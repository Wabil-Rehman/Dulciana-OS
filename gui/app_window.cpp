#include "app_window.h"
#include "theme.h"
#include <QHBoxLayout>
#include <QPainter>
#include <QVBoxLayout>

AppWindow::AppWindow(const QString& title, const QString& icon, int pid, OsApp* app, QWidget* parent)
    : QWidget(parent), pid(pid), app(app)
{
    setAccessibleName(title);
    setMouseTracking(true);   // for the resize cursor at the edges

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(SHADOW + 1, SHADOW + 1, SHADOW + 1, SHADOW + 1);
    mainLayout->setSpacing(0);

    // Title bar. It ignores the mouse, so dragging is handled by this class.
    auto* titleBar = new QWidget(this);
    titleBar->setFixedHeight(TITLE_HEIGHT);
    titleBar->setCursor(Qt::ArrowCursor);
    auto* bar = new QHBoxLayout(titleBar);
    bar->setContentsMargins(12, 0, 6, 0);
    bar->setSpacing(6);
    titleLabel = new QLabel(QString("%1  <b>%2</b> &nbsp;<span style='color:#b8a080'>PID %3</span>")
        .arg(icon, title.toHtmlEscaped()).arg(pid), titleBar);
    titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    bar->addWidget(titleLabel);
    bar->addStretch();

    QPushButton* minButton = titleButton("─", "Minimize", "#d97706");
    connect(minButton, &QPushButton::clicked, this, [this] { emit minimizeRequested(this->pid); });
    maxButton = titleButton("☐", "Maximize", "#d97706");
    connect(maxButton, &QPushButton::clicked, this, &AppWindow::toggleMaximized);
    QPushButton* closeButton = titleButton("✕", "Close", "#d5372e");
    connect(closeButton, &QPushButton::clicked, this, [this] { emit closeRequested(this->pid); });
    for (auto* b : {minButton, maxButton, closeButton}) bar->addWidget(b);
    mainLayout->addWidget(titleBar);

    app->setParent(this);
    app->setCursor(Qt::ArrowCursor);
    mainLayout->addWidget(app, 1);

    const QSize extra(2 * SHADOW + 2, 2 * SHADOW + 2 + TITLE_HEIGHT);
    resize(app->preferredSize() + extra);
    setMinimumSize(QSize(340, 220).expandedTo(app->minimumSizeHint()) + extra);
}

QPushButton* AppWindow::titleButton(const QString& text, const QString& name, const QString& hoverColor) {
    auto* b = new QPushButton(text, this);
    b->setToolTip(name);
    b->setAccessibleName(name);
    b->setFixedSize(32, 24);
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::NoFocus);
    b->setStyleSheet(QString(
        "QPushButton { background: rgba(80,60,20,0.6); color: #d8c49a; border: none; border-radius: 6px; padding: 0; }"
        "QPushButton:hover { background: %1; color: white; }").arg(hoverColor));
    return b;
}

void AppWindow::setActive(bool a) {
    if (active == a) return;
    active = a;
    update();
}

// ---- Painting --------------------------------------------------------------

void AppWindow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF f = QRectF(frame()).adjusted(0.5, 0.5, -0.5, -0.5);

    if (!filled) {
        p.setBrush(Qt::NoBrush);
        for (int i = 1; i < SHADOW; i++) {
            p.setPen(QColor(0, 0, 0, (SHADOW - i) * (active ? 9 : 5)));
            p.drawRoundedRect(f.adjusted(-i, -i, i, i), 10 + i, 10 + i);
        }
    }

    // Frame and title bar
    p.setPen(QPen(active ? QColor(245, 158, 11, 190) : QColor(120, 95, 35), 1));
    p.setBrush(Theme::WINDOW);
    p.drawRoundedRect(f, 8, 8);
    QLinearGradient title(f.left(), 0, f.right(), 0);
    title.setColorAt(0.0, QColor(42, 34, 16));
    title.setColorAt(0.5, active ? QColor(62, 48, 20) : QColor(46, 37, 18));
    title.setColorAt(1.0, QColor(42, 34, 16));
    p.setPen(Qt::NoPen);
    p.setBrush(title);
    p.drawRoundedRect(f.adjusted(1, 1, -1, TITLE_HEIGHT - f.height()), 7, 7);
    p.setPen(QColor(245, 158, 11, active ? 110 : 45));
    const qreal line = SHADOW + 1 + TITLE_HEIGHT - 0.5;
    p.drawLine(QPointF(f.left() + 1, line), QPointF(f.right() - 1, line));
}

// ---- Moving and resizing ---------------------------------------------------

bool AppWindow::onTitleBar(const QPoint& pos) const {
    const QRect f = frame();
    return f.contains(pos) && pos.y() < f.top() + TITLE_HEIGHT;
}

Qt::Edges AppWindow::edgesAt(const QPoint& pos) const {
    if (filled) return {};
    const QRect f = frame();
    if (f.adjusted(3, 3, -3, -3).contains(pos)) return {};
    const int corner = 16;
    Qt::Edges edges;
    if (pos.x() < f.left() + 3) edges |= Qt::LeftEdge;
    if (pos.x() > f.right() - 3) edges |= Qt::RightEdge;
    if (pos.y() < f.top() + 3) edges |= Qt::TopEdge;
    if (pos.y() > f.bottom() - 3) edges |= Qt::BottomEdge;
    // Near a corner both edges move
    if (edges & (Qt::TopEdge | Qt::BottomEdge)) {
        if (pos.x() < f.left() + corner) edges |= Qt::LeftEdge;
        if (pos.x() > f.right() - corner) edges |= Qt::RightEdge;
    }
    if (edges & (Qt::LeftEdge | Qt::RightEdge)) {
        if (pos.y() < f.top() + corner) edges |= Qt::TopEdge;
        if (pos.y() > f.bottom() - corner) edges |= Qt::BottomEdge;
    }
    return edges;
}

void AppWindow::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    dragStart = mapToParent(e->pos());
    startGeometry = geometry();
    resizing = edgesAt(e->pos());
    dragging = !resizing && !filled && onTitleBar(e->pos());
}

void AppWindow::mouseMoveEvent(QMouseEvent* e) {
    const QPoint mouse = mapToParent(e->pos());
    if (dragging) {
        // The title bar always stays reachable
        QPoint pos = startGeometry.topLeft() + mouse - dragStart;
        const QSize area = parentWidget()->size();
        pos.setX(qBound(140 - width(), pos.x(), area.width() - 140));
        pos.setY(qBound(-SHADOW, pos.y(), area.height() - TITLE_HEIGHT - SHADOW));
        move(pos);
        return;
    }
    if (resizing) {
        resizeTo(mouse);
        return;
    }
    const Qt::Edges edges = edgesAt(e->pos());
    const bool horizontal = edges & (Qt::LeftEdge | Qt::RightEdge);
    const bool vertical = edges & (Qt::TopEdge | Qt::BottomEdge);
    if (horizontal && vertical) {
        const bool falling = edges == (Qt::LeftEdge | Qt::TopEdge) || edges == (Qt::RightEdge | Qt::BottomEdge);
        setCursor(falling ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
    } else {
        setCursor(horizontal ? Qt::SizeHorCursor : vertical ? Qt::SizeVerCursor : Qt::ArrowCursor);
    }
}

void AppWindow::resizeTo(const QPoint& mouse) {
    const QPoint delta = mouse - dragStart;
    QRect g = startGeometry;
    if (resizing & Qt::RightEdge) g.setRight(qMax(g.left() + minimumWidth() - 1, g.right() + delta.x()));
    if (resizing & Qt::BottomEdge) g.setBottom(qMax(g.top() + minimumHeight() - 1, g.bottom() + delta.y()));
    if (resizing & Qt::LeftEdge) g.setLeft(qMin(g.right() - minimumWidth() + 1, g.left() + delta.x()));
    if (resizing & Qt::TopEdge) g.setTop(qBound(-SHADOW, g.top() + delta.y(), g.bottom() - minimumHeight() + 1));
    setGeometry(g);
}

void AppWindow::mouseReleaseEvent(QMouseEvent*) {
    dragging = false;
    resizing = {};
}

void AppWindow::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && onTitleBar(e->pos())) toggleMaximized();
}

void AppWindow::fillParent() {
    setGeometry(parentWidget()->rect().adjusted(-SHADOW, -SHADOW, SHADOW, SHADOW));
}

void AppWindow::toggleMaximized() {
    filled = !filled;
    if (filled) {
        normalGeometry = geometry();
        fillParent();
    } else {
        setGeometry(normalGeometry);
    }
    maxButton->setToolTip(filled ? "Restore" : "Maximize");
    maxButton->setAccessibleName(maxButton->toolTip());
    maxButton->setText(filled ? "❐" : "☐");
    raise();
}

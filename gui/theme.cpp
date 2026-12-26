// ============================================================================
// Dulciana OS - Theme Implementation
// ============================================================================
#include "theme.h"
#include <QPainter>
#include <QPolygonF>
#include <QStyle>
#include <cmath>

QString Theme::styleSheet() {
    return QStringLiteral(R"(
* { font-family: 'Ubuntu', 'Noto Sans', 'Noto Color Emoji', sans-serif; font-size: 13px; color: #fef3c7; }

/* ---- Text ---- */
QLabel { background: transparent; }
QLabel[kind="title"]   { font-size: 17px; font-weight: bold; }
QLabel[kind="caption"] { color: #b8a080; font-size: 12px; }
QLabel[kind="status"]  { color: #b8a080; font-size: 12px; }
QLabel[kind="good"]    { color: #4ac864; font-size: 12px; }
QLabel[kind="bad"]     { color: #ff8a7a; font-size: 12px; }
QLabel[kind="panel"]   { background: #14100a; border: 1px solid #3d3210; border-radius: 6px; padding: 12px;
                         font-family: 'Ubuntu Mono', 'DejaVu Sans Mono', 'Noto Color Emoji', monospace; }

/* ---- Buttons ---- */
QPushButton { background: #3d3210; color: #fef3c7; border: 1px solid #5a4a18; border-radius: 6px; padding: 6px 14px; }
QPushButton:hover   { background: #5a4a18; }
QPushButton:pressed { background: #2a2210; }
QPushButton:checked { background: #6b5316; border-color: #f59e0b; }
QPushButton:disabled { color: #7d6c4c; background: #241d0c; border-color: #3a3012; }
QPushButton:focus { border-color: #fbbf24; }
QPushButton[kind="primary"] { background: qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #f59e0b,stop:1 #d97706);
                              color: #1a1408; border: none; font-weight: bold; padding: 8px 16px; }
QPushButton[kind="primary"]:hover    { background: #fbbf24; }
QPushButton[kind="primary"]:pressed  { background: #b45309; }
QPushButton[kind="primary"]:disabled { background: #4a3a14; color: #8d7b58; }
QPushButton[kind="danger"] { background: #b3261e; color: white; border: none; font-weight: bold; padding: 8px 16px; }
QPushButton[kind="danger"]:hover    { background: #d5372e; }
QPushButton[kind="danger"]:pressed  { background: #8c1d17; }
QPushButton[kind="danger"]:disabled { background: #46201c; color: #a08078; }

/* ---- Input ---- */
QLineEdit, QTextEdit, QPlainTextEdit, QSpinBox, QTimeEdit, QListWidget, QTableWidget, QComboBox {
    background: #14100a; color: #fef3c7; border: 1px solid #5a4a18; border-radius: 6px; padding: 6px;
    selection-background-color: #8a5a0c; selection-color: #fff7dc; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QTimeEdit:focus { border-color: #f59e0b; }
QTextEdit, QPlainTextEdit { font-family: 'Ubuntu Mono', 'DejaVu Sans Mono', 'Noto Color Emoji', monospace; font-size: 14px; }
QSpinBox::up-button, QTimeEdit::up-button { width: 18px; margin: 2px 2px 0 0; }
QSpinBox::down-button, QTimeEdit::down-button { width: 18px; margin: 0 2px 2px 0; }
QCheckBox { spacing: 6px; }

/* ---- Lists and tables ---- */
QListWidget::item { padding: 8px; border-bottom: 1px solid #2a2210; }
QListWidget::item:selected { background: #6b5316; color: #fff7dc; }
QTableWidget { gridline-color: #2a2210; padding: 0; }
QTableWidget::item:selected { background: #6b5316; color: #fff7dc; }
QHeaderView { background: #2a2210; }
QHeaderView::section { background: #2a2210; color: #d8c49a; border: none; border-right: 1px solid #3d3210;
                       padding: 6px; font-weight: bold; font-size: 12px; }
QTableCornerButton::section { background: #2a2210; border: none; }

/* ---- Bars ---- */
QProgressBar { background: #14100a; border: 1px solid #5a4a18; border-radius: 5px; text-align: center; min-height: 14px; }
QProgressBar::chunk { background: #d97706; border-radius: 4px; }
QSlider::groove:horizontal { background: #3d3210; height: 5px; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #f59e0b; border-radius: 2px; }
QSlider::handle:horizontal { background: #fbbf24; width: 14px; margin: -5px 0; border-radius: 7px; }
QScrollBar:vertical   { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle { background: #5a4a18; border-radius: 3px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:hover { background: #8a6d20; }
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page { background: none; border: none; width: 0; height: 0; }

/* ---- Tabs ---- */
QTabWidget::pane { border: 1px solid #3d3210; border-radius: 6px; top: -1px; }
QTabBar::tab { background: transparent; color: #b8a080; padding: 7px 14px; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #fbbf24; border-bottom-color: #f59e0b; font-weight: bold; }
QTabBar::tab:hover { color: #fef3c7; }

/* ---- Menus and dialogs ---- */
QMenu { background: #1f180a; border: 1px solid #6b5316; border-radius: 8px; padding: 6px; }
QMenu::item { padding: 6px 28px 6px 14px; border-radius: 5px; }
QMenu::item:selected { background: #5a4a18; }
QMenu::separator { height: 1px; background: #3d3210; margin: 6px 8px; }
QDialog, QMessageBox { background: #1a1408; }
QToolTip { background: #2a2210; color: #fef3c7; border: 1px solid #8a6d20; padding: 5px; font-size: 12px; }
QFileDialog QListView, QFileDialog QTreeView { background: #14100a; border: 1px solid #5a4a18; }
)");
}

QIcon Theme::programIcon() {
    QPixmap pixmap(256, 256);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    QPolygonF hexagon;
    for (int i = 0; i < 6; i++) {
        const double a = i * std::acos(-1.0) / 3;
        hexagon << QPointF(128 + 116 * std::sin(a), 128 - 116 * std::cos(a));
    }
    p.setPen(QPen(QColor(180, 83, 9), 12, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(GOLD);
    p.drawPolygon(hexagon);
    p.setFont(font(130, true));
    p.setPen(WINDOW);
    p.drawText(pixmap.rect(), Qt::AlignCenter, "D");
    p.end();
    return QIcon(pixmap);
}

QFont Theme::font(int pixelSize, bool bold) {
    QFont f;
    f.setFamilies({"Ubuntu", "Noto Sans", "Noto Color Emoji"});
    f.setPixelSize(pixelSize);
    f.setBold(bold);
    return f;
}

static QLabel* makeLabel(const QString& text, const char* kind, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setProperty("kind", kind);
    return label;
}

QLabel* Theme::title(const QString& text, QWidget* parent) { return makeLabel(text, "title", parent); }
QLabel* Theme::caption(const QString& text, QWidget* parent) { return makeLabel(text, "caption", parent); }

QLabel* Theme::status(const QString& text, QWidget* parent) {
    QLabel* label = makeLabel(text, "status", parent);
    label->setWordWrap(true);
    label->setMinimumHeight(18);
    return label;
}

void Theme::setStatus(QLabel* label, const QString& text, const char* kind) {
    label->setText(text);
    if (label->property("kind").toString() == kind) return;
    label->setProperty("kind", kind);
    label->style()->unpolish(label);   // apply the rules of the new kind
    label->style()->polish(label);
}

static QPushButton* makeButton(const QString& text, const char* kind, QWidget* parent) {
    auto* b = new QPushButton(text, parent);
    b->setCursor(Qt::PointingHandCursor);
    if (kind) b->setProperty("kind", kind);
    return b;
}

QPushButton* Theme::button(const QString& text, QWidget* parent) { return makeButton(text, nullptr, parent); }
QPushButton* Theme::primaryButton(const QString& text, QWidget* parent) { return makeButton(text, "primary", parent); }
QPushButton* Theme::dangerButton(const QString& text, QWidget* parent) { return makeButton(text, "danger", parent); }

QColor Theme::stateColor(ProcessState state) {
    switch (state) {
        case ProcessState::RUNNING:    return QColor(74, 222, 128);
        case ProcessState::READY:      return QColor(96, 175, 255);
        case ProcessState::WAITING:    return QColor(245, 178, 60);
        case ProcessState::TERMINATED: return QColor(255, 120, 105);
        case ProcessState::NEW:        break;
    }
    return MUTED;
}

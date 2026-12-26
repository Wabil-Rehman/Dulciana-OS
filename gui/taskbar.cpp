#include "taskbar.h"
#include "theme.h"
#include <QLinearGradient>
#include <QPainter>
#include <QTime>

// ---- TaskButton ------------------------------------------------------------

TaskButton::TaskButton(const QString& icon, const QString& name, int pid, QWidget* parent)
    : QPushButton(icon, parent), icon(icon), name(name)
{
    setCheckable(true);
    setMaximumWidth(170);
    setFixedHeight(34);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setToolTip(QString("%1 (PID %2)").arg(name).arg(pid));
    setAccessibleName(QString("Task %1").arg(name));
    setStyleSheet("QPushButton { padding: 0 4px; background: rgba(50,40,16,0.8); }"
                  "QPushButton:hover { background: #5a4a18; }"
                  "QPushButton:checked { background: #6b5316; border-color: #f59e0b; }");
}

void TaskButton::resizeEvent(QResizeEvent* event) {
    QPushButton::resizeEvent(event);
    const int room = width() - fontMetrics().horizontalAdvance(icon) - 26;
    setText(room < 36 ? icon : icon + "  " + fontMetrics().elidedText(name, Qt::ElideRight, room));
}

// ---- Taskbar ---------------------------------------------------------------

Taskbar::Taskbar(QWidget* parent) : QWidget(parent) {
    setFixedHeight(52);
    auto* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(10, 6, 12, 6);
    mainLayout->setSpacing(6);

    startBtn = Theme::primaryButton("⬡ Dulciana", this);
    startBtn->setFixedHeight(38);
    startBtn->setFocusPolicy(Qt::NoFocus);
    startBtn->setToolTip("All applications and shut down");
    connect(startBtn, &QPushButton::clicked, this, &Taskbar::startMenuClicked);
    mainLayout->addWidget(startBtn);
    mainLayout->addWidget(separator());

    // Pinned apps quick-launch area
    pinnedLayout = new QHBoxLayout;
    pinnedLayout->setSpacing(4);
    mainLayout->addLayout(pinnedLayout);
    mainLayout->addWidget(separator());

    // Running task area
    taskLayout = new QHBoxLayout;
    taskLayout->setSpacing(4);
    mainLayout->addLayout(taskLayout, 1);
    taskLayout->addStretch(0);

    // System info and clock
    const QString box = "QLabel { background: rgba(25,20,8,0.6); border: 1px solid rgba(120,90,30,0.5);"
                        " border-radius: 6px; padding: 2px 10px; font-size: 12px; %1 }";
    sysInfoLabel = new QLabel(this);
    sysInfoLabel->setMinimumWidth(178);
    sysInfoLabel->setStyleSheet(box.arg("color: #d8c49a;"));
    mainLayout->addWidget(sysInfoLabel);
    clockLabel = new QLabel(this);
    clockLabel->setStyleSheet(box.arg("font-weight: bold;"));
    mainLayout->addWidget(clockLabel);

    auto showTime = [this] { clockLabel->setText(QTime::currentTime().toString("hh:mm:ss AP")); };
    clockTimer = new QTimer(this);
    connect(clockTimer, &QTimer::timeout, this, showTime);
    clockTimer->start(1000);
    showTime();
    updateSystemInfo(0, 0, 0, 0);
}

QWidget* Taskbar::separator() {
    auto* line = new QWidget(this);
    line->setFixedSize(1, 30);
    line->setStyleSheet("background: rgba(180,150,60,0.3);");
    return line;
}

void Taskbar::addPinned(const QString& name, const QString& icon) {
    auto* btn = new QPushButton(icon, this);
    btn->setFixedSize(38, 38);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setToolTip(name);
    btn->setAccessibleName("Pinned " + name);
    btn->setStyleSheet(
        "QPushButton { background: rgba(35,28,12,0.7); border: 1px solid rgba(140,110,40,0.35);"
        "  border-radius: 10px; font-size: 18px; padding: 0; }"
        "QPushButton:hover { background: rgba(60,48,18,0.9); border-color: rgba(251,191,36,0.65); }"
        "QPushButton:pressed { background: rgba(245,158,11,0.35); }");
    connect(btn, &QPushButton::clicked, this, [this, name] { emit pinnedAppClicked(name); });
    pinnedLayout->addWidget(btn);
}

void Taskbar::addTask(int pid, const QString& name, const QString& icon) {
    auto* btn = new TaskButton(icon, name, pid, this);
    connect(btn, &QPushButton::clicked, this, [this, pid] { emit taskClicked(pid); });
    taskLayout->insertWidget(taskLayout->count() - 1, btn, 1);   // before the stretch
    taskButtons[pid] = btn;
}

void Taskbar::removeTask(int pid) {
    auto it = taskButtons.find(pid);
    if (it == taskButtons.end()) return;
    it->second->hide();
    it->second->deleteLater();
    taskButtons.erase(it);
}

void Taskbar::setActiveTask(int pid) {
    for (auto& [id, btn] : taskButtons) btn->setChecked(id == pid);
}

void Taskbar::updateSystemInfo(int processes, int memUsed, int memTotal, double cpuUse) {
    sysInfoLabel->setText(QString("%1 %2  |  CPU %3%\nRAM %4 / %5 KB")
        .arg(processes).arg(processes == 1 ? "process" : "processes").arg(qRound(cpuUse * 100))
        .arg(memUsed).arg(memTotal));
}

void Taskbar::paintEvent(QPaintEvent*) {
    QPainter p(this);

    // Dark warm glass taskbar
    QLinearGradient bg(0, 0, 0, height());
    bg.setColorAt(0.0, QColor(25, 20, 8));
    bg.setColorAt(1.0, QColor(15, 12, 5));
    p.fillRect(rect(), bg);

    // Top border - golden glow
    QLinearGradient topGlow(0, 0, width(), 0);
    topGlow.setColorAt(0.0, QColor(251, 191, 36, 0));
    topGlow.setColorAt(0.2, QColor(245, 158, 11, 45));
    topGlow.setColorAt(0.5, QColor(253, 224, 71, 60));
    topGlow.setColorAt(0.8, QColor(245, 158, 11, 45));
    topGlow.setColorAt(1.0, QColor(251, 191, 36, 0));
    p.setPen(QPen(QBrush(topGlow), 1));
    p.drawLine(0, 0, width(), 0);
}

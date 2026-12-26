#include "boot_screen.h"
#include "wallpaper.h"
#include <QFont>
#include <QGraphicsDropShadowEffect>
#include <QGuiApplication>
#include <QScreen>
#include <QVBoxLayout>

BootScreen::BootScreen(Kernel* kernel, QWidget* parent)
    : QWidget(parent), kernel(kernel), steps(kernel->bootSteps())
{
    setFixedSize(960, 600);
    setWindowFlags(Qt::FramelessWindowHint);
    setWindowTitle("Dulciana OS");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(14);
    layout->addStretch(3);

    auto addLine = [&](const QString& text, const QString& style) {
        auto* label = new QLabel(text, this);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet(style);
        layout->addWidget(label);
        return label;
    };

    QLabel* title = addLine("Dulciana OS", "color: white; font-size: 64px; font-weight: bold;");
    auto* glow = new QGraphicsDropShadowEffect(title);
    glow->setColor(QColor(251, 191, 36));
    glow->setBlurRadius(45);
    glow->setOffset(0, 0);
    title->setGraphicsEffect(glow);
    addLine("Multi-Process Operating System Simulator", "color: #d8a63a; font-size: 18px;");
    addLine("v2.0 — CL-2006 OS Lab Project", "color: #a08646; font-size: 13px;");
    layout->addSpacing(36);

    progressBar = new QProgressBar(this);
    progressBar->setRange(0, (int)steps.size());
    progressBar->setFixedSize(440, 6);
    progressBar->setTextVisible(false);
    progressBar->setStyleSheet(
        "QProgressBar { background: rgba(90,70,25,0.6); border: none; border-radius: 3px; min-height: 6px; }"
        "QProgressBar::chunk { background: #f59e0b; border-radius: 3px; }");
    layout->addWidget(progressBar, 0, Qt::AlignCenter);
    statusLabel = addLine("Starting...", "color: #d8c49a; font-size: 14px;"
                          " font-family: 'Ubuntu Mono', 'DejaVu Sans Mono', monospace;");
    layout->addStretch(2);

    addLine("Wabil Rehman  •  Haroon Noor  •  Moiz Tariq", "color: #a08646; font-size: 13px;");
    layout->addSpacing(18);

    bootTimer = new QTimer(this);
    connect(bootTimer, &QTimer::timeout, this, &BootScreen::runNextStep);
}

void BootScreen::startBoot() {
    if (QScreen* screen = QGuiApplication::primaryScreen())
        move(screen->availableGeometry().center() - rect().center());
    show();
    bootTimer->start(260);
}

void BootScreen::runNextStep() {
    const QString line = steps[nextStep]();
    kernel->logger()->info("Kernel", line);
    statusLabel->setText(line);
    progressBar->setValue((int)++nextStep);
    if (nextStep < steps.size()) return;
    bootTimer->stop();
    QTimer::singleShot(700, this, &BootScreen::bootComplete);
}

void BootScreen::paintEvent(QPaintEvent*) {
    static const QPixmap background = makeWallpaper(size(), devicePixelRatioF(), 60);
    QPainter(this).drawPixmap(0, 0, background);
}

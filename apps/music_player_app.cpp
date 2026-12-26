#include "music_player_app.h"
#include "../gui/theme.h"
#include <QHBoxLayout>
#include <QPainter>
#include <QRandomGenerator>
#include <QVBoxLayout>

// ---- Equalizer -------------------------------------------------------------

Equalizer::Equalizer(QWidget* parent) : QWidget(parent), levels(24, 3) {
    setMinimumHeight(110);
}

void Equalizer::step(bool playing) {
    for (int& level : levels) {
        const int target = playing ? QRandomGenerator::global()->bounded(12, 100) : 3;
        level = (level + 2 * target) / 3;
    }
    update();
}

void Equalizer::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::FIELD);
    p.drawRoundedRect(rect(), 10, 10);
    const double slot = (width() - 32.0) / levels.size();
    const double room = height() - 28;
    QLinearGradient gold(0, 14, 0, height() - 14);
    gold.setColorAt(0, Theme::GOLD_LIGHT);
    gold.setColorAt(1, QColor(180, 83, 9));
    p.setBrush(gold);
    for (int i = 0; i < levels.size(); i++) {
        const double h = qMax(3.0, room * levels[i] / 100);
        p.drawRoundedRect(QRectF(16 + i * slot + 1.5, height() - 14 - h, slot - 3, h), 2, 2);
    }
}

// ---- Player ----------------------------------------------------------------

MusicPlayerApp::MusicPlayerApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 14, 18, 14);
    layout->setSpacing(10);
    layout->addWidget(Theme::title("🎵 Music Player", this));

    equalizer = new Equalizer(this);
    layout->addWidget(equalizer, 1);

    trackLabel = new QLabel(this);
    trackLabel->setAlignment(Qt::AlignCenter);
    trackLabel->setStyleSheet("font-size: 16px; font-weight: bold;");
    layout->addWidget(trackLabel);

    auto* timeRow = new QHBoxLayout;
    slider = new QSlider(Qt::Horizontal, this);
    timeLabel = Theme::caption("", this);
    timeRow->addWidget(slider, 1);
    timeRow->addWidget(timeLabel);
    layout->addLayout(timeRow);

    auto* controls = new QHBoxLayout;
    controls->setSpacing(12);
    auto roundButton = [this](const QString& icon, const QString& name, int size, bool primary) {
        auto* b = primary ? Theme::primaryButton(icon, this) : Theme::button(icon, this);
        b->setToolTip(name);
        b->setAccessibleName(name);
        b->setFixedSize(size, size);
        b->setStyleSheet(QString("QPushButton { border-radius: %1px; padding: 0; font-size: %2px; }").arg(size / 2).arg(size / 3));
        return b;
    };
    auto* prevBtn = roundButton("⏮", "Previous track", 42, false);
    playBtn = roundButton("▶", "Play or pause", 54, true);
    auto* nextBtn = roundButton("⏭", "Next track", 42, false);
    controls->addStretch();
    for (auto* b : {prevBtn, playBtn, nextBtn}) controls->addWidget(b);
    controls->addStretch();
    layout->addLayout(controls);

    statusLabel = Theme::status("Simulated playback, press play", this);
    statusLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(statusLabel);

    connect(playBtn, &QPushButton::clicked, this, [this] {
        playing = !playing;
        playBtn->setText(playing ? "⏸" : "▶");
        if (playing) playNextSecond();
    });
    connect(nextBtn, &QPushButton::clicked, this, [this] { selectTrack(trackIndex + 1); });
    connect(prevBtn, &QPushButton::clicked, this, [this] { selectTrack(trackIndex - 1); });
    connect(slider, &QSlider::sliderMoved, this, [this](int seconds) { position = seconds; showTime(); });
    selectTrack(0);
}

void MusicPlayerApp::onAttached() {
    connect(kernel, &Kernel::tickCompleted, this, [this](int tick) {
        bool mine = false, busy = false;
        for (const IODevice& d : kernel->resourceAllocator()->getDevices()) {
            if (d.id != Resource::Audio) continue;
            busy = d.busy && d.currentPid != pid;
            mine = d.currentPid == pid;
        }
        if (isVisible()) equalizer->step(mine && playing);
        if (tick % 5 != 0) return;
        if (!playing) Theme::setStatus(statusLabel, "Paused");
        else if (busy) Theme::setStatus(statusLabel, "Sharing the Audio device with another player");
        else Theme::setStatus(statusLabel, "Playing in the background (Q3)", "good");
    });
}

void MusicPlayerApp::playNextSecond() {
    if (requested) return;
    requested = true;
    kernel->submit(pid, {{Op::CPU, 1, 0}, {Op::IO, Resource::Audio, 9}});
}

void MusicPlayerApp::onIoFinished(int deviceId) {
    if (deviceId != Resource::Audio) return;
    requested = false;
    if (!playing) return;
    if (++position >= tracks[trackIndex].seconds) selectTrack(trackIndex + 1);
    showTime();
    playNextSecond();
}

void MusicPlayerApp::selectTrack(int index) {
    trackIndex = (index + tracks.size()) % tracks.size();
    position = 0;
    trackLabel->setText(tracks[trackIndex].name);
    slider->setRange(0, tracks[trackIndex].seconds);
    showTime();
}

void MusicPlayerApp::showTime() {
    auto text = [](int s) { return QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0')); };
    if (!slider->isSliderDown()) slider->setValue(position);
    timeLabel->setText(text(position) + " / " + text(tracks[trackIndex].seconds));
}

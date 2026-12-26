#ifndef MUSIC_PLAYER_APP_H
#define MUSIC_PLAYER_APP_H
#include "os_app.h"
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QVector>

// Moving bars, drawn while the Audio device works for this player
class Equalizer : public QWidget {
public:
    explicit Equalizer(QWidget* parent);
    void step(bool playing);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QVector<int> levels;
};

// Simulated playback: every second of music needs a little CPU to decode it and
// then the Audio device for the rest of that second. There is one Audio device,
// so two players share it and each gets on at half speed.
class MusicPlayerApp : public OsApp {
    Q_OBJECT
public:
    explicit MusicPlayerApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(420, 400); }
    int getPosition() const { return position; }

protected:
    void onAttached() override;
    void onIoFinished(int deviceId) override;

private:
    void playNextSecond();
    void selectTrack(int index);
    void showTime();

    struct Track { QString name; int seconds; };
    const QVector<Track> tracks = {
        {"Midnight Sonata", 214}, {"Electric Dreams", 187}, {"Neon Pulse", 203},
        {"Cosmic Wave", 241}, {"Digital Rain", 176}};

    Equalizer* equalizer;
    QLabel* trackLabel;
    QLabel* timeLabel;
    QSlider* slider;
    QPushButton* playBtn;
    QLabel* statusLabel;
    bool playing = false;
    bool requested = false;     // one second is on its way through the kernel
    int trackIndex = 0;
    int position = 0;           // seconds
};
#endif

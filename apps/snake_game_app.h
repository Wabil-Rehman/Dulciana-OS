#ifndef SNAKE_GAME_APP_H
#define SNAKE_GAME_APP_H
#include "os_app.h"
#include <QKeyEvent>
#include <deque>

// The snake makes one move for every tick its process has the CPU. While you
// play, the process is busy: start a few CPU-bound processes in Kernel Lab and
// the snake slows down, because it has to share the two cores.
class SnakeGameApp : public OsApp {
    Q_OBJECT
public:
    explicit SnakeGameApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(436, 420); }
    void onMinimized(bool minimized) override;

    enum State { START, PLAYING, PAUSED, GAME_OVER };
    State getState() const { return state; }
    int getScore() const { return score; }
    QPoint getHead() const { return snake.front(); }

protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void onCpuTick() override;

private:
    void resetGame();
    void setState(State s);
    void turn(const QPoint& wanted);
    void moveSnake();
    void spawnFood();

    static const int GRID_W = 22, GRID_H = 18;

    std::deque<QPoint> snake;
    QPoint food;
    QPoint direction{1, 0};
    QPoint nextDirection{1, 0};   // buffered direction
    State state = START;
    int score = 0;
    int highScore = 0;
};
#endif

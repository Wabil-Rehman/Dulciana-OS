#include "snake_game_app.h"
#include "../gui/theme.h"
#include <QMap>
#include <QPainter>
#include <QRandomGenerator>
#include <algorithm>

SnakeGameApp::SnakeGameApp(QWidget* parent) : OsApp(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(300, 290);
    resetGame();
}

void SnakeGameApp::resetGame() {
    const QPoint middle(GRID_W / 2, GRID_H / 2);
    snake = {middle, middle - QPoint(1, 0), middle - QPoint(2, 0)};
    direction = nextDirection = QPoint(1, 0);
    score = 0;
    spawnFood();
}

void SnakeGameApp::setState(State s) {
    state = s;
    kernel->setBusy(pid, state == PLAYING);   // needs the CPU only while playing
    update();
}

void SnakeGameApp::onMinimized(bool minimized) {
    if (minimized && state == PLAYING) setState(PAUSED);
}

void SnakeGameApp::onCpuTick() {
    if (state == PLAYING) moveSnake();
}

void SnakeGameApp::spawnFood() {
    do {
        food = QPoint(QRandomGenerator::global()->bounded(GRID_W),
                      QRandomGenerator::global()->bounded(GRID_H));
    } while (std::find(snake.begin(), snake.end(), food) != snake.end());
}

void SnakeGameApp::moveSnake() {
    direction = nextDirection;
    const QPoint head = snake.front() + direction;
    const bool eats = head == food;

    // The end of the tail moves away in the same step, so its cell is free
    if (!eats) snake.pop_back();
    const bool hitWall = !QRect(0, 0, GRID_W, GRID_H).contains(head);
    const bool hitSelf = std::find(snake.begin(), snake.end(), head) != snake.end();
    if (hitWall || hitSelf) {
        highScore = qMax(highScore, score);
        setState(GAME_OVER);
        return;
    }
    snake.push_front(head);
    if (eats) {
        score += 10;
        if ((int)snake.size() == GRID_W * GRID_H) { setState(GAME_OVER); return; }   // board is full
        spawnFood();
    }
    update();
}

void SnakeGameApp::turn(const QPoint& wanted) {
    if (wanted != -direction) nextDirection = wanted;   // never straight back into itself
}

void SnakeGameApp::keyPressEvent(QKeyEvent* e) {
    static const QMap<int, QPoint> directions = {
        {Qt::Key_Up, {0, -1}}, {Qt::Key_W, {0, -1}}, {Qt::Key_Down, {0, 1}}, {Qt::Key_S, {0, 1}},
        {Qt::Key_Left, {-1, 0}}, {Qt::Key_A, {-1, 0}}, {Qt::Key_Right, {1, 0}}, {Qt::Key_D, {1, 0}}};
    const bool space = e->key() == Qt::Key_Space;
    if (!space && !directions.contains(e->key())) { OsApp::keyPressEvent(e); return; }

    if (state == GAME_OVER) {
        if (!space) return;       // an arrow pressed too late must not start a new game
        resetGame();
    } else if (state == PLAYING && space) {
        setState(PAUSED);
        return;
    }
    if (!space) turn(directions[e->key()]);
    if (state != PLAYING) setState(PLAYING);
}

void SnakeGameApp::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // The board fills the window and stays centred
    const int header = 38, margin = 12;
    const int cell = qMin((width() - 2 * margin) / GRID_W, (height() - header - margin) / GRID_H);
    const QRect board((width() - cell * GRID_W) / 2, header + (height() - header - margin - cell * GRID_H) / 2,
                      cell * GRID_W, cell * GRID_H);
    auto text = [&](int size, bool bold, const QColor& color, const QRect& where, int flags, const QString& s) {
        p.setFont(Theme::font(size, bold));
        p.setPen(color);
        p.drawText(where, flags, s);
    };

    const QRect head(board.left(), 0, board.width(), header);
    text(16, true, Theme::TEXT, head, Qt::AlignLeft | Qt::AlignVCenter, QString("Score: %1").arg(score));
    text(13, false, Theme::MUTED, head, Qt::AlignRight | Qt::AlignVCenter, QString("Best: %1").arg(highScore));

    p.setBrush(QColor(12, 10, 4));
    p.setPen(QPen(QColor(110, 88, 34), 1));
    p.drawRoundedRect(board.adjusted(-2, -2, 2, 2), 5, 5);

    auto cellRect = [&](const QPoint& at, int inset) {
        return QRect(board.left() + at.x() * cell, board.top() + at.y() * cell, cell, cell)
            .adjusted(inset, inset, -inset, -inset);
    };

    // Food
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(239, 90, 80));
    p.drawEllipse(cellRect(food, 3));

    // Snake: bright head, body fades towards the tail
    for (size_t i = snake.size(); i-- > 0;) {
        if (i == 0) p.setBrush(QColor(253, 224, 71));
        else p.setBrush(QColor(217, 119, 6, qMax(110, 235 - (int)i * 4)));
        p.drawRoundedRect(cellRect(snake[i], 1), 4, 4);
    }
    if (state == PLAYING) return;

    // Message in the middle of the board
    p.fillRect(board, QColor(0, 0, 0, 165));
    const int y = board.center().y();
    auto line = [&](int offset, int size, bool bold, const QColor& color, const QString& s) {
        text(size, bold, color, QRect(board.left(), y + offset - 24, board.width(), 48), Qt::AlignCenter, s);
    };
    if (state == GAME_OVER) {
        line(-46, 30, true, QColor(255, 120, 105), "GAME OVER");
        line(-4, 20, true, Theme::GOLD_LIGHT, QString("Score: %1").arg(score));
        line(36, 14, false, Theme::TEXT, "Press SPACE to play again");
    } else {
        // Above the middle, where the snake starts
        line(-96, 30, true, Theme::GOLD_LIGHT, state == PAUSED ? "PAUSED" : "🐍 SNAKE");
        line(-56, 14, false, Theme::TEXT, state == PAUSED ? "Any arrow key or SPACE to go on"
                                                          : "Arrow keys or WASD to start");
        line(-32, 13, false, Theme::MUTED, "SPACE pauses the game");
    }
}

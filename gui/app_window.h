// ============================================================================
// Dulciana OS - Application Window
// Title bar with the PID, dragging, resizing, maximizing. Holds one OsApp.
// ============================================================================
#ifndef APP_WINDOW_H
#define APP_WINDOW_H

#include "../apps/os_app.h"
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QWidget>

class AppWindow : public QWidget {
    Q_OBJECT
public:
    static constexpr int SHADOW = 10;        // transparent margin: shadow and resize handle
    static constexpr int TITLE_HEIGHT = 36;

    AppWindow(const QString& title, const QString& icon, int pid, OsApp* app, QWidget* parent);

    int getPid() const { return pid; }
    OsApp* getApp() const { return app; }
    void setActive(bool active);             // the window the user works with
    bool isFilled() const { return filled; } // maximized inside the desktop
    void fillParent();
    void toggleMaximized();

signals:
    void closeRequested(int pid);
    void minimizeRequested(int pid);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    QRect frame() const { return rect().adjusted(SHADOW, SHADOW, -SHADOW, -SHADOW); }
    bool onTitleBar(const QPoint& pos) const;
    Qt::Edges edgesAt(const QPoint& pos) const;
    void resizeTo(const QPoint& mouse);
    QPushButton* titleButton(const QString& text, const QString& name, const QString& hoverColor);

    int pid;
    OsApp* app;
    QLabel* titleLabel;
    QPushButton* maxButton;
    bool active = false;
    bool filled = false;
    QRect normalGeometry;

    bool dragging = false;
    Qt::Edges resizing;
    QPoint dragStart;
    QRect startGeometry;
};

#endif // APP_WINDOW_H

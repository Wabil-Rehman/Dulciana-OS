// ============================================================================
// Dulciana OS - Desktop
// Icons, windows, start menu and messages. Turns clicks into processes.
// ============================================================================
#ifndef DESKTOP_H
#define DESKTOP_H

#include "../kernel/kernel.h"
#include "app_window.h"
#include "taskbar.h"
#include <QElapsedTimer>
#include <QGridLayout>
#include <QPixmap>
#include <QWidget>
#include <functional>
#include <map>
#include <vector>

struct AppInfo {
    QString name;
    QString icon;
    int priority;
    int memRequired;
    bool pinned;
    std::function<OsApp*()> create;
};

class Desktop : public QWidget {
    Q_OBJECT
public:
    explicit Desktop(Kernel* kernel, QWidget* parent = nullptr);

    int launch(const QString& appName);          // PID, or -1
    AppWindow* getWindow(int pid) const;
    void notify(const QString& title, const QString& text);   // message at the bottom right

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void setupAppList();
    void createIcon(const AppInfo& app, QGridLayout* grid, int row, int col);
    void onIconClicked(const QString& appName);
    void onCloseRequested(int pid);
    void onTaskClicked(int pid);
    void minimize(int pid);
    void activate(int pid);                      // bring to front, -1: nothing is active
    void removeWindow(int pid);
    void placeWindow(AppWindow* win);
    void showStartMenu();
    void updateTaskbarInfo();
    void layoutMessages();

    Kernel* kernel;
    Taskbar* taskbar;
    QWidget* windowArea;                         // everything above the taskbar
    QPixmap wallpaper;

    std::vector<AppInfo> appList;
    std::map<int, AppWindow*> openWindows;
    std::vector<QWidget*> messages;
    int activePid = -1;
    int placed = 0;

    QString lastClicked;                         // a double click must not launch twice
    QElapsedTimer sinceClick;
};

#endif // DESKTOP_H

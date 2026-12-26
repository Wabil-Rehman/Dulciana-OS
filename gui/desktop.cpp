#include "desktop.h"
#include "theme.h"
#include "wallpaper.h"
#include "../apps/alarm_app.h"
#include "../apps/calculator_app.h"
#include "../apps/clock_app.h"
#include "../apps/copy_file_app.h"
#include "../apps/file_creator_app.h"
#include "../apps/file_deleter_app.h"
#include "../apps/file_info_app.h"
#include "../apps/kernel_lab_app.h"
#include "../apps/move_file_app.h"
#include "../apps/music_player_app.h"
#include "../apps/notepad_app.h"
#include "../apps/random_gen_app.h"
#include "../apps/snake_game_app.h"
#include "../apps/system_monitor_app.h"
#include "../apps/task_manager_app.h"
#include "../apps/text_editor_app.h"
#include <QApplication>
#include <QCloseEvent>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QVBoxLayout>
#include <algorithm>

template <class App> static OsApp* make() { return new App(); }

Desktop::Desktop(Kernel* kernel, QWidget* parent)
    : QWidget(parent), kernel(kernel)
{
    setMinimumSize(1024, 600);
    setFocusPolicy(Qt::StrongFocus);
    setupAppList();

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    windowArea = new QWidget(this);
    mainLayout->addWidget(windowArea, 1);
    taskbar = new Taskbar(this);
    mainLayout->addWidget(taskbar);

    // 16 icons in a 4 x 4 grid on the left, windows open to the right of it
    auto* iconArea = new QWidget(windowArea);
    auto* grid = new QGridLayout(iconArea);
    grid->setContentsMargins(28, 22, 0, 0);
    grid->setSpacing(12);
    for (int i = 0; i < (int)appList.size(); i++) createIcon(appList[i], grid, i / 4, i % 4);
    iconArea->adjustSize();

    connect(taskbar, &Taskbar::taskClicked, this, &Desktop::onTaskClicked);
    connect(taskbar, &Taskbar::pinnedAppClicked, this, &Desktop::onIconClicked);
    connect(taskbar, &Taskbar::startMenuClicked, this, &Desktop::showStartMenu);
    connect(kernel, &Kernel::tickCompleted, this, &Desktop::updateTaskbarInfo);

    // Whatever ends a process (its window, Task Manager, the deadlock detector
    // or `kill` in a terminal), its window goes away with it.
    connect(kernel, &Kernel::appClosed, this, [this](int pid, const QString&) { removeWindow(pid); });
    connect(kernel, &Kernel::deadlockResolved, this, [this](const std::vector<int>& pids, int victim) {
        notify("Deadlock resolved", QString("%1 processes were waiting for each other. PID %2 was ended "
                                            "and its locks were released.").arg(pids.size()).arg(victim));
    });

    qApp->installEventFilter(this);
}

void Desktop::setupAppList() {
    appList = {
        // name            icon  priority  KB  pinned
        {"Calculator",       "🔢", 6, 32, true,  make<CalculatorApp>},
        {"Notepad",          "📝", 6, 48, true,  make<NotepadApp>},
        {"Clock",            "🕐", 5, 16, true,  make<ClockApp>},
        {"File Creator",     "📄", 5, 32, false, make<FileCreatorApp>},
        {"File Deleter",     "🗑️", 5, 32, false, make<FileDeleterApp>},
        {"File Info",        "ℹ️",  5, 16, false, make<FileInfoApp>},
        {"Copy File",        "📋", 5, 32, false, make<CopyFileApp>},
        {"Move File",        "📦", 5, 32, false, make<MoveFileApp>},
        {"Snake Game",       "🐍", 4, 64, false, make<SnakeGameApp>},
        {"Music Player",     "🎵", 3, 48, true,  make<MusicPlayerApp>},
        {"Alarm",            "⏰", 5, 16, false, make<AlarmApp>},
        {"System Monitor",   "📊", 8, 32, true,  make<SystemMonitorApp>},
        {"Text Editor",      "📃", 6, 64, false, make<TextEditorApp>},
        {"Random Generator", "🎲", 4, 16, false, make<RandomGenApp>},
        {"Task Manager",     "⚙️",  9, 32, true,  make<TaskManagerApp>},
        {"Kernel Lab",       "🧪", 8, 32, true,  make<KernelLabApp>},
    };
}

void Desktop::createIcon(const AppInfo& app, QGridLayout* grid, int row, int col) {
    auto* container = new QWidget(this);
    container->setFixedSize(116, 108);
    auto* box = new QVBoxLayout(container);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(4);

    auto* btn = new QPushButton(app.icon, container);
    btn->setFixedSize(78, 78);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFocusPolicy(Qt::TabFocus);
    btn->setToolTip("Open " + app.name);
    btn->setAccessibleName(app.name);
    btn->setStyleSheet(
        "QPushButton {"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "    stop:0 rgba(40,35,20,0.88), stop:1 rgba(25,22,12,0.78));"
        "  border: 1px solid rgba(180,150,60,0.3); border-radius: 20px; font-size: 40px; padding: 0;"
        "}"
        "QPushButton:hover { background: rgba(60,50,20,0.95); border-color: rgba(251,191,36,0.6); }"
        "QPushButton:pressed, QPushButton:focus { border-color: rgba(251,191,36,0.8); }");
    connect(btn, &QPushButton::clicked, this, [this, name = app.name] { onIconClicked(name); });

    auto* label = new QLabel(app.name, container);
    label->setAlignment(Qt::AlignCenter);
    box->addWidget(btn, 0, Qt::AlignHCenter);
    box->addWidget(label);
    grid->addWidget(container, row, col);

    if (app.pinned) taskbar->addPinned(app.name, app.icon);
}

// ---- Processes and their windows -------------------------------------------

void Desktop::onIconClicked(const QString& appName) {
    // The second click of a double click is not a second launch
    const bool doubleClick = lastClicked == appName && sinceClick.isValid()
        && sinceClick.elapsed() < qMax(500, QApplication::doubleClickInterval());
    lastClicked = appName;
    sinceClick.start();
    if (!doubleClick) launch(appName);
}

int Desktop::launch(const QString& appName) {
    auto info = std::find_if(appList.begin(), appList.end(),
        [&](const AppInfo& a) { return a.name == appName; });
    if (info == appList.end()) return -1;

    OsApp* app = info->create();
    const int pid = kernel->launchApp(appName.toStdString(), info->priority, info->memRequired, app->program());
    if (pid < 0) {
        delete app;
        notify("Out of memory", QString("Cannot launch %1: it needs %2 KB, but only %3 KB are free. "
                                        "Close an application first.")
            .arg(appName).arg(info->memRequired).arg(kernel->memoryManager()->getFreeMemory()));
        return -1;
    }

    auto* win = new AppWindow(appName, info->icon, pid, app, windowArea);
    connect(win, &AppWindow::closeRequested, this, &Desktop::onCloseRequested);
    connect(win, &AppWindow::minimizeRequested, this, &Desktop::minimize);
    connect(app, &OsApp::notify, this, &Desktop::notify);
    openWindows[pid] = win;
    taskbar->addTask(pid, appName, info->icon);
    app->attach(kernel, pid);
    placeWindow(win);
    win->show();
    activate(pid);
    updateTaskbarInfo();
    return pid;
}

void Desktop::placeWindow(AppWindow* win) {
    const QSize area = windowArea->size();
    const int step = placed++ % 6;
    int x = 566 + step * 30, y = 8 + step * 26;
    // Keep all of it on the desktop if it fits
    x = qBound(-AppWindow::SHADOW, x, qMax(0, area.width() - win->width()));
    y = qBound(-AppWindow::SHADOW, y, qMax(0, area.height() - win->height()));
    win->move(x, y);
}

AppWindow* Desktop::getWindow(int pid) const {
    auto it = openWindows.find(pid);
    return (it != openWindows.end()) ? it->second : nullptr;
}

void Desktop::onCloseRequested(int pid) {
    AppWindow* win = getWindow(pid);
    if (win && win->getApp()->confirmClose()) kernel->closeApp(pid);   // appClosed removes the window
}

void Desktop::removeWindow(int pid) {
    AppWindow* win = getWindow(pid);
    if (!win) return;   // a process without a window
    openWindows.erase(pid);
    taskbar->removeTask(pid);
    win->hide();
    win->deleteLater();
    if (activePid == pid) {
        // The next window from the top becomes the active one
        activePid = -1;
        const auto children = windowArea->children();
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            auto* next = qobject_cast<AppWindow*>(*it);
            if (next && next != win && next->isVisible()) { activate(next->getPid()); break; }
        }
        if (activePid == -1) activate(-1);
    }
    updateTaskbarInfo();
}

void Desktop::minimize(int pid) {
    AppWindow* win = getWindow(pid);
    if (!win) return;
    win->hide();
    win->getApp()->onMinimized(true);
    kernel->setMinimized(pid, true);
    if (activePid == pid) activate(-1);
}

void Desktop::onTaskClicked(int pid) {
    AppWindow* win = getWindow(pid);
    if (!win) return;
    if (win->isVisible() && activePid == pid) {
        minimize(pid);
        return;
    }
    if (!win->isVisible()) {
        win->show();
        win->getApp()->onMinimized(false);
        kernel->setMinimized(pid, false);
    }
    activate(pid);
}

void Desktop::activate(int pid) {
    activePid = pid;
    for (auto& [id, win] : openWindows) win->setActive(id == pid);
    taskbar->setActiveTask(pid);
    AppWindow* win = getWindow(pid);
    if (!win) return;
    win->raise();
    for (QWidget* m : messages) m->raise();
    QWidget* focus = QApplication::focusWidget();
    if (focus && win->isAncestorOf(focus)) return;
    QWidget* last = win->focusWidget();   // where the keyboard was in this window
    (last ? last : win->getApp())->setFocus();
}

// One place that sees every click and key: it brings the clicked window to the
// front and tells the kernel that there is input for its process.
bool Desktop::eventFilter(QObject* object, QEvent* event) {
    const bool click = event->type() == QEvent::MouseButtonPress;
    const bool key = event->type() == QEvent::KeyPress && object == QApplication::focusWidget();
    if (click || key) {
        for (auto* w = qobject_cast<QWidget*>(object); w; w = w->parentWidget()) {
            auto* win = qobject_cast<AppWindow*>(w);
            if (!win) continue;
            if (click && openWindows.count(win->getPid())) activate(win->getPid());
            kernel->inputEvent(win->getPid());
            break;
        }
    }
    return QWidget::eventFilter(object, event);
}

// ---- Start menu, messages, status ------------------------------------------

void Desktop::showStartMenu() {
    QMenu menu(this);
    for (const auto& app : appList)
        menu.addAction(app.icon + "   " + app.name, this, [this, name = app.name] { launch(name); });
    menu.addSeparator();
    menu.addAction("💡   About Dulciana OS", this, [this] {
        notify("Dulciana OS v2.0", "CL-2006 Operating Systems Lab\nWabil Rehman, Haroon Noor, Moiz Tariq");
    });
    menu.addAction("⏻   Shut down", this, &QWidget::close);
    const QPoint corner = taskbar->mapToGlobal(QPoint(10, 0));
    menu.exec(corner - QPoint(0, menu.sizeHint().height() + 4));
}

void Desktop::notify(const QString& title, const QString& text) {
    auto* box = new QLabel(QString("<b style='color:#fbbf24'>%1</b><br>%2")
        .arg(title.toHtmlEscaped(), text.toHtmlEscaped().replace("\n", "<br>")), windowArea);
    box->setWordWrap(true);
    box->setFixedWidth(330);
    box->setStyleSheet("background: #2a2210; border: 1px solid #f59e0b; border-radius: 8px; padding: 12px;");
    box->adjustSize();
    box->show();
    messages.push_back(box);
    layoutMessages();
    QTimer::singleShot(6000, box, [this, box] {
        messages.erase(std::remove(messages.begin(), messages.end(), box), messages.end());
        box->deleteLater();
        layoutMessages();
    });
}

void Desktop::layoutMessages() {
    int y = windowArea->height() - 14;   // the newest one at the bottom right
    for (auto it = messages.rbegin(); it != messages.rend(); ++it) {
        y -= (*it)->height();
        (*it)->move(windowArea->width() - (*it)->width() - 14, y);
        (*it)->raise();
        y -= 8;
    }
}

void Desktop::updateTaskbarInfo() {
    taskbar->updateSystemInfo(kernel->processManager()->getProcessCount(),
                              kernel->memoryManager()->getUsedMemory(),
                              kernel->memoryManager()->getTotalMemory(),
                              kernel->getStats().cpuUse);
}

void Desktop::paintEvent(QPaintEvent*) {
    const QSize wanted = size() * devicePixelRatioF();
    if (wallpaper.size() != wanted) wallpaper = makeWallpaper(size(), devicePixelRatioF(), 110);
    QPainter(this).drawPixmap(0, 0, wallpaper);
}

void Desktop::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    layout()->activate();
    for (auto& [pid, win] : openWindows) {
        if (win->isFilled()) win->fillParent();
    }
    layoutMessages();
}

void Desktop::closeEvent(QCloseEvent* event) {
    // Unsaved documents get their chance first
    std::vector<int> pids;
    for (auto& [pid, win] : openWindows) pids.push_back(pid);
    for (int pid : pids) {
        AppWindow* win = getWindow(pid);
        if (win && !win->getApp()->confirmClose()) {
            event->ignore();
            return;
        }
    }
    kernel->shutdown();
    event->accept();
}

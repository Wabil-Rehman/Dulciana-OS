// ============================================================================
// Dulciana OS - Desktop Tests
// Clicks and types in the real windows, without a screen. Most of these tests
// repeat a bug that version 1.0 had.
// ============================================================================
#include "apps/calculator_app.h"
#include "apps/kernel_lab_app.h"
#include "apps/music_player_app.h"
#include "apps/notepad_app.h"
#include "apps/snake_game_app.h"
#include "apps/system_monitor_app.h"
#include "apps/task_manager_app.h"
#include "gui/desktop.h"
#include "gui/theme.h"
#include <QApplication>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QtTest>
#include <memory>

class GuiTests : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> home;
    std::unique_ptr<Kernel> kernel;
    std::unique_ptr<Desktop> desktop;

    template <class App> App* open(const QString& name) {
        const int pid = desktop->launch(name);
        AppWindow* win = desktop->getWindow(pid);
        return win ? qobject_cast<App*>(win->getApp()) : nullptr;
    }
    int lastPid() const { return kernel->processManager()->getCreatedCount(); }
    void ticks(int n) { for (int i = 0; i < n; i++) kernel->tick(); }

    // Key events the way a keyboard sends them: to whatever has the focus
    static void key(int k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(QApplication::focusWidget(), (Qt::Key)k, m);
    }
    static void type(const QString& text) { QTest::keyClicks(QApplication::focusWidget(), text); }

    static QPushButton* button(QWidget* in, const QString& text) {
        for (auto* b : in->findChildren<QPushButton*>())
            if (b->text().contains(text)) return b;
        return nullptr;
    }
    // Answers the next question box, however long it takes to appear
    static void answer(const QString& buttonText) {
        QTimer::singleShot(30, qApp, [buttonText] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!box) { answer(buttonText); return; }
            button(box, buttonText)->click();
        });
    }
    static QString calculate(CalculatorApp* c, const QStringList& keys) {
        c->press("C");
        for (const QString& k : keys) c->press(k);
        return c->text();
    }

private slots:
    void init() {
        home = std::make_unique<QTemporaryDir>();
        qputenv("HOME", home->path().toUtf8());
        kernel = std::make_unique<Kernel>(false);
        desktop = std::make_unique<Desktop>(kernel.get());
        kernel->boot();
        desktop->resize(1200, 700);
        desktop->show();
        QVERIFY(QTest::qWaitForWindowExposed(desktop.get()));
        QApplication::setActiveWindow(desktop.get());
    }
    void cleanup() {
        kernel->shutdown();
        desktop.reset();
        kernel.reset();
    }

    // ---- Crashes of version 1.0 ----

    void keyboardNeverCrashesAnApp_data() {
        QTest::addColumn<QString>("name");
        for (const char* name : {"Calculator", "Notepad", "Clock", "File Creator", "File Deleter", "File Info",
                                 "Copy File", "Move File", "Snake Game", "Music Player", "Alarm", "System Monitor",
                                 "Text Editor", "Random Generator", "Task Manager", "Kernel Lab"})
            QTest::newRow(name) << QString(name);
    }
    void keyboardNeverCrashesAnApp() {
        QFETCH(QString, name);
        auto* app = open<OsApp>(name);
        QVERIFY(app);
        for (int k : {Qt::Key_Shift, Qt::Key_Control, Qt::Key_Escape, Qt::Key_A, Qt::Key_7, Qt::Key_F5, Qt::Key_Left})
            key(k);
        key(Qt::Key_H, Qt::ShiftModifier);
        key(Qt::Key_S, Qt::ControlModifier);
        ticks(5);
        QVERIFY(desktop->getWindow(lastPid()));
    }

    void systemMonitorCanBeClosed() {
        open<SystemMonitorApp>("System Monitor");
        const int pid = lastPid();
        ticks(3);
        kernel->closeApp(pid);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        open<OsApp>("Clock");          // writes to the log, which used to reach the dead window
        open<OsApp>("Notepad");
        ticks(20);
        QCOMPARE(kernel->processManager()->getProcessCount(), 2);
    }

    // ---- Desktop ----

    void killedProcessLosesItsWindow() {
        open<SnakeGameApp>("Snake Game");
        const int pid = lastPid();
        QVERIFY(desktop->getWindow(pid));
        kernel->killApp(pid);
        QVERIFY(!desktop->getWindow(pid));
    }

    void doubleClickOpensOneWindow() {
        auto* icon = button(desktop.get(), "🕐");
        QTest::mouseClick(icon, Qt::LeftButton);
        QTest::mouseDClick(icon, Qt::LeftButton);
        QCOMPARE(kernel->processManager()->getProcessCount(), 1);
    }

    void clickBringsWindowToTheFront() {
        auto* calculator = open<CalculatorApp>("Calculator");
        auto* clock = open<OsApp>("Clock");
        auto* back = qobject_cast<AppWindow*>(calculator->parentWidget());
        auto* front = qobject_cast<AppWindow*>(clock->parentWidget());
        const auto& stack = back->parentWidget()->children();
        QVERIFY(stack.indexOf(back) < stack.indexOf(front));
        QTest::mouseClick(button(calculator, "7"), Qt::LeftButton);   // not on the title bar
        QVERIFY(stack.indexOf(back) > stack.indexOf(front));
        QCOMPARE(calculator->text(), QString("7"));
    }

    void clickOnTheTitleBarKeepsTheKeyboard() {
        auto* app = open<OsApp>("File Creator");
        AppWindow* win = desktop->getWindow(lastPid());
        auto* content = app->findChild<QTextEdit*>();
        content->setFocus();
        type("one ");
        QTest::mouseClick(win, Qt::LeftButton, {}, QPoint(150, AppWindow::SHADOW + 15));   // to drag it
        type("two");
        QCOMPARE(content->toPlainText(), QString("one two"));

        open<OsApp>("Clock");
        QTest::mouseClick(win, Qt::LeftButton, {}, QPoint(150, AppWindow::SHADOW + 15));   // back to this one
        type(" three");
        QCOMPARE(content->toPlainText(), QString("one two three"));
    }

    void minimizedAppMovesToTheBackground() {
        auto* snake = open<SnakeGameApp>("Snake Game");
        const int pid = lastPid();
        key(Qt::Key_Up);
        QCOMPARE(snake->getState(), SnakeGameApp::PLAYING);
        auto* win = desktop->getWindow(pid);
        emit win->minimizeRequested(pid);
        QVERIFY(!win->isVisible());
        QCOMPARE(snake->getState(), SnakeGameApp::PAUSED);
        QCOMPARE(kernel->processManager()->getProcess(pid)->getQueueLevel(), QueueLevel::Q3_BACKGROUND);
    }

    void seventeenthAppIsRejected() {
        for (int i = 0; i < 16; i++) QVERIFY(open<OsApp>("Clock"));
        QCOMPARE(desktop->launch("Clock"), -1);
        ticks(30);
        QCOMPARE(kernel->processManager()->getProcessCount(), 16);
    }

    // ---- Task Manager ----

    void selectionSurvivesTheRefresh() {
        open<OsApp>("Clock");
        const int clock = lastPid();
        auto* manager = open<TaskManagerApp>("Task Manager");
        manager->getTable()->selectRow(0);
        ticks(40);                                    // several refreshes
        QCOMPARE(manager->getTable()->selectionModel()->selectedRows().size(), 1);
        answer("Kill");
        QTest::mouseClick(button(manager, "Kill Process"), Qt::LeftButton);
        QVERIFY(!desktop->getWindow(clock));
        ticks(10);
        QCOMPARE(manager->getTable()->item(0, 2)->text(), QString("TERMINATED"));
        QVERIFY(!button(manager, "Kill Process")->isEnabled());   // it is dead already
        ticks(Kernel::REAP_AFTER_TICKS + 10);
        QCOMPARE(manager->getTable()->rowCount(), 1);  // only the Task Manager itself
    }

    // ---- Calculator ----

    void calculatorSums() {
        auto* c = open<CalculatorApp>("Calculator");
        QCOMPARE(calculate(c, {"5", "+", ".", "2", "="}), QString("5.2"));
        QCOMPARE(calculate(c, {"1", "2", "3", "4", "5", "6", "7", "±"}), QString("-1234567"));
        QCOMPARE(calculate(c, {"8", "÷", "0", "="}), QString("Cannot divide by zero"));
        QCOMPARE(calculate(c, {"0", "0", "7"}), QString("7"));
        QCOMPARE(calculate(c, {".", "1", "+", ".", "2", "="}), QString("0.3"));
        QCOMPARE(calculate(c, {"2", "+", "3", "×", "4", "="}), QString("20"));    // from left to right
        QCOMPARE(calculate(c, {"5", "+", "×", "3", "="}), QString("15"));         // the last operator counts
        QCOMPARE(calculate(c, {"2", "×", "3", "=", "=", "="}), QString("54"));    // repeats × 3
        QCOMPARE(calculate(c, {"5", "0", "%"}), QString("0.5"));
        QCOMPARE(calculate(c, {"1", "2", "⌫", "⌫", "⌫"}), QString("0"));
        c->press("C");
        type("12.5*4-");
        type("10");
        key(Qt::Key_Return);
        QCOMPARE(c->text(), QString("40"));
    }

    // ---- Snake ----

    void snakeSurvivesStartingToTheLeft() {
        auto* snake = open<SnakeGameApp>("Snake Game");
        ticks(10);
        key(Qt::Key_Left);            // the snake looks to the right
        ticks(3);
        QCOMPARE(snake->getState(), SnakeGameApp::PLAYING);
    }

    void snakeMovesOnlyWhileItHasTheCpu() {
        auto* snake = open<SnakeGameApp>("Snake Game");
        const int pid = lastPid();
        ticks(10);
        key(Qt::Key_Up);
        int moves = 0, cpu = kernel->processManager()->getProcess(pid)->getTotalCpuTime();
        QPoint last = snake->getHead();
        for (int i = 0; i < 6; i++) {
            kernel->tick();
            if (snake->getHead() != last) moves++;
            last = snake->getHead();
        }
        QCOMPARE(moves, kernel->processManager()->getProcess(pid)->getTotalCpuTime() - cpu);
        QVERIFY(moves >= 5);
    }

    // ---- Music ----

    void twoPlayersShareTheAudioDevice() {
        auto* one = open<MusicPlayerApp>("Music Player");
        auto* two = open<MusicPlayerApp>("Music Player");
        ticks(5);
        button(one, "▶")->click();
        ticks(101);
        QCOMPARE(one->getPosition(), 10);      // one second of music per second
        button(two, "▶")->click();
        ticks(200);
        QVERIFY(qAbs((one->getPosition() - 10) - two->getPosition()) <= 1);
        QVERIFY(two->getPosition() >= 9 && two->getPosition() <= 11);
    }

    // ---- Files ----

    void notepadReallySavesByItself() {
        auto* pad = open<NotepadApp>("Notepad");
        ticks(5);
        type("Important Notes");
        QDir disk(kernel->fileSystem().getRoot());
        QTRY_COMPARE_WITH_TIMEOUT((ticks(1), disk.entryList({"notepad-autosave-*"}).size()), 1, 8000);
        QFile f(disk.filePath(disk.entryList({"notepad-autosave-*"}).first()));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("Important Notes"));

        // Killed without a question: the next Notepad brings the text back
        kernel->killApp(lastPid());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        pad = open<NotepadApp>("Notepad");
        QCOMPARE(pad->findChild<QTextEdit*>()->toPlainText(), QString("Important Notes"));
    }

    void closingUnsavedTextAsks() {
        open<NotepadApp>("Notepad");
        const int pid = lastPid();
        type("draft");
        answer("Cancel");
        emit desktop->getWindow(pid)->closeRequested(pid);
        QVERIFY(desktop->getWindow(pid));
        answer("Discard");
        emit desktop->getWindow(pid)->closeRequested(pid);
        QVERIFY(!desktop->getWindow(pid));
    }

    void appMayBeKilledWhileItAsks() {
        open<NotepadApp>("Notepad");
        const int pid = lastPid();
        type("draft");
        QTimer::singleShot(100, this, [&] {
            kernel->killApp(pid);
            QTimer::singleShot(100, this, [] { QApplication::activeModalWidget()->close(); });
        });
        emit desktop->getWindow(pid)->closeRequested(pid);
        QVERIFY(!desktop->getWindow(pid));
    }

    void aPlainNameMeansAFileOnTheDisk() {
        QFile first(home->path() + "/DulcianaDisk/first.txt");
        QVERIFY(first.open(QIODevice::WriteOnly));
        first.write("text");
        first.close();
        auto* app = open<OsApp>("Copy File");
        const auto fields = app->findChildren<QLineEdit*>();
        fields[0]->setText("first.txt");
        fields[1]->setText("second.txt");
        button(app, "Copy")->click();
        ticks(40);
        QFile second(home->path() + "/DulcianaDisk/second.txt");
        QVERIFY(second.open(QIODevice::ReadOnly));
        QCOMPARE(second.readAll(), QByteArray("text"));

        fields[1]->setText("../outside.txt");
        button(app, "Copy")->click();
        ticks(40);
        QVERIFY(!QFile::exists(home->path() + "/outside.txt"));
    }

    void creatorAsksBeforeItReplacesAFile() {
        const QString path = kernel->fileSystem().getRoot() + "/a.txt";
        auto content = [&] {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("missing");
        };
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write("my only copy") > 0);
        f.close();

        auto* creator = open<OsApp>("File Creator");
        ticks(5);
        auto* name = creator->findChild<QLineEdit*>();
        name->setText("a.txt");
        answer("Cancel");
        button(creator, "Create File")->click();
        ticks(40);
        QCOMPARE(content(), QByteArray("my only copy"));

        answer("Replace");
        button(creator, "Create File")->click();
        ticks(40);
        QCOMPARE(content(), QByteArray(""));

        name->setText("../outside.txt");              // not on the simulated disk
        button(creator, "Create File")->click();
        ticks(40);
        QVERIFY(!QFile::exists(home->path() + "/outside.txt"));
    }

    // ---- Kernel Lab ----

    void labDeadlockIsShownAndResolved() {
        auto* lab = open<KernelLabApp>("Kernel Lab");
        ticks(5);
        lab->startDeadlock();
        ticks(25);
        DeadlockDetector d;
        d.buildRAG(kernel->syncManager()->getResourceHolders(), kernel->syncManager()->getResourceWaiters());
        QVERIFY(d.detectCycle());
        ticks(60);
        QCOMPARE(kernel->processManager()->getProcessCount(), 1);   // one was ended, the other finished
        QVERIFY(kernel->syncManager()->getResourceHolders().empty());
    }

    void closingTheLabEndsItsProcesses() {
        auto* lab = open<KernelLabApp>("Kernel Lab");
        const int pid = lastPid();
        for (int i = 0; i < 3; i++) lab->startLoop();
        lab->startBigProcess();
        ticks(20);
        QCOMPARE(kernel->processManager()->getProcessCount(), 5);
        kernel->closeApp(pid);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(kernel->processManager()->getProcessCount(), 0);
    }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setStyleSheet(Theme::styleSheet());
    GuiTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "gui_tests.moc"

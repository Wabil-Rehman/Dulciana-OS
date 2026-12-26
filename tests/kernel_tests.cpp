// ============================================================================
// Dulciana OS - Kernel Tests
// Runs the kernel without a window and without waiting: every test moves the
// clock itself by calling tick().
// ============================================================================
#include "kernel/kernel.h"
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>
#include <csignal>

class KernelTests : public QObject {
    Q_OBJECT

private:
    static void run(Kernel& k, int ticks) { for (int i = 0; i < ticks; i++) k.tick(); }

    static ProcessState stateOf(Kernel& k, int pid) {
        PCB* pcb = k.processManager()->getProcess(pid);
        return pcb ? pcb->getState() : ProcessState::TERMINATED;
    }

    static bool alive(Kernel& k, int pid) { return stateOf(k, pid) != ProcessState::TERMINATED; }

    static int cpuOf(Kernel& k, int pid) { return k.processManager()->getProcess(pid)->getTotalCpuTime(); }

    // A simulator that is booted, but whose clock only moves when a test says so
    struct BootedKernel : Kernel {
        explicit BootedKernel(bool linuxProcesses = false) : Kernel(linuxProcesses) { boot(); }
    };

private slots:
    void initTestCase() {
        QVERIFY(home.isValid());
        qputenv("HOME", home.path().toUtf8());   // never touch the real ~/DulcianaDisk
    }

    // ---- Scheduler ----

    // In version 1.0 only the first app ever got the CPU
    void everyProcessGetsTheCpu() {
        BootedKernel k;
        std::vector<int> pids;
        for (int priority : {6, 6, 5, 4, 5, 8, 9})
            pids.push_back(k.launchApp("App", priority, 32, Programs::cpuBound()));
        run(k, 600);
        int least = INT_MAX, most = 0;
        for (int pid : pids) {
            least = std::min(least, cpuOf(k, pid));
            most = std::max(most, cpuOf(k, pid));
        }
        QVERIFY2(least > 100, qPrintable(QString("a process got only %1 of 1200 ticks").arg(least)));
        QVERIFY2(most < 2 * least, qPrintable(QString("unfair: %1 to %2 ticks").arg(least).arg(most)));
    }

    void quantumEndsATurn() {
        BootedKernel k;
        for (int i = 0; i < 3; i++) k.launchApp("Loop", 5, 32, Programs::cpuBound());
        for (int i = 0; i < 200; i++) {
            k.tick();
            for (PCB* pcb : k.processManager()->getRunningProcesses())
                QVERIFY(pcb->getCpuBurstTime() < k.scheduler()->getQuantum());
        }
    }

    void coresNeverIdleWhileSomebodyIsReady() {
        BootedKernel k;
        for (int i = 0; i < 4; i++) k.launchApp("Loop", 5, 32, Programs::cpuBound());
        for (int i = 0; i < 200; i++) {
            k.tick();
            QCOMPARE(k.resourceAllocator()->getFreeCoreCount(), 0);
        }
        QCOMPARE(k.getStats().cpuUse, 1.0);
    }

    void loneProcessKeepsItsCore() {
        BootedKernel k;
        int pid = k.launchApp("Loop", 5, 32, Programs::cpuBound());
        run(k, 100);
        QCOMPARE(cpuOf(k, pid), 99);                                // no gaps between quanta
        QCOMPARE(k.scheduler()->getContextSwitchCount(), 1);        // and no needless switches
    }

    void cpuBoundProcessSinksAndInteractiveOneStays() {
        BootedKernel k;
        int loop = k.launchApp("Loop", 5, 32, Programs::cpuBound());
        int app = k.launchApp("App", 5, 32);
        run(k, 10);
        QCOMPARE(k.processManager()->getProcess(loop)->getQueueLevel(), QueueLevel::Q3_BACKGROUND);
        k.inputEvent(app);
        run(k, 2);
        QCOMPARE(k.processManager()->getProcess(app)->getQueueLevel(), QueueLevel::Q2_NORMAL);
    }

    void agingPreventsStarvation() {
        BootedKernel k;
        // Two system processes that sleep for a moment again and again never sink,
        // and three of them keep both cores of Q1 busy.
        Program greedy = {{Op::CPU, 2, 0}, {Op::SLEEP, 1, 0}, {Op::JUMP, 0, 0}};
        for (int i = 0; i < 4; i++) k.launchApp("System", 9, 32, greedy);
        int music = k.launchApp("Background", 2, 32, Programs::cpuBound());
        int promotions = 0;
        connect(k.scheduler(), &Scheduler::agingApplied, this, [&](int pid) { if (pid == music) promotions++; });
        run(k, 600);
        QVERIFY(promotions > 0);
        QVERIFY(cpuOf(k, music) > 10);
    }

    void contextIsSavedAndRestored() {
        BootedKernel k;
        // Needs 7 ticks, so it is preempted twice in the middle of the burst
        Program p = {{Op::CPU, 7, 0}, {Op::EXIT, 0, 0}};
        std::vector<int> pids;
        for (int i = 0; i < 5; i++) pids.push_back(k.launchApp("Job", 5, 32, p));
        run(k, 40);
        for (int pid : pids) {
            QVERIFY(!alive(k, pid));
            QCOMPARE(cpuOf(k, pid), 7);   // lost nothing, repeated nothing
        }
    }

    // ---- States ----

    void idleAppWaitsForInput() {
        BootedKernel k;
        int pid = k.launchApp("App", 5, 32);
        run(k, 10);
        QCOMPARE(stateOf(k, pid), ProcessState::WAITING);
        int before = cpuOf(k, pid);
        run(k, 20);
        QCOMPARE(cpuOf(k, pid), before);      // costs nothing while idle
        k.inputEvent(pid);
        QCOMPARE(stateOf(k, pid), ProcessState::READY);
        run(k, 2);
        QCOMPARE(cpuOf(k, pid), before + 1);
        QCOMPARE(stateOf(k, pid), ProcessState::WAITING);
    }

    void busyAppRunsUntilToldOtherwise() {
        BootedKernel k;
        int pid = k.launchApp("Snake", 4, 64);
        run(k, 10);
        int ticks = 0;
        connect(&k, &Kernel::cpuTick, this, [&](int p) { if (p == pid) ticks++; });
        k.setBusy(pid, true);
        run(k, 51);
        QCOMPARE(ticks, 50);
        k.setBusy(pid, false);
        run(k, 5);
        QCOMPARE(stateOf(k, pid), ProcessState::WAITING);
    }

    void periodicProcessWakesUpOnTime() {
        BootedKernel k;
        int pid = k.launchApp("Clock", 5, 16, Programs::periodic(10));
        run(k, 101);
        QCOMPARE(cpuOf(k, pid), 10);
    }

    // ---- Memory ----

    void fifteenAppsFitAndTheSeventeenthDoesNot() {
        BootedKernel k;
        for (int i = 1; i <= 16; i++) QVERIFY(k.launchApp("App", 5, 32) > 0);
        QCOMPARE(k.memoryManager()->getUsedMemory(), 1024);
        QCOMPARE(k.memoryManager()->getWastedMemory(), 16 * 32);
        QCOMPARE(k.launchApp("App", 5, 32), -1);
        k.closeApp(3);
        QVERIFY(k.launchApp("App", 5, 32) > 0);
    }

    void bigProcessNeedsPartitionsInARow() {
        MemoryManager m(1024, 64);
        for (int pid = 1; pid <= 16; pid++) QVERIFY(m.allocate(pid, 64));
        for (int pid = 1; pid <= 16; pid += 2) m.deallocate(pid);
        QCOMPARE(m.getFreeMemory(), 512);
        QCOMPARE(m.getLargestFreeBlock(), 64);
        QVERIFY(!m.allocate(100, 128));          // external fragmentation
        m.deallocate(2);
        QVERIFY(m.allocate(100, 180));           // partitions 0-2
        QCOMPARE(m.getProcessBase(100), 0);
        QCOMPARE(m.getProcessLimit(100), 191);
        QCOMPARE(m.getWastedMemory(), 12);
    }

    // ---- Synchronization ----

    void lockBlocksTheSecondProcess() {
        BootedKernel k;
        Program p = {{Op::LOCK, Resource::FilesystemLock, 0}, {Op::CPU, 5, 0},
                     {Op::UNLOCK, Resource::FilesystemLock, 0}, {Op::EXIT, 0, 0}};
        int a = k.launchApp("A", 5, 32, p), b = k.launchApp("B", 5, 32, p);
        run(k, 2);
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::FilesystemLock), a);
        QCOMPARE(stateOf(k, b), ProcessState::WAITING);
        QCOMPARE(k.processManager()->getProcess(b)->getWaitReason(), std::string("FilesystemLock"));
        run(k, 6);
        QVERIFY(!alive(k, a));
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::FilesystemLock), b);
        run(k, 10);
        QVERIFY(!alive(k, b));
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::FilesystemLock), -1);
    }

    void semaphoreLetsThreeIn() {
        BootedKernel k;
        Program p = {{Op::SEM_WAIT, Resource::IOSemaphore, 0}, {Op::SLEEP, 20, 0},
                     {Op::SEM_SIGNAL, Resource::IOSemaphore, 0}, {Op::EXIT, 0, 0}};
        for (int i = 0; i < 5; i++) k.launchApp("Worker", 5, 16, p);
        run(k, 5);
        Semaphore s = k.syncManager()->getAllSemaphores()[0];
        QCOMPARE(s.value, 0);
        QCOMPARE((int)s.holders.size(), 3);
        QCOMPARE((int)s.waitQueue.size(), 2);
        run(k, 60);
        QCOMPARE(k.processManager()->getProcessCount(), 0);
        QCOMPARE(k.syncManager()->getAllSemaphores()[0].value, 3);
    }

    void deadProcessReleasesItsLocks() {
        BootedKernel k;
        Program hold = {{Op::LOCK, Resource::DisplayLock, 0}, {Op::SEM_WAIT, Resource::IOSemaphore, 0},
                        {Op::CPU, -1, 0}};
        int a = k.launchApp("A", 5, 32, hold), b = k.launchApp("B", 5, 32, hold);
        run(k, 3);
        k.killApp(a);
        run(k, 3);
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::DisplayLock), b);
        k.killApp(b);
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::DisplayLock), -1);
        QCOMPARE(k.syncManager()->getAllSemaphores()[0].value, 3);
    }

    // ---- Deadlock ----

    void deadlockIsFoundOnceAndResolved() {
        BootedKernel k;
        auto crossing = [](int first, int second) {
            return Program{{Op::CPU, 1, 0}, {Op::LOCK, first, 0}, {Op::CPU, 4, 0}, {Op::LOCK, second, 0},
                           {Op::CPU, 2, 0}, {Op::UNLOCK, second, 0}, {Op::UNLOCK, first, 0}, {Op::EXIT, 0, 0}};
        };
        int a = k.launchApp("A", 5, 32, crossing(Resource::FilesystemLock, Resource::DisplayLock));
        int b = k.launchApp("B", 5, 32, crossing(Resource::DisplayLock, Resource::FilesystemLock));
        std::vector<int> found;
        int victim = -1, times = 0;
        connect(&k, &Kernel::deadlockResolved, this, [&](const std::vector<int>& pids, int v) {
            found = pids; victim = v; times++;
        });
        run(k, Kernel::DEADLOCK_PATIENCE);
        QCOMPARE(stateOf(k, a), ProcessState::WAITING);
        QCOMPARE(stateOf(k, b), ProcessState::WAITING);
        QCOMPARE(times, 0);           // it might still have been a normal wait
        run(k, 20);
        QCOMPARE((int)found.size(), 2);
        QCOMPARE(victim, b);
        QVERIFY(!alive(k, b));
        QVERIFY(!alive(k, a));        // the survivor got the lock and finished its work
        run(k, 500);
        QCOMPARE(times, 1);
        QVERIFY(k.syncManager()->getResourceHolders().empty());
    }

    void processOutsideTheCycleIsNotCounted() {
        DeadlockDetector d;
        d.buildRAG({{1, 10}, {2, 20}}, {{10, 2}, {20, 1}, {5, 1}});   // 5 waits, but is not in the cycle
        QVERIFY(d.detectCycle());
        QCOMPARE((int)d.getDeadlockedProcesses().size(), 2);
        QCOMPARE(d.suggestVictim(), 20);
        d.buildRAG({{1, 10}}, {{20, 1}, {30, 1}});                    // a queue is no deadlock
        QVERIFY(!d.detectCycle());
        QCOMPARE(d.suggestVictim(), -1);
    }

    // ---- fork, exec, wait and the disk ----

    void fileJobForksAndTheParentWaits() {
        BootedKernel k;
        const QString target = k.fileSystem().getRoot() + "/hello.txt";
        int app = k.launchApp("File Creator", 5, 32);
        run(k, 5);
        QString message;
        bool ok = false;
        connect(&k, &Kernel::childExited, this, [&](int parent, int, bool result, const QString& text) {
            QCOMPARE(parent, app);
            ok = result;
            message = text;
        });
        k.runFileJob(app, {"create", "", target.toStdString(), "salam"});
        run(k, 4);
        std::vector<int> children = k.processManager()->getLiveChildren(app);
        QCOMPARE((int)children.size(), 1);
        QCOMPARE(k.processManager()->getProcess(children[0])->getName(), std::string("create-worker"));
        QCOMPARE(stateOf(k, app), ProcessState::WAITING);
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::FilesystemLock), children[0]);
        run(k, 30);
        QVERIFY2(ok, qPrintable(message));
        QVERIFY(!alive(k, children[0]));
        QCOMPARE(stateOf(k, app), ProcessState::WAITING);   // back to waiting for input
        QCOMPARE(k.processManager()->getProcess(app)->getWaitKind(), WaitKind::INPUT);
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("salam"));
    }

    void twoJobsTakeTurnsOnTheDisk() {
        BootedKernel k;
        const std::string root = k.fileSystem().getRoot().toStdString();
        int a = k.launchApp("A", 5, 32), b = k.launchApp("B", 5, 32);
        run(k, 5);
        int finished = 0;
        connect(&k, &Kernel::childExited, this, [&](int, int, bool ok) { QVERIFY(ok); finished++; });
        k.runFileJob(a, {"create", "", root + "/one.txt", "1"});
        k.runFileJob(b, {"create", "", root + "/two.txt", "2"});
        run(k, 22);
        QCOMPARE(finished, 1);
        run(k, 22);
        QCOMPARE(finished, 2);
    }

    void failedJobReportsWhy() {
        BootedKernel k;
        const std::string root = k.fileSystem().getRoot().toStdString();
        int app = k.launchApp("Copy File", 5, 32);
        QString message;
        connect(&k, &Kernel::childExited, this, [&](int, int, bool ok, const QString& text) { QVERIFY(!ok); message = text; });
        k.runFileJob(app, {"copy", root + "/does-not-exist", root + "/x", ""});
        run(k, 40);
        QCOMPARE(message, QString("Source file not found"));
    }

    void forkFailsWithoutFreeMemory() {
        BootedKernel k;
        int app = k.launchApp("Copy File", 5, 32);
        for (int i = 0; i < 15; i++) k.launchApp("App", 5, 32);
        run(k, 40);
        QString message;
        connect(&k, &Kernel::childExited, this, [&](int parent, int, bool ok, const QString& text) {
            QCOMPARE(parent, app);
            QVERIFY(!ok);
            message = text;
        });
        k.runFileJob(app, {"delete", "/nowhere", "", ""});
        run(k, 10);
        QVERIFY(message.startsWith("Out of memory"));
        QCOMPARE(k.processManager()->getProcess(app)->getWaitKind(), WaitKind::INPUT);   // still usable
    }

    void diskFolderIsASandbox() {
        BootedKernel k;
        const FileSystem& fs = k.fileSystem();
        QVERIFY(fs.contains(fs.getRoot() + "/a.txt"));
        QVERIFY(!fs.contains(fs.getRoot() + "/../a.txt"));
        QVERIFY(!fs.contains("/etc/passwd"));
        QVERIFY(!fs.contains(""));
        QFile::link("/tmp", fs.getRoot() + "/escape");
        QVERIFY(!fs.contains(fs.getRoot() + "/escape/a.txt"));
        QFile::remove(fs.getRoot() + "/escape");
    }

    // ---- Ending processes ----

    void terminatedProcessesDisappear() {
        BootedKernel k;
        for (int i = 0; i < 200; i++) k.closeApp(k.launchApp("App", 5, 32));
        run(k, Kernel::REAP_AFTER_TICKS + 5);
        QCOMPARE((int)k.processManager()->getAllProcesses().size(), 0);
        QCOMPARE(k.memoryManager()->getUsedMemory(), 0);
    }

    void closingTwiceIsHarmless() {
        BootedKernel k;
        int closed = 0;
        connect(&k, &Kernel::appClosed, this, [&] { closed++; });
        int pid = k.launchApp("App", 5, 32);
        run(k, 3);
        k.closeApp(pid);
        k.killApp(pid);
        k.inputEvent(pid);
        k.interruptHandler()->raiseInterrupt(InterruptType::IO_COMPLETE, pid);
        run(k, 10);
        QCOMPARE(closed, 1);
        QCOMPARE(k.resourceAllocator()->getFreeCoreCount(), 2);
        QCOMPARE(k.scheduler()->getTotalQueuedCount(), 0);
    }

    // ---- The real Linux processes ----

    void everyProcessHasALinuxProcess() {
        BootedKernel k(true);
        QVERIFY2(k.usesLinuxProcesses(), "dulciana-worker is missing next to the test program");
        int pid = k.launchApp("Snake", 4, 64, Programs::cpuBound());
        pid_t linuxPid = k.getLinuxPid(pid);
        QVERIFY(linuxPid > 0);
        QTRY_COMPARE(linuxState(linuxPid), QChar('T'));     // READY: stopped
        k.tick();
        QTRY_COMPARE(linuxState(linuxPid), QChar('S'));     // RUNNING: alive, sleeping between heartbeats
        k.killApp(pid);
        QCOMPARE(::kill(linuxPid, 0), -1);                  // gone, not even a zombie
    }

    void appStandsStillWhileItsProcessIsStopped() {
        BootedKernel k(true);
        k.scheduler()->setQuantum(1000);                    // a new turn would send SIGCONT
        int pid = k.launchApp("Snake", 4, 64, Programs::cpuBound());
        int ticks = 0;
        connect(&k, &Kernel::cpuTick, this, [&] { ticks++; });
        k.tick();
        QTRY_VERIFY((k.tick(), ticks) > 0);
        ::kill(k.getLinuxPid(pid), SIGSTOP);
        QTest::qWait(50);
        k.tick();
        int before = ticks;
        QTest::qWait(50);
        k.tick();
        QCOMPARE(ticks, before);
    }

    void killFromATerminalClosesTheApp() {
        BootedKernel k(true);
        int pid = k.launchApp("App", 5, 32, Programs::cpuBound());
        k.tick();
        QTest::qWait(100);                                  // let it start
        ::kill(k.getLinuxPid(pid), SIGKILL);
        QTRY_VERIFY((k.tick(), !alive(k, pid)));
        QCOMPARE(k.memoryManager()->getUsedMemory(), 0);
    }

    void workerDoesTheRealFileWork() {
        BootedKernel k(true);
        const QString root = k.fileSystem().getRoot();
        QByteArray data(3 * 1024 * 1024 + 17, 'x');
        for (int i = 0; i < data.size(); i += 101) data[i] = (char)(i % 251);
        QFile f(root + "/big.bin");
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(data) == data.size());
        f.close();

        int app = k.launchApp("Copy File", 5, 32);
        bool done = false, ok = false;
        int lastPercent = 0;
        connect(&k, &Kernel::childProgress, this, [&](int, int percent) { QVERIFY(percent >= lastPercent); lastPercent = percent; });
        connect(&k, &Kernel::childExited, this, [&](int, int, bool result) { done = true; ok = result; });
        k.runFileJob(app, {"copy", (root + "/big.bin").toStdString(), (root + "/copy.bin").toStdString(), ""});
        QTRY_VERIFY_WITH_TIMEOUT((QTest::qWait(20), k.tick(), done), 10000);
        QVERIFY(ok);
        QCOMPARE(lastPercent, 100);
        QFile c(root + "/copy.bin");
        QVERIFY(c.open(QIODevice::ReadOnly));
        QCOMPARE(c.readAll(), data);
    }

    void killedCopyLeavesNoHalfFile() {
        BootedKernel k(true);
        const QString root = k.fileSystem().getRoot();
        QFile f(root + "/source.txt");
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write("important") > 0);
        f.close();
        int app = k.launchApp("Copy File", 5, 32);
        QString message;
        int percent = 0;
        connect(&k, &Kernel::childProgress, this, [&](int, int p) { percent = p; });
        connect(&k, &Kernel::childExited, this, [&](int, int, bool, const QString& text) { message = text; });
        k.runFileJob(app, {"copy", (root + "/source.txt").toStdString(), (root + "/target.txt").toStdString(), ""});
        QTRY_VERIFY_WITH_TIMEOUT((QTest::qWait(20), k.tick(), percent > 20), 10000);
        k.killApp(k.processManager()->getLiveChildren(app).at(0));
        QCOMPARE(message, QString("The process was killed before it finished"));
        QVERIFY(!QFile::exists(root + "/target.txt"));
        QVERIFY(!QFile::exists(root + "/target.txt.part"));
        run(k, 5);
        QCOMPARE(k.processManager()->getProcess(app)->getWaitKind(), WaitKind::INPUT);
        QCOMPARE(k.syncManager()->getMutexOwner(Resource::FilesystemLock), -1);
    }

    void shutdownLeavesNothingBehind() {
        std::vector<int> linuxPids;
        {
            BootedKernel k(true);
            for (int i = 0; i < 6; i++) linuxPids.push_back(k.getLinuxPid(k.launchApp("App", 5, 32)));
            k.tick();
            k.shutdown();
            QCOMPARE(k.processManager()->getProcessCount(), 0);
        }
        for (int pid : linuxPids) QCOMPARE(::kill(pid, 0), -1);
    }

private:
    static QChar linuxState(pid_t pid) {
        QFile f(QString("/proc/%1/stat").arg(pid));
        if (!f.open(QIODevice::ReadOnly)) return '-';
        QByteArray text = f.readAll();
        return text.at(text.lastIndexOf(')') + 2);
    }

    QTemporaryDir home;
};

QTEST_GUILESS_MAIN(KernelTests)
#include "kernel_tests.moc"

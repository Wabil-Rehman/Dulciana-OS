// ============================================================================
// Dulciana OS - Kernel
// Owns every subsystem and drives them with one timer. Uses only QtCore: the
// kernel knows nothing about windows. The GUI talks to it through the public
// methods and listens to its signals.
// ============================================================================
#ifndef KERNEL_H
#define KERNEL_H

#include "deadlock_detector.h"
#include "file_job.h"
#include "filesystem.h"
#include "host_process.h"
#include "interrupt_handler.h"
#include "memory_manager.h"
#include "process_manager.h"
#include "resource_allocator.h"
#include "scheduler.h"
#include "sync_manager.h"
#include "system_logger.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <QObject>
#include <QTimer>

// IDs of the resources created at boot
namespace Resource {
enum Mutex { FilesystemLock = 1, DisplayLock = 2 };
enum Semaphore { IOSemaphore = 1 };
enum Device { Disk = 1, Display = 2, Audio = 3 };
}

// What happened in one tick. The Gantt chart draws the last ones.
struct TickRecord {
    int tick = 0;
    std::vector<int> cores;                 // PID on each core, -1 = idle
    std::map<int, ProcessState> states;     // every live process
};

struct SchedulerStats {
    int finished = 0;            // processes that have ended
    double avgTurnaround = 0;    // in ms, of the finished ones
    double avgWaiting = 0;       // in ms, time in the ready queues, all processes
    double avgResponse = 0;      // in ms, from creation to the first CPU tick
    double cpuUse = 0;           // 0..1 over the last 10 seconds
};

class Kernel : public QObject {
    Q_OBJECT
public:
    static constexpr int TICK_MS = 100;
    static constexpr int DEADLOCK_CHECK_TICKS = 10;   // look for one every second
    static constexpr int DEADLOCK_PATIENCE = 30;      // a lock may take 3 seconds before it is suspicious
    static constexpr int REAP_AFTER_TICKS = 50;       // TERMINATED stays visible this long
    static constexpr int HISTORY_TICKS = 300;         // 30 seconds

    explicit Kernel(bool useLinuxProcesses = true, QObject* parent = nullptr);
    ~Kernel() override = default;

    // Boot sequence. Each step sets up one part and returns the line to show.
    std::vector<std::function<QString()>> bootSteps();
    void boot();         // all steps at once
    void shutdown();     // end every process and stop the clock

    // Launch an application as a process, returns its PID or -1 when out of memory
    int launchApp(const std::string& appName, int priority, int memRequired,
                  const Program& program = Programs::interactive());
    void closeApp(int pid);    // PROCESS_EXIT interrupt
    void killApp(int pid);     // KILL_PROCESS interrupt

    // What an app may ask for
    void inputEvent(int pid);                 // the user clicked or typed in its window
    void setBusy(int pid, bool busy);         // true: it wants the CPU all the time
    void submit(int pid, const Program& steps);        // extra work for the process
    void runFileJob(int pid, const FileJob& job);      // fork + exec + wait
    void setMinimized(int pid, bool minimized);

    // Subsystem access
    ProcessManager* processManager() { return &procMgr; }
    Scheduler* scheduler() { return &sched; }
    MemoryManager* memoryManager() { return &memMgr; }
    SyncManager* syncManager() { return &syncMgr; }
    DeadlockDetector* deadlockDetector() { return &deadlockDet; }
    SystemLogger* logger() { return &sysLog; }
    InterruptHandler* interruptHandler() { return &irqHandler; }
    ResourceAllocator* resourceAllocator() { return &resAlloc; }
    FileSystem& fileSystem() { return fileSys; }

    // For display
    int getTickCount() const { return tickCount; }
    const std::deque<TickRecord>& getHistory() const { return history; }
    SchedulerStats getStats();
    QString nameOf(int pid) const;             // also for processes that just ended
    int getLinuxPid(int pid) const;            // -1 if there is no Linux process
    bool usesLinuxProcesses() const { return !workerPath.empty(); }

    // One tick of the clock
    void tick();

signals:
    void appLaunched(int pid, const QString& name);
    void appClosed(int pid, const QString& name);
    void cpuTick(int pid);       // this process just had the CPU for one tick
    void ioFinished(int pid, int deviceId);
    void childProgress(int parentPid, int percent);
    void childExited(int parentPid, int childPid, bool ok, const QString& message);
    void deadlockResolved(const std::vector<int>& pids, int victim);
    void tickCompleted(int tickNum);

private:
    struct RunningJob {
        FileJob job;
        int parentPid = 0;
        bool started = false;
        bool finished = false;
        FileJobResult result;
    };

    void setupInterruptHandlers();

    // The parts of a tick, in this order
    void collectDeadWorkers();
    void wakeSleepers();
    void runDevices();
    void runCores();
    void dispatch();
    void checkDeadlock();
    void recordHistory();

    // Processes
    void startProcess(int pid, const FileJob* job = nullptr);
    void forkFileWorker(int parentPid, int jobId);
    void terminate(int pid);
    void runSystemCalls(int pid);
    void handleSystemCall(int pid);
    QString describe(const Instruction& in) const;
    void block(int pid, WaitKind kind, const std::string& reason);
    void wake(int pid);
    void leaveCore(PCB* pcb);                  // saves its context
    bool pollJob(int pid, RunningJob& running, int ticksLeft);
    HostProcess* hostOf(int pid) const;

    ProcessManager procMgr;
    Scheduler sched;
    MemoryManager memMgr;
    SyncManager syncMgr;
    DeadlockDetector deadlockDet;
    SystemLogger sysLog;
    InterruptHandler irqHandler;
    ResourceAllocator resAlloc;
    FileSystem fileSys;

    QTimer* schedulerTimer;
    int tickCount = 0;
    bool halted = false;
    Instruction trap;                          // the system call being handled
    std::map<int, int> sleepers;               // PID -> tick to wake it up
    std::map<int, FileJob> queuedJobs;         // job ID -> job, until fork()
    std::map<int, RunningJob> jobs;            // worker PID -> its job
    int nextJobId = 1;

    bool wantLinuxProcesses;
    std::string workerPath;
    std::map<int, std::unique_ptr<HostProcess>> hosts;

    std::deque<TickRecord> history;
    std::map<int, QString> names;
    int finishedCount = 0;
    double sumTurnaround = 0, sumWaiting = 0, sumResponse = 0;
    int respondedCount = 0;
};

#endif // KERNEL_H

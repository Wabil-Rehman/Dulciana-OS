// ============================================================================
// Dulciana OS - Kernel Implementation
// ============================================================================
#include "kernel.h"
#include <algorithm>
#include <QFile>

namespace {
const int WORKER_MEMORY = 32;      // KB, for the processes that do file jobs
const int SIMULATED_DISK_TICKS = 15;

// create, copy, move and delete all follow this program
Program fileWorkerProgram() {
    return {{Op::CPU, 1, 0},
            {Op::LOCK, Resource::FilesystemLock, 0},
            {Op::SEM_WAIT, Resource::IOSemaphore, 0},
            {Op::IO, Resource::Disk, SIMULATED_DISK_TICKS},
            {Op::SEM_SIGNAL, Resource::IOSemaphore, 0},
            {Op::UNLOCK, Resource::FilesystemLock, 0},
            {Op::CPU, 1, 0},
            {Op::EXIT, 0, 0}};
}
}

Kernel::Kernel(bool useLinuxProcesses, QObject* parent) : QObject(parent),
    memMgr(1024, 64), resAlloc(2), wantLinuxProcesses(useLinuxProcesses)
{
    // Connect subsystem logs to central logger
    auto info = [this](const char* source) { return [this, source](const QString& m) { sysLog.info(source, m); }; };
    auto debug = [this](const char* source) { return [this, source](const QString& m) { sysLog.debug(source, m); }; };
    connect(&procMgr, &ProcessManager::logMessage, this, info("ProcessMgr"));
    connect(&procMgr, &ProcessManager::traceMessage, this, debug("ProcessMgr"));
    connect(&sched, &Scheduler::logMessage, this, info("Scheduler"));
    connect(&sched, &Scheduler::traceMessage, this, debug("Scheduler"));
    connect(&memMgr, &MemoryManager::logMessage, this, info("MemoryMgr"));
    connect(&syncMgr, &SyncManager::logMessage, this, info("SyncMgr"));
    connect(&irqHandler, &InterruptHandler::logMessage, this, info("IRQ"));
    connect(&irqHandler, &InterruptHandler::traceMessage, this, debug("IRQ"));
    connect(&resAlloc, &ResourceAllocator::traceMessage, this, debug("ResAlloc"));
    connect(&deadlockDet, &DeadlockDetector::logMessage, this,
            [this](const QString& m) { sysLog.warn("Deadlock", m); });

    // A lock or semaphore was handed to a waiting process
    connect(&syncMgr, &SyncManager::processUnblocked, this, [this](int pid, const QString&) { wake(pid); });

    // The disk is free for this worker: let it do its job
    connect(&resAlloc, &ResourceAllocator::ioStarted, this, [this](int pid, int) {
        auto it = jobs.find(pid);
        if (it == jobs.end()) return;
        it->second.started = true;
        if (HostProcess* host = hostOf(pid)) host->startJob();
    });
    connect(&resAlloc, &ResourceAllocator::ioCompleted, this, [this](int pid, int deviceId) {
        irqHandler.raiseInterrupt(InterruptType::IO_COMPLETE, pid, resAlloc.getDeviceName(deviceId));
        emit ioFinished(pid, deviceId);
    });

    schedulerTimer = new QTimer(this);
    schedulerTimer->setTimerType(Qt::PreciseTimer);
    connect(schedulerTimer, &QTimer::timeout, this, &Kernel::tick);
}

// ---- Boot and shutdown -----------------------------------------------------

std::vector<std::function<QString()>> Kernel::bootSteps() {
    return {
        [this] {
            sysLog.info("Kernel", "=== Dulciana OS booting ===");
            return QString("Process Manager: process table ready");
        },
        [this] {
            return QString("Memory Manager: %1 KB in %2 partitions of %3 KB")
                .arg(memMgr.getTotalMemory()).arg(memMgr.getPartitionCount()).arg(memMgr.getPartitionSize());
        },
        [this] {
            return QString("CPU Scheduler: MLFQ on %1 cores, quantum %2 ms")
                .arg(resAlloc.getTotalCores()).arg(sched.getQuantum() * TICK_MS);
        },
        [this] {
            setupInterruptHandlers();
            return QString("Interrupt Handler: %1 handlers registered").arg(irqHandler.getHandlerCount());
        },
        [this] {
            for (const char* name : {"Disk", "Display", "Audio"}) resAlloc.addIODevice(name);
            return QString("I/O devices: Disk, Display, Audio");
        },
        [this] {
            syncMgr.createMutex("FilesystemLock");
            syncMgr.createMutex("DisplayLock");
            syncMgr.createSemaphore("IOSemaphore", 3);
            return QString("Synchronization: 2 mutexes, 1 semaphore");
        },
        [] {
            return QString("Deadlock Detector: acts on circular waits of %1 s").arg(DEADLOCK_PATIENCE * TICK_MS / 1000);
        },
        [this] {
            return fileSys.mount() ? QString("File system: mounted %1").arg(fileSys.getRoot())
                                   : QString("File system: %1 is not writable").arg(fileSys.getRoot());
        },
        [this] {
            if (wantLinuxProcesses) workerPath = HostProcess::findWorker();
            return usesLinuxProcesses() ? QString("Linux processes: fork() and exec() ready")
                                        : QString("Linux processes: off, simulation only");
        },
        [this] {
            schedulerTimer->start(TICK_MS);
            sysLog.info("Kernel", "=== Boot complete ===");
            return QString("Dulciana OS ready.");
        },
    };
}

void Kernel::boot() {
    for (auto& step : bootSteps()) sysLog.info("Kernel", step());
}

void Kernel::shutdown() {
    if (halted) return;
    halted = true;
    schedulerTimer->stop();
    sysLog.info("Kernel", "=== Shutting down ===");
    for (PCB* pcb : procMgr.getAllProcesses()) terminate(pcb->getPid());
    sysLog.info("Kernel", "System halted");
}

void Kernel::setupInterruptHandlers() {
    irqHandler.registerHandler(InterruptType::TIMER, [this](int pid, const std::string&) {
        PCB* pcb = procMgr.getProcess(pid);
        if (!pcb || pcb->getState() != ProcessState::RUNNING) return;
        leaveCore(pcb);
        procMgr.preemptProcess(pid);
        sched.demoteProcess(pcb);
        sched.enqueueProcess(pcb);
    });
    irqHandler.registerHandler(InterruptType::IO_COMPLETE, [this](int pid, const std::string&) { wake(pid); });
    irqHandler.registerHandler(InterruptType::PROCESS_EXIT, [this](int pid, const std::string&) { terminate(pid); });
    irqHandler.registerHandler(InterruptType::KILL_PROCESS, [this](int pid, const std::string&) { terminate(pid); });
    irqHandler.registerHandler(InterruptType::SYSTEM_CALL, [this](int pid, const std::string&) { handleSystemCall(pid); });

    auto changeQueue = [this](int pid, bool minimized) {
        PCB* pcb = procMgr.getProcess(pid);
        if (!pcb || pcb->getState() == ProcessState::TERMINATED) return;
        pcb->setMinimized(minimized);
        pcb->returnToBaseQueue();
        if (pcb->getState() == ProcessState::READY) sched.enqueueProcess(pcb);
    };
    irqHandler.registerHandler(InterruptType::MINIMIZE, [changeQueue](int pid, const std::string&) { changeQueue(pid, true); });
    irqHandler.registerHandler(InterruptType::RESTORE, [changeQueue](int pid, const std::string&) { changeQueue(pid, false); });
}

// ---- Creating and ending processes -----------------------------------------

int Kernel::launchApp(const std::string& appName, int priority, int memRequired, const Program& program) {
    if (!memMgr.hasEnoughMemory(memRequired)) {
        sysLog.error("Kernel", QString("Cannot launch '%1': OOM (needs %2KB, %3KB free, largest free block %4KB)")
            .arg(QString::fromStdString(appName)).arg(memRequired)
            .arg(memMgr.getFreeMemory()).arg(memMgr.getLargestFreeBlock()));
        return -1;
    }
    int pid = procMgr.createProcess(appName, priority, memRequired);
    memMgr.allocate(pid, memRequired);
    procMgr.getProcess(pid)->loadProgram(appName, priority, memRequired, program);
    startProcess(pid);
    return pid;
}

void Kernel::startProcess(int pid, const FileJob* job) {
    PCB* pcb = procMgr.getProcess(pid);
    const QString name = QString::fromStdString(pcb->getName());
    pcb->createdTick = tickCount;
    pcb->setMemoryBounds(memMgr.getProcessBase(pid), memMgr.getProcessLimit(pid));
    names[pid] = name;

    if (usesLinuxProcesses()) {
        auto host = std::make_unique<HostProcess>();
        if (host->start(workerPath, pcb->getName(), job)) {
            sysLog.info("Kernel", QString("PID=%1 runs as Linux process %2").arg(pid).arg(host->getLinuxPid()));
            hosts[pid] = std::move(host);
        } else {
            sysLog.warn("Kernel", QString("fork() failed on Linux, PID=%1 is simulated only").arg(pid));
        }
    }
    procMgr.admitProcess(pid);
    sched.enqueueProcess(pcb);
    emit appLaunched(pid, name);
}

// fork() + exec(): the parent gets a child that does one file job
void Kernel::forkFileWorker(int parentPid, int jobId) {
    FileJob job = queuedJobs[jobId];
    queuedJobs.erase(jobId);
    PCB* parent = procMgr.getProcess(parentPid);

    // After fork() the child is a copy, so it needs as much memory as its parent
    if (!memMgr.hasEnoughMemory(parent->getMemoryRequired())) {
        sysLog.error("Kernel", QString("fork() by PID=%1 failed: OOM").arg(parentPid));
        emit childExited(parentPid, -1, false, "Out of memory, close an application first");
        return;
    }
    const int child = procMgr.forkProcess(parentPid);
    memMgr.allocate(child, parent->getMemoryRequired());

    // exec() throws that copy away and loads the worker
    memMgr.deallocate(child);
    memMgr.allocate(child, WORKER_MEMORY);
    procMgr.execProcess(child, job.verb + "-worker", parent->getOriginalPriority(), WORKER_MEMORY,
                        fileWorkerProgram());
    jobs[child] = RunningJob{job, parentPid, false, false, {}};
    startProcess(child, &job);
}

void Kernel::closeApp(int pid) {
    irqHandler.raiseInterrupt(InterruptType::PROCESS_EXIT, pid);
}

void Kernel::killApp(int pid) {
    irqHandler.raiseInterrupt(InterruptType::KILL_PROCESS, pid);
}

void Kernel::terminate(int pid) {
    PCB* pcb = procMgr.getProcess(pid);
    if (!pcb || pcb->getState() == ProcessState::TERMINATED) return;
    const QString name = QString::fromStdString(pcb->getName());
    const int parentPid = pcb->getParentPid();

    // Mark it as terminated first: from here on nothing can wake it up again
    sched.removeProcess(pid);
    leaveCore(pcb);
    pcb->finishedTick = tickCount;
    procMgr.terminateProcess(pid);

    // Give back everything it held
    hosts.erase(pid);                 // SIGKILL for the Linux process
    sleepers.erase(pid);
    resAlloc.cancelIO(pid);
    syncMgr.releaseAll(pid);
    memMgr.deallocate(pid);
    procMgr.adoptOrphans(pid);

    finishedCount++;
    sumTurnaround += pcb->finishedTick - pcb->createdTick;
    sumWaiting += pcb->getTotalWaitTime();
    if (pcb->firstRunTick >= 0) {
        sumResponse += pcb->firstRunTick - pcb->createdTick;
        respondedCount++;
    }

    // It was a file worker: tell the parent how the job ended
    auto it = jobs.find(pid);
    if (it != jobs.end()) {
        RunningJob done = it->second;
        jobs.erase(it);
        if (!done.finished) {
            done.result = {false, "The process was killed before it finished"};
            if (done.started) QFile::remove(QFile::decodeName((done.job.target + ".part").c_str()));
        }
        emit childExited(done.parentPid, pid, done.result.ok, QString::fromStdString(done.result.message));
    }

    // A parent in wait() continues when its last child is gone
    PCB* parent = procMgr.getProcess(parentPid);
    if (parent && parent->getState() == ProcessState::WAITING && parent->getWaitKind() == WaitKind::CHILD
        && procMgr.getLiveChildren(parentPid).empty())
        wake(parentPid);

    emit appClosed(pid, name);
}

// ---- What an app may ask for -----------------------------------------------

void Kernel::inputEvent(int pid) {
    PCB* pcb = procMgr.getProcess(pid);
    if (!pcb || pcb->getState() == ProcessState::TERMINATED) return;
    const bool asleep = pcb->getState() == ProcessState::WAITING
        && (pcb->getWaitKind() == WaitKind::INPUT || pcb->getWaitKind() == WaitKind::TIMER);
    if (asleep) irqHandler.raiseInterrupt(InterruptType::IO_COMPLETE, pid, "input");
    else pcb->setPendingInput();      // it will see it when it asks for input
}

void Kernel::setBusy(int pid, bool busy) {
    PCB* pcb = procMgr.getProcess(pid);
    if (!pcb || pcb->isBusy() == busy) return;
    pcb->setBusy(busy);
    if (busy) inputEvent(pid);
}

void Kernel::submit(int pid, const Program& steps) {
    PCB* pcb = procMgr.getProcess(pid);
    if (!pcb || pcb->getState() == ProcessState::TERMINATED) return;
    pcb->addSteps(steps);
    inputEvent(pid);
}

void Kernel::runFileJob(int pid, const FileJob& job) {
    const int id = nextJobId++;
    queuedJobs[id] = job;
    submit(pid, {{Op::CPU, 1, 0}, {Op::FORK_EXEC, id, 0}, {Op::WAIT_CHILD, 0, 0}});
}

void Kernel::setMinimized(int pid, bool minimized) {
    irqHandler.raiseInterrupt(minimized ? InterruptType::MINIMIZE : InterruptType::RESTORE, pid);
}

// ---- One tick of the clock -------------------------------------------------

void Kernel::tick() {
    tickCount++;
    collectDeadWorkers();
    wakeSleepers();
    runDevices();
    runCores();       // the running processes used the CPU since the last tick
    dispatch();       // give free cores to the next processes
    for (PCB* pcb : procMgr.getReadyProcesses()) pcb->addWaitTick();
    sched.applyAgingToAll();
    if (tickCount % DEADLOCK_CHECK_TICKS == 0) checkDeadlock();
    for (int pid : procMgr.reapTerminated(tickCount - REAP_AFTER_TICKS))
        sysLog.debug("ProcessMgr", QString("PCB of PID=%1 removed").arg(pid));
    recordHistory();
    emit tickCompleted(tickCount);
}

// Somebody ended a worker from the Linux side, for example with `kill`
void Kernel::collectDeadWorkers() {
    std::vector<int> dead;
    for (auto& [pid, host] : hosts) {
        if (host->hasDied()) dead.push_back(pid);
    }
    for (int pid : dead) {
        if (hostOf(pid)->wasEverAlive()) {
            sysLog.warn("Kernel", QString("The Linux process of PID=%1 was ended from outside").arg(pid));
            irqHandler.raiseInterrupt(InterruptType::PROCESS_EXIT, pid, "killed by Linux");
        } else {
            sysLog.warn("Kernel", QString("The worker of PID=%1 did not start, simulating it").arg(pid));
            hosts.erase(pid);
        }
    }
}

void Kernel::wakeSleepers() {
    std::vector<int> due;
    for (const auto& [pid, wakeTick] : sleepers) {
        if (wakeTick <= tickCount) due.push_back(pid);
    }
    for (int pid : due) irqHandler.raiseInterrupt(InterruptType::IO_COMPLETE, pid, "timer");
}

void Kernel::runDevices() {
    resAlloc.tickDevices();
    for (const IODevice& device : resAlloc.getDevices()) {
        if (!device.busy) continue;
        auto job = jobs.find(device.currentPid);
        const bool done = (job != jobs.end()) ? pollJob(job->first, job->second, device.ticksLeft)
                                              : device.ticksLeft == 0;
        if (done) resAlloc.completeIO(device.id);
    }
}

bool Kernel::pollJob(int pid, RunningJob& running, int ticksLeft) {
    if (HostProcess* host = hostOf(pid)) {
        emit childProgress(running.parentPid, host->getJobProgress());
        if (host->getJobResult() == 0) return false;
        running.result = {host->getJobResult() > 0, host->getJobMessage()};
    } else {
        emit childProgress(running.parentPid, 100 - 100 * ticksLeft / SIMULATED_DISK_TICKS);
        if (ticksLeft > 0) return false;
        running.result = ::runFileJob(running.job, 0, [](int) {});
    }
    running.finished = true;
    return true;
}

void Kernel::runCores() {
    for (int core = 0; core < resAlloc.getTotalCores(); core++) {
        const int pid = resAlloc.getCore(core).pid;
        if (pid == -1) continue;
        PCB* pcb = procMgr.getProcess(pid);
        pcb->addCpuBurst(1);

        // The app moves on only if its Linux process really ran
        HostProcess* host = hostOf(pid);
        if (!host || host->madeProgress()) emit cpuTick(pid);

        if (pcb->getState() != ProcessState::RUNNING) continue;
        pcb->finishCpuTick(resAlloc.getCore(core).registers);
        runSystemCalls(pid);
        if (pcb->getState() == ProcessState::RUNNING && sched.isQuantumExpired(pcb))
            irqHandler.raiseInterrupt(InterruptType::TIMER, pid);
    }
}

void Kernel::dispatch() {
    while (resAlloc.getFreeCoreCount() > 0) {
        PCB* next = sched.dispatchNext();
        if (!next) break;
        const int pid = next->getPid();
        if (!procMgr.dispatchProcess(pid)) continue;

        const int coreNumber = resAlloc.assignCore(pid);
        CpuCore& core = resAlloc.getCore(coreNumber);
        core.registers = next->getRegisters();          // restore its context
        if (core.lastPid != pid) sched.incrementContextSwitch();
        if (next->firstRunTick < 0) next->firstRunTick = tickCount;
        if (HostProcess* host = hostOf(pid)) host->resume();

        runSystemCalls(pid);   // may block at once and free the core again
    }
}

void Kernel::checkDeadlock() {
    // Short waits are normal, so only processes that wait for long go into the graph
    std::map<int, int> waiters = syncMgr.getResourceWaiters();
    for (auto it = waiters.begin(); it != waiters.end();) {
        const bool recent = tickCount - procMgr.getProcess(it->first)->blockedTick < DEADLOCK_PATIENCE;
        it = recent ? waiters.erase(it) : std::next(it);
    }
    deadlockDet.buildRAG(syncMgr.getResourceHolders(), waiters);
    if (!deadlockDet.detectCycle()) return;
    const std::vector<int> pids = deadlockDet.getDeadlockedProcesses();
    const int victim = deadlockDet.suggestVictim();
    sysLog.warn("Kernel", QString("Resolving the deadlock: killing PID=%1, its locks go to the others").arg(victim));
    killApp(victim);
    emit deadlockResolved(pids, victim);
}

void Kernel::recordHistory() {
    TickRecord record;
    record.tick = tickCount;
    for (const CpuCore& core : resAlloc.getCores()) record.cores.push_back(core.pid);
    for (PCB* pcb : procMgr.getAllProcesses()) {
        if (pcb->getState() != ProcessState::TERMINATED) record.states[pcb->getPid()] = pcb->getState();
    }
    history.push_back(record);
    if ((int)history.size() > HISTORY_TICKS) history.pop_front();

    // Forget the names of processes that are no longer in the table or the history
    if (tickCount % HISTORY_TICKS == 0) {
        for (auto it = names.begin(); it != names.end();) {
            const int pid = it->first;
            const bool used = procMgr.getProcess(pid) || std::any_of(history.begin(), history.end(),
                [pid](const TickRecord& r) { return r.states.count(pid) > 0; });
            it = used ? std::next(it) : names.erase(it);
        }
    }
}

// ---- Running a process -----------------------------------------------------

// System calls take no CPU time. Run them until the process needs the CPU
// again, has to wait, or ends. The limit is for programs without a CPU burst.
void Kernel::runSystemCalls(int pid) {
    PCB* pcb = procMgr.getProcess(pid);
    for (int i = 0; i < 16; i++) {
        const int core = resAlloc.getCoreOf(pid);
        if (core == -1) return;
        CPURegisters& registers = resAlloc.getCore(core).registers;
        const Instruction in = pcb->currentInstruction(registers);
        if (in.op == Op::CPU) return;
        pcb->advance(registers);
        if (in.op == Op::JUMP) {
            registers.programCounter = in.arg;
            continue;
        }
        trap = in;
        irqHandler.raiseInterrupt(InterruptType::SYSTEM_CALL, pid, describe(in).toStdString());
    }
}

void Kernel::handleSystemCall(int pid) {
    const Instruction in = trap;
    PCB* pcb = procMgr.getProcess(pid);
    if (!pcb) return;
    switch (in.op) {
        case Op::WAIT_INPUT:
            if (!pcb->isBusy() && !pcb->takePendingInput()) block(pid, WaitKind::INPUT, "input");
            break;
        case Op::SLEEP:
            block(pid, WaitKind::TIMER, "timer");
            sleepers[pid] = tickCount + in.arg;
            break;
        case Op::LOCK:
            if (!syncMgr.lockMutex(in.arg, pid)) block(pid, WaitKind::LOCK, syncMgr.getMutexName(in.arg));
            break;
        case Op::UNLOCK:
            syncMgr.unlockMutex(in.arg, pid);
            break;
        case Op::SEM_WAIT:
            if (!syncMgr.semWait(in.arg, pid)) block(pid, WaitKind::SEMAPHORE, syncMgr.getSemaphoreName(in.arg));
            break;
        case Op::SEM_SIGNAL:
            syncMgr.semSignal(in.arg, pid);
            break;
        case Op::IO:
            block(pid, WaitKind::DEVICE, resAlloc.getDeviceName(in.arg));
            resAlloc.requestIO(in.arg, pid, in.ticks);
            break;
        case Op::FORK_EXEC:
            forkFileWorker(pid, in.arg);
            break;
        case Op::WAIT_CHILD:
            if (!procMgr.getLiveChildren(pid).empty()) block(pid, WaitKind::CHILD, "child process");
            break;
        case Op::EXIT:
            irqHandler.raiseInterrupt(InterruptType::PROCESS_EXIT, pid);
            break;
        case Op::CPU:
        case Op::JUMP:
            break;
    }
}

QString Kernel::describe(const Instruction& in) const {
    switch (in.op) {
        case Op::WAIT_INPUT: return "read(input)";
        case Op::SLEEP:      return QString("sleep(%1 ms)").arg(in.arg * TICK_MS);
        case Op::LOCK:       return QString("lock(%1)").arg(syncMgr.getMutexName(in.arg).c_str());
        case Op::UNLOCK:     return QString("unlock(%1)").arg(syncMgr.getMutexName(in.arg).c_str());
        case Op::SEM_WAIT:   return QString("sem_wait(%1)").arg(syncMgr.getSemaphoreName(in.arg).c_str());
        case Op::SEM_SIGNAL: return QString("sem_signal(%1)").arg(syncMgr.getSemaphoreName(in.arg).c_str());
        case Op::IO:         return QString("io(%1)").arg(resAlloc.getDeviceName(in.arg).c_str());
        case Op::FORK_EXEC:  return "fork() + exec()";
        case Op::WAIT_CHILD: return "wait()";
        case Op::EXIT:       return "exit()";
        case Op::CPU:
        case Op::JUMP:       break;
    }
    return "";
}

void Kernel::block(int pid, WaitKind kind, const std::string& reason) {
    PCB* pcb = procMgr.getProcess(pid);
    leaveCore(pcb);
    CPURegisters saved = pcb->getRegisters();
    saved.flags = 1;
    pcb->setRegisters(saved);
    pcb->blockedTick = tickCount;
    procMgr.blockProcess(pid, kind, reason);
    pcb->returnToBaseQueue();   // it did not use its whole quantum
}

void Kernel::wake(int pid) {
    sleepers.erase(pid);
    if (!procMgr.unblockProcess(pid)) return;   // it was not waiting
    if (HostProcess* host = hostOf(pid)) host->pause();   // READY, but not on a core yet
    sched.enqueueProcess(procMgr.getProcess(pid));
}

void Kernel::leaveCore(PCB* pcb) {
    const int core = resAlloc.getCoreOf(pcb->getPid());
    if (core == -1) return;
    pcb->setRegisters(resAlloc.getCore(core).registers);   // save its context
    pcb->resetCpuBurst();
    resAlloc.releaseCore(pcb->getPid());
    if (HostProcess* host = hostOf(pcb->getPid())) host->pause();
}

// ---- For display -----------------------------------------------------------

HostProcess* Kernel::hostOf(int pid) const {
    auto it = hosts.find(pid);
    return (it != hosts.end()) ? it->second.get() : nullptr;
}

int Kernel::getLinuxPid(int pid) const {
    HostProcess* host = hostOf(pid);
    return host ? (int)host->getLinuxPid() : -1;
}

QString Kernel::nameOf(int pid) const {
    auto it = names.find(pid);
    return (it != names.end()) ? it->second : QString("PID %1").arg(pid);
}

SchedulerStats Kernel::getStats() {
    SchedulerStats stats;
    stats.finished = finishedCount;
    if (finishedCount > 0) stats.avgTurnaround = sumTurnaround / finishedCount * TICK_MS;

    double waiting = sumWaiting, response = sumResponse;
    int total = finishedCount, responded = respondedCount;
    for (PCB* pcb : procMgr.getAllProcesses()) {
        if (pcb->getState() == ProcessState::TERMINATED) continue;   // already in the sums
        waiting += pcb->getTotalWaitTime();
        total++;
        if (pcb->firstRunTick >= 0) {
            response += pcb->firstRunTick - pcb->createdTick;
            responded++;
        }
    }
    if (total > 0) stats.avgWaiting = waiting / total * TICK_MS;
    if (responded > 0) stats.avgResponse = response / responded * TICK_MS;

    int busy = 0, coreTicks = 0;
    const int first = std::max(0, (int)history.size() - 100);
    for (int i = first; i < (int)history.size(); i++) {
        for (int pid : history[i].cores) {
            coreTicks++;
            if (pid != -1) busy++;
        }
    }
    if (coreTicks > 0) stats.cpuUse = (double)busy / coreTicks;
    return stats;
}

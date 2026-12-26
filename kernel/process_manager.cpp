// ============================================================================
// Dulciana OS - Process Manager Implementation
// ============================================================================
#include "process_manager.h"

ProcessManager::ProcessManager(QObject* parent) : QObject(parent) {}

// ---- Creating processes ----------------------------------------------------

int ProcessManager::createProcess(const std::string& name, int priority, int memoryRequired, int parentPid) {
    int pid;
    {
        std::lock_guard<std::mutex> lock(mtx);
        pid = nextPid++;
        processTable[pid] = std::make_shared<PCB>(pid, name, priority, memoryRequired, parentPid);
    }
    emit processCreated(pid, QString::fromStdString(name));
    emit logMessage(QString("Created '%1' (PID=%2, Parent=%3, Priority=%4, Mem=%5KB)")
        .arg(QString::fromStdString(name)).arg(pid).arg(parentPid).arg(priority).arg(memoryRequired));
    return pid;
}

int ProcessManager::forkProcess(int parentPid) {
    PCB* parent = getProcess(parentPid);
    if (!parent) return -1;
    int childPid = createProcess(parent->getName(), parent->getOriginalPriority(),
                                 parent->getMemoryRequired(), parentPid);
    // Same program, same point in it: the child is a copy of its parent.
    PCB* child = getProcess(childPid);
    child->loadProgram(parent->getName(), parent->getOriginalPriority(),
                       parent->getMemoryRequired(), parent->getProgram());
    child->setRegisters(parent->getRegisters());
    emit logMessage(QString("fork(): PID=%1 created child PID=%2").arg(parentPid).arg(childPid));
    return childPid;
}

bool ProcessManager::execProcess(int pid, const std::string& name, int priority, int memoryRequired,
                                 const Program& program) {
    PCB* pcb = getProcess(pid);
    if (!pcb || pcb->getState() == ProcessState::TERMINATED) return false;
    QString oldName = QString::fromStdString(pcb->getName());
    pcb->loadProgram(name, priority, memoryRequired, program);
    emit logMessage(QString("exec(): PID=%1 replaced '%2' with '%3'")
        .arg(pid).arg(oldName, QString::fromStdString(name)));
    return true;
}

// ---- Lifecycle -------------------------------------------------------------

bool ProcessManager::changeState(int pid, ProcessState from, ProcessState to, QString* oldName) {
    QString oldState, newState;
    {
        std::lock_guard<std::mutex> lock(mtx);
        auto it = processTable.find(pid);
        if (it == processTable.end() || it->second->getState() != from) return false;
        oldState = QString::fromStdString(it->second->getStateString());
        it->second->setState(to);
        newState = QString::fromStdString(it->second->getStateString());
        if (oldName) *oldName = QString::fromStdString(it->second->getName());
    }
    // The lock is released first, so a slot may safely call back into this class.
    emit processStateChanged(pid, oldState, newState);
    return true;
}

bool ProcessManager::admitProcess(int pid) {
    if (!changeState(pid, ProcessState::NEW, ProcessState::READY)) return false;
    emit traceMessage(QString("PID=%1 admitted (NEW -> READY)").arg(pid));
    return true;
}

bool ProcessManager::dispatchProcess(int pid) {
    if (!changeState(pid, ProcessState::READY, ProcessState::RUNNING)) return false;
    getProcess(pid)->resetWaitTime();
    emit traceMessage(QString("PID=%1 dispatched (READY -> RUNNING)").arg(pid));
    return true;
}

bool ProcessManager::preemptProcess(int pid) {
    if (!changeState(pid, ProcessState::RUNNING, ProcessState::READY)) return false;
    emit traceMessage(QString("PID=%1 preempted (RUNNING -> READY), quantum expired").arg(pid));
    return true;
}

bool ProcessManager::blockProcess(int pid, WaitKind kind, const std::string& reason) {
    if (!changeState(pid, ProcessState::RUNNING, ProcessState::WAITING)) return false;
    getProcess(pid)->setWaiting(kind, reason);
    emit traceMessage(QString("PID=%1 blocked (RUNNING -> WAITING) on %2")
        .arg(pid).arg(QString::fromStdString(reason)));
    return true;
}

bool ProcessManager::unblockProcess(int pid) {
    if (!changeState(pid, ProcessState::WAITING, ProcessState::READY)) return false;
    PCB* pcb = getProcess(pid);
    emit traceMessage(QString("PID=%1 unblocked (WAITING -> READY), done waiting for %2")
        .arg(pid).arg(QString::fromStdString(pcb->getWaitReason())));
    pcb->setWaiting(WaitKind::NONE, "");
    return true;
}

bool ProcessManager::terminateProcess(int pid) {
    PCB* pcb = getProcess(pid);
    if (!pcb || pcb->getState() == ProcessState::TERMINATED) return false;
    QString name;
    changeState(pid, pcb->getState(), ProcessState::TERMINATED, &name);
    pcb->setWaiting(WaitKind::NONE, "");
    emit processTerminated(pid, name);
    emit logMessage(QString("'%1' (PID=%2) terminated after %3 ticks of CPU")
        .arg(name).arg(pid).arg(pcb->getTotalCpuTime()));
    return true;
}

// ---- Children --------------------------------------------------------------

std::vector<int> ProcessManager::getLiveChildren(int pid) const {
    std::vector<int> children;
    std::lock_guard<std::mutex> lock(mtx);
    for (const auto& [id, pcb] : processTable) {
        if (pcb->getParentPid() == pid && pcb->getState() != ProcessState::TERMINATED)
            children.push_back(id);
    }
    return children;
}

void ProcessManager::adoptOrphans(int deadParent) {
    for (int child : getLiveChildren(deadParent)) {
        getProcess(child)->setParentPid(0);
        emit logMessage(QString("Orphan PID=%1 adopted by PID=0").arg(child));
    }
}

std::vector<int> ProcessManager::reapTerminated(int beforeTick) {
    std::vector<int> reaped;
    std::lock_guard<std::mutex> lock(mtx);
    for (auto it = processTable.begin(); it != processTable.end();) {
        const PCB& pcb = *it->second;
        if (pcb.getState() == ProcessState::TERMINATED && pcb.finishedTick < beforeTick) {
            reaped.push_back(it->first);
            it = processTable.erase(it);
        } else {
            ++it;
        }
    }
    return reaped;
}

// ---- Getters ---------------------------------------------------------------

PCB* ProcessManager::getProcess(int pid) {
    std::lock_guard<std::mutex> lock(mtx);
    auto it = processTable.find(pid);
    return (it != processTable.end()) ? it->second.get() : nullptr;
}

std::vector<PCB*> ProcessManager::getAllProcesses() {
    std::vector<PCB*> result;
    std::lock_guard<std::mutex> lock(mtx);
    for (auto& [id, pcb] : processTable) result.push_back(pcb.get());
    return result;
}

std::vector<PCB*> ProcessManager::getProcessesByState(ProcessState state) {
    std::vector<PCB*> result;
    std::lock_guard<std::mutex> lock(mtx);
    for (auto& [id, pcb] : processTable) {
        if (pcb->getState() == state) result.push_back(pcb.get());
    }
    return result;
}

int ProcessManager::getProcessCount() const {
    int count = 0;
    std::lock_guard<std::mutex> lock(mtx);
    for (const auto& [id, pcb] : processTable) {
        if (pcb->getState() != ProcessState::TERMINATED) count++;
    }
    return count;
}

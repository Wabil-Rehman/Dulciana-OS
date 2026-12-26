// ============================================================================
// Dulciana OS - Process Manager
// Handles process creation (fork/exec/wait), lifecycle control, and PCBs
// ============================================================================
#ifndef PROCESS_MANAGER_H
#define PROCESS_MANAGER_H

#include "pcb.h"
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include <QObject>

class ProcessManager : public QObject {
    Q_OBJECT
public:
    explicit ProcessManager(QObject* parent = nullptr);
    ~ProcessManager() override = default;

    // Creating processes
    int createProcess(const std::string& name, int priority, int memoryRequired, int parentPid = 0);
    int forkProcess(int parentPid);   // the child starts as a copy of its parent
    bool execProcess(int pid, const std::string& name, int priority, int memoryRequired,
                     const Program& program);

    // Lifecycle
    bool admitProcess(int pid);          // NEW -> READY
    bool dispatchProcess(int pid);       // READY -> RUNNING
    bool preemptProcess(int pid);        // RUNNING -> READY
    bool blockProcess(int pid, WaitKind kind, const std::string& reason);  // RUNNING -> WAITING
    bool unblockProcess(int pid);        // WAITING -> READY
    bool terminateProcess(int pid);      // any -> TERMINATED

    // Children
    std::vector<int> getLiveChildren(int pid) const;
    void adoptOrphans(int deadParent);   // hand its children over to PID 0

    // Remove PCBs that were terminated before the given tick
    std::vector<int> reapTerminated(int beforeTick);

    // Getters
    PCB* getProcess(int pid);
    std::vector<PCB*> getAllProcesses();
    std::vector<PCB*> getProcessesByState(ProcessState state);
    std::vector<PCB*> getReadyProcesses() { return getProcessesByState(ProcessState::READY); }
    std::vector<PCB*> getRunningProcesses() { return getProcessesByState(ProcessState::RUNNING); }
    int getProcessCount() const;         // live processes only
    int getCreatedCount() const { return nextPid - 1; }

signals:
    void processCreated(int pid, const QString& name);
    void processStateChanged(int pid, const QString& oldState, const QString& newState);
    void processTerminated(int pid, const QString& name);
    void logMessage(const QString& msg);
    void traceMessage(const QString& msg);   // routine detail, logged as DEBUG

private:
    bool changeState(int pid, ProcessState from, ProcessState to, QString* oldName = nullptr);

    std::map<int, std::shared_ptr<PCB>> processTable;
    int nextPid = 1;
    mutable std::mutex mtx;   // never held while a signal is emitted
};

#endif // PROCESS_MANAGER_H

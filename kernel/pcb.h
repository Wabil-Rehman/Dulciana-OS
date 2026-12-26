// ============================================================================
// Dulciana OS - Process Control Block (PCB)
// Tracks per-process state: PID, state, priority, memory, CPU registers, etc.
// ============================================================================
#ifndef PCB_H
#define PCB_H

#include "program.h"
#include <deque>
#include <string>

// Process states matching the lifecycle diagram
enum class ProcessState {
    NEW,
    READY,
    RUNNING,
    WAITING,
    TERMINATED
};

// What a WAITING process is waiting for
enum class WaitKind { NONE, INPUT, TIMER, LOCK, SEMAPHORE, DEVICE, CHILD };

// Priority queue level for multi-level feedback queue
enum class QueueLevel {
    Q1_HIGH_PRIORITY,   // System / aged tasks - first come, first served
    Q2_NORMAL,          // User apps - Round Robin
    Q3_BACKGROUND       // Music, minimized apps, CPU-bound processes
};

// Simulated CPU register set. Saved into the PCB on every context switch and
// loaded back into the core when the process is dispatched again.
struct CPURegisters {
    int programCounter = 0;  // index of the current instruction
    int stackPointer = 0;    // top of the process's memory
    int accumulator = 0;     // ticks already spent on the current CPU burst
    int flags = 0;           // 1 = the last system call had to wait
};

class PCB {
public:
    PCB(int pid, const std::string& name, int priority, int memoryRequired, int parentPid = 0);
    ~PCB() = default;

    // Identity
    int getPid() const { return pid; }
    int getParentPid() const { return parentPid; }
    const std::string& getName() const { return name; }
    void setParentPid(int parent) { parentPid = parent; }

    // State
    ProcessState getState() const { return state; }
    void setState(ProcessState s) { state = s; }
    std::string getStateString() const;
    WaitKind getWaitKind() const { return waitKind; }
    const std::string& getWaitReason() const { return waitReason; }
    void setWaiting(WaitKind kind, const std::string& reason) { waitKind = kind; waitReason = reason; }

    // Priority and queue
    int getPriority() const { return priority; }
    int getOriginalPriority() const { return originalPriority; }
    QueueLevel getQueueLevel() const { return queueLevel; }
    QueueLevel getBaseQueue() const;
    std::string getQueueString() const;
    static QueueLevel queueForPriority(int priority);
    bool promote();             // aging: one queue up
    bool demote();              // used a whole quantum: one queue down
    void returnToBaseQueue();   // gave the CPU back early: undo both
    void setMinimized(bool m) { minimized = m; }
    bool isMinimized() const { return minimized; }

    // Memory
    int getMemoryRequired() const { return memoryRequired; }
    int getMemoryBase() const { return memoryBase; }
    int getMemoryLimit() const { return memoryLimit; }
    void setMemoryBounds(int base, int limit);

    // CPU context
    const CPURegisters& getRegisters() const { return registers; }
    void setRegisters(const CPURegisters& r) { registers = r; }

    // Program. exec() replaces it; steps are extra work asked for by the app's
    // window and run before the program continues.
    const Program& getProgram() const { return program; }
    void loadProgram(const std::string& newName, int newPriority, int newMemory, const Program& p);
    void addSteps(const Program& s) { steps.insert(steps.end(), s.begin(), s.end()); }
    Instruction currentInstruction(const CPURegisters& regs) const;
    void advance(CPURegisters& regs);      // go to the next instruction
    void finishCpuTick(CPURegisters& regs); // one tick of the current burst is done

    // Input that arrived while the process was not waiting for it
    void setPendingInput() { pendingInput = true; }
    bool takePendingInput() { bool had = pendingInput; pendingInput = false; return had; }
    void setBusy(bool b) { busy = b; }     // true: wants the CPU all the time
    bool isBusy() const { return busy; }

    // Accounting, all in ticks
    int getWaitTime() const { return waitTime; }         // in the ready queue since it last ran
    int getCpuBurstTime() const { return cpuBurstTime; } // this turn on the CPU
    int getTotalCpuTime() const { return totalCpuTime; }
    int getTotalWaitTime() const { return totalWaitTime; }
    void addWaitTick() { waitTime++; totalWaitTime++; }
    void resetWaitTime() { waitTime = 0; }
    void addCpuBurst(int burst) { cpuBurstTime += burst; totalCpuTime += burst; }
    void resetCpuBurst() { cpuBurstTime = 0; }

    int createdTick = 0;
    int blockedTick = 0;     // when it last started to wait
    int firstRunTick = -1;   // response time = firstRunTick - createdTick
    int finishedTick = -1;   // turnaround time = finishedTick - createdTick

private:
    int pid;
    int parentPid;
    std::string name;
    ProcessState state = ProcessState::NEW;
    WaitKind waitKind = WaitKind::NONE;
    std::string waitReason;

    int priority;           // Current priority (changes with aging)
    int originalPriority;   // Original assigned priority
    QueueLevel queueLevel;
    bool minimized = false;

    int memoryRequired;
    int memoryBase = -1;
    int memoryLimit = -1;

    CPURegisters registers;
    Program program;
    std::deque<Instruction> steps;
    bool pendingInput = false;
    bool busy = false;

    int waitTime = 0;
    int cpuBurstTime = 0;
    int totalCpuTime = 0;
    int totalWaitTime = 0;
};

#endif // PCB_H

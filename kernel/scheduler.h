// ============================================================================
// Dulciana OS - Scheduler
// Multi-Level Feedback Queue: Q1 (FCFS), Q2 (Round Robin), Q3 (Background)
//
// The rules:
//   1. A free core takes the first process of the highest non-empty queue.
//   2. Nobody keeps a core longer than the time quantum. A process that uses
//      all of it moves one queue down (it is CPU-bound).
//   3. A process that blocks before that returns to its own queue.
//   4. Aging: waiting too long moves a process one queue up, so nobody starves.
// ============================================================================
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "pcb.h"
#include <deque>
#include <mutex>
#include <vector>
#include <QObject>

class Scheduler : public QObject {
    Q_OBJECT
public:
    explicit Scheduler(QObject* parent = nullptr);
    ~Scheduler() override = default;

    // Enqueue process into the queue its PCB says it belongs to
    void enqueueProcess(PCB* pcb);

    // Get next process to run (dispatcher)
    PCB* dispatchNext();

    // Remove from queues
    void removeProcess(int pid);

    // Quantum management
    int getQuantum() const { return timeQuantum; }
    void setQuantum(int q);
    bool isQuantumExpired(const PCB* pcb) const;

    // Rule 2: the process used its whole quantum
    void demoteProcess(PCB* pcb);

    // Rule 4: called on every tick
    void applyAgingToAll();
    int getAgingThreshold() const { return agingThreshold; }

    // Queue info for display
    std::vector<PCB*> getQ1Processes() const { return copyOf(q1HighPriority); }
    std::vector<PCB*> getQ2Processes() const { return copyOf(q2Normal); }
    std::vector<PCB*> getQ3Processes() const { return copyOf(q3Background); }
    int getTotalQueuedCount() const;

    // Stats: a core went from one process to a different one
    int getContextSwitchCount() const { return contextSwitches; }
    void incrementContextSwitch() { contextSwitches++; }

signals:
    void processScheduled(int pid, const QString& queue);
    void agingApplied(int pid, const QString& fromQueue, const QString& toQueue);
    void logMessage(const QString& msg);
    void traceMessage(const QString& msg);

private:
    std::vector<PCB*> copyOf(const std::deque<PCB*>& q) const;
    std::deque<PCB*>& queueFor(QueueLevel level);

    // Multi-level queues
    std::deque<PCB*> q1HighPriority;  // FCFS
    std::deque<PCB*> q2Normal;        // Round Robin
    std::deque<PCB*> q3Background;    // Background

    int timeQuantum = 3;       // in ticks
    int agingThreshold = 20;   // in ticks
    int contextSwitches = 0;
    mutable std::mutex mtx;    // never held while a signal is emitted
};

#endif // SCHEDULER_H

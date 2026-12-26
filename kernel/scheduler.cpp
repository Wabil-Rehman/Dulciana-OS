// ============================================================================
// Dulciana OS - Scheduler Implementation
// Multi-Level Feedback Queue with aging
// ============================================================================
#include "scheduler.h"
#include <algorithm>

Scheduler::Scheduler(QObject* parent) : QObject(parent) {}

std::deque<PCB*>& Scheduler::queueFor(QueueLevel level) {
    switch (level) {
        case QueueLevel::Q1_HIGH_PRIORITY: return q1HighPriority;
        case QueueLevel::Q2_NORMAL:        return q2Normal;
        case QueueLevel::Q3_BACKGROUND:    break;
    }
    return q3Background;
}

void Scheduler::enqueueProcess(PCB* pcb) {
    if (!pcb) return;
    removeProcess(pcb->getPid());   // never in two queues at once
    {
        std::lock_guard<std::mutex> lock(mtx);
        queueFor(pcb->getQueueLevel()).push_back(pcb);
    }
    QString queue = QString::fromStdString(pcb->getQueueString());
    emit processScheduled(pcb->getPid(), queue);
    emit traceMessage(QString("Enqueued PID=%1 '%2' into %3")
        .arg(pcb->getPid()).arg(QString::fromStdString(pcb->getName()), queue));
}

PCB* Scheduler::dispatchNext() {
    PCB* next = nullptr;
    {
        std::lock_guard<std::mutex> lock(mtx);
        for (auto* queue : {&q1HighPriority, &q2Normal, &q3Background}) {
            if (queue->empty()) continue;
            next = queue->front();
            queue->pop_front();
            break;
        }
    }
    if (next) {
        emit traceMessage(QString("Dispatching PID=%1 from %2")
            .arg(next->getPid()).arg(QString::fromStdString(next->getQueueString())));
    }
    return next;
}

void Scheduler::removeProcess(int pid) {
    std::lock_guard<std::mutex> lock(mtx);
    for (auto* queue : {&q1HighPriority, &q2Normal, &q3Background}) {
        queue->erase(std::remove_if(queue->begin(), queue->end(),
            [pid](PCB* p) { return p->getPid() == pid; }), queue->end());
    }
}

void Scheduler::setQuantum(int q) {
    timeQuantum = std::max(1, q);
    emit logMessage(QString("Time quantum set to %1 ticks").arg(timeQuantum));
}

bool Scheduler::isQuantumExpired(const PCB* pcb) const {
    return pcb->getCpuBurstTime() >= timeQuantum;
}

void Scheduler::demoteProcess(PCB* pcb) {
    QString from = QString::fromStdString(pcb->getQueueString());
    if (!pcb->demote()) return;   // already in the lowest queue
    emit traceMessage(QString("PID=%1 used its whole quantum: %2 -> %3")
        .arg(pcb->getPid()).arg(from, QString::fromStdString(pcb->getQueueString())));
}

void Scheduler::applyAgingToAll() {
    struct Promotion { int pid; QString from; QString to; int waited; };
    std::vector<Promotion> promoted;
    {
        std::lock_guard<std::mutex> lock(mtx);
        // Q2 first: a process that moves up from Q3 must not move twice in one tick
        for (auto level : {QueueLevel::Q2_NORMAL, QueueLevel::Q3_BACKGROUND}) {
            auto& queue = queueFor(level);
            for (auto it = queue.begin(); it != queue.end();) {
                PCB* pcb = *it;
                if (pcb->getWaitTime() < agingThreshold) { ++it; continue; }
                it = queue.erase(it);
                QString from = QString::fromStdString(pcb->getQueueString());
                int waited = pcb->getWaitTime();
                pcb->promote();
                pcb->resetWaitTime();
                queueFor(pcb->getQueueLevel()).push_back(pcb);
                promoted.push_back({pcb->getPid(), from,
                                    QString::fromStdString(pcb->getQueueString()), waited});
            }
        }
    }
    for (const auto& p : promoted) {
        emit agingApplied(p.pid, p.from, p.to);
        emit logMessage(QString("AGING: PID=%1 promoted %2 -> %3 (waited %4 ticks)")
            .arg(p.pid).arg(p.from, p.to).arg(p.waited));
    }
}

std::vector<PCB*> Scheduler::copyOf(const std::deque<PCB*>& q) const {
    std::lock_guard<std::mutex> lock(mtx);
    return std::vector<PCB*>(q.begin(), q.end());
}

int Scheduler::getTotalQueuedCount() const {
    std::lock_guard<std::mutex> lock(mtx);
    return (int)(q1HighPriority.size() + q2Normal.size() + q3Background.size());
}

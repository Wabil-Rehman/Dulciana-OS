// ============================================================================
// Dulciana OS - PCB Implementation
// ============================================================================
#include "pcb.h"
#include <algorithm>

PCB::PCB(int pid, const std::string& name, int priority, int memoryRequired, int parentPid)
    : pid(pid), parentPid(parentPid), name(name), priority(priority),
      originalPriority(priority), queueLevel(queueForPriority(priority)),
      memoryRequired(memoryRequired), program(Programs::interactive())
{
}

std::string PCB::getStateString() const {
    switch (state) {
        case ProcessState::NEW:        return "NEW";
        case ProcessState::READY:      return "READY";
        case ProcessState::RUNNING:    return "RUNNING";
        case ProcessState::WAITING:    return "WAITING";
        case ProcessState::TERMINATED: return "TERMINATED";
    }
    return "UNKNOWN";
}

std::string PCB::getQueueString() const {
    switch (queueLevel) {
        case QueueLevel::Q1_HIGH_PRIORITY: return "Q1-HIGH";
        case QueueLevel::Q2_NORMAL:        return "Q2-NORMAL";
        case QueueLevel::Q3_BACKGROUND:    return "Q3-BACKGROUND";
    }
    return "UNKNOWN";
}

QueueLevel PCB::queueForPriority(int priority) {
    if (priority >= 8) return QueueLevel::Q1_HIGH_PRIORITY;
    if (priority >= 4) return QueueLevel::Q2_NORMAL;
    return QueueLevel::Q3_BACKGROUND;
}

QueueLevel PCB::getBaseQueue() const {
    return minimized ? QueueLevel::Q3_BACKGROUND : queueForPriority(originalPriority);
}

bool PCB::promote() {
    if (queueLevel == QueueLevel::Q1_HIGH_PRIORITY) return false;
    queueLevel = (queueLevel == QueueLevel::Q3_BACKGROUND) ? QueueLevel::Q2_NORMAL
                                                           : QueueLevel::Q1_HIGH_PRIORITY;
    priority = std::min(priority + 2, 10);
    return true;
}

bool PCB::demote() {
    if (queueLevel == QueueLevel::Q3_BACKGROUND) return false;
    queueLevel = (queueLevel == QueueLevel::Q1_HIGH_PRIORITY) ? QueueLevel::Q2_NORMAL
                                                              : QueueLevel::Q3_BACKGROUND;
    priority = std::max(priority - 2, 1);
    return true;
}

void PCB::returnToBaseQueue() {
    queueLevel = getBaseQueue();
    priority = originalPriority;
}

void PCB::setMemoryBounds(int base, int limit) {
    memoryBase = base;
    memoryLimit = limit;
    registers.stackPointer = limit;
}

// exec(): same process, new program
void PCB::loadProgram(const std::string& newName, int newPriority, int newMemory, const Program& p) {
    name = newName;
    priority = originalPriority = newPriority;
    memoryRequired = newMemory;
    program = p;
    steps.clear();
    pendingInput = busy = false;
    registers.programCounter = 0;
    registers.accumulator = 0;
    registers.flags = 0;
    returnToBaseQueue();
}

Instruction PCB::currentInstruction(const CPURegisters& regs) const {
    if (!steps.empty()) return steps.front();
    if (regs.programCounter < (int)program.size()) return program[regs.programCounter];
    return Instruction{};   // ran past the end: EXIT
}

void PCB::advance(CPURegisters& regs) {
    if (!steps.empty()) {
        steps.pop_front();
    } else {
        regs.programCounter++;
        regs.accumulator = 0;
    }
}

void PCB::finishCpuTick(CPURegisters& regs) {
    Instruction in = currentInstruction(regs);
    if (in.op != Op::CPU || in.arg < 0) return;
    if (!steps.empty()) {
        if (--steps.front().arg <= 0) steps.pop_front();
    } else if (++regs.accumulator >= in.arg) {
        advance(regs);
    }
}

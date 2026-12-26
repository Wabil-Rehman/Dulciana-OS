// ============================================================================
// Dulciana OS - Process Programs
// Every process runs a small list of instructions. The program counter in the
// PCB points at the current one, so a context switch has a real context to
// save, and system calls (lock, I/O, fork, wait) happen while a process runs.
// ============================================================================
#ifndef PROGRAM_H
#define PROGRAM_H

#include <vector>

enum class Op {
    CPU,         // compute for arg ticks (arg < 0: for ever)
    WAIT_INPUT,  // sleep until the user does something in the app's window
    SLEEP,       // sleep for arg ticks
    LOCK,        // lock mutex arg
    UNLOCK,      // unlock mutex arg
    SEM_WAIT,    // P() on semaphore arg
    SEM_SIGNAL,  // V() on semaphore arg
    IO,          // use device arg for `ticks` ticks
    FORK_EXEC,   // fork a child that execs file job arg
    WAIT_CHILD,  // sleep until the child exits, like wait()
    JUMP,        // continue at instruction arg
    EXIT         // end the process
};

struct Instruction {
    Op op = Op::EXIT;
    int arg = 0;
    int ticks = 0;
};

using Program = std::vector<Instruction>;

namespace Programs {

// A normal desktop app: start up, then sleep until there is input to handle.
inline Program interactive() {
    return {{Op::CPU, 3, 0}, {Op::WAIT_INPUT, 0, 0}, {Op::CPU, 1, 0}, {Op::JUMP, 1, 0}};
}

// Wakes up regularly to refresh itself (Clock, Task Manager, ...).
inline Program periodic(int everyTicks) {
    return {{Op::CPU, 1, 0}, {Op::SLEEP, everyTicks - 1, 0}, {Op::JUMP, 0, 0}};
}

// Never gives the CPU back by itself.
inline Program cpuBound() {
    return {{Op::CPU, -1, 0}};
}

} // namespace Programs

#endif // PROGRAM_H

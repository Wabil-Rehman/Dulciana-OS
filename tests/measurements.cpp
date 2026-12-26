// ============================================================================
// Dulciana OS - Measurements
// Prints CPU shares, the effect of the time quantum, and memory use:
// ./build/measurements
// Runs without a window and without waiting, the clock is moved with tick().
// ============================================================================
#include "kernel/kernel.h"
#include <QCoreApplication>
#include <algorithm>
#include <cstdio>
#include <random>
#include <vector>

namespace {

struct App { const char* name; int priority; int memory; };

struct BootedKernel : Kernel {
    BootedKernel() : Kernel(false) { boot(); }
};

void run(Kernel& kernel, int ticks) {
    for (int i = 0; i < ticks; i++) kernel.tick();
}

// Seven processes that never give the CPU back by themselves
void cpuShares() {
    const App apps[] = {{"Calculator", 6, 32}, {"Notepad", 6, 48}, {"Clock", 5, 16}, {"Snake Game", 4, 64},
                        {"Alarm", 5, 16}, {"System Monitor", 8, 32}, {"Task Manager", 9, 32}};
    const int seconds = 60;
    BootedKernel kernel;
    std::vector<int> pids;
    for (const App& app : apps) pids.push_back(kernel.launchApp(app.name, app.priority, app.memory, Programs::cpuBound()));
    run(kernel, seconds * 1000 / Kernel::TICK_MS);

    std::printf("CPU shares: 7 processes that always want the CPU, %d s on 2 cores\n", seconds);
    for (size_t i = 0; i < pids.size(); i++) {
        const double used = kernel.processManager()->getProcess(pids[i])->getTotalCpuTime() * Kernel::TICK_MS / 1000.0;
        std::printf("  %-15s priority %d  %5.1f s  %4.1f %%\n", apps[i].name, apps[i].priority, used,
                    100 * used / (2 * seconds));
    }
}

// Six processes keep the CPU busy while somebody uses an app about every
// two seconds. How long does the app wait for a core after a key press?
void quantumExperiment() {
    const int ticks = 3000;   // 5 minutes
    std::printf("\nTime quantum: 6 CPU-bound processes and one app in use\n");
    std::printf("  quantum   switches per minute   wait after a key press (average, worst)\n");
    for (int quantum : {1, 3, 5, 10}) {
        BootedKernel kernel;
        kernel.scheduler()->setQuantum(quantum);
        for (int i = 0; i < 6; i++) kernel.launchApp("cpu-loop", 5, 16, Programs::cpuBound());
        const int app = kernel.launchApp("App", 5, 32);
        run(kernel, 50);

        int pressedAt = -1, presses = 0, sum = 0, worst = 0;
        QObject::connect(&kernel, &Kernel::cpuTick, [&](int pid) {
            if (pid != app || pressedAt < 0) return;
            const int waited = kernel.getTickCount() - 1 - pressedAt;   // it got the core one tick ago
            sum += waited;
            worst = std::max(worst, waited);
            presses++;
            pressedAt = -1;
        });
        std::mt19937 random(1);   // the same key presses for every quantum
        const int switchesBefore = kernel.scheduler()->getContextSwitchCount();
        for (int t = 0, next = 7; t < ticks; t++) {
            if (t == next) {
                pressedAt = kernel.getTickCount();
                kernel.inputEvent(app);
                next += 15 + random() % 10;
            }
            kernel.tick();
        }
        const int switches = kernel.scheduler()->getContextSwitchCount() - switchesBefore;
        std::printf("  %4d ms   %6d                %4.0f ms, %4d ms   (%d presses)\n", quantum * Kernel::TICK_MS,
                    switches * 600 / ticks, (double)sum * Kernel::TICK_MS / presses, worst * Kernel::TICK_MS, presses);
    }
}

// Every application once, then one more
void memoryUse() {
    const App apps[] = {{"Calculator", 6, 32}, {"Notepad", 6, 48}, {"Clock", 5, 16}, {"File Creator", 5, 32},
                        {"File Deleter", 5, 32}, {"File Info", 5, 16}, {"Copy File", 5, 32}, {"Move File", 5, 32},
                        {"Snake Game", 4, 64}, {"Music Player", 3, 48}, {"Alarm", 5, 16}, {"System Monitor", 8, 32},
                        {"Text Editor", 6, 64}, {"Random Generator", 4, 16}, {"Task Manager", 9, 32}, {"Kernel Lab", 8, 32}};
    BootedKernel kernel;
    for (const App& app : apps) kernel.launchApp(app.name, app.priority, app.memory);
    const MemoryManager* memory = kernel.memoryManager();
    std::printf("\nMemory: all 16 applications asked for %d KB and occupy %d KB, %d KB are wasted\n",
                memory->getUsedMemory() - memory->getWastedMemory(), memory->getUsedMemory(), memory->getWastedMemory());
    std::printf("  one more Clock: %s\n", kernel.launchApp("Clock", 5, 16) < 0 ? "rejected, out of memory" : "started");
}

} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    cpuShares();
    quantumExperiment();
    memoryUse();
    return 0;
}

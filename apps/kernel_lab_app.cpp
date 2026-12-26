#include "kernel_lab_app.h"
#include "../gui/charts.h"
#include "../gui/theme.h"
#include <QHBoxLayout>
#include <QSlider>
#include <QVBoxLayout>

KernelLabApp::KernelLabApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(16, 12, 14, 14);
    layout->setSpacing(16);

    auto* left = new QVBoxLayout;
    left->setSpacing(5);
    left->addWidget(Theme::title("🧪 Kernel Lab", this));
    auto addExperiment = [&](const QString& name, const QString& text, void (KernelLabApp::*action)()) {
        auto* button = Theme::button(name, this);
        button->setStyleSheet("text-align: left; font-weight: bold;");
        connect(button, &QPushButton::clicked, this, action);
        left->addWidget(button);
        left->addWidget(Theme::caption(text, this));
        left->addSpacing(4);
    };
    addExperiment("Start a CPU-bound process", "Never gives the CPU back by itself", &KernelLabApp::startLoop);
    addExperiment("Create a deadlock", "Two processes, two locks, opposite order", &KernelLabApp::startDeadlock);
    addExperiment("Fill the semaphore", "Five workers, but only three may enter", &KernelLabApp::startWorkers);
    addExperiment("Start a 256 KB process", "Needs four free partitions in a row", &KernelLabApp::startBigProcess);

    quantumLabel = Theme::caption("", this);
    auto* slider = new QSlider(Qt::Horizontal, this);
    slider->setRange(1, 10);
    slider->setValue(3);
    left->addWidget(quantumLabel);
    left->addWidget(slider);
    connect(slider, &QSlider::valueChanged, this, [this](int ticks) {
        kernel->scheduler()->setQuantum(ticks);
        showQuantum(ticks);
    });
    slider->setObjectName("quantum");
    left->addStretch();
    auto* stop = Theme::dangerButton("End all experiments", this);
    connect(stop, &QPushButton::clicked, this, &KernelLabApp::stopAll);
    left->addWidget(stop);
    layout->addLayout(left);

    auto* right = new QVBoxLayout;
    graphPlace = new QWidget(this);
    right->addWidget(graphPlace, 1);
    statusLabel = Theme::status("Press a button to start an experiment", this);
    statusLabel->setMinimumHeight(34);
    right->addWidget(statusLabel);
    layout->addLayout(right, 1);
}

KernelLabApp::~KernelLabApp() {
    stopAll();   // nobody could end these processes after the window is gone
}

void KernelLabApp::onAttached() {
    auto* box = new QVBoxLayout(graphPlace);
    box->setContentsMargins(0, 0, 0, 0);
    box->addWidget(new ResourceGraph(kernel, graphPlace));

    const int quantum = kernel->scheduler()->getQuantum();
    auto* slider = findChild<QSlider*>("quantum");
    slider->blockSignals(true);
    slider->setValue(quantum);
    slider->blockSignals(false);
    showQuantum(quantum);

    connect(kernel, &Kernel::appClosed, this, [this](int p, const QString&) { children.erase(p); });
    connect(kernel, &Kernel::deadlockResolved, this, [this](const std::vector<int>&, int victim) {
        Theme::setStatus(statusLabel, QString("The detector ended PID %1. The other process got the lock and finished.")
            .arg(victim), "good");
    });
}

void KernelLabApp::showQuantum(int ticks) {
    quantumLabel->setText(QString("Time quantum: %1 ms").arg(ticks * Kernel::TICK_MS));
}

int KernelLabApp::run(const std::string& name, int memory, const Program& program) {
    const int child = kernel->launchApp(name, 5, memory, program);
    if (child > 0) children.insert(child);
    else Theme::setStatus(statusLabel, QString("Out of memory: %1 needs %2 KB in a row, the largest free block is %3 KB")
        .arg(QString::fromStdString(name)).arg(memory).arg(kernel->memoryManager()->getLargestFreeBlock()), "bad");
    return child;
}

void KernelLabApp::startLoop() {
    const int p = run("cpu-loop", 16, Programs::cpuBound());
    if (p > 0) Theme::setStatus(statusLabel, QString("PID %1 wants the CPU all the time. With more than two of them "
                                                     "the cores are shared.").arg(p));
}

void KernelLabApp::startDeadlock() {
    // Each takes its first lock, works for a second, then asks for the other one
    auto crossing = [](int first, int second) {
        return Program{{Op::CPU, 2, 0}, {Op::LOCK, first, 0}, {Op::SLEEP, 10, 0}, {Op::LOCK, second, 0},
                       {Op::CPU, 5, 0}, {Op::UNLOCK, second, 0}, {Op::UNLOCK, first, 0}, {Op::EXIT, 0, 0}};
    };
    const int a = run("printer-job", 16, crossing(Resource::FilesystemLock, Resource::DisplayLock));
    const int b = run("screen-saver", 16, crossing(Resource::DisplayLock, Resource::FilesystemLock));
    if (a > 0 && b > 0)
        Theme::setStatus(statusLabel, QString("PID %1 and PID %2 each hold one lock and will ask for the other").arg(a).arg(b));
}

void KernelLabApp::startWorkers() {
    const Program worker = {{Op::CPU, 1, 0}, {Op::SEM_WAIT, Resource::IOSemaphore, 0}, {Op::SLEEP, 40, 0},
                            {Op::SEM_SIGNAL, Resource::IOSemaphore, 0}, {Op::EXIT, 0, 0}};
    int started = 0;
    for (int i = 0; i < 5; i++) started += run("io-worker", 16, worker) > 0;
    if (started == 5) Theme::setStatus(statusLabel, "Three workers got a unit, two wait until one is given back");
}

void KernelLabApp::startBigProcess() {
    const int p = run("big-process", 256, Programs::interactive());
    if (p > 0) Theme::setStatus(statusLabel, QString("PID %1 got four partitions in a row, see the memory map").arg(p));
}

void KernelLabApp::stopAll() {
    const std::set<int> running = children;   // killApp() changes the set
    for (int p : running) kernel->killApp(p);
    children.clear();
    if (statusLabel) Theme::setStatus(statusLabel, "All experiments ended");
}

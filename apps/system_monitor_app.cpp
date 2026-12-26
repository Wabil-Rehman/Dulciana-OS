#include "system_monitor_app.h"
#include "../gui/charts.h"
#include "../gui/theme.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QStringList>
#include <QVBoxLayout>

SystemMonitorApp::SystemMonitorApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 10);
    tabs = new QTabWidget(this);
    layout->addWidget(tabs);
}

void SystemMonitorApp::onAttached() {
    tabs->addTab(overviewTab(), "Overview");
    tabs->addTab(new GanttChart(kernel, tabs), "Gantt chart");
    tabs->addTab(memoryTab(), "Memory map");
    tabs->addTab(locksTab(), "Locks");
    tabs->addTab(logTab(), "System log");
    refresh();
}

static QLabel* panel(QWidget* parent) {
    auto* label = new QLabel(parent);
    label->setProperty("kind", "panel");
    label->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    label->setTextFormat(Qt::RichText);
    return label;
}

QWidget* SystemMonitorApp::overviewTab() {
    auto* page = new QWidget(tabs);
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(10, 10, 10, 10);
    grid->setSpacing(8);
    for (int i = 0; i < 4; i++) {
        tiles[i] = panel(page);
        tiles[i]->setAlignment(Qt::AlignCenter);
        grid->addWidget(tiles[i], 0, i);
        grid->setColumnStretch(i, 1);
    }
    grid->addWidget(new CpuGraph(kernel, page), 1, 0, 1, 4);
    grid->setRowStretch(1, 1);
    coreLabel = panel(page);
    timeLabel = panel(page);
    queueLabel = panel(page);
    queueLabel->setWordWrap(true);
    grid->addWidget(coreLabel, 2, 0, 1, 2);
    grid->addWidget(timeLabel, 2, 2, 1, 2);
    grid->addWidget(queueLabel, 3, 0, 1, 4);
    return page;
}

QWidget* SystemMonitorApp::memoryTab() {
    auto* page = new QWidget(tabs);
    auto* box = new QVBoxLayout(page);
    box->addWidget(new MemoryMap(kernel, page), 1);
    memoryLabel = Theme::caption("", page);
    memoryLabel->setWordWrap(true);
    box->addWidget(memoryLabel);
    return page;
}

QWidget* SystemMonitorApp::locksTab() {
    auto* page = new QWidget(tabs);
    auto* box = new QVBoxLayout(page);
    box->addWidget(new ResourceGraph(kernel, page), 1);
    deviceLabel = Theme::caption("", page);
    box->addWidget(deviceLabel);
    return page;
}

QWidget* SystemMonitorApp::logTab() {
    auto* page = new QWidget(tabs);
    auto* box = new QVBoxLayout(page);
    logView = new QPlainTextEdit(page);
    logView->setReadOnly(true);
    logView->setMaximumBlockCount(1500);
    logView->setLineWrapMode(QPlainTextEdit::NoWrap);
    logView->setStyleSheet("QPlainTextEdit { font-size: 12px; }");
    detail = new QCheckBox("Show every scheduling step and system call", page);
    box->addWidget(logView, 1);
    box->addWidget(detail);

    // Everything since boot, then live. The connection ends with this window.
    for (const LogEntry& entry : kernel->logger()->getAllLogs()) addLogLine(entry);
    connect(kernel->logger(), &SystemLogger::newLogEntry, this, &SystemMonitorApp::addLogLine);
    return page;
}

void SystemMonitorApp::addLogLine(const LogEntry& entry) {
    if (entry.level == "DEBUG" && !detail->isChecked()) return;
    const char* color = entry.level == "ERROR" ? "#ff8a7a" : entry.level == "WARN" ? "#fbbf24"
                      : entry.level == "DEBUG" ? "#8d7b58" : "#d8c49a";
    logView->appendHtml(QString("<span style='color:%1; white-space:pre'>%2  %3  %4</span>")
        .arg(color, entry.timestamp.toString("hh:mm:ss.zzz"), entry.source.leftJustified(10).replace(' ', "&nbsp;"),
             entry.message.toHtmlEscaped()));
}

void SystemMonitorApp::refresh() {
    const SchedulerStats stats = kernel->getStats();
    const MemoryManager* memory = kernel->memoryManager();
    ProcessManager* processes = kernel->processManager();
    Scheduler* scheduler = kernel->scheduler();

    auto tile = [this](int i, const QString& value, const QString& name) {
        tiles[i]->setText(QString("<span style='font-size:22px; color:#fbbf24'><b>%1</b></span><br>"
                                  "<span style='color:#b8a080; font-size:12px'>%2</span>").arg(value, name));
    };
    tile(0, QString("%1%").arg(qRound(stats.cpuUse * 100)), "CPU usage");
    tile(1, QString("%1 KB").arg(memory->getUsedMemory()), QString("of %1 KB memory").arg(memory->getTotalMemory()));
    tile(2, QString::number(processes->getProcessCount()), "processes");
    tile(3, QString::number(scheduler->getContextSwitchCount()), "context switches");

    auto describe = [this](int pid) {
        return pid == -1 ? QString("idle") : QString("PID %1 %2").arg(pid).arg(kernel->nameOf(pid).toHtmlEscaped());
    };
    QStringList lines;
    const auto& cores = kernel->resourceAllocator()->getCores();
    for (size_t i = 0; i < cores.size(); i++) lines << QString("<b>Core %1</b>  %2").arg(i).arg(describe(cores[i].pid));
    lines << QString("<b>Quantum</b> %1 ms").arg(scheduler->getQuantum() * Kernel::TICK_MS);
    coreLabel->setText(lines.join("<br>"));

    auto time = [](double ms) { return ms < 1000 ? QString("%1 ms").arg(qRound(ms)) : QString("%1 s").arg(ms / 1000, 0, 'f', 1); };
    timeLabel->setText(QString("<b>Average waiting</b> %1<br><b>Average response</b> %2<br><b>Average turnaround</b> %3")
        .arg(time(stats.avgWaiting), time(stats.avgResponse),
             stats.finished ? QString("%1 (%2 ended)").arg(time(stats.avgTurnaround)).arg(stats.finished) : "none ended yet"));

    auto queue = [](const std::vector<PCB*>& list) {
        QStringList pids;
        for (PCB* pcb : list) pids << QString::number(pcb->getPid());
        return pids.isEmpty() ? QString("empty") : "PID " + pids.join(", ");
    };
    std::vector<PCB*> waiting = processes->getProcessesByState(ProcessState::WAITING);
    queueLabel->setText(QString("<b>Q1 High</b> %1<br><b>Q2 Normal</b> %2<br><b>Q3 Background</b> %3<br><b>Waiting</b> %4")
        .arg(queue(scheduler->getQ1Processes()), queue(scheduler->getQ2Processes()),
             queue(scheduler->getQ3Processes()), queue(waiting)));

    memoryLabel->setText(QString("%1 KB in use for %2 KB of requests: %3 KB are wasted inside partitions (internal "
                                 "fragmentation).  Largest free block: %4 KB.")
        .arg(memory->getUsedMemory()).arg(memory->getUsedMemory() - memory->getWastedMemory())
        .arg(memory->getWastedMemory()).arg(memory->getLargestFreeBlock()));

    QStringList devices;
    for (const IODevice& d : kernel->resourceAllocator()->getDevices()) {
        QString text = QString("%1: %2").arg(QString::fromStdString(d.name), d.busy ? QString("PID %1").arg(d.currentPid) : "idle");
        if (!d.waitQueue.empty()) text += QString(" (+%1 waiting)").arg(d.waitQueue.size());
        devices << text;
    }
    deviceLabel->setText("Devices    " + devices.join("    |    "));
}

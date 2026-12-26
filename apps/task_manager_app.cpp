#include "task_manager_app.h"
#include "../gui/theme.h"
#include <QHBoxLayout>
#include <QHeaderView>
#include <QVBoxLayout>

TaskManagerApp::TaskManagerApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 12);
    layout->setSpacing(8);
    layout->addWidget(Theme::title("⚙️ Task Manager", this));

    table = new QTableWidget(0, COLUMNS, this);
    table->setHorizontalHeaderLabels({"PID", "Name", "State", "Waits for", "Queue", "Prio", "Memory", "CPU", "Linux PID"});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setFocusPolicy(Qt::StrongFocus);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(28);
    auto* header = table->horizontalHeader();
    header->setHighlightSections(false);
    header->setSectionResizeMode(QHeaderView::Fixed);
    const int widths[COLUMNS] = {42, 0, 92, 108, 74, 44, 66, 58, 72};
    for (int c = 0; c < COLUMNS; c++) {
        if (widths[c] > 0) table->setColumnWidth(c, widths[c]);
        else header->setSectionResizeMode(c, QHeaderView::Stretch);
    }
    table->horizontalHeaderItem(CPU_TIME)->setToolTip("Time on a CPU core, in seconds");
    table->horizontalHeaderItem(LINUX_PID)->setToolTip("The real process on Ubuntu, try: ps -p <PID>");
    layout->addWidget(table, 1);

    auto* bottom = new QHBoxLayout;
    summary = Theme::caption("", this);
    killBtn = Theme::dangerButton("Kill Process", this);
    killBtn->setEnabled(false);
    bottom->addWidget(summary, 1);
    bottom->addWidget(killBtn);
    layout->addLayout(bottom);

    connect(table, &QTableWidget::itemSelectionChanged, this, &TaskManagerApp::updateButton);
    connect(killBtn, &QPushButton::clicked, this, &TaskManagerApp::killSelected);
}

int TaskManagerApp::selectedPid() const {
    const auto rows = table->selectionModel()->selectedRows(PID);
    return rows.isEmpty() ? -1 : rows.first().data().toInt();
}

void TaskManagerApp::updateButton() {
    PCB* pcb = kernel->processManager()->getProcess(selectedPid());
    killBtn->setEnabled(pcb && pcb->getState() != ProcessState::TERMINATED);
}

void TaskManagerApp::killSelected() {
    const int target = selectedPid();
    if (target < 0) return;
    const QString name = kernel->nameOf(target);
    Kernel* k = kernel;                 // this window may be gone after the question
    if (confirm("Kill process", QString("Kill %1 (PID %2)? Unsaved work in it is lost.").arg(name).arg(target), "Kill"))
        k->killApp(target);
}

// Changes the cells in place, so the selection and the scroll position stay
void TaskManagerApp::refresh() {
    const auto processes = kernel->processManager()->getAllProcesses();

    // Rows are sorted by PID, like the process table
    int row = 0;
    for (PCB* pcb : processes) {
        while (row < table->rowCount() && table->item(row, PID)->text().toInt() < pcb->getPid()) table->removeRow(row);
        if (row >= table->rowCount() || table->item(row, PID)->text().toInt() != pcb->getPid()) {
            table->insertRow(row);
            for (int c = 0; c < COLUMNS; c++) {
                auto* item = new QTableWidgetItem;
                item->setTextAlignment(c == NAME || c == WAITS_FOR ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
                table->setItem(row, c, item);
            }
            table->item(row, PID)->setText(QString::number(pcb->getPid()));
        }
        auto set = [&](int column, const QString& text) { table->item(row, column)->setText(text); };
        const bool dead = pcb->getState() == ProcessState::TERMINATED;
        const int linuxPid = kernel->getLinuxPid(pcb->getPid());
        set(NAME, (pcb->getParentPid() > 0 ? "↳ " : "") + QString::fromStdString(pcb->getName()));   // ↳ = child
        set(STATE, QString::fromStdString(pcb->getStateString()));
        set(WAITS_FOR, QString::fromStdString(pcb->getWaitReason()));
        set(QUEUE, dead ? "" : QString::fromStdString(pcb->getQueueString()).section('-', 0, 0));
        set(PRIORITY, QString::number(pcb->getPriority()));
        set(MEMORY, dead ? "freed" : QString("%1 KB").arg(pcb->getMemoryRequired()));
        set(CPU_TIME, QString("%1 s").arg(pcb->getTotalCpuTime() * Kernel::TICK_MS / 1000.0, 0, 'f', 1));
        set(LINUX_PID, linuxPid > 0 ? QString::number(linuxPid) : "–");
        table->item(row, STATE)->setForeground(Theme::stateColor(pcb->getState()));
        row++;
    }
    while (table->rowCount() > row) table->removeRow(row);
    updateButton();
    summary->setText(QString("%1 processes, %2 created since boot")
        .arg(kernel->processManager()->getProcessCount()).arg(kernel->processManager()->getCreatedCount()));
}

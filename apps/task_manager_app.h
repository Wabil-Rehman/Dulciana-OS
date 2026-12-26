#ifndef TASK_MANAGER_APP_H
#define TASK_MANAGER_APP_H
#include "os_app.h"
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>

class TaskManagerApp : public OsApp {
    Q_OBJECT
public:
    explicit TaskManagerApp(QWidget* parent = nullptr);
    Program program() const override { return Programs::periodic(5); }   // refreshes twice per second
    QSize preferredSize() const override { return QSize(716, 420); }
    QTableWidget* getTable() const { return table; }

protected:
    void onAttached() override { refresh(); }
    void onCpuTick() override { refresh(); }

private:
    enum Column { PID, NAME, STATE, WAITS_FOR, QUEUE, PRIORITY, MEMORY, CPU_TIME, LINUX_PID, COLUMNS };
    void refresh();
    int selectedPid() const;    // -1 if nothing is selected
    void killSelected();
    void updateButton();        // only a live process can be killed

    QTableWidget* table;
    QPushButton* killBtn;
    QLabel* summary;
};
#endif

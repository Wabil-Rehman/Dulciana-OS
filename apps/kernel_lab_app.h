#ifndef KERNEL_LAB_APP_H
#define KERNEL_LAB_APP_H
#include "os_app.h"
#include <QLabel>
#include <set>

// Experiments with the kernel: puts load on the CPU, creates a real deadlock,
// fills the semaphore and the memory. Its processes have no window of their
// own, look for them in Task Manager and System Monitor.
class KernelLabApp : public OsApp {
    Q_OBJECT
public:
    explicit KernelLabApp(QWidget* parent = nullptr);
    ~KernelLabApp() override;
    QSize preferredSize() const override { return QSize(690, 440); }

    void startLoop();         // a process that never gives the CPU back
    void startDeadlock();     // two processes that take two locks in opposite order
    void startWorkers();      // five processes for a semaphore with three units
    void startBigProcess();   // needs four partitions in a row
    void stopAll();

protected:
    void onAttached() override;

private:
    int run(const std::string& name, int memory, const Program& program);
    void showQuantum(int ticks);

    std::set<int> children;   // started here and still alive
    QLabel* quantumLabel;
    QLabel* statusLabel;
    QWidget* graphPlace;
};
#endif

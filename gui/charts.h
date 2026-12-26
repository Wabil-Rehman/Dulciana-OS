// ============================================================================
// Dulciana OS - Charts
// Live pictures of the kernel: Gantt chart, memory map, CPU usage and the
// resource allocation graph. They only read from the kernel.
// ============================================================================
#ifndef CHARTS_H
#define CHARTS_H

#include "../kernel/kernel.h"
#include <QWidget>
#include <map>
#include <vector>

// Redraws itself on every kernel tick while it is visible
class KernelChart : public QWidget {
public:
    KernelChart(Kernel* kernel, QWidget* parent);

protected:
    virtual void onTick() {}
    virtual QString tipAt(const QPoint&) const { return QString(); }
    bool event(QEvent* event) override;
    Kernel* kernel;
};

// Top: which process each core worked on. Below: one row per process with a
// solid bar while it ran, a hollow one while it was ready, a line while it waited.
class GanttChart : public KernelChart {
public:
    static constexpr int SHOWN_TICKS = 100;   // 10 seconds

    GanttChart(Kernel* kernel, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;
    void onTick() override;
    QString tipAt(const QPoint& pos) const override;

private:
    struct Layout { QRectF plot; double tickWidth; int coreHeight; double rowTop; double rowHeight; };
    Layout computeLayout() const;
    QColor colorOf(int pid) const;

    std::map<int, int> colors;       // PID -> colour, kept as long as it uses the CPU
    std::vector<int> rows;           // PIDs, one row each
};

// One box per partition: the used part is filled, the wasted part is hatched
class MemoryMap : public KernelChart {
public:
    MemoryMap(Kernel* kernel, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;
    QString tipAt(const QPoint& pos) const override;

private:
    QRectF cell(int index) const;
};

// CPU usage of the last 30 seconds
class CpuGraph : public KernelChart {
public:
    CpuGraph(Kernel* kernel, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;
    QString tipAt(const QPoint& pos) const override;

private:
    std::vector<double> usage() const;   // one value per half second, 0..1
};

// Resource allocation graph: boxes are locks and semaphores, circles are
// processes. A circle of arrows is a deadlock and turns red.
class ResourceGraph : public KernelChart {
public:
    ResourceGraph(Kernel* kernel, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;
};

#endif // CHARTS_H

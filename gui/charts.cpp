#include "charts.h"
#include "theme.h"
#include <QHelpEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <algorithm>
#include <cmath>
#include <set>

// Eight colours that stay apart for colour-blind people too, in this fixed
// order, on the dark background. A ninth process at the same time is grey.
static const QColor PROCESS_COLORS[] = {
    QColor("#338ced"), QColor("#e76624"), QColor("#00a888"), QColor("#d28e05"),
    QColor("#e24d8b"), QColor("#0aac23"), QColor("#9887ef"), QColor("#eb6263")};
static const QColor OTHER_COLOR(140, 130, 112);
static const QColor GRID(58, 48, 26);

static void drawSurface(QPainter& p, const QRect& rect) {
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(61, 50, 16), 1));
    p.setBrush(Theme::FIELD);
    p.drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
}

// ---- Base class ------------------------------------------------------------

KernelChart::KernelChart(Kernel* kernel, QWidget* parent) : QWidget(parent), kernel(kernel) {
    connect(kernel, &Kernel::tickCompleted, this, [this] {
        onTick();
        if (isVisible()) update();
    });
}

bool KernelChart::event(QEvent* event) {
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        const QString tip = tipAt(help->pos());
        if (tip.isEmpty()) QToolTip::hideText();
        else QToolTip::showText(help->globalPos(), tip, this);
        return true;
    }
    return QWidget::event(event);
}

// ---- Gantt chart -----------------------------------------------------------

GanttChart::GanttChart(Kernel* kernel, QWidget* parent) : KernelChart(kernel, parent) {
    setMinimumSize(420, 220);
}

static size_t firstShown(const std::deque<TickRecord>& history) {
    return history.size() > (size_t)GanttChart::SHOWN_TICKS ? history.size() - GanttChart::SHOWN_TICKS : 0;
}

void GanttChart::onTick() {
    const auto& history = kernel->getHistory();
    std::set<int> seen;
    std::map<int, int> ran;   // PID -> ticks on a core
    for (size_t i = firstShown(history); i < history.size(); i++) {
        for (const auto& [pid, state] : history[i].states) seen.insert(pid);
        for (int pid : history[i].cores) if (pid != -1) ran[pid]++;
    }
    rows.assign(seen.begin(), seen.end());

    // There are eight colours. They go to the processes that really use the CPU,
    // and a process keeps its colour as long as it does. All others are grey.
    const int enough = 3;
    for (auto it = colors.begin(); it != colors.end();)
        it = ran[it->first] >= enough ? std::next(it) : colors.erase(it);
    for (const auto& [pid, ticks] : ran) {
        if (ticks < enough || colors.count(pid)) continue;
        std::set<int> taken;
        for (const auto& [other, color] : colors) taken.insert(color);
        for (int color = 0; color < 8; color++) {
            if (!taken.count(color)) { colors[pid] = color; break; }
        }
    }
}

QColor GanttChart::colorOf(int pid) const {
    auto it = colors.find(pid);
    return it != colors.end() ? PROCESS_COLORS[it->second] : OTHER_COLOR;
}

GanttChart::Layout GanttChart::computeLayout() const {
    Layout l;
    const int left = 158, right = 12, top = 34, bottom = 24;
    l.plot = QRectF(left, top, qMax(50, width() - left - right), qMax(50, height() - top - bottom));
    l.tickWidth = l.plot.width() / SHOWN_TICKS;
    l.coreHeight = qBound(22, (int)(l.plot.height() * 0.08), 40);
    l.rowTop = l.plot.top() + kernel->resourceAllocator()->getTotalCores() * l.coreHeight + 10;
    l.rowHeight = rows.empty() ? 20 : qBound(9.0, (l.plot.bottom() - l.rowTop) / rows.size(), l.coreHeight * 1.0);
    return l;
}

void GanttChart::paintEvent(QPaintEvent*) {
    QPainter p(this);
    drawSurface(p, rect());
    const auto& history = kernel->getHistory();
    const Layout l = computeLayout();
    const size_t first = firstShown(history);
    const int shown = (int)(history.size() - first);
    // The newest tick is always at the right edge
    auto xOf = [&](int index) { return l.plot.right() - (shown - index) * l.tickWidth; };
    const int nameSize = l.rowHeight >= 15 ? 12 : 10;

    // Legend
    p.setFont(Theme::font(12));
    double x = 12;
    auto legend = [&](const QString& text, auto drawMark) {
        drawMark(QRectF(x, 11, 20, 12));
        p.setPen(Theme::MUTED);
        p.drawText(QPointF(x + 26, 21), text);
        x += 26 + p.fontMetrics().horizontalAdvance(text) + 18;
    };
    legend("running", [&](const QRectF& r) { p.fillRect(r, Theme::MUTED); });
    legend("ready, waits for a core", [&](const QRectF& r) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Theme::MUTED, 1.2));
        p.drawRect(r.adjusted(0, 3, 0, -3));
    });
    legend("waiting for input, a timer, a lock or a device", [&](const QRectF& r) {
        p.setPen(QPen(QColor(120, 104, 74), 1.5));
        p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y()));
    });

    // Time axis
    p.setFont(Theme::font(11));
    for (int seconds = 0; seconds <= 10; seconds += 5) {
        const double gx = l.plot.right() - seconds * 1000.0 / Kernel::TICK_MS * l.tickWidth;
        p.setPen(QPen(GRID, 1));
        p.drawLine(QPointF(gx, l.plot.top()), QPointF(gx, l.plot.bottom()));
        p.setPen(Theme::MUTED);
        const QString text = seconds == 0 ? "now" : QString("%1 s ago").arg(seconds);
        const double w = p.fontMetrics().horizontalAdvance(text);
        p.drawText(QPointF(qBound(l.plot.left(), gx - w / 2, l.plot.right() - w), height() - 8), text);
    }

    // Cores: one block per turn, labelled with the PID where it fits
    for (int core = 0; core < kernel->resourceAllocator()->getTotalCores(); core++) {
        const double y = l.plot.top() + core * l.coreHeight;
        p.setFont(Theme::font(12, true));
        p.setPen(Theme::TEXT);
        p.drawText(QRectF(12, y, 140, l.coreHeight), Qt::AlignVCenter, QString("Core %1").arg(core));
        for (int i = 0; i < shown;) {
            const int pid = history[first + i].cores[core];
            int end = i + 1;
            while (end < shown && history[first + end].cores[core] == pid) end++;
            if (pid != -1) {
                const QRectF block(xOf(i), y + 3, qMax(1.0, (end - i) * l.tickWidth - 1.5), l.coreHeight - 6);
                p.fillRect(block, colorOf(pid));
                p.setFont(Theme::font(11, true));
                const QString label = QString::number(pid);
                if (p.fontMetrics().horizontalAdvance(label) + 6 < block.width()) {
                    p.setPen(Qt::white);
                    p.drawText(block, Qt::AlignCenter, label);
                }
            }
            i = end;
        }
    }
    p.setPen(QPen(GRID, 1));
    p.drawLine(QPointF(12, l.rowTop - 5), QPointF(l.plot.right(), l.rowTop - 5));

    // One row per process
    for (size_t row = 0; row < rows.size(); row++) {
        const int pid = rows[row];
        const double y = l.rowTop + row * l.rowHeight, middle = y + l.rowHeight / 2;
        const QColor color = colorOf(pid);
        p.fillRect(QRectF(12, middle - 4, 8, 8), color);
        p.setFont(Theme::font(nameSize));
        p.setPen(Theme::TEXT);
        p.drawText(QRectF(26, y, 126, l.rowHeight), Qt::AlignVCenter,
                   p.fontMetrics().elidedText(QString("%1  %2").arg(pid).arg(kernel->nameOf(pid)), Qt::ElideRight, 126));

        auto stateAt = [&](int i) {
            const auto& states = history[first + i].states;
            auto it = states.find(pid);
            return it == states.end() ? ProcessState::TERMINATED : it->second;
        };
        for (int i = 0; i < shown;) {
            const ProcessState state = stateAt(i);
            int end = i + 1;
            while (end < shown && stateAt(end) == state) end++;
            const double x1 = xOf(i), x2 = xOf(end), h = l.rowHeight;
            if (state == ProcessState::RUNNING) {
                p.fillRect(QRectF(x1, y + h * 0.14, qMax(1.0, x2 - x1 - 0.5), h * 0.72), color);
            } else if (state == ProcessState::READY) {
                p.setBrush(QColor(color.red(), color.green(), color.blue(), 45));
                p.setPen(QPen(color, 1));
                p.drawRect(QRectF(x1 + 0.5, y + h * 0.3, qMax(1.0, x2 - x1 - 1.5), h * 0.4));
            } else if (state == ProcessState::WAITING) {
                p.setPen(QPen(QColor(120, 104, 74), 1.5));
                p.drawLine(QPointF(x1, middle), QPointF(x2 - 0.5, middle));
            }
            i = end;
        }
    }
    if (rows.empty()) {
        p.setPen(Theme::MUTED);
        p.drawText(l.plot, Qt::AlignCenter, "No processes yet");
    }
}

QString GanttChart::tipAt(const QPoint& pos) const {
    const auto& history = kernel->getHistory();
    const Layout l = computeLayout();
    const int back = (int)((l.plot.right() - pos.x()) / l.tickWidth);
    if (!l.plot.contains(pos) || back < 0 || back >= (int)history.size()) return QString();
    const TickRecord& record = history[history.size() - 1 - back];
    const QString when = QString("%1 s ago").arg(back * Kernel::TICK_MS / 1000.0, 0, 'f', 1);
    const int core = (int)((pos.y() - l.plot.top()) / l.coreHeight);
    if (core < (int)record.cores.size()) {
        const int pid = record.cores[core];
        return QString("Core %1, %2: %3").arg(core).arg(when,
            pid == -1 ? "idle" : QString("%1 (PID %2)").arg(kernel->nameOf(pid)).arg(pid));
    }
    const int row = (int)((pos.y() - l.rowTop) / l.rowHeight);
    if (pos.y() < l.rowTop || row >= (int)rows.size()) return QString();
    auto it = record.states.find(rows[row]);
    if (it == record.states.end()) return QString();
    static const std::map<ProcessState, QString> names = {{ProcessState::NEW, "NEW"}, {ProcessState::READY, "READY"},
        {ProcessState::RUNNING, "RUNNING"}, {ProcessState::WAITING, "WAITING"}, {ProcessState::TERMINATED, "TERMINATED"}};
    return QString("%1 (PID %2), %3: %4").arg(kernel->nameOf(it->first)).arg(it->first).arg(when, names.at(it->second));
}

// ---- Memory map ------------------------------------------------------------

MemoryMap::MemoryMap(Kernel* kernel, QWidget* parent) : KernelChart(kernel, parent) {
    setMinimumSize(420, 200);
}

QRectF MemoryMap::cell(int index) const {
    const int columns = 4, rows = (kernel->memoryManager()->getPartitionCount() + columns - 1) / columns;
    const double w = (width() - 16.0) / columns, h = (height() - 16.0) / rows;
    return QRectF(8 + index % columns * w + 2, 8 + index / columns * h + 2, w - 4, h - 4);
}

void MemoryMap::paintEvent(QPaintEvent*) {
    QPainter p(this);
    drawSurface(p, rect());
    const auto partitions = kernel->memoryManager()->getPartitions();
    for (int i = 0; i < (int)partitions.size(); i++) {
        const MemoryPartition& part = partitions[i];
        const QRectF box = cell(i);
        QPainterPath shape;
        shape.addRoundedRect(box, 5, 5);
        p.fillPath(shape, QColor(30, 25, 15));
        if (part.allocated) {
            p.save();
            p.setClipPath(shape);
            QRectF used = box;
            used.setWidth(box.width() * part.used / part.size);
            p.fillRect(box, QBrush(QColor(150, 118, 44), Qt::BDiagPattern));
            p.fillRect(used, QColor(150, 88, 10));
            p.restore();
        }
        const QRectF text = box.adjusted(9, 5, -6, -5);
        p.setFont(Theme::font(11));
        p.setPen(part.allocated ? QColor(235, 215, 170) : QColor(120, 106, 80));
        p.drawText(text, Qt::AlignLeft | Qt::AlignTop, QString("%1 KB").arg(part.base));
        if (!part.allocated) {
            p.drawText(text, Qt::AlignCenter, "free");
            continue;
        }
        p.drawText(text, Qt::AlignLeft | Qt::AlignBottom, QString("%1 of %2 KB used").arg(part.used).arg(part.size));
        p.setFont(Theme::font(13, true));
        p.setPen(Qt::white);
        const QString name = QString("%1  %2").arg(part.ownerPid).arg(kernel->nameOf(part.ownerPid));
        p.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(name, Qt::ElideRight, (int)text.width()));
    }
}

QString MemoryMap::tipAt(const QPoint& pos) const {
    const auto partitions = kernel->memoryManager()->getPartitions();
    for (int i = 0; i < (int)partitions.size(); i++) {
        const MemoryPartition& part = partitions[i];
        if (!cell(i).contains(pos)) continue;
        if (!part.allocated) return QString("Partition %1, %2 to %3 KB: free").arg(i).arg(part.base).arg(part.limit);
        return QString("Partition %1, %2 to %3 KB\n%4 (PID %5)\n%6 KB used, %7 KB wasted")
            .arg(i).arg(part.base).arg(part.limit).arg(kernel->nameOf(part.ownerPid)).arg(part.ownerPid)
            .arg(part.used).arg(part.size - part.used);
    }
    return QString();
}

// ---- CPU usage -------------------------------------------------------------

CpuGraph::CpuGraph(Kernel* kernel, QWidget* parent) : KernelChart(kernel, parent) {
    setMinimumSize(300, 110);
}

std::vector<double> CpuGraph::usage() const {
    // Average over one second, so single ticks do not look like a storm
    const auto& history = kernel->getHistory();
    std::vector<double> values;
    for (int end = (int)history.size(); end >= 10 && values.size() < 59; end -= 5) {
        int busy = 0, all = 0;
        for (int i = end - 10; i < end; i++) {
            for (int pid : history[i].cores) { all++; busy += pid != -1; }
        }
        values.push_back((double)busy / all);
    }
    std::reverse(values.begin(), values.end());
    return values;
}

static QRectF cpuPlot(const QWidget* w) { return QRectF(44, 12, w->width() - 58, w->height() - 36); }

void CpuGraph::paintEvent(QPaintEvent*) {
    QPainter p(this);
    drawSurface(p, rect());
    const QRectF plot = cpuPlot(this);
    p.setFont(Theme::font(11));
    for (int percent : {0, 50, 100}) {
        const double y = plot.bottom() - plot.height() * percent / 100;
        p.setPen(QPen(GRID, 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(Theme::MUTED);
        p.drawText(QRectF(4, y - 8, 34, 16), Qt::AlignRight | Qt::AlignVCenter, QString("%1%").arg(percent));
    }
    p.drawText(QPointF(plot.left(), height() - 8), "30 s ago");
    p.drawText(QRectF(plot.right() - 60, height() - 22, 60, 16), Qt::AlignRight, "now");

    const std::vector<double> values = usage();
    if (values.size() < 2) return;
    QPolygonF line;
    for (size_t i = 0; i < values.size(); i++)
        line << QPointF(plot.right() - (values.size() - 1 - i) * plot.width() / 58, plot.bottom() - plot.height() * values[i]);
    QPolygonF area = line;
    area << QPointF(line.last().x(), plot.bottom()) << QPointF(line.first().x(), plot.bottom());
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(245, 158, 11, 28));
    p.drawPolygon(area);
    p.setPen(QPen(Theme::GOLD, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(line);
    p.setPen(QPen(Theme::FIELD, 2));
    p.setBrush(Theme::GOLD_LIGHT);
    p.drawEllipse(line.last(), 5, 5);
}

QString CpuGraph::tipAt(const QPoint& pos) const {
    const QRectF plot = cpuPlot(this);
    const std::vector<double> values = usage();
    const int back = qRound((plot.right() - pos.x()) / (plot.width() / 58));
    if (!plot.contains(pos) || back >= (int)values.size()) return QString();
    return QString("%1 s ago: CPU %2%").arg(back / 2.0, 0, 'f', 1).arg(qRound(values[values.size() - 1 - back] * 100));
}

// ---- Resource allocation graph ---------------------------------------------

ResourceGraph::ResourceGraph(Kernel* kernel, QWidget* parent) : KernelChart(kernel, parent) {
    setMinimumSize(300, 240);
}

static void drawArrow(QPainter& p, QPointF from, QPointF to, double fromGap, double toGap, const QPen& pen) {
    const QPointF d = to - from;
    const double length = std::hypot(d.x(), d.y());
    if (length < 1) return;
    const QPointF u = d / length;
    from += u * fromGap;
    to -= u * toGap;
    p.setPen(pen);
    p.drawLine(from, to - u * 6);
    const QPointF side(-u.y(), u.x());
    p.setPen(Qt::NoPen);
    p.setBrush(pen.color());
    p.drawPolygon(QPolygonF({to, to - u * 11 + side * 5, to - u * 11 - side * 5}));
}

void ResourceGraph::paintEvent(QPaintEvent*) {
    QPainter p(this);
    drawSurface(p, rect());
    const SyncManager* sync = kernel->syncManager();

    // Collect the arrows: resource -> holder, waiter -> resource
    struct Node { QString name, detail; QPointF at; };
    std::vector<Node> resources;
    struct Edge { int pid; int resource; bool holds; };
    std::vector<Edge> edges;
    std::map<int, std::pair<bool, bool>> processes;   // PID -> holds something, waits for something
    auto add = [&](int pid, int resource, bool holds) {
        edges.push_back({pid, resource, holds});
        (holds ? processes[pid].first : processes[pid].second) = true;
    };
    for (const MutexLock& m : sync->getAllMutexes()) {
        const int index = (int)resources.size();
        resources.push_back({QString::fromStdString(m.name), m.locked ? "locked" : "free", {}});
        if (m.locked) add(m.ownerPid, index, true);
        for (int pid : m.waitQueue) add(pid, index, false);
    }
    for (const Semaphore& s : sync->getAllSemaphores()) {
        const int index = (int)resources.size();
        resources.push_back({QString::fromStdString(s.name), QString("%1 of %2 free").arg(s.value).arg(s.maxValue), {}});
        for (const auto& holder : s.holders) add(holder.first, index, true);
        for (int pid : s.waitQueue) add(pid, index, false);
    }

    // Is there a circle right now? (The kernel itself only looks every few seconds.)
    DeadlockDetector detector;
    detector.buildRAG(sync->getResourceHolders(), sync->getResourceWaiters());
    std::set<int> stuck;
    if (detector.detectCycle())
        for (int pid : detector.getDeadlockedProcesses()) stuck.insert(pid);

    // Places: resources in the middle, holders on the left, waiters on the right,
    // processes that do both on alternating sides
    const QRectF area = QRectF(rect()).adjusted(14, 40, -14, -34);
    for (size_t i = 0; i < resources.size(); i++)
        resources[i].at = QPointF(area.center().x(), area.top() + area.height() * (i + 0.5) / resources.size());
    std::vector<int> left, right;
    for (const auto& [pid, role] : processes) {
        const bool toLeft = role.first && role.second ? left.size() <= right.size() : role.first;
        (toLeft ? left : right).push_back(pid);
    }
    std::map<int, QPointF> places;
    for (auto* side : {&left, &right}) {
        for (size_t i = 0; i < side->size(); i++)
            places[(*side)[i]] = QPointF(side == &left ? area.left() + 34 : area.right() - 34,
                                         area.top() + area.height() * (i + 0.5) / side->size());
    }

    const QColor holdColor = Theme::GOLD, waitColor(96, 175, 255), bad = QColor(255, 95, 80);
    const double boxW = 132, boxH = 42, radius = 23;
    for (const Edge& e : edges) {
        const bool red = stuck.count(e.pid) && e.resource < (int)sync->getAllMutexes().size();
        const QPen pen(red ? bad : e.holds ? holdColor : waitColor, red ? 3 : 2);
        const QPointF process = places[e.pid];
        QPointF box = resources[e.resource].at;
        box.rx() += process.x() < box.x() ? -boxW / 2 : boxW / 2;   // the side that faces the process
        if (e.holds) drawArrow(p, box, process, 2, radius + 3, pen);
        else drawArrow(p, process, box, radius + 2, 3, pen);
    }
    for (const Node& r : resources) {
        const QRectF box(r.at.x() - boxW / 2, r.at.y() - boxH / 2, boxW, boxH);
        p.setPen(QPen(QColor(138, 109, 32), 1.5));
        p.setBrush(QColor(42, 34, 16));
        p.drawRoundedRect(box, 5, 5);
        p.setFont(Theme::font(13, true));
        p.setPen(Theme::TEXT);
        p.drawText(box.adjusted(0, 4, 0, -18), Qt::AlignCenter, r.name);
        p.setFont(Theme::font(11));
        p.setPen(Theme::MUTED);
        p.drawText(box.adjusted(0, 20, 0, -2), Qt::AlignCenter, r.detail);
    }
    for (const auto& [pid, at] : places) {
        p.setPen(QPen(stuck.count(pid) ? bad : QColor(190, 160, 90), stuck.count(pid) ? 3 : 1.5));
        p.setBrush(QColor(30, 25, 15));
        p.drawEllipse(at, radius, radius);
        p.setFont(Theme::font(13, true));
        p.setPen(Theme::TEXT);
        p.drawText(QRectF(at.x() - 24, at.y() - 12, 48, 24), Qt::AlignCenter, QString("P%1").arg(pid));
        p.setFont(Theme::font(11));
        const QString name = p.fontMetrics().elidedText(kernel->nameOf(pid), Qt::ElideRight, 92);
        const double w = p.fontMetrics().horizontalAdvance(name) + 6;
        const QRectF label(at.x() - w / 2, at.y() + radius + 2, w, 15);
        p.fillRect(label, Theme::FIELD);   // keeps the name readable on top of an arrow
        p.setPen(Theme::MUTED);
        p.drawText(label, Qt::AlignCenter, name);
    }

    // Headline and legend
    p.setFont(Theme::font(13, true));
    p.setPen(stuck.empty() ? Theme::TEXT : bad);
    p.drawText(QRectF(14, 8, width() - 28, 24), Qt::AlignVCenter,
        !stuck.empty() ? QString("DEADLOCK: %1 processes wait for each other").arg(stuck.size())
        : edges.empty() ? QString("All locks are free") : QString("Locks in use"));
    p.setFont(Theme::font(11));
    double x = 14;
    const double y = height() - 14;
    const std::pair<QColor, QString> keys[] = {{holdColor, "is held by"}, {waitColor, "waits for"}, {bad, "circular wait"}};
    for (const auto& [color, text] : keys) {
        drawArrow(p, QPointF(x, y), QPointF(x + 26, y), 0, 0, QPen(color, 2));
        p.setPen(Theme::MUTED);
        p.drawText(QPointF(x + 32, y + 4), text);
        x += 32 + p.fontMetrics().horizontalAdvance(text) + 16;
    }
}

// ============================================================================
// Dulciana OS - Taskbar
// ============================================================================
#ifndef TASKBAR_H
#define TASKBAR_H

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QWidget>
#include <map>

// A button that shows as much of the app's name as fits, at least its icon
class TaskButton : public QPushButton {
public:
    TaskButton(const QString& icon, const QString& name, int pid, QWidget* parent);
    QSize sizeHint() const override { return QSize(150, 34); }
    QSize minimumSizeHint() const override { return QSize(30, 34); }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    QString icon, name;
};

class Taskbar : public QWidget {
    Q_OBJECT
public:
    explicit Taskbar(QWidget* parent = nullptr);
    void addPinned(const QString& name, const QString& icon);
    void addTask(int pid, const QString& name, const QString& icon);
    void removeTask(int pid);
    void setActiveTask(int pid);     // -1: none
    void updateSystemInfo(int processes, int memUsed, int memTotal, double cpuUse);
    QPushButton* getStartButton() const { return startBtn; }

signals:
    void taskClicked(int pid);
    void startMenuClicked();
    void pinnedAppClicked(const QString& appName);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QWidget* separator();

    QPushButton* startBtn;
    QHBoxLayout* pinnedLayout;
    QHBoxLayout* taskLayout;
    QLabel* clockLabel;
    QLabel* sysInfoLabel;
    QTimer* clockTimer;
    std::map<int, TaskButton*> taskButtons;
};

#endif // TASKBAR_H

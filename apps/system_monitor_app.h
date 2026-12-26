#ifndef SYSTEM_MONITOR_APP_H
#define SYSTEM_MONITOR_APP_H
#include "os_app.h"
#include <QCheckBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTabWidget>

class SystemMonitorApp : public OsApp {
    Q_OBJECT
public:
    explicit SystemMonitorApp(QWidget* parent = nullptr);
    Program program() const override { return Programs::periodic(5); }   // new numbers twice per second
    QSize preferredSize() const override { return QSize(630, 470); }
    QTabWidget* getTabs() const { return tabs; }

protected:
    void onAttached() override;
    void onCpuTick() override { refresh(); }

private:
    QWidget* overviewTab();
    QWidget* memoryTab();
    QWidget* locksTab();
    QWidget* logTab();
    void refresh();
    void addLogLine(const LogEntry& entry);

    QTabWidget* tabs;
    QLabel* tiles[4] = {};         // big numbers
    QLabel* coreLabel = nullptr;
    QLabel* queueLabel = nullptr;
    QLabel* timeLabel = nullptr;
    QLabel* memoryLabel = nullptr;
    QLabel* deviceLabel = nullptr;
    QPlainTextEdit* logView = nullptr;
    QCheckBox* detail = nullptr;
};
#endif

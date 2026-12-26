#ifndef ALARM_APP_H
#define ALARM_APP_H
#include "os_app.h"
#include <QDateTime>
#include <QLabel>
#include <QListWidget>
#include <QTimeEdit>

class AlarmApp : public OsApp {
    Q_OBJECT
public:
    explicit AlarmApp(QWidget* parent = nullptr);
    Program program() const override { return Programs::periodic(5); }   // looks at the clock twice per second
    QSize preferredSize() const override { return QSize(440, 380); }

protected:
    void onCpuTick() override;

private:
    void addAlarm(const QDateTime& due);
    void showCount();

    QTimeEdit* timeEdit;
    QListWidget* alarmList;    // each item keeps its time in Qt::UserRole
    QLabel* statusLabel;
};
#endif

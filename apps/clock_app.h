#ifndef CLOCK_APP_H
#define CLOCK_APP_H
#include "os_app.h"
#include <QDateTime>

class ClockApp : public OsApp {
    Q_OBJECT
public:
    explicit ClockApp(QWidget* parent = nullptr);
    Program program() const override { return Programs::periodic(10); }   // once per second
    QSize preferredSize() const override { return QSize(360, 420); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void onCpuTick() override;

private:
    QDateTime now;    // read when the process gets the CPU
};
#endif

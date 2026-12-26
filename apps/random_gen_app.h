#ifndef RANDOM_GEN_APP_H
#define RANDOM_GEN_APP_H
#include "os_app.h"
#include <QLabel>
#include <QPlainTextEdit>
#include <QSpinBox>

class RandomGenApp : public OsApp {
    Q_OBJECT
public:
    explicit RandomGenApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(460, 400); }

protected:
    void onCpuTick() override;

private:
    QSpinBox* minSpin;
    QSpinBox* maxSpin;
    QSpinBox* countSpin;
    QLabel* resultLabel;
    QPlainTextEdit* history;
    bool wanted = false;    // the button was pressed, generate when we get the CPU
};
#endif

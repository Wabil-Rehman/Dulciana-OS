// ============================================================================
// Dulciana OS - Boot Screen
// Shows what the kernel is really doing: every line is one step of
// Kernel::bootSteps(), printed after that step has run.
// ============================================================================
#ifndef BOOT_SCREEN_H
#define BOOT_SCREEN_H

#include "../kernel/kernel.h"
#include <QLabel>
#include <QPixmap>
#include <QProgressBar>
#include <QTimer>
#include <QWidget>

class BootScreen : public QWidget {
    Q_OBJECT
public:
    explicit BootScreen(Kernel* kernel, QWidget* parent = nullptr);
    void startBoot();

signals:
    void bootComplete();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void runNextStep();

    Kernel* kernel;
    std::vector<std::function<QString()>> steps;
    size_t nextStep = 0;
    QLabel* statusLabel;
    QProgressBar* progressBar;
    QTimer* bootTimer;
};

#endif // BOOT_SCREEN_H

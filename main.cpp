// ============================================================================
// Dulciana OS - Main Entry Point
// A Multi-Process Operating System Simulator with Graphical Interface
// Course: Operating Systems Lab (CL-2006)
// Group: Wabil Rehman, Haroon Noor, Moiz Tariq
// ============================================================================
#include "gui/boot_screen.h"
#include "gui/desktop.h"
#include "gui/theme.h"
#include "kernel/kernel.h"
#include <QApplication>
#include <cstdio>

int main(int argc, char* argv[]) {
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    app.setApplicationName("Dulciana OS");
    app.setApplicationVersion("2.0");
    app.setStyle("Fusion");
    app.setStyleSheet(Theme::styleSheet());
    app.setWindowIcon(Theme::programIcon());

    Kernel kernel;
    BootScreen bootScreen(&kernel);
    Desktop desktop(&kernel);
    desktop.setWindowTitle("Dulciana OS v2.0 - Multi-Process OS Simulator");
    desktop.resize(1200, 700);

    // The boot screen runs the kernel's boot steps, then the desktop appears
    QObject::connect(&bootScreen, &BootScreen::bootComplete, &desktop, [&]() {
        desktop.show();
        desktop.setFocus();
        bootScreen.hide();
    });
    bootScreen.startBoot();

    const int result = app.exec();
    kernel.shutdown();   // also when the program ended without closing the desktop
    std::printf("Dulciana OS halted: %d processes created, %d left running.\n",
                kernel.processManager()->getCreatedCount(), kernel.processManager()->getProcessCount());
    return result;
}

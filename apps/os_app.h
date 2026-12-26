// ============================================================================
// Dulciana OS - Application Base Class
// Connects the window of an app to its process. The app does its own work in
// onCpuTick(), which is only called while the process really has the CPU.
// ============================================================================
#ifndef OS_APP_H
#define OS_APP_H

#include "../kernel/kernel.h"
#include <QString>
#include <QWidget>

class OsApp : public QWidget {
    Q_OBJECT
public:
    explicit OsApp(QWidget* parent = nullptr);

    // Called once, right after the process was created
    void attach(Kernel* k, int processId);

    // What the process does, see kernel/program.h
    virtual Program program() const { return Programs::interactive(); }
    virtual QSize preferredSize() const { return QSize(520, 420); }

    // The window is about to close. Return false to keep it open.
    virtual bool confirmClose() { return true; }
    virtual void onMinimized(bool) {}

signals:
    void notify(const QString& title, const QString& text);   // message on the desktop

protected:
    virtual void onAttached() {}
    virtual void onCpuTick() {}
    virtual void onIoFinished(int /*deviceId*/) {}
    virtual void onJobProgress(int /*percent*/) {}
    virtual void onJobFinished(bool /*ok*/, const QString& /*message*/) {}

    // File work is done by a child process, see Kernel::runFileJob()
    void startJob(const char* verb, const QString& source, const QString& target,
                  const QString& content = QString());
    bool isOnDisk(const QString& path) const;    // inside ~/DulcianaDisk?
    QString diskRoot() const;
    static QString shortPath(const QString& path);   // ~ instead of the home folder
    QString fullPath(const QString& typed) const;    // a plain name means a file on the disk

    // Dialogs. The process may be killed while one of them is open, so they
    // belong to the desktop, not to this window. After that they return false
    // or an empty string: the caller must then return without touching anything.
    bool confirm(const QString& title, const QString& question, const QString& yes);
    QString askOpenFile(const QString& title);
    QString askSaveFile(const QString& title, const QString& suggestedName = QString(),
                        const QString& filter = QString());

    Kernel* kernel = nullptr;
    int pid = -1;
};

#endif // OS_APP_H

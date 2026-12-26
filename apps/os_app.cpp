#include "os_app.h"
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>

OsApp::OsApp(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground);
    setFocusPolicy(Qt::ClickFocus);
}

void OsApp::attach(Kernel* k, int processId) {
    kernel = k;
    pid = processId;
    // `this` as third argument: the connection ends together with the window
    connect(k, &Kernel::cpuTick, this, [this](int p) { if (p == pid) onCpuTick(); });
    connect(k, &Kernel::ioFinished, this, [this](int p, int device) { if (p == pid) onIoFinished(device); });
    connect(k, &Kernel::childProgress, this, [this](int parent, int percent) {
        if (parent == pid) onJobProgress(percent);
    });
    connect(k, &Kernel::childExited, this, [this](int parent, int, bool ok, const QString& message) {
        if (parent == pid) onJobFinished(ok, message);
    });
    onAttached();
}

void OsApp::startJob(const char* verb, const QString& source, const QString& target, const QString& content) {
    kernel->runFileJob(pid, FileJob{verb, QFile::encodeName(source).toStdString(),
                                    QFile::encodeName(target).toStdString(), content.toStdString()});
}

bool OsApp::isOnDisk(const QString& path) const {
    return kernel->fileSystem().contains(path);
}

QString OsApp::shortPath(const QString& path) {
    const QString home = QDir::homePath();
    return path.startsWith(home + "/") ? "~" + path.mid(home.size()) : path;
}

QString OsApp::fullPath(const QString& typed) const {
    const QString path = typed.trimmed();
    if (path.isEmpty()) return path;
    if (path == "~" || path.startsWith("~/")) return QDir::homePath() + path.mid(1);
    return QDir::cleanPath(QDir(diskRoot()).filePath(path));   // an absolute path stays as it is
}

QString OsApp::diskRoot() const {
    return kernel->fileSystem().getRoot();
}

bool OsApp::confirm(const QString& title, const QString& question, const QString& yes) {
    QPointer<OsApp> self(this);
    QMessageBox box(QMessageBox::NoIcon, title, question, QMessageBox::NoButton, window());
    QPushButton* yesButton = box.addButton(yes, QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton("Cancel", QMessageBox::RejectRole));
    box.exec();
    return self && box.clickedButton() == yesButton;
}

QString OsApp::askOpenFile(const QString& title) {
    QPointer<OsApp> self(this);
    QString path = QFileDialog::getOpenFileName(window(), title, diskRoot(), QString(), nullptr,
                                                QFileDialog::DontUseNativeDialog);
    return self ? path : QString();
}

QString OsApp::askSaveFile(const QString& title, const QString& suggestedName, const QString& filter) {
    QPointer<OsApp> self(this);
    QString path = QFileDialog::getSaveFileName(window(), title, diskRoot() + "/" + suggestedName, filter,
                                                nullptr, QFileDialog::DontUseNativeDialog);
    return self ? path : QString();
}

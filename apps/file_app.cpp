#include "file_app.h"
#include "../gui/theme.h"
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>

FileApp::FileApp(const QString& title, QWidget* parent) : OsApp(parent), form(new QVBoxLayout(this)) {
    form->setContentsMargins(16, 14, 16, 14);
    form->setSpacing(8);
    form->addWidget(Theme::title(title, this));
}

QLineEdit* FileApp::addPathField(const QString& caption, const QString& placeholder, Pick pick) {
    form->addWidget(Theme::caption(caption, this));
    auto* row = new QHBoxLayout;
    auto* edit = new QLineEdit(this);
    edit->setPlaceholderText(placeholder);
    edit->setAccessibleName(caption.section(" (", 0, 0));
    if (!focusProxy()) setFocusProxy(edit);     // start typing right away
    auto* browse = Theme::button("Browse", this);
    row->addWidget(edit, 1);
    row->addWidget(browse);
    form->addLayout(row);
    connect(browse, &QPushButton::clicked, this, [this, edit, pick] {
        const QString path = pick == NEW_FILE ? askSaveFile("Choose a name") : askOpenFile("Choose a file");
        if (!path.isEmpty()) edit->setText(path);
    });
    return edit;
}

void FileApp::addAction(QPushButton* button) {
    action = button;
    form->addSpacing(4);
    form->addWidget(action);
    progress = new QProgressBar(this);
    progress->setRange(0, 100);
    progress->hide();
    form->addWidget(progress);
    statusLabel = Theme::status("", this);
    form->addWidget(statusLabel);
}

void FileApp::onAttached() {
    Theme::setStatus(statusLabel, "Works inside " + shortPath(diskRoot()));
}

void FileApp::start(const char* verb, const QString& source, const QString& target, const QString& content) {
    action->setEnabled(false);
    progress->setValue(0);
    progress->show();
    Theme::setStatus(statusLabel, "Waiting for the disk...");
    startJob(verb, source, target, content);
}

void FileApp::fail(const QString& why) {
    Theme::setStatus(statusLabel, why, "bad");
}

bool FileApp::checkOnDisk(const QString& path) {
    if (isOnDisk(path)) return true;
    fail("Only files inside " + shortPath(diskRoot()) + " can be created, changed or deleted");
    return false;
}

bool FileApp::confirmOverwrite(const QString& path) {
    if (!QFileInfo::exists(path)) return true;
    return confirm("File exists", QFileInfo(path).fileName() + " already exists. Replace it?", "Replace");
}

QString FileApp::inFolder(const QString& path, const QString& source) {
    return QFileInfo(path).isDir() ? QDir(path).filePath(QFileInfo(source).fileName()) : path;
}

void FileApp::onJobProgress(int percent) {
    progress->setValue(percent);
    if (percent > 0) Theme::setStatus(statusLabel, "Working... the child process has the disk");
}

void FileApp::onJobFinished(bool ok, const QString& message) {
    progress->hide();
    action->setEnabled(true);
    QString text = message;
    Theme::setStatus(statusLabel, text.replace(QDir::homePath() + "/", "~/"), ok ? "good" : "bad");
    if (ok) onDone();
}

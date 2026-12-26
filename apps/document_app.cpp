#include "document_app.h"
#include "../gui/theme.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>
#include <QTime>

static const int AUTO_SAVE_MS = 5000;     // at most this long after a change
static QSet<QString> autoSavesInUse;      // of all open document windows

DocumentApp::DocumentApp(const QString& autoSaveName, QWidget* parent)
    : OsApp(parent), editor(new QTextEdit(this)), statusLabel(Theme::status("", this)), prefix(autoSaveName)
{
    editor->setAccessibleName("Text");
    autoSaveTimer.setSingleShot(true);
    autoSaveTimer.setInterval(AUTO_SAVE_MS);
    // The timer only asks for it. The work is done when the process has the CPU.
    connect(&autoSaveTimer, &QTimer::timeout, this, [this] {
        autoSaveDue = true;
        kernel->inputEvent(pid);
    });
    connect(editor, &QTextEdit::textChanged, this, [this] {
        if (!prefix.isEmpty() && !autoSaveTimer.isActive()) autoSaveTimer.start();
    });
}

DocumentApp::~DocumentApp() {
    autoSavesInUse.remove(autoSavePath);  // a killed app leaves the file for recovery
}

void DocumentApp::onAttached() {
    setFocusProxy(editor);
    if (!prefix.isEmpty()) recover();
}

void DocumentApp::onCpuTick() {
    if (!autoSaveDue) return;
    autoSaveDue = false;
    if (editor->document()->isModified()) autoSave();
}

// ---- Files -----------------------------------------------------------------

bool DocumentApp::write(const QString& path, QString* error) const {
    QSaveFile file(path);     // replaces the old file only when everything is written
    if (file.open(QIODevice::WriteOnly)) {
        const QString text = isRichText(path) ? editor->toHtml() : editor->toPlainText();
        file.write(text.toUtf8());
        if (file.commit()) return true;
    }
    if (error) *error = file.errorString();
    return false;
}

void DocumentApp::load(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        Theme::setStatus(statusLabel, "Cannot open: " + file.errorString(), "bad");
        return;
    }
    const QString text = QString::fromUtf8(file.readAll());
    if (isRichText(path)) editor->setHtml(text); else editor->setPlainText(text);
    editor->document()->setModified(false);
}

void DocumentApp::newDocument() {
    if (!confirmClose()) return;
    editor->clear();
    editor->document()->setModified(false);
    filePath.clear();
    Theme::setStatus(statusLabel, "New document");
}

void DocumentApp::openDocument() {
    if (!confirmClose()) return;
    const QString path = askOpenFile("Open");
    if (path.isEmpty()) return;
    load(path);
    filePath = path;
    Theme::setStatus(statusLabel, "Opened " + shortPath(path));
}

bool DocumentApp::saveDocument() {
    QString path = filePath;
    if (path.isEmpty()) path = askSaveFile("Save", defaultName(), saveFilter());
    if (path.isEmpty()) return false;
    QString error;
    if (!write(path, &error)) {
        Theme::setStatus(statusLabel, "Not saved: " + error, "bad");
        return false;
    }
    filePath = path;
    editor->document()->setModified(false);
    removeAutoSave();
    Theme::setStatus(statusLabel, "Saved " + shortPath(path), "good");
    return true;
}

bool DocumentApp::confirmClose() {
    if (!editor->document()->isModified()) return true;
    QPointer<DocumentApp> self(this);
    QMessageBox box(QMessageBox::NoIcon, "Unsaved changes", "Save the changes before closing this text?",
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, window());
    box.setDefaultButton(QMessageBox::Save);      // Enter must never throw the text away
    const int answer = box.exec();
    if (!self || answer == QMessageBox::Cancel) return false;
    if (answer == QMessageBox::Save) return saveDocument();
    removeAutoSave();
    editor->document()->setModified(false);
    return true;
}

// ---- Auto-save and recovery ------------------------------------------------

// Goes to a separate file, so "Discard" really brings back the old version.
void DocumentApp::autoSave() {
    if (autoSavePath.isEmpty()) {
        autoSavePath = kernel->fileSystem().newFileName(prefix, "txt");
        autoSavesInUse.insert(autoSavePath);
    }
    QString error;
    if (write(autoSavePath, &error))
        Theme::setStatus(statusLabel, QString("Auto-saved at %1 to %2")
            .arg(QTime::currentTime().toString("hh:mm:ss"), shortPath(autoSavePath)), "good");
    else
        Theme::setStatus(statusLabel, "Auto-save failed: " + error, "bad");
}

void DocumentApp::removeAutoSave() {
    autoSaveTimer.stop();
    if (autoSavePath.isEmpty()) return;
    QFile::remove(autoSavePath);
    autoSavesInUse.remove(autoSavePath);
    autoSavePath.clear();
}

void DocumentApp::recover() {
    const QStringList files = QDir(diskRoot()).entryList({prefix + "-*.txt"}, QDir::Files, QDir::Time);
    for (const QString& name : files) {
        const QString path = diskRoot() + "/" + name;
        if (autoSavesInUse.contains(path)) continue;    // belongs to another open window
        load(path);
        autoSavePath = path;
        autoSavesInUse.insert(path);
        editor->document()->setModified(true);          // it still has no name of its own
        autoSaveTimer.stop();
        Theme::setStatus(statusLabel, "Recovered unsaved text from " +
            QFileInfo(path).lastModified().toString("d MMM, hh:mm:ss"), "good");
        return;
    }
}

#include "copy_file_app.h"
#include "../gui/theme.h"
#include <QFileInfo>

CopyFileApp::CopyFileApp(QWidget* parent) : FileApp("📋 Copy File", parent) {
    sourceEdit = addPathField("Source (from anywhere on the computer)", "File to copy", ANY_FILE);
    targetEdit = addPathField("Destination", "New name or a folder", NEW_FILE);
    auto* copyBtn = Theme::primaryButton("Copy", this);
    addAction(copyBtn);
    form->addStretch();
    connect(copyBtn, &QPushButton::clicked, this, &CopyFileApp::startCopy);
}

void CopyFileApp::startCopy() {
    const QString source = fullPath(sourceEdit->text());
    if (!QFileInfo(source).isFile()) { fail("Source file not found"); return; }
    if (targetEdit->text().trimmed().isEmpty()) { fail("Choose a destination"); return; }
    const QString target = inFolder(fullPath(targetEdit->text()), source);
    if (!checkOnDisk(target) || !confirmOverwrite(target)) return;
    start("copy", source, target);
}

#include "move_file_app.h"
#include "../gui/theme.h"
#include <QFileInfo>

MoveFileApp::MoveFileApp(QWidget* parent) : FileApp("📦 Move File", parent) {
    sourceEdit = addPathField("Source", "File to move or rename", ANY_FILE);
    targetEdit = addPathField("Destination", "New name or a folder", NEW_FILE);
    auto* moveBtn = Theme::primaryButton("Move", this);
    addAction(moveBtn);
    form->addStretch();
    connect(moveBtn, &QPushButton::clicked, this, &MoveFileApp::startMove);
}

void MoveFileApp::startMove() {
    const QString source = fullPath(sourceEdit->text());
    if (!QFileInfo(source).isFile()) { fail("Source file not found"); return; }
    if (targetEdit->text().trimmed().isEmpty()) { fail("Choose a destination"); return; }
    const QString target = inFolder(fullPath(targetEdit->text()), source);
    // Moving also deletes the source, so both ends must be on the disk
    if (!checkOnDisk(source) || !checkOnDisk(target) || !confirmOverwrite(target)) return;
    start("move", source, target);
}

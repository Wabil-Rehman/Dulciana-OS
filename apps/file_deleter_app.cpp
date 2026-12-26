#include "file_deleter_app.h"
#include "../gui/theme.h"
#include <QFileInfo>

FileDeleterApp::FileDeleterApp(QWidget* parent) : FileApp("🗑️ Delete File", parent) {
    pathEdit = addPathField("File", "Choose the file to delete", ANY_FILE);
    auto* deleteBtn = Theme::dangerButton("Delete File", this);
    addAction(deleteBtn);
    form->addStretch();

    connect(deleteBtn, &QPushButton::clicked, this, [this] {
        const QString path = fullPath(pathEdit->text());
        if (path.isEmpty()) { fail("Choose a file first"); return; }
        if (!checkOnDisk(path)) return;
        if (!QFileInfo(path).isFile()) { fail("File not found"); return; }
        if (!confirm("Delete file", "Delete " + QFileInfo(path).fileName() + "? This cannot be undone.", "Delete")) return;
        start("delete", path, "");
    });
}

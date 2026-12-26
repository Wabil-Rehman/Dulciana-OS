#include "file_creator_app.h"
#include "../gui/theme.h"

FileCreatorApp::FileCreatorApp(QWidget* parent) : FileApp("📄 Create New File", parent) {
    form->addWidget(Theme::caption("File name", this));
    nameEdit = new QLineEdit(this);
    nameEdit->setPlaceholderText("example.txt");
    nameEdit->setAccessibleName("File name");
    form->addWidget(nameEdit);
    setFocusProxy(nameEdit);

    form->addWidget(Theme::caption("Content (optional)", this));
    contentEdit = new QTextEdit(this);
    contentEdit->setAcceptRichText(false);
    contentEdit->setTabChangesFocus(true);
    contentEdit->setAccessibleName("Content");
    form->addWidget(contentEdit, 1);

    auto* createBtn = Theme::primaryButton("Create File", this);
    addAction(createBtn);
    connect(createBtn, &QPushButton::clicked, this, &FileCreatorApp::create);
    connect(nameEdit, &QLineEdit::returnPressed, createBtn, &QPushButton::click);
}

void FileCreatorApp::create() {
    const QString name = nameEdit->text().trimmed();
    if (name.isEmpty()) { fail("Type a file name first"); return; }
    const QString path = diskRoot() + "/" + name;
    if (!checkOnDisk(path) || !confirmOverwrite(path)) return;
    start("create", "", path, contentEdit->toPlainText());
}

void FileCreatorApp::onDone() {
    nameEdit->clear();
    contentEdit->clear();
}

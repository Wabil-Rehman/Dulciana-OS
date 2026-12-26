#include "notepad_app.h"
#include "../gui/theme.h"
#include <QHBoxLayout>
#include <QVBoxLayout>

NotepadApp::NotepadApp(QWidget* parent) : DocumentApp("notepad-autosave", parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 6);
    layout->setSpacing(6);

    auto* toolbar = new QHBoxLayout;
    toolbar->setSpacing(6);
    auto* newBtn = Theme::button("📄 New", this);
    auto* openBtn = Theme::button("📂 Open", this);
    auto* saveBtn = Theme::button("💾 Save", this);
    for (auto* b : {newBtn, openBtn, saveBtn}) toolbar->addWidget(b);
    toolbar->addStretch();
    layout->addLayout(toolbar);

    editor->setAcceptRichText(false);
    editor->setPlaceholderText("Start typing here...");
    layout->addWidget(editor, 1);
    Theme::setStatus(statusLabel, "Ready  |  Auto-save: ON");
    layout->addWidget(statusLabel);

    connect(newBtn, &QPushButton::clicked, this, [this] { newDocument(); });
    connect(openBtn, &QPushButton::clicked, this, [this] { openDocument(); });
    connect(saveBtn, &QPushButton::clicked, this, [this] { saveDocument(); });
}

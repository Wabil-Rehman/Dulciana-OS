#include "text_editor_app.h"
#include "../gui/theme.h"
#include <QHBoxLayout>
#include <QRegularExpression>
#include <QSpinBox>
#include <QVBoxLayout>

TextEditorApp::TextEditorApp(QWidget* parent) : DocumentApp("", parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 6);
    layout->setSpacing(6);

    auto* toolbar = new QHBoxLayout;
    toolbar->setSpacing(6);
    auto* openBtn = Theme::button("📂 Open", this);
    auto* saveBtn = Theme::button("💾 Save", this);
    auto formatButton = [this](const QString& text, const QString& style) {
        auto* b = Theme::button(text, this);
        b->setCheckable(true);
        b->setFixedWidth(38);
        b->setFocusPolicy(Qt::NoFocus);     // keep the selection in the text
        b->setStyleSheet("QPushButton { padding: 6px 0; " + style + " }");
        return b;
    };
    auto* boldBtn = formatButton("B", "font-weight: bold;");
    auto* italicBtn = formatButton("I", "font-style: italic;");
    auto* underlineBtn = formatButton("U", "text-decoration: underline;");
    auto* sizeSpin = new QSpinBox(this);
    sizeSpin->setRange(8, 72);
    sizeSpin->setValue(14);
    sizeSpin->setSuffix(" pt");
    sizeSpin->setToolTip("Font size");
    for (QWidget* w : std::initializer_list<QWidget*>{openBtn, saveBtn, boldBtn, italicBtn, underlineBtn, sizeSpin})
        toolbar->addWidget(w);
    toolbar->addStretch();
    layout->addLayout(toolbar);

    editor->setStyleSheet("QTextEdit { font-family: 'Ubuntu', 'Noto Sans', sans-serif; font-size: 14pt; }");
    layout->addWidget(editor, 1);
    layout->addWidget(statusLabel);

    auto showPosition = [this] {
        const QTextCursor c = editor->textCursor();
        const int words = editor->toPlainText().split(QRegularExpression("\\s+")).filter(QRegularExpression("\\S")).size();
        Theme::setStatus(statusLabel, QString("Line %1, column %2  |  %3 words")
            .arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1).arg(words));
    };
    connect(editor, &QTextEdit::cursorPositionChanged, this, showPosition);
    showPosition();

    connect(openBtn, &QPushButton::clicked, this, [this] { openDocument(); });
    connect(saveBtn, &QPushButton::clicked, this, [this] { saveDocument(); });

    // Each button changes only its own property and leaves the rest of the format alone
    connect(boldBtn, &QPushButton::clicked, this, [this](bool on) {
        QTextCharFormat f;
        f.setFontWeight(on ? QFont::Bold : QFont::Normal);
        editor->mergeCurrentCharFormat(f);
    });
    connect(italicBtn, &QPushButton::clicked, this, [this](bool on) {
        QTextCharFormat f;
        f.setFontItalic(on);
        editor->mergeCurrentCharFormat(f);
    });
    connect(underlineBtn, &QPushButton::clicked, this, [this](bool on) {
        QTextCharFormat f;
        f.setFontUnderline(on);
        editor->mergeCurrentCharFormat(f);
    });
    connect(sizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int size) {
        QTextCharFormat f;
        f.setFontPointSize(size);
        editor->mergeCurrentCharFormat(f);
    });
    // The toolbar follows the text under the cursor
    connect(editor, &QTextEdit::currentCharFormatChanged, this,
            [boldBtn, italicBtn, underlineBtn, sizeSpin](const QTextCharFormat& f) {
        boldBtn->setChecked(f.fontWeight() >= QFont::Bold);
        italicBtn->setChecked(f.fontItalic());
        underlineBtn->setChecked(f.fontUnderline());
        QSignalBlocker quiet(sizeSpin);
        sizeSpin->setValue(f.fontPointSize() > 0 ? qRound(f.fontPointSize()) : 14);
    });
}

bool TextEditorApp::isRichText(const QString& path) const {
    return path.endsWith(".html", Qt::CaseInsensitive) || path.endsWith(".htm", Qt::CaseInsensitive);
}

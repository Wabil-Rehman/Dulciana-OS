#include "file_info_app.h"
#include "../gui/theme.h"
#include <QDateTime>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLocale>
#include <QVBoxLayout>

FileInfoApp::FileInfoApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(8);
    layout->addWidget(Theme::title("ℹ️ File Information", this));

    auto* row = new QHBoxLayout;
    pathEdit = new QLineEdit(this);
    pathEdit->setPlaceholderText("Choose or type a file");
    pathEdit->setAccessibleName("File");
    setFocusProxy(pathEdit);
    auto* browseBtn = Theme::button("Browse", this);
    row->addWidget(pathEdit, 1);
    row->addWidget(browseBtn);
    layout->addLayout(row);

    infoLabel = new QLabel("No file chosen", this);
    infoLabel->setProperty("kind", "panel");
    infoLabel->setWordWrap(true);
    infoLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    infoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(infoLabel, 1);

    connect(browseBtn, &QPushButton::clicked, this, [this] {
        const QString path = askOpenFile("Choose a file");
        if (!path.isEmpty()) pathEdit->setText(path);
    });
    connect(pathEdit, &QLineEdit::textChanged, this, &FileInfoApp::showInfo);
}

static QString permissionText(const QFileInfo& fi) {
    const QFile::Permissions p = fi.permissions();
    const std::pair<QFile::Permission, char> bits[] = {
        {QFile::ReadOwner, 'r'}, {QFile::WriteOwner, 'w'}, {QFile::ExeOwner, 'x'},
        {QFile::ReadGroup, 'r'}, {QFile::WriteGroup, 'w'}, {QFile::ExeGroup, 'x'},
        {QFile::ReadOther, 'r'}, {QFile::WriteOther, 'w'}, {QFile::ExeOther, 'x'}};
    QString text = fi.isDir() ? "d" : "-";
    for (const auto& [bit, letter] : bits) text += p.testFlag(bit) ? letter : '-';
    return text;
}

void FileInfoApp::showInfo(const QString& path) {
    const QFileInfo fi(fullPath(path));
    if (!fi.exists()) {
        infoLabel->setText(path.trimmed().isEmpty() ? "No file chosen" : "File not found");
        return;
    }
    auto date = [](const QDateTime& t) { return t.isValid() ? t.toString("yyyy-MM-dd hh:mm:ss") : QString("not recorded"); };
    const QStringList lines = {
        "Name         " + fi.fileName(),
        "Folder       " + fi.absolutePath(),
        QString("Size         %1 bytes").arg(QLocale(QLocale::English).toString(fi.size())),
        "Type         " + (fi.isDir() ? QString("folder") : fi.suffix().isEmpty() ? QString("unknown") : fi.suffix()),
        "Permissions  " + permissionText(fi),
        "Owner        " + fi.owner(),
        "Created      " + date(fi.birthTime()),
        "Modified     " + date(fi.lastModified()),
        "Accessed     " + date(fi.lastRead())};
    infoLabel->setText("<pre style='font-family: Ubuntu Mono, DejaVu Sans Mono, monospace; white-space: pre-wrap;'>"
                       + lines.join("\n").toHtmlEscaped() + "</pre>");
}

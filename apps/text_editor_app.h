#ifndef TEXT_EDITOR_APP_H
#define TEXT_EDITOR_APP_H
#include "document_app.h"

class TextEditorApp : public DocumentApp {
    Q_OBJECT
public:
    explicit TextEditorApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(560, 420); }

protected:
    // Bold, italic and sizes survive saving: they are kept as HTML
    bool isRichText(const QString& path) const override;
    QString saveFilter() const override { return "Formatted text (*.html);;Plain text (*.txt)"; }
    QString defaultName() const override { return "document.html"; }
};
#endif

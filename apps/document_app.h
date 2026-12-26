// ============================================================================
// Dulciana OS - Document Apps
// What Notepad and Text Editor share: open, save, auto-save, recovery after a
// crash or a kill, and the question about unsaved changes.
// ============================================================================
#ifndef DOCUMENT_APP_H
#define DOCUMENT_APP_H

#include "os_app.h"
#include <QLabel>
#include <QTextEdit>
#include <QTimer>

class DocumentApp : public OsApp {
    Q_OBJECT
public:
    // autoSaveName: how the auto-save files of this app start, "" = no auto-save
    DocumentApp(const QString& autoSaveName, QWidget* parent);
    ~DocumentApp() override;
    bool confirmClose() override;

protected:
    virtual bool isRichText(const QString& /*path*/) const { return false; }
    virtual QString saveFilter() const { return "Text files (*.txt);;All files (*)"; }
    virtual QString defaultName() const { return "untitled.txt"; }

    void onAttached() override;
    void onCpuTick() override;

    void newDocument();
    void openDocument();
    bool saveDocument();            // false: cancelled or failed

    QTextEdit* editor;
    QLabel* statusLabel;

private:
    bool write(const QString& path, QString* error) const;
    void load(const QString& path);
    void autoSave();
    void removeAutoSave();
    void recover();

    QString filePath;               // "" until the document has a name
    QString prefix;
    QString autoSavePath;
    QTimer autoSaveTimer;
    bool autoSaveDue = false;
};

#endif // DOCUMENT_APP_H

// ============================================================================
// Dulciana OS - File Apps
// What File Creator, File Deleter, Copy File and Move File share. The work is
// done by a child process that locks the file system and waits for the disk,
// so the window shows how far it is instead of doing the job itself.
// ============================================================================
#ifndef FILE_APP_H
#define FILE_APP_H

#include "os_app.h"
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

class FileApp : public OsApp {
    Q_OBJECT
public:
    explicit FileApp(const QString& title, QWidget* parent);

protected:
    enum Pick { ANY_FILE, NEW_FILE };
    QLineEdit* addPathField(const QString& caption, const QString& placeholder, Pick pick);
    void addAction(QPushButton* button);          // the main button, progress bar and status

    void start(const char* verb, const QString& source, const QString& target, const QString& content = QString());
    void fail(const QString& why);
    bool checkOnDisk(const QString& path);        // shows a message if it is not
    bool confirmOverwrite(const QString& path);   // true if there is nothing to overwrite
    static QString inFolder(const QString& path, const QString& source);  // a folder as target keeps the name

    void onAttached() override;
    void onJobProgress(int percent) override;
    void onJobFinished(bool ok, const QString& message) override;
    virtual void onDone() {}                      // after a successful job

    QVBoxLayout* form;

private:
    QPushButton* action = nullptr;
    QProgressBar* progress = nullptr;
    QLabel* statusLabel = nullptr;
};

#endif // FILE_APP_H

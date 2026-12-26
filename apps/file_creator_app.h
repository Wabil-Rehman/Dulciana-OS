#ifndef FILE_CREATOR_APP_H
#define FILE_CREATOR_APP_H
#include "file_app.h"
#include <QTextEdit>

class FileCreatorApp : public FileApp {
    Q_OBJECT
public:
    explicit FileCreatorApp(QWidget* parent = nullptr);

protected:
    void onDone() override;

private:
    void create();

    QLineEdit* nameEdit;
    QTextEdit* contentEdit;
};
#endif

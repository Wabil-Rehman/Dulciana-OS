#ifndef COPY_FILE_APP_H
#define COPY_FILE_APP_H
#include "file_app.h"

class CopyFileApp : public FileApp {
    Q_OBJECT
public:
    explicit CopyFileApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(520, 330); }

private:
    void startCopy();

    QLineEdit* sourceEdit;
    QLineEdit* targetEdit;
};
#endif

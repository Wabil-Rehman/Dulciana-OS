#ifndef FILE_DELETER_APP_H
#define FILE_DELETER_APP_H
#include "file_app.h"

class FileDeleterApp : public FileApp {
    Q_OBJECT
public:
    explicit FileDeleterApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(500, 260); }

protected:
    void onDone() override { pathEdit->clear(); }

private:
    QLineEdit* pathEdit;
};
#endif

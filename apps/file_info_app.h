#ifndef FILE_INFO_APP_H
#define FILE_INFO_APP_H
#include "os_app.h"
#include <QLabel>
#include <QLineEdit>

class FileInfoApp : public OsApp {
    Q_OBJECT
public:
    explicit FileInfoApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(520, 380); }

private:
    void showInfo(const QString& path);

    QLineEdit* pathEdit;
    QLabel* infoLabel;
};
#endif

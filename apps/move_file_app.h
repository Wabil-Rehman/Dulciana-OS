#ifndef MOVE_FILE_APP_H
#define MOVE_FILE_APP_H
#include "file_app.h"

class MoveFileApp : public FileApp {
    Q_OBJECT
public:
    explicit MoveFileApp(QWidget* parent = nullptr);
    QSize preferredSize() const override { return QSize(520, 330); }

private:
    void startMove();

    QLineEdit* sourceEdit;
    QLineEdit* targetEdit;
};
#endif

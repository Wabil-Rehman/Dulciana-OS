#ifndef NOTEPAD_APP_H
#define NOTEPAD_APP_H
#include "document_app.h"

class NotepadApp : public DocumentApp {
    Q_OBJECT
public:
    explicit NotepadApp(QWidget* parent = nullptr);
};
#endif

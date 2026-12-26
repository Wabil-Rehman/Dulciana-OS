#ifndef CALCULATOR_APP_H
#define CALCULATOR_APP_H
#include "os_app.h"
#include <QLabel>
#include <QLineEdit>

class CalculatorApp : public OsApp {
    Q_OBJECT
public:
    explicit CalculatorApp(QWidget* parent = nullptr);
    void press(const QString& key);          // "0".."9" "." "+" "-" "×" "÷" "=" "±" "%" "C" "⌫"
    QString text() const { return display->text(); }

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void compute(double right);
    void show(const QString& text);
    void reset();
    static QString format(double value);

    QLineEdit* display;
    QLabel* history;
    QString entry = "0";     // the number on the display
    double left = 0;         // first operand
    QString op;              // pending operator
    QString lastOp;          // "=" again repeats the last operation
    double lastRight = 0;
    bool typing = false;     // the user is entering `entry` right now
};
#endif

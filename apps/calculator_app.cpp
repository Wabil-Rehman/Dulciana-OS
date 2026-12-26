#include "calculator_app.h"
#include "../gui/theme.h"
#include <QGridLayout>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <cmath>

CalculatorApp::CalculatorApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 14);
    layout->setSpacing(6);

    history = Theme::caption(" ", this);
    history->setAlignment(Qt::AlignRight);
    layout->addWidget(history);

    display = new QLineEdit("0", this);
    display->setReadOnly(true);
    display->setFocusPolicy(Qt::NoFocus);   // the keyboard goes to keyPressEvent()
    display->setAlignment(Qt::AlignRight);
    display->setFixedHeight(56);
    display->setStyleSheet("QLineEdit { color: #fbbf24; font-size: 28px; border-radius: 10px; padding: 0 16px;"
                           " font-family: 'Ubuntu Mono', 'DejaVu Sans Mono', monospace; }");
    layout->addWidget(display);

    auto* grid = new QGridLayout;
    grid->setSpacing(6);
    const QStringList keys = {"C", "±", "%", "÷", "7", "8", "9", "×", "4", "5", "6", "-",
                              "1", "2", "3", "+", "⌫", "0", ".", "="};
    for (int i = 0; i < keys.size(); i++) {
        const QString key = keys[i];
        const bool isOp = QString("÷×-+=").contains(key);
        QPushButton* b = isOp ? Theme::primaryButton(key, this) : Theme::button(key, this);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        b->setMinimumSize(56, 42);
        b->setFocusPolicy(Qt::NoFocus);
        b->setStyleSheet("QPushButton { font-size: 18px; font-weight: bold; border-radius: 10px; padding: 0; }");
        connect(b, &QPushButton::clicked, this, [this, key] { press(key); });
        grid->addWidget(b, i / 4, i % 4);
    }
    layout->addLayout(grid, 1);
}

void CalculatorApp::keyPressEvent(QKeyEvent* event) {
    static const QMap<int, QString> special = {
        {Qt::Key_Return, "="}, {Qt::Key_Enter, "="}, {Qt::Key_Equal, "="}, {Qt::Key_Escape, "C"},
        {Qt::Key_Delete, "C"}, {Qt::Key_Backspace, "⌫"}, {Qt::Key_Asterisk, "×"}, {Qt::Key_Slash, "÷"},
        {Qt::Key_Comma, "."}};
    const QString text = event->text();
    if (special.contains(event->key())) press(special[event->key()]);
    else if (text.size() == 1 && QString("0123456789.+-%").contains(text)) press(text);
    else OsApp::keyPressEvent(event);
}

void CalculatorApp::press(const QString& key) {
    if (key == "C") { reset(); return; }
    if (display->text() != entry) reset();     // an error message was on the display

    if (key.size() == 1 && key[0].isDigit()) {
        if (!typing || entry == "0") entry = key;
        else if (entry == "-0") entry = "-" + key;
        else if (entry.size() < 16) entry += key;
        typing = true;
    } else if (key == ".") {
        if (!typing) entry = "0";              // ".2" means 0.2, whatever is on the display
        if (!entry.contains('.')) entry += ".";
        typing = true;
    } else if (key == "⌫") {
        if (typing) entry.chop(1);
        if (entry.isEmpty() || entry == "-") entry = "0";
    } else if (key == "±") {
        // Works on the text, so no digit gets lost
        entry = entry.startsWith('-') ? entry.mid(1) : "-" + entry;
        typing = true;
    } else if (key == "%") {
        entry = format(entry.toDouble() / 100.0);
        typing = true;
    } else if (key == "=") {
        const double value = entry.toDouble();
        if (!op.isEmpty()) {
            lastOp = op;
            compute(typing ? value : left);
        } else if (!lastOp.isEmpty()) {
            left = value;
            op = lastOp;
            compute(lastRight);
        }
        return;
    } else {                                   // + - × ÷
        if (typing && !op.isEmpty()) {
            compute(entry.toDouble());
            if (display->text() != entry) return;   // division by zero
        } else {
            left = entry.toDouble();
        }
        op = key;
        typing = false;
        history->setText(format(left) + " " + op);
    }
    show(entry);
}

void CalculatorApp::compute(double right) {
    double result = right;
    if (op == "+") result = left + right;
    else if (op == "-") result = left - right;
    else if (op == "×") result = left * right;
    else if (op == "÷") result = left / right;
    history->setText(QString("%1 %2 %3 =").arg(format(left), op, format(right)));
    if (op == "÷" && right == 0) { show("Cannot divide by zero"); return; }
    if (!std::isfinite(result)) { show("Number too large"); return; }
    lastRight = right;
    left = result;
    op.clear();
    typing = false;
    entry = format(result);
    show(entry);
}

void CalculatorApp::show(const QString& text) {
    display->setText(text);
}

void CalculatorApp::reset() {
    entry = "0";
    left = lastRight = 0;
    op.clear();
    lastOp.clear();
    typing = false;
    history->setText(" ");
    show(entry);
}

QString CalculatorApp::format(double value) {
    const QString text = QString::number(value, 'g', 12);   // 12 digits hide 0.1 + 0.2 = 0.30000000000000004
    return text == "-0" ? "0" : text;
}

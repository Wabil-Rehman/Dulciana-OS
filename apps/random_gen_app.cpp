#include "random_gen_app.h"
#include "../gui/theme.h"
#include <QHBoxLayout>
#include <QRandomGenerator>
#include <QStringList>
#include <QVBoxLayout>

RandomGenApp::RandomGenApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);
    layout->addWidget(Theme::title("🎲 Random Number Generator", this));

    auto* row = new QHBoxLayout;
    auto addSpin = [&](const QString& name, int from, int to, int value) {
        auto* spin = new QSpinBox(this);
        spin->setRange(from, to);
        spin->setValue(value);
        row->addWidget(Theme::caption(name, this));
        row->addWidget(spin, 1);
        return spin;
    };
    minSpin = addSpin("Min", -999999, 999999, 1);
    maxSpin = addSpin("Max", -999999, 999999, 100);
    countSpin = addSpin("Count", 1, 1000, 10);
    layout->addLayout(row);

    resultLabel = new QLabel("–", this);
    resultLabel->setProperty("kind", "panel");
    resultLabel->setAlignment(Qt::AlignCenter);
    resultLabel->setStyleSheet("QLabel { color: #fbbf24; font-size: 38px; font-weight: bold; padding: 10px; }");
    layout->addWidget(resultLabel);

    auto* genBtn = Theme::primaryButton("Generate", this);
    layout->addWidget(genBtn);

    history = new QPlainTextEdit(this);
    history->setReadOnly(true);
    layout->addWidget(history, 1);

    connect(genBtn, &QPushButton::clicked, this, [this] {
        wanted = true;
        kernel->inputEvent(pid);
    });
}

void RandomGenApp::onCpuTick() {
    if (!wanted) return;
    wanted = false;
    int low = minSpin->value(), high = maxSpin->value();
    if (low > high) std::swap(low, high);
    QStringList numbers;
    for (int i = 0; i < countSpin->value(); i++)
        numbers << QString::number(QRandomGenerator::global()->bounded(low, high + 1));
    resultLabel->setText(numbers.last());
    history->appendPlainText(QString("%1 to %2:  %3").arg(low).arg(high).arg(numbers.join(", ")));
}

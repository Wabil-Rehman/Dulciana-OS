#include "alarm_app.h"
#include "../gui/theme.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>

AlarmApp::AlarmApp(QWidget* parent) : OsApp(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(8);
    layout->addWidget(Theme::title("⏰ Alarms", this));

    auto* setRow = new QHBoxLayout;
    timeEdit = new QTimeEdit(QTime::currentTime().addSecs(60), this);
    timeEdit->setDisplayFormat("hh:mm:ss AP");
    timeEdit->setStyleSheet("font-size: 18px;");
    auto* addBtn = Theme::primaryButton("Add Alarm", this);
    setRow->addWidget(timeEdit, 1);
    setRow->addWidget(addBtn);
    layout->addLayout(setRow);

    auto* quickRow = new QHBoxLayout;
    quickRow->addWidget(Theme::caption("Ring in", this));
    const std::pair<const char*, int> quick[] = {{"10 s", 10}, {"1 min", 60}, {"5 min", 300}};
    for (const auto& [text, seconds] : quick) {
        auto* b = Theme::button(text, this);
        connect(b, &QPushButton::clicked, this, [this, s = seconds] { addAlarm(QDateTime::currentDateTime().addSecs(s)); });
        quickRow->addWidget(b);
    }
    quickRow->addStretch();
    layout->addLayout(quickRow);

    alarmList = new QListWidget(this);
    alarmList->setStyleSheet("QListWidget { font-size: 15px; }");
    layout->addWidget(alarmList, 1);

    auto* bottomRow = new QHBoxLayout;
    statusLabel = Theme::status("No active alarms", this);
    auto* removeBtn = Theme::button("Remove selected", this);
    bottomRow->addWidget(statusLabel, 1);
    bottomRow->addWidget(removeBtn);
    layout->addLayout(bottomRow);

    connect(addBtn, &QPushButton::clicked, this, [this] {
        QDateTime due(QDate::currentDate(), timeEdit->time());
        if (due <= QDateTime::currentDateTime()) due = due.addDays(1);   // that time has passed today
        addAlarm(due);
    });
    connect(removeBtn, &QPushButton::clicked, this, [this] {
        delete alarmList->currentItem();
        showCount();
    });
}

void AlarmApp::addAlarm(const QDateTime& due) {
    auto* item = new QListWidgetItem(QString("🔔  %1%2").arg(due.toString("hh:mm:ss AP"),
        due.date() == QDate::currentDate() ? "" : "  (tomorrow)"));
    item->setData(Qt::UserRole, due);
    alarmList->addItem(item);
    showCount();
}

void AlarmApp::onCpuTick() {
    const QDateTime now = QDateTime::currentDateTime();
    for (int i = 0; i < alarmList->count(); i++) {
        QListWidgetItem* item = alarmList->item(i);
        const QDateTime due = item->data(Qt::UserRole).toDateTime();
        if (!due.isValid() || due > now) continue;
        item->setData(Qt::UserRole, QVariant());     // rings once
        const QString time = due.toString("hh:mm:ss AP");
        item->setText("✅  " + time + "  has rung");
        QApplication::beep();
        emit notify("⏰ Alarm", "It is " + time);
        showCount();
    }
}

void AlarmApp::showCount() {
    int active = 0;
    for (int i = 0; i < alarmList->count(); i++) {
        if (alarmList->item(i)->data(Qt::UserRole).isValid()) active++;
    }
    Theme::setStatus(statusLabel, active == 0 ? QString("No active alarms")
                                              : QString("%1 active").arg(active));
}

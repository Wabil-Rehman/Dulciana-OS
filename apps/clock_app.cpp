#include "clock_app.h"
#include "../gui/theme.h"
#include <QPainter>
#include <cmath>

ClockApp::ClockApp(QWidget* parent) : OsApp(parent), now(QDateTime::currentDateTime()) {
    setMinimumSize(240, 280);
}

void ClockApp::onCpuTick() {
    now = QDateTime::currentDateTime();
    update();
}

void ClockApp::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // The analog face on top, the digital time and the date below it
    const int textHeight = 92;
    const QRectF top(0, 0, width(), height() - textHeight);
    const double r = qMin(top.width(), top.height()) / 2 - 16;
    const QPointF c = top.center() + QPointF(0, 4);
    auto at = [&](double turns, double radius) {
        const double a = turns * 2 * M_PI;
        return c + QPointF(std::sin(a), -std::cos(a)) * radius;
    };

    p.setPen(QPen(QColor(138, 109, 32), 2));
    p.setBrush(Theme::FIELD);
    p.drawEllipse(c, r, r);
    for (int i = 0; i < 60; i++) {
        const bool hour = i % 5 == 0;
        p.setPen(QPen(hour ? Theme::GOLD_LIGHT : QColor(110, 90, 40), hour ? 2.5 : 1));
        p.drawLine(at(i / 60.0, r - (hour ? 12 : 6)), at(i / 60.0, r - 3));
    }

    const QTime t = now.time();
    const double seconds = t.second(), minutes = t.minute() + seconds / 60, hours = t.hour() % 12 + minutes / 60;
    auto hand = [&](double turns, double length, double width, const QColor& color) {
        p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(at(turns + 0.5, r * 0.08), at(turns, r * length));
    };
    hand(hours / 12, 0.52, 5, Theme::TEXT);
    hand(minutes / 60, 0.76, 3.5, Theme::TEXT);
    hand(seconds / 60, 0.84, 1.5, Theme::GOLD);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::GOLD);
    p.drawEllipse(c, 5, 5);

    const QRect text(0, height() - textHeight, width(), textHeight);
    p.setFont(Theme::font(38, true));
    p.setPen(Theme::GOLD_LIGHT);
    p.drawText(text.adjusted(0, 6, 0, -36), Qt::AlignCenter, t.toString("hh:mm:ss"));
    p.setFont(Theme::font(15));
    p.setPen(Theme::MUTED);
    p.drawText(text.adjusted(0, 54, 0, -8), Qt::AlignCenter, now.date().toString("dddd, d MMMM yyyy"));
}

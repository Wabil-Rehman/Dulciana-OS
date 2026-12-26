// ============================================================================
// Dulciana OS - Theme
// All colours and widget styles in one place, so every app looks the same.
// ============================================================================
#ifndef THEME_H
#define THEME_H

#include "../kernel/pcb.h"
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QVariant>

namespace Theme {

// Surfaces, from back to front
const QColor WINDOW(26, 20, 8);
const QColor FIELD(20, 16, 10);
const QColor BORDER(90, 74, 24);
// Text
const QColor TEXT(254, 243, 199);
const QColor MUTED(184, 160, 128);
// Accent
const QColor GOLD(245, 158, 11);
const QColor GOLD_LIGHT(251, 191, 36);
// Meaning
const QColor GOOD(74, 200, 100);
const QColor BAD(239, 90, 80);

QIcon programIcon();

// The style sheet of the whole program. Widgets pick a look with the dynamic
// property "kind", which the helpers below set.
QString styleSheet();

QLabel* title(const QString& text, QWidget* parent);
QLabel* caption(const QString& text, QWidget* parent);           // small text above a field
QLabel* status(const QString& text, QWidget* parent);            // result line of an app
void setStatus(QLabel* label, const QString& text, const char* kind = "status");  // "status", "good", "bad"

QPushButton* button(const QString& text, QWidget* parent);         // plain
QPushButton* primaryButton(const QString& text, QWidget* parent);  // the main action
QPushButton* dangerButton(const QString& text, QWidget* parent);   // deletes or kills

QColor stateColor(ProcessState state);
QFont font(int pixelSize, bool bold = false);   // for widgets that paint themselves

} // namespace Theme

#endif // THEME_H

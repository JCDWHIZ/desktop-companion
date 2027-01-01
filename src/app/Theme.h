#pragma once

#include <QFrame>
#include <QString>

class QApplication;
class QLabel;
class QVBoxLayout;
class QWidget;

// "Visor Glass & Slate Chassis" — a cohesive dark aesthetic derived from the
// 3D companion robot's own shader palette (slate shell, deep visor glass, and
// soft cyan eye accents) paired with Windows 11 DWM chrome.
namespace Theme {

void install(QApplication& app);

// Applies dark title bar, rounded corners, and matching caption/border colors
// on Windows 11. Safe no-op elsewhere.
void styleWindow(QWidget* window);

// Creates a compact header row with the robot's custom-painted visor badge,
// title, subtitle, and optional trailing widget (e.g., pill badge or buttons).
QWidget* makeHeader(const QString& title, const QString& subtitle, QWidget* trailing = nullptr);

// Creates a rounded elevated card container with an optional uppercase eyebrow
// label. Caller adds content to `outLayout`.
QFrame* makeCard(const QString& sectionTitle, QVBoxLayout** outLayout, QLabel** outTitle = nullptr);

// Convenience helper for assigning a QSS dynamic property and re-polishing.
void setRole(QWidget* widget, const char* role);
void setAccent(QWidget* widget, const char* accent);

} // namespace Theme

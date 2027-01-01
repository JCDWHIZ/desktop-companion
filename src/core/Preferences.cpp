#include "core/Preferences.h"

#include "character/RobotRig.h"

#include <QSettings>

#include <algorithm>
#include <cmath>

Preferences Preferences::load()
{
    const QSettings settings;
    const Preferences standard;
    Preferences p;
    const auto flag = [&settings](const char* key, bool fallback) {
        return settings.value(QLatin1StringView(key), fallback).toBool();
    };
    p.size = static_cast<Size>(std::clamp(
        settings.value(QStringLiteral("companion/size"), static_cast<int>(standard.size)).toInt(), 0, 3));
    p.sleepAfterMinutes = std::clamp(
        settings.value(QStringLiteral("companion/sleepAfterMinutes"), standard.sleepAfterMinutes).toInt(), 0, 24 * 60);
    p.quiet = flag("companion/quiet", standard.quiet);
    p.reactToTyping = flag("reactions/typing", standard.reactToTyping);
    p.reactToNotifications = flag("reactions/notifications", standard.reactToNotifications);
    p.reactToPower = flag("reactions/power", standard.reactToPower);
    p.appAwareness = flag("privacy/appAwareness", standard.appAwareness);
    p.deniedApps = settings.value(QStringLiteral("privacy/deniedApps")).toStringList();
    return p;
}

void Preferences::save() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("companion/size"), static_cast<int>(size));
    settings.setValue(QStringLiteral("companion/sleepAfterMinutes"), sleepAfterMinutes);
    settings.setValue(QStringLiteral("companion/quiet"), quiet);
    settings.setValue(QStringLiteral("reactions/typing"), reactToTyping);
    settings.setValue(QStringLiteral("reactions/notifications"), reactToNotifications);
    settings.setValue(QStringLiteral("reactions/power"), reactToPower);
    settings.setValue(QStringLiteral("privacy/appAwareness"), appAwareness);
    settings.setValue(QStringLiteral("privacy/deniedApps"), deniedApps);
}

double Preferences::unit() const noexcept
{
    switch (size) {
    case Size::Tiny: return 25;
    case Size::Small: return 32;
    case Size::Medium: return 41;
    case Size::Large: return 57;
    }
    return 32;
}

int Preferences::windowWidth() const noexcept { return static_cast<int>(std::lround(unit() * robot::View::width)); }
int Preferences::windowHeight() const noexcept { return static_cast<int>(std::lround(unit() * robot::View::height)); }
double Preferences::scale() const noexcept { return unit() / 32; }

std::vector<std::string> Preferences::deniedList() const
{
    std::vector<std::string> list;
    list.reserve(static_cast<std::size_t>(deniedApps.size()));
    for (const auto& app : deniedApps) list.push_back(app.toStdString());
    return list;
}

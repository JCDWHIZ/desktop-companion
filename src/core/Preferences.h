#pragma once

#include <QStringList>

#include <string>
#include <vector>

// Everything the user can choose. Plain values; stored with QSettings.
struct Preferences {
    enum class Size { Tiny, Small, Medium, Large };

    Size size{Size::Small};
    int sleepAfterMinutes{10};      // 0 = never by himself
    bool quiet{false};
    bool reactToTyping{true};
    bool reactToNotifications{true};
    bool reactToPower{true};
    bool appAwareness{false};       // privacy level 1; only ever on by choice
    QStringList deniedApps;

    [[nodiscard]] static Preferences load();
    void save() const;

    // Logical pixels per model unit; he is about 4.4 units tall.
    [[nodiscard]] double unit() const noexcept;
    [[nodiscard]] int windowWidth() const noexcept;
    [[nodiscard]] int windowHeight() const noexcept;
    // Relative to the default size.
    [[nodiscard]] double scale() const noexcept;
    [[nodiscard]] std::vector<std::string> deniedList() const;
    [[nodiscard]] int privacyLevel() const noexcept { return appAwareness ? 1 : 0; }

    friend bool operator==(const Preferences&, const Preferences&) = default;
};

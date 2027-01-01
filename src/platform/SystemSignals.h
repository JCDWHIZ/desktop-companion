#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

// Snapshots of ambient system state. Nothing here can see what is typed, read
// or shown: only counters, flags and, when asked for explicitly, the file name
// of the program in front.
class SystemSignals {
public:
    // Positions are physical screen pixels.
    struct Area { int left{}, top{}, right{}, bottom{}; };
    struct Point { int x{}, y{}; };
    struct Pointer { int x{}, y{}; bool buttonDown{}; };
    struct Power {
        bool hasBattery{};
        bool pluggedIn{};
        int percent{-1};            // -1 when unknown
    };

    virtual ~SystemSignals() = default;

    // Time of the last input of any kind, in wrapping milliseconds.
    [[nodiscard]] virtual std::uint32_t lastInputTick() const noexcept = 0;
    [[nodiscard]] virtual Pointer pointer() const noexcept = 0;
    [[nodiscard]] virtual Power power() const noexcept = 0;
    // Where a notification banner is showing, if one is. Its content is never
    // looked at.
    [[nodiscard]] virtual std::optional<Area> notificationArea() const noexcept = 0;
    // Roughly where text is being entered: the text cursor if the program in
    // front reports one, otherwise the pointer or the middle of its window.
    // A position only, never what is written there.
    [[nodiscard]] virtual std::optional<Point> writingPlace() const noexcept = 0;
    // Full-screen apps, games and presentations.
    [[nodiscard]] virtual bool isUserBusy() const noexcept = 0;
    // File name such as "Code.exe", or empty. Call only with the user's consent.
    [[nodiscard]] virtual std::string foregroundExecutable() const = 0;
};

[[nodiscard]] std::unique_ptr<SystemSignals> createSystemSignals();

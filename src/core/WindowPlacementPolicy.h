#pragma once

#include <cstddef>
#include <optional>
#include <vector>

struct WindowPlacementRect {
    int x{};
    int y{};
    int width{};
    int height{};
};

[[nodiscard]] std::size_t selectBestScreen(
    const WindowPlacementRect& window,
    const std::vector<WindowPlacementRect>& availableScreens,
    std::size_t fallbackScreenIndex = 0) noexcept;

[[nodiscard]] WindowPlacementRect clampWindowToScreen(
    WindowPlacementRect window,
    const WindowPlacementRect& availableScreen,
    int margin) noexcept;

// Stands the window on the lower edge of the screen's working area. `overlap`
// is the strip below the character's feet that may cover the taskbar.
[[nodiscard]] WindowPlacementRect placeOnGround(
    WindowPlacementRect window,
    const WindowPlacementRect& availableScreen,
    int overlap) noexcept;

// Where the middle of `body` has to go so that `obstacle` no longer covers it:
// the nearer side with at least `room` pixels to the screen edge. Empty when he
// is not in the way or there is nowhere to go.
[[nodiscard]] std::optional<int> stepAside(
    const WindowPlacementRect& body,
    const WindowPlacementRect& obstacle,
    const WindowPlacementRect& availableScreen,
    int gap, int room) noexcept;

#include "core/WindowPlacementPolicy.h"

#include <algorithm>
#include <cstdint>

namespace {
[[nodiscard]] std::int64_t intersectionArea(const WindowPlacementRect& first,
                                             const WindowPlacementRect& second) noexcept
{
    const auto left = std::max(first.x, second.x);
    const auto top = std::max(first.y, second.y);
    const auto right = std::min(first.x + first.width, second.x + second.width);
    const auto bottom = std::min(first.y + first.height, second.y + second.height);

    if (right <= left || bottom <= top) {
        return 0;
    }

    return static_cast<std::int64_t>(right - left) * (bottom - top);
}
} // namespace

std::size_t selectBestScreen(const WindowPlacementRect& window,
                             const std::vector<WindowPlacementRect>& availableScreens,
                             std::size_t fallbackScreenIndex) noexcept
{
    if (availableScreens.empty()) {
        return 0;
    }

    std::size_t bestScreen = fallbackScreenIndex < availableScreens.size()
        ? fallbackScreenIndex
        : 0;
    std::int64_t bestArea = 0;

    for (std::size_t index = 0; index < availableScreens.size(); ++index) {
        const auto area = intersectionArea(window, availableScreens[index]);
        if (area > bestArea) {
            bestArea = area;
            bestScreen = index;
        }
    }

    return bestScreen;
}

WindowPlacementRect clampWindowToScreen(WindowPlacementRect window,
                                        const WindowPlacementRect& availableScreen,
                                        int margin) noexcept
{
    const auto safeMargin = std::max(margin, 0);
    const auto minimumX = availableScreen.x + safeMargin;
    const auto minimumY = availableScreen.y + safeMargin;
    const auto usableWidth = std::max(availableScreen.width - (2 * safeMargin), 0);
    const auto usableHeight = std::max(availableScreen.height - (2 * safeMargin), 0);

    const auto maximumX = minimumX + std::max(usableWidth - window.width, 0);
    const auto maximumY = minimumY + std::max(usableHeight - window.height, 0);

    window.x = std::clamp(window.x, minimumX, maximumX);
    window.y = std::clamp(window.y, minimumY, maximumY);
    return window;
}

WindowPlacementRect placeOnGround(WindowPlacementRect window,
                                  const WindowPlacementRect& availableScreen,
                                  int overlap) noexcept
{
    window = clampWindowToScreen(window, availableScreen, 0);
    window.y = availableScreen.y + availableScreen.height - window.height + overlap;
    return window;
}

std::optional<int> stepAside(const WindowPlacementRect& body,
                             const WindowPlacementRect& obstacle,
                             const WindowPlacementRect& availableScreen,
                             int gap, int room) noexcept
{
    if (intersectionArea(body, obstacle) == 0) {
        return std::nullopt;
    }

    const auto half = body.width / 2, middle = body.x + half;
    const auto left = obstacle.x - gap - half;
    const auto right = obstacle.x + obstacle.width + gap + half;
    const bool leftFits = left - room >= availableScreen.x;
    const bool rightFits = right + room <= availableScreen.x + availableScreen.width;
    if (leftFits && (!rightFits || middle - left <= right - middle)) {
        return left;
    }
    return rightFits ? std::optional{right} : std::nullopt;
}

// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "core/WindowPlacementPolicy.h"

#include <cassert>
#include <iostream>
#include <vector>

int main()
{
    const std::vector<WindowPlacementRect> screens{
        {0, 0, 1920, 1040},
        {-1600, 0, 1600, 900},
    };

    assert(selectBestScreen({-1500, 100, 260, 300}, screens) == 1);
    assert(selectBestScreen({3000, 100, 260, 300}, screens) == 0);

    const auto clampedRight = clampWindowToScreen(
        {3000, 100, 260, 300}, screens[0], 20);
    assert(clampedRight.x == 1640);
    assert(clampedRight.y == 100);

    const auto clampedNegative = clampWindowToScreen(
        {-2000, -20, 260, 300}, screens[1], 20);
    assert(clampedNegative.x == -1580);
    assert(clampedNegative.y == 20);

    const auto oversized = clampWindowToScreen(
        {500, 500, 2000, 1200}, screens[0], 20);
    assert(oversized.x == 20);
    assert(oversized.y == 20);

    const auto grounded = placeOnGround({3000, 100, 173, 237}, screens[0], 6);
    assert(grounded.x == 1747);
    assert(grounded.y == 809);
    assert(placeOnGround({-1500, -400, 173, 237}, screens[1], 0).y == 663);

    // A notification banner in the lower right corner.
    const WindowPlacementRect banner{1524, 880, 396, 160};
    assert(!stepAside({300, 900, 84, 140}, banner, screens[0], 16, 86));
    assert(!stepAside({1600, 700, 84, 140}, banner, screens[0], 16, 86));
    assert(stepAside({1700, 900, 84, 140}, banner, screens[0], 16, 86) == 1524 - 16 - 42);
    assert(stepAside({380, 900, 84, 140}, {0, 880, 400, 160}, screens[0], 16, 86) == 400 + 16 + 42);
    assert(!stepAside({500, 900, 84, 140}, {0, 880, 1920, 160}, screens[0], 16, 86));

    std::cout << "WindowPlacementPolicyTests passed\n";
    return 0;
}

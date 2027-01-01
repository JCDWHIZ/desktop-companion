#pragma once

#include "character/RobotAnimator.h"

#include <vector>

namespace robot {

// Decides whether a new frame would look any different from the last one drawn.
//
// Drawing costs far more than animating, and much of the time he only breathes:
// a pixel or two of travel per second. Movement is always measured against the
// frame that is on screen, so small steps add up and never get lost.
class RedrawGate final {
public:
    // The furthest anything may be from where it belongs, in physical pixels.
    static constexpr float tolerance = 0.3f;

    // True if the state is worth drawing, which then counts as drawn.
    [[nodiscard]] bool admit(const RobotAnimator& animator, float pixelsPerUnit);
    // Draw the next state whatever it looks like.
    void reset() noexcept { drawn_ = false; }

private:
    [[nodiscard]] bool bodyMoved(const Skeleton& now, float limit) const noexcept;
    [[nodiscard]] bool faceMoved(const Pose& now, float limit) const noexcept;
    [[nodiscard]] bool effectsMoved(const std::vector<FxQuad>& now, float limit) const noexcept;

    bool drawn_{false};
    float pixelsPerUnit_{};
    Skeleton skeleton_;
    Pose pose_;
    std::vector<FxQuad> effects_;
};

} // namespace robot

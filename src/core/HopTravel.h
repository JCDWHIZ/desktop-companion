#pragma once

#include <algorithm>
#include <cmath>

// Getting about on the ground in small hops. The window only moves while his
// feet are in the air, so both the window and the animation use these times.
namespace HopTiming {
inline constexpr float period = 0.44f, liftOff = 0.13f, touchDown = 0.35f;
}

class HopTravel final {
public:
    HopTravel() = default;
    // Logical pixels; `scale` is relative to the default size.
    HopTravel(float from, float to, float scale) noexcept
        : from_(from), to_(to),
          hops_(std::max(1, static_cast<int>(std::ceil(std::fabs(to - from) / (135 * scale))))) {}

    [[nodiscard]] float duration() const noexcept { return static_cast<float>(hops_) * HopTiming::period; }
    [[nodiscard]] float at(float time) const noexcept
    {
        if (time <= 0) return from_;
        if (time >= duration()) return to_;
        const float hop = std::floor(time / HopTiming::period);
        const float s = std::clamp((time - hop * HopTiming::period - HopTiming::liftOff)
                                   / (HopTiming::touchDown - HopTiming::liftOff), 0.0f, 1.0f);
        return from_ + (to_ - from_) * (hop + s * s * (3 - 2 * s)) / static_cast<float>(hops_);
    }

private:
    float from_{}, to_{};
    int hops_{1};
};

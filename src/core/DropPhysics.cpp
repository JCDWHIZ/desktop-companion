#include "core/DropPhysics.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float freeFall = 0.34f;       // seconds before the parachute bites
constexpr float driftDecay = 1.6f;
}

DropPlan::DropPlan(DropStyle style, float height, float sidewaysSpeed, float scale) noexcept
    : style_(style), height_(std::max(height, 0.0f)), gravity_(1500 * scale), drift_(sidewaysSpeed)
{
    if (style == DropStyle::Parachute) {
        // Slow enough to enjoy, bounded so that a tall screen is not a wait.
        const float fallen = gravity_ * freeFall * freeFall / 2;
        const float rest = std::max(height_ - fallen, 0.0f);
        terminal_ = std::max(120 * scale, rest / 3.4f);
        // Solve heightAt(duration) = 0 numerically: the easing has no inverse.
        float low = 0, high = 30;
        duration_ = high;
        for (int i = 0; i < 40; ++i) {
            const float middle = (low + high) / 2;
            (heightAt(middle) > 0 ? low : high) = middle;
        }
        duration_ = high;
    } else {
        // A flip starts with a small jump, which also buys time to rotate.
        launch_ = style == DropStyle::Flip ? 330 * scale : 0;
        duration_ = (launch_ + std::sqrt(launch_ * launch_ + 2 * gravity_ * height_)) / gravity_;
    }
}

float DropPlan::heightAt(float time) const noexcept
{
    if (time <= 0) return height_;
    if (time >= duration_ && duration_ > 0) return 0;
    if (style_ != DropStyle::Parachute) return height_ + launch_ * time - gravity_ * time * time / 2;

    if (time <= freeFall) return height_ - gravity_ * time * time / 2;
    // Speed eases from the free-fall speed to the terminal speed.
    constexpr float brake = 5.5f;
    const float t = time - freeFall, fast = gravity_ * freeFall;
    const float fallen = gravity_ * freeFall * freeFall / 2;
    return height_ - fallen - terminal_ * t - (fast - terminal_) * (1 - std::exp(-brake * t)) / brake;
}

float DropPlan::sidewaysAt(float time) const noexcept
{
    return drift_ * (1 - std::exp(-driftDecay * std::max(time, 0.0f))) / driftDecay;
}

DropStyle chooseDropStyle(float height, float scale, float chance) noexcept
{
    if (height < 70 * scale) return DropStyle::Hop;
    if (height < 230 * scale) return DropStyle::Flip;
    return chance < 0.6f ? DropStyle::Parachute : DropStyle::Flip;
}

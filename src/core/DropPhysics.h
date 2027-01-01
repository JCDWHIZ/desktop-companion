#pragma once

// Motion of the companion's window between being let go and touching the
// ground. Heights are logical pixels above the ground; time is in seconds.
enum class DropStyle { Hop, Flip, Parachute };

class DropPlan final {
public:
    DropPlan() = default;
    // `scale` is the companion's height relative to the 140 px default, so a
    // bigger robot also falls at a believable speed.
    DropPlan(DropStyle style, float height, float sidewaysSpeed, float scale) noexcept;

    [[nodiscard]] DropStyle style() const noexcept { return style_; }
    [[nodiscard]] float duration() const noexcept { return duration_; }
    [[nodiscard]] float heightAt(float time) const noexcept;
    [[nodiscard]] float sidewaysAt(float time) const noexcept;

private:
    DropStyle style_{DropStyle::Hop};
    float height_{}, gravity_{}, launch_{}, terminal_{}, drift_{}, duration_{};
};

// `chance` is a uniform random number in [0, 1).
[[nodiscard]] DropStyle chooseDropStyle(float height, float scale, float chance) noexcept;

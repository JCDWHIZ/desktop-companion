#pragma once

#include "animation/AnimationClip.h"

enum class AnimationPriority {
    Ambient,
    State,
    Manual,
    Critical,
};

struct AnimationRequest {
    AnimationClip clip{AnimationClip::Neutral};
    AnimationPriority priority{AnimationPriority::Ambient};
    bool interruptible{true};
    AnimationClip fallback{AnimationClip::Neutral};
};

class AnimationController final {
public:
    [[nodiscard]] AnimationClip activeClip() const noexcept;
    [[nodiscard]] AnimationRequest activeRequest() const noexcept;

    [[nodiscard]] bool request(AnimationRequest request) noexcept;
    [[nodiscard]] bool completeCurrent() noexcept;
    void force(AnimationRequest request) noexcept;

private:
    AnimationRequest activeRequest_{};
};

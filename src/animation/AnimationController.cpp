#include "animation/AnimationController.h"

AnimationClip AnimationController::activeClip() const noexcept
{
    return activeRequest_.clip;
}

AnimationRequest AnimationController::activeRequest() const noexcept
{
    return activeRequest_;
}

bool AnimationController::request(AnimationRequest request) noexcept
{
    if (request.clip == activeRequest_.clip) {
        return false;
    }

    if (!activeRequest_.interruptible && request.priority <= activeRequest_.priority) {
        return false;
    }

    activeRequest_ = request;
    return true;
}

bool AnimationController::completeCurrent() noexcept
{
    if (activeRequest_.fallback == activeRequest_.clip) {
        return false;
    }

    activeRequest_ = {
        activeRequest_.fallback,
        AnimationPriority::Ambient,
        true,
        AnimationClip::Neutral,
    };
    return true;
}

void AnimationController::force(AnimationRequest request) noexcept
{
    activeRequest_ = request;
}

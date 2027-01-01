// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "animation/AnimationController.h"

#include <cassert>
#include <iostream>

int main()
{
    AnimationController controller;
    assert(controller.activeClip() == AnimationClip::Neutral);

    assert(controller.request({AnimationClip::Idle, AnimationPriority::Ambient,
                               true, AnimationClip::Neutral}));
    assert(controller.request({AnimationClip::Wave, AnimationPriority::Manual,
                               false, AnimationClip::Idle}));
    assert(!controller.request({AnimationClip::Drowsy, AnimationPriority::Ambient,
                                true, AnimationClip::Neutral}));
    assert(controller.request({AnimationClip::Sleep, AnimationPriority::Critical,
                               true, AnimationClip::Neutral}));
    assert(controller.completeCurrent());
    assert(controller.activeClip() == AnimationClip::Neutral);

    controller.force({AnimationClip::Wake, AnimationPriority::State,
                      true, AnimationClip::Idle});
    assert(controller.activeClip() == AnimationClip::Wake);
    assert(controller.completeCurrent());
    assert(controller.activeClip() == AnimationClip::Idle);

    std::cout << "AnimationControllerTests passed\n";
    return 0;
}

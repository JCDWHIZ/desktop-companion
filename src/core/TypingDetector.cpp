#include "core/TypingDetector.h"

#include <cmath>

using namespace std::chrono_literals;

void TypingDetector::add(const Sample& sample, std::chrono::steady_clock::time_point now) noexcept
{
    if (hasPrevious_) {
        const bool input = sample.lastInputTick != previous_.lastInputTick;
        const bool pointer = sample.pointerX != previous_.pointerX || sample.pointerY != previous_.pointerY
            || sample.pointerButtonDown || previous_.pointerButtonDown;
        const float seconds = std::chrono::duration<float>(now - previousAt_).count();
        const float blend = 1 - std::exp(-seconds / 1.2f);
        const bool key = input && !pointer;
        level_ += ((key ? 1.0f : 0.0f) - level_) * blend;
        if (key) lastKeyAt_ = now;
        // Starting takes sustained input; stopping takes a real pause.
        if (!typing_) typing_ = level_ > 0.62f;
        else if (now - lastKeyAt_ > 2s) typing_ = false;
    }
    previous_ = sample;
    previousAt_ = now;
    hasPrevious_ = true;
}

#pragma once

#include <chrono>
#include <cstdint>

// Infers that the user is probably typing without ever seeing a key.
//
// Windows reports only *when* the last input of any kind happened. If that
// time advances while the pointer stays put and no mouse button is down, the
// input was most likely the keyboard. No hook is installed and nothing about
// which keys were pressed is available here, by design. Long scrolling looks
// the same, which is an accepted inaccuracy.
class TypingDetector final {
public:
    struct Sample {
        std::uint32_t lastInputTick{};
        int pointerX{};
        int pointerY{};
        bool pointerButtonDown{};
    };

    // Call at a steady rate of a few times per second.
    void add(const Sample& sample, std::chrono::steady_clock::time_point now) noexcept;
    void reset() noexcept { *this = {}; }

    [[nodiscard]] bool isTyping() const noexcept { return typing_; }
    // 0 when paused, 1 when input arrives in every sample.
    [[nodiscard]] float intensity() const noexcept { return level_; }

private:
    Sample previous_{};
    bool hasPrevious_{false};
    bool typing_{false};
    float level_{};
    std::chrono::steady_clock::time_point previousAt_{};
    std::chrono::steady_clock::time_point lastKeyAt_{};
};

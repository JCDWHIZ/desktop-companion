#pragma once

#include <chrono>

namespace CompanionConfig {

inline constexpr auto behaviorTick = std::chrono::milliseconds{250};
inline constexpr auto typingTick = std::chrono::milliseconds{125};
inline constexpr auto awarenessTick = std::chrono::milliseconds{1000};
inline constexpr auto greetingDuration = std::chrono::milliseconds{3400};
inline constexpr auto wakeActivityWindow = std::chrono::seconds{2};
inline constexpr auto drowsyDuration = std::chrono::seconds{3};
// Long enough to push up out of bed, stand and finish a stretch.
inline constexpr auto wakeDuration = std::chrono::milliseconds{4700};
// Long enough for the superhero landing and getting up from it.
inline constexpr auto landingDuration = std::chrono::milliseconds{2200};

// Part of the strip below his feet that overlaps the taskbar, in model units.
inline constexpr double groundOverlap = 0.17;

// His outline in model units, for telling whether something covers him.
inline constexpr double bodyHalfWidth = 1.35;
inline constexpr double bodyHeight = 4.4;
inline constexpr double headHeight = 3.25;     // of its middle, above the window's lower edge
inline constexpr int bannerGap = 14;           // pixels between him and a notification

} // namespace CompanionConfig

#pragma once

#include <array>
#include <optional>
#include <string_view>

enum class AnimationClip {
    Neutral,
    Idle,
    Wave,
    Drowsy,
    Sleep,
    Wake,
    Read,
    Relax,
    Type,
    CheckWatch,
    Alert,
    Charge,
    LowBattery,
    LookOver,
    ThumbsUp,
    HopAside,
    Held,
    FallHop,
    FallFlip,
    FallParachute,
    LandSoft,
    LandHero,
};

inline constexpr std::array<std::string_view, 22> animationClipNames{
    "neutral", "idle", "wave", "drowsy", "sleep", "wake", "read", "relax", "type", "watch",
    "alert", "charge", "lowbattery", "look", "thumbsup", "hops", "held", "hop", "flip", "parachute", "land", "hero",
};

constexpr std::string_view toString(AnimationClip clip) noexcept
{
    return animationClipNames[static_cast<std::size_t>(clip)];
}

constexpr std::optional<AnimationClip> animationClipFromName(std::string_view name) noexcept
{
    for (std::size_t i = 0; i < animationClipNames.size(); ++i) {
        if (animationClipNames[i] == name) return static_cast<AnimationClip>(i);
    }
    return std::nullopt;
}

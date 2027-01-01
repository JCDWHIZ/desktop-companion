#pragma once

#include <array>
#include <cstddef>
#include <string_view>

enum class CompanionState {
    Waving,
    Idle,
    Drowsy,
    Sleeping,
    Waking,
    Reading,
    Relaxing,
    Typing,
    CheckingWatch,
    Alerted,
    Charging,
    LowBattery,
    LookingOver,
    Approving,
    SteppingAside,
    Held,
    Falling,
    Landing,
};

inline constexpr std::array<std::string_view, 18> companionStateNames{
    "waving", "idle", "drowsy", "sleeping", "waking", "reading", "relaxing", "typing",
    "checking-watch", "alerted", "charging", "low-battery", "looking-over", "approving", "stepping-aside", "held", "falling", "landing",
};

constexpr std::string_view toString(CompanionState state) noexcept
{
    return companionStateNames[static_cast<std::size_t>(state)];
}

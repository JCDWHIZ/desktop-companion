#pragma once

#include "behavior/CompanionState.h"

#include <array>
#include <chrono>

// What an action is allowed to do. Kept as data so that routines can be tuned
// without touching the engine.
struct ActionSpec {
    CompanionState state;
    int priority;                         // higher may interrupt lower
    std::chrono::milliseconds shortest;   // a duration is drawn from this range
    std::chrono::milliseconds longest;
    std::chrono::seconds cooldown;        // before it may start by itself again
    float weight;                         // likelihood as a spontaneous routine; 0 = never
};

namespace ActionPriority {
inline constexpr int Ambient = 0, Reaction = 10, Greeting = 20, Physical = 100;
}

// Reactions leave him a second to get out of his chair first.
inline constexpr std::array actionCatalog{
    ActionSpec{CompanionState::Reading, ActionPriority::Ambient,
               std::chrono::seconds{35}, std::chrono::seconds{80}, std::chrono::minutes{4}, 3.0f},
    ActionSpec{CompanionState::Relaxing, ActionPriority::Ambient,
               std::chrono::seconds{25}, std::chrono::seconds{55}, std::chrono::minutes{3}, 2.0f},
    ActionSpec{CompanionState::CheckingWatch, ActionPriority::Ambient,
               std::chrono::milliseconds{3600}, std::chrono::milliseconds{3600}, std::chrono::minutes{8}, 1.2f},
    ActionSpec{CompanionState::Typing, ActionPriority::Ambient,
               std::chrono::seconds{90}, std::chrono::seconds{150}, std::chrono::seconds{75}, 0.0f},
    // Keeping the user company while they type; see considerCompany().
    ActionSpec{CompanionState::LookingOver, ActionPriority::Ambient,
               std::chrono::milliseconds{2400}, std::chrono::milliseconds{3300}, std::chrono::seconds{0}, 0.0f},
    ActionSpec{CompanionState::Approving, ActionPriority::Ambient,
               std::chrono::milliseconds{3700}, std::chrono::milliseconds{3700}, std::chrono::seconds{0}, 0.0f},
    ActionSpec{CompanionState::Alerted, ActionPriority::Reaction,
               std::chrono::milliseconds{3900}, std::chrono::milliseconds{3900}, std::chrono::seconds{45}, 0.0f},
    ActionSpec{CompanionState::Charging, ActionPriority::Reaction,
               std::chrono::milliseconds{4300}, std::chrono::milliseconds{4300}, std::chrono::seconds{20}, 0.0f},
    ActionSpec{CompanionState::LowBattery, ActionPriority::Reaction + 1,
               std::chrono::milliseconds{6100}, std::chrono::milliseconds{6100}, std::chrono::minutes{5}, 0.0f},
};

constexpr const ActionSpec* findAction(CompanionState state) noexcept
{
    for (const auto& action : actionCatalog) {
        if (action.state == state) return &action;
    }
    return nullptr;
}

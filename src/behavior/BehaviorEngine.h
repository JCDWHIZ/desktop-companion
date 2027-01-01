#pragma once

#include "behavior/ActionCatalog.h"
#include "behavior/CompanionState.h"

#include <array>
#include <chrono>
#include <deque>
#include <random>

// Decides what the companion does. Knows nothing about Qt, Windows or how
// anything looks: it turns permitted signals into semantic states.
class BehaviorEngine final {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    struct Settings {
        std::chrono::milliseconds greetingDuration;
        std::chrono::seconds sleepAfter;
        std::chrono::seconds wakeActivityWindow;
        std::chrono::seconds drowsyDuration;
        std::chrono::milliseconds wakeDuration;
        std::chrono::milliseconds landingDuration{1700};
        bool spontaneousRoutines{false};
        unsigned seed{1};
    };

    enum class Command {
        Wave, Sleep, Wake, Read, Relax, CheckWatch,
        MorningRoutine,     // asleep, then wake, check the time and greet
        PickUp, Drop, Land,
        StepAside, Arrive,  // hop out of the way of something, or back
    };

    // Things that happened. Low-value repeats are merged and stale ones dropped.
    enum class Event { Notification, ChargerConnected, BatteryLow };

    // Broad hint about what the user is doing. Only shifts probabilities.
    enum class Mood { None, Working, Watching, Focus };

    explicit BehaviorEngine(Settings settings, TimePoint startedAt = Clock::now());

    [[nodiscard]] CompanionState state() const noexcept { return state_; }
    [[nodiscard]] bool update(std::chrono::seconds systemIdleFor, TimePoint now = Clock::now());
    [[nodiscard]] bool handleCommand(Command command, TimePoint now = Clock::now());

    void post(Event event, TimePoint now = Clock::now());
    void setQuiet(bool quiet) noexcept { quiet_ = quiet; }
    void setTyping(bool typing, TimePoint now = Clock::now());
    void setMood(Mood mood) noexcept { mood_ = mood; }
    // Zero disables automatic sleep.
    void setSleepAfter(std::chrono::seconds sleepAfter) noexcept { settings_.sleepAfter = sleepAfter; }

private:
    struct Pending { Event event; TimePoint at; };

    void transitionTo(CompanionState next, TimePoint now);
    void finishTimedState(TimePoint now);
    void handleEvents(TimePoint now);
    void considerSleep(std::chrono::seconds idle, TimePoint now);
    void considerTyping(TimePoint now);
    void considerCompany(TimePoint now);
    void considerRoutine(TimePoint now);
    [[nodiscard]] bool isAmbient() const noexcept;
    [[nodiscard]] bool isCoolingDown(const ActionSpec& action, TimePoint now) const noexcept;
    [[nodiscard]] bool isQuiet() const noexcept { return quiet_ || mood_ == Mood::Focus; }
    [[nodiscard]] double random(double low, double high);

    static constexpr std::size_t maxPending = 4;

    Settings settings_;
    CompanionState state_{CompanionState::Waving};
    TimePoint stateEnteredAt_;
    std::chrono::milliseconds stateDuration_{};
    bool wakesOnActivity_{false};
    bool morning_{false};
    bool quiet_{false};
    bool typing_{false};
    TimePoint typingChangedAt_;
    TimePoint nextCompany_;
    int looksSinceApproval_{0};
    std::chrono::milliseconds typingLeft_{};     // to return to after looking over
    Mood mood_{Mood::None};
    std::deque<Pending> pending_;
    std::array<TimePoint, actionCatalog.size()> lastEnded_;
    std::chrono::milliseconds restBeforeRoutine_{};
    CompanionState lastRoutine_{CompanionState::Idle};
    std::minstd_rand random_;
};

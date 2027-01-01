#include "behavior/BehaviorEngine.h"

#include <algorithm>

using namespace std::chrono_literals;

namespace {
constexpr auto eventLifetime = 12s;
constexpr auto typingPause = 5s;
constexpr auto morningNap = 2600ms;

CompanionState stateFor(BehaviorEngine::Event event) noexcept
{
    switch (event) {
    case BehaviorEngine::Event::Notification: return CompanionState::Alerted;
    case BehaviorEngine::Event::ChargerConnected: return CompanionState::Charging;
    case BehaviorEngine::Event::BatteryLow: return CompanionState::LowBattery;
    }
    return CompanionState::Alerted;
}

std::size_t indexOf(const ActionSpec& action) noexcept
{
    return static_cast<std::size_t>(&action - actionCatalog.data());
}
} // namespace

BehaviorEngine::BehaviorEngine(Settings settings, TimePoint startedAt)
    : settings_(settings), stateEnteredAt_(startedAt), typingChangedAt_(startedAt - 1min),
      nextCompany_(startedAt), random_(settings.seed)
{
    // Far enough back that nothing starts out cooling down.
    lastEnded_.fill(startedAt - 24h);
}

double BehaviorEngine::random(double low, double high)
{
    return std::uniform_real_distribution<double>(low, high)(random_);
}

bool BehaviorEngine::isAmbient() const noexcept
{
    if (state_ == CompanionState::Idle) return true;
    const auto* action = findAction(state_);
    return action && action->priority == ActionPriority::Ambient;
}

bool BehaviorEngine::isCoolingDown(const ActionSpec& action, TimePoint now) const noexcept
{
    return now - lastEnded_[indexOf(action)] < action.cooldown;
}

void BehaviorEngine::setTyping(bool typing, TimePoint now)
{
    if (typing == typing_) return;
    // Let a new piece of writing get going before taking an interest in it.
    if (typing && now - typingChangedAt_ > 20s)
        nextCompany_ = now + std::chrono::milliseconds{static_cast<long long>(random(9'000, 16'000))};
    typing_ = typing;
    typingChangedAt_ = now;
}

void BehaviorEngine::post(Event event, TimePoint now)
{
    const auto same = std::find_if(pending_.begin(), pending_.end(),
                                   [event](const Pending& p) { return p.event == event; });
    if (same != pending_.end()) return;
    if (pending_.size() == maxPending) pending_.pop_front();
    pending_.push_back({event, now});
}

bool BehaviorEngine::update(std::chrono::seconds idle, TimePoint now)
{
    const auto previous = state_;

    finishTimedState(now);
    if (state_ == CompanionState::Drowsy) {
        if (idle <= settings_.wakeActivityWindow) {
            transitionTo(CompanionState::Waking, now);
        } else if (settings_.sleepAfter > 0s && idle >= settings_.sleepAfter) {
            wakesOnActivity_ = true;
            transitionTo(CompanionState::Sleeping, now);
        }
    } else if (state_ == CompanionState::Sleeping) {
        if ((wakesOnActivity_ && idle <= settings_.wakeActivityWindow)
            || (morning_ && now - stateEnteredAt_ >= morningNap)) {
            transitionTo(CompanionState::Waking, now);
        }
    }

    if (state_ == previous) handleEvents(now);
    if (state_ == previous) considerSleep(idle, now);
    if (state_ == previous) considerTyping(now);
    if (state_ == previous) considerCompany(now);
    if (state_ == previous) considerRoutine(now);
    return state_ != previous;
}

void BehaviorEngine::finishTimedState(TimePoint now)
{
    const auto elapsed = now - stateEnteredAt_;
    switch (state_) {
    case CompanionState::Waving:
        if (elapsed >= settings_.greetingDuration) transitionTo(CompanionState::Idle, now);
        return;
    case CompanionState::Waking:
        if (elapsed >= settings_.wakeDuration)
            transitionTo(morning_ ? CompanionState::CheckingWatch : CompanionState::Waving, now);
        return;
    case CompanionState::Landing:
        if (elapsed >= settings_.landingDuration) transitionTo(CompanionState::Idle, now);
        return;
    case CompanionState::SteppingAside:
        // Normally ended by Arrive; never wait for it forever.
        if (elapsed >= 8s) transitionTo(CompanionState::Idle, now);
        return;
    case CompanionState::LookingOver:
    case CompanionState::Approving:
        if (elapsed < stateDuration_) return;
        if (typing_ && typingLeft_ > 0ms) {
            transitionTo(CompanionState::Typing, now);
            stateDuration_ = typingLeft_;
        } else {
            transitionTo(CompanionState::Idle, now);
        }
        return;
    case CompanionState::Typing:
        // Stops shortly after the user does; the maximum still applies.
        if (!typing_ && now - typingChangedAt_ >= typingPause && elapsed >= 4s) {
            transitionTo(CompanionState::Idle, now);
            return;
        }
        break;
    default:
        break;
    }
    if (findAction(state_) && elapsed >= stateDuration_) {
        const bool greetNext = morning_ && state_ == CompanionState::CheckingWatch;
        transitionTo(greetNext ? CompanionState::Waving : CompanionState::Idle, now);
        if (greetNext) morning_ = false;
    }
}

void BehaviorEngine::handleEvents(TimePoint now)
{
    std::erase_if(pending_, [now](const Pending& p) { return now - p.at > eventLifetime; });
    if (pending_.empty() || !isAmbient()) return;

    const auto best = std::max_element(pending_.begin(), pending_.end(), [](const auto& a, const auto& b) {
        return findAction(stateFor(a.event))->priority < findAction(stateFor(b.event))->priority;
    });
    const auto event = best->event;
    pending_.erase(best);
    // Quiet mode silences everything except a battery that is about to die.
    if (isQuiet() && event != Event::BatteryLow) return;
    if (isCoolingDown(*findAction(stateFor(event)), now)) return;
    transitionTo(stateFor(event), now);
}

void BehaviorEngine::considerSleep(std::chrono::seconds idle, TimePoint now)
{
    if (settings_.sleepAfter <= 0s || !isAmbient()) return;
    if (idle >= settings_.sleepAfter - std::min(settings_.sleepAfter, settings_.drowsyDuration))
        transitionTo(CompanionState::Drowsy, now);
}

void BehaviorEngine::considerTyping(TimePoint now)
{
    if (!settings_.spontaneousRoutines || !typing_ || isQuiet()) return;
    if (!isAmbient() || state_ == CompanionState::Typing || state_ == CompanionState::CheckingWatch
        || state_ == CompanionState::LookingOver || state_ == CompanionState::Approving) return;
    if (now - stateEnteredAt_ < 2s || isCoolingDown(*findAction(CompanionState::Typing), now)) return;
    transitionTo(CompanionState::Typing, now);
}

void BehaviorEngine::considerCompany(TimePoint now)
{
    if (!settings_.spontaneousRoutines || !typing_ || isQuiet() || now < nextCompany_) return;
    if (state_ != CompanionState::Typing && state_ != CompanionState::Idle) return;
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - stateEnteredAt_);
    if (elapsed < 5s) return;

    typingLeft_ = state_ == CompanionState::Typing ? std::max(stateDuration_ - elapsed, 5000ms) : 0ms;
    // A thumbs up stays special, but never takes long to come.
    const bool approve = looksSinceApproval_ >= 2 || (looksSinceApproval_ > 0 && random(0, 1) < 0.5);
    looksSinceApproval_ = approve ? 0 : looksSinceApproval_ + 1;
    nextCompany_ = now + std::chrono::milliseconds{static_cast<long long>(random(20'000, 45'000))};
    transitionTo(approve ? CompanionState::Approving : CompanionState::LookingOver, now);
}

void BehaviorEngine::considerRoutine(TimePoint now)
{
    if (!settings_.spontaneousRoutines || isQuiet() || state_ != CompanionState::Idle) return;
    if (now - stateEnteredAt_ < restBeforeRoutine_) return;

    std::array<double, actionCatalog.size()> weights{};
    double total = 0;
    for (const auto& action : actionCatalog) {
        double weight = action.weight;
        if (isCoolingDown(action, now)) weight = 0;
        if (action.state == lastRoutine_) weight *= 0.35;
        if (mood_ == Mood::Watching && action.state == CompanionState::Relaxing) weight *= 4;
        if (mood_ == Mood::Working && action.state == CompanionState::Reading) weight *= 1.6;
        weights[indexOf(action)] = weight;
        total += weight;
    }
    if (total <= 0) return;

    double pick = random(0, total);
    for (const auto& action : actionCatalog) {
        pick -= weights[indexOf(action)];
        if (pick > 0 || weights[indexOf(action)] <= 0) continue;
        lastRoutine_ = action.state;
        transitionTo(action.state, now);
        return;
    }
}

bool BehaviorEngine::handleCommand(Command command, TimePoint now)
{
    const auto previous = state_;
    const bool airborne = state_ == CompanionState::Held || state_ == CompanionState::Falling;

    switch (command) {
    case Command::PickUp:
        morning_ = false;
        transitionTo(CompanionState::Held, now);
        break;
    case Command::Drop:
        if (state_ == CompanionState::Held) transitionTo(CompanionState::Falling, now);
        break;
    case Command::Land:
        if (airborne) transitionTo(CompanionState::Landing, now);
        break;
    case Command::StepAside:
        // Banners are drawn above him, so staying put hides nothing.
        if (!isQuiet() && (isAmbient() || state_ == CompanionState::Waving || state_ == CompanionState::Alerted))
            transitionTo(CompanionState::SteppingAside, now);
        break;
    case Command::Arrive:
        if (state_ == CompanionState::SteppingAside) transitionTo(CompanionState::Idle, now);
        break;
    case Command::Wave:
        if (!airborne) transitionTo(CompanionState::Waving, now);
        break;
    case Command::Sleep:
        if (airborne) break;
        morning_ = false;
        wakesOnActivity_ = false;
        transitionTo(CompanionState::Sleeping, now);
        break;
    case Command::Wake:
        if (airborne) break;
        wakesOnActivity_ = false;
        transitionTo(CompanionState::Waking, now);
        break;
    case Command::MorningRoutine:
        if (airborne) break;
        morning_ = true;
        wakesOnActivity_ = false;
        transitionTo(CompanionState::Sleeping, now);
        break;
    case Command::Read:
        if (!airborne) transitionTo(CompanionState::Reading, now);
        break;
    case Command::Relax:
        if (!airborne) transitionTo(CompanionState::Relaxing, now);
        break;
    case Command::CheckWatch:
        if (!airborne) transitionTo(CompanionState::CheckingWatch, now);
        break;
    }
    return state_ != previous;
}

void BehaviorEngine::transitionTo(CompanionState next, TimePoint now)
{
    if (const auto* ending = findAction(state_)) lastEnded_[indexOf(*ending)] = now;
    state_ = next;
    stateEnteredAt_ = now;
    if (const auto* starting = findAction(next)) {
        stateDuration_ = std::chrono::milliseconds{static_cast<long long>(
            random(static_cast<double>(starting->shortest.count()), static_cast<double>(starting->longest.count())))};
    }
    if (next == CompanionState::Idle)
        restBeforeRoutine_ = std::chrono::milliseconds{static_cast<long long>(random(25'000, 75'000))};
}

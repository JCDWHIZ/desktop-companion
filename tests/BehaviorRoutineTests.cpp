#include "behavior/BehaviorEngine.h"
#include "core/AppAwareness.h"
#include "core/DropPhysics.h"
#include "core/HopTravel.h"
#include "core/PowerWatcher.h"
#include "core/TypingDetector.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>

using namespace std::chrono_literals;
using Command = BehaviorEngine::Command;
using Event = BehaviorEngine::Event;

namespace {
int line = 0;
void check(bool condition, const char* what)
{
    ++line;
    if (condition) return;
    std::cerr << "BehaviorRoutineTests failed at check " << line << ": " << what << '\n';
    std::exit(1);
}
#define CHECK(condition) check((condition), #condition)

const auto start = BehaviorEngine::TimePoint{} + 48h;

BehaviorEngine makeEngine(unsigned seed = 1, std::chrono::seconds sleepAfter = 0s)
{
    return BehaviorEngine({3400ms, sleepAfter, 2s, 3s, 4700ms, 1700ms, true, seed}, start);
}
// Runs at the application's tick and returns the new time.
BehaviorEngine::TimePoint run(BehaviorEngine& engine, BehaviorEngine::TimePoint now,
                              std::chrono::milliseconds length, std::chrono::seconds idle = 1s)
{
    for (const auto end = now + length; now < end;) {
        now += 250ms;
        static_cast<void>(engine.update(idle, now));
    }
    return now;
}

void routines()
{
    std::map<CompanionState, int> seen;
    int changes = 0;
    for (unsigned seed = 1; seed <= 6; ++seed) {
        auto engine = makeEngine(seed);
        auto now = start, lastReading = start - 1h;
        auto previous = engine.state();
        for (int i = 0; i < 4 * 60 * 60; ++i) {
            now += 250ms;
            if (!engine.update(1s, now)) continue;
            ++changes;
            if (engine.state() == CompanionState::Reading) CHECK(now - lastReading >= 4min);
            if (previous == CompanionState::Reading) lastReading = now;
            previous = engine.state();
            ++seen[previous];
        }
    }
    CHECK(seen[CompanionState::Reading] > 3);
    CHECK(seen[CompanionState::Relaxing] > 3);
    CHECK(seen[CompanionState::CheckingWatch] > 3);
    CHECK(seen[CompanionState::Typing] == 0);
    CHECK(changes < 6 * 60 * 3);        // calm: under three changes a minute

    auto quiet = makeEngine();
    quiet.setQuiet(true);
    auto now = run(quiet, start, 5s);
    for (int i = 0; i < 4 * 60 * 30; ++i) {
        CHECK(!quiet.update(1s, now += 250ms));
        CHECK(quiet.state() == CompanionState::Idle);
    }
}

void events()
{
    auto engine = makeEngine();
    auto now = run(engine, start, 4s);
    CHECK(engine.state() == CompanionState::Idle);
    for (int i = 0; i < 50; ++i) engine.post(Event::Notification, now);     // merged
    engine.post(Event::BatteryLow, now);
    now = run(engine, now, 250ms);
    CHECK(engine.state() == CompanionState::LowBattery);                    // most urgent first
    now = run(engine, now, 6500ms);
    CHECK(engine.state() == CompanionState::Alerted);                       // then the other one
    now = run(engine, now, 4300ms);
    CHECK(engine.state() == CompanionState::Idle);
    engine.post(Event::Notification, now);
    now = run(engine, now, 1s);
    CHECK(engine.state() == CompanionState::Idle);                          // cooling down

    // A greeting is never interrupted, and stale events are forgotten.
    auto greeting = makeEngine();
    greeting.post(Event::Notification, start);
    CHECK(!greeting.update(0s, start + 1s));
    CHECK(greeting.handleCommand(Command::Sleep, start + 2s));
    now = run(greeting, start + 2s, 20s, 100s);
    CHECK(greeting.handleCommand(Command::Wake, now));
    now = run(greeting, now, 9s);
    CHECK(greeting.state() == CompanionState::Idle);

    auto quiet = makeEngine();
    quiet.setQuiet(true);
    now = run(quiet, start, 4s);
    quiet.post(Event::Notification, now);
    now = run(quiet, now, 1s);
    CHECK(quiet.state() == CompanionState::Idle);
    quiet.post(Event::BatteryLow, now);
    now = run(quiet, now, 1s);
    CHECK(quiet.state() == CompanionState::LowBattery);
}

void typingAlong()
{
    auto engine = makeEngine();
    auto now = run(engine, start, 6s);
    engine.setTyping(true, now);
    now = run(engine, now, 1s);
    CHECK(engine.state() == CompanionState::Typing);
    // While the user keeps typing he looks over and approves now and then,
    // and goes back to his own laptop each time.
    std::map<CompanionState, int> seen;
    auto previous = engine.state();
    const auto began = now;
    while (now - began < 85s) {
        now += 250ms;
        if (!engine.update(0s, now)) continue;
        ++seen[engine.state()];
        if (previous == CompanionState::LookingOver || previous == CompanionState::Approving)
            CHECK(engine.state() == CompanionState::Typing);
        previous = engine.state();
    }
    CHECK(seen[CompanionState::LookingOver] >= 1);
    CHECK(seen[CompanionState::LookingOver] + seen[CompanionState::Approving] <= 5);
    CHECK(seen[CompanionState::Idle] == 0);
    if (engine.state() != CompanionState::Typing) now = run(engine, now, 4s);
    CHECK(engine.state() == CompanionState::Typing);
    engine.setTyping(false, now);
    now = run(engine, now, 3s);
    CHECK(engine.state() == CompanionState::Typing);        // short pause for thought
    now = run(engine, now, 3s);
    CHECK(engine.state() == CompanionState::Idle);
    engine.setTyping(true, now);
    now = run(engine, now, 10s);
    CHECK(engine.state() != CompanionState::Typing);        // cooldown
}

void companyWhileTyping()
{
    int looks = 0, approvals = 0;
    for (unsigned seed = 1; seed <= 5; ++seed) {
        auto engine = makeEngine(seed);
        engine.setTyping(true, start + 30s);
        auto now = run(engine, start, 30s);
        for (int i = 0; i < 4 * 60 * 10; ++i) {
            if (!engine.update(0s, now += 250ms)) continue;
            looks += engine.state() == CompanionState::LookingOver;
            approvals += engine.state() == CompanionState::Approving;
        }
    }
    CHECK(approvals >= 5 * 3 && approvals <= looks);        // often enough, never the norm
    CHECK(looks + approvals < 5 * 10 * 3);                  // under three a minute

    // Someone already typing when he starts up is given the same time.
    for (unsigned seed = 1; seed <= 20; ++seed) {
        auto early = makeEngine(seed);
        early.setTyping(true, start + 1s);
        auto now = start;
        while (now < start + 60s && early.state() != CompanionState::LookingOver)
            static_cast<void>(early.update(0s, now += 250ms));
        CHECK(now >= start + 10s && now <= start + 30s);
    }

    auto quiet = makeEngine();
    quiet.setQuiet(true);
    quiet.setTyping(true, start + 30s);
    static_cast<void>(run(quiet, start, 120s));
    CHECK(quiet.state() == CompanionState::Idle);
}

void outOfTheWay()
{
    auto engine = makeEngine();
    auto now = run(engine, start, 5s);
    engine.post(Event::Notification, now);
    CHECK(engine.handleCommand(Command::StepAside, now));
    CHECK(engine.state() == CompanionState::SteppingAside);
    now = run(engine, now, 2s);
    CHECK(engine.state() == CompanionState::SteppingAside);
    CHECK(engine.handleCommand(Command::Arrive, now));
    now = run(engine, now, 250ms);
    CHECK(engine.state() == CompanionState::Alerted);       // then looks at it
    CHECK(engine.handleCommand(Command::Sleep, now));
    CHECK(!engine.handleCommand(Command::StepAside, now));  // sleeps through it
    CHECK(engine.handleCommand(Command::PickUp, now));
    CHECK(!engine.handleCommand(Command::StepAside, now));

    for (const float distance : {-900.0f, -20.0f, 60.0f, 430.0f}) {
        const HopTravel travel(500, 500 + distance, 1);
        CHECK(travel.at(0) == 500 && travel.at(travel.duration()) == 500 + distance);
        float previous = 500;
        for (float t = 0; t < travel.duration() + 0.1f; t += 1.0f / 60) {
            const float x = travel.at(t);
            CHECK(std::fabs(x - previous) < 18 && (x - previous) * distance >= 0);
            previous = x;
        }
    }
}

void physical()
{
    auto engine = makeEngine();
    auto now = start;
    CHECK(engine.handleCommand(Command::PickUp, now));
    now = run(engine, now, 60s, 100s);
    CHECK(engine.state() == CompanionState::Held);
    CHECK(!engine.handleCommand(Command::Wave, now));
    CHECK(engine.handleCommand(Command::Drop, now));
    now = run(engine, now, 3s);
    CHECK(engine.state() == CompanionState::Falling);
    CHECK(engine.handleCommand(Command::Land, now));
    CHECK(engine.state() == CompanionState::Landing);
    now = run(engine, now, 2s);
    CHECK(engine.state() == CompanionState::Idle);
    CHECK(!engine.handleCommand(Command::Land, now));
}

void morning()
{
    auto engine = makeEngine();
    CHECK(engine.handleCommand(Command::MorningRoutine, start));
    CHECK(engine.state() == CompanionState::Sleeping);
    auto now = run(engine, start, 3s);
    CHECK(engine.state() == CompanionState::Waking);
    now = run(engine, now, 5s);
    CHECK(engine.state() == CompanionState::CheckingWatch);
    now = run(engine, now, 4s);
    CHECK(engine.state() == CompanionState::Waving);
    now = run(engine, now, 4s);
    CHECK(engine.state() == CompanionState::Idle);

    auto sleepless = makeEngine(1, 0s);
    now = run(sleepless, start, 4s);
    now = run(sleepless, now, 10s, 90000s);
    CHECK(sleepless.state() == CompanionState::Idle);
}

void typingDetector()
{
    const auto simulate = [](auto&& next) {
        TypingDetector detector;
        std::uint32_t tick = 100;
        bool ever = false;
        for (int i = 0; i < 80; ++i) {
            TypingDetector::Sample sample{tick, 10, 10, false};
            next(i, sample, tick);
            sample.lastInputTick = tick;
            detector.add(sample, start + i * 125ms);
            ever = ever || detector.isTyping();
        }
        return std::pair{ever, detector};
    };
    CHECK(simulate([](int i, auto&, auto& tick) { if (i % 5) tick += 120; }).first);
    CHECK(!simulate([](int i, auto& s, auto& tick) { tick += 120; s.pointerX = i; }).first);
    CHECK(!simulate([](int, auto& s, auto& tick) { tick += 120; s.pointerButtonDown = true; }).first);
    CHECK(!simulate([](int i, auto&, auto& tick) { if (i % 8 == 0) tick += 900; }).first);    // odd shortcuts
    const auto stopped = simulate([](int i, auto&, auto& tick) { if (i < 40) tick += 120; });
    CHECK(stopped.first && !stopped.second.isTyping());
}

void apps()
{
    CHECK(categorizeApp("Code.exe") == AppCategory::Working);
    CHECK(categorizeApp("VLC.EXE") == AppCategory::Watching);
    CHECK(categorizeApp("Zoom.exe") == AppCategory::Focus);
    CHECK(categorizeApp("something.exe") == AppCategory::Unknown);
    CHECK(isAppPrivate("1Password.exe"));
    CHECK(isAppPrivate("KeePassXC.exe"));
    CHECK(isAppPrivate("MyBank.exe"));
    CHECK(categorizeApp("Code.exe", {" CODE "}) == AppCategory::Unknown);
    CHECK(categorizeApp("Code.exe", {"", "vlc.exe"}) == AppCategory::Working);
    CHECK(categorizeApp("") == AppCategory::Unknown);
}

void power()
{
    using Change = PowerWatcher::Change;
    PowerWatcher watcher;
    CHECK(watcher.add(true, true, 80) == Change::None);         // already plugged in at start
    CHECK(watcher.add(true, false, 79) == Change::None);
    CHECK(watcher.add(true, true, 79) == Change::ChargerConnected);
    CHECK(watcher.add(true, false, 20) == Change::BatteryLow);
    CHECK(watcher.add(true, false, 21) == Change::None);
    CHECK(watcher.add(true, false, 20) == Change::None);        // once per discharge
    CHECK(watcher.add(true, true, 20) == Change::ChargerConnected);
    CHECK(watcher.add(true, false, 15) == Change::BatteryLow);
    CHECK(PowerWatcher().add(false, true, -1) == Change::None);
    CHECK(PowerWatcher().add(true, false, -1) == Change::None);
}

void drops()
{
    CHECK(chooseDropStyle(30, 1, 0) == DropStyle::Hop);
    CHECK(chooseDropStyle(150, 1, 0) == DropStyle::Flip);
    CHECK(chooseDropStyle(500, 1, 0.1f) == DropStyle::Parachute);
    CHECK(chooseDropStyle(500, 1, 0.9f) == DropStyle::Flip);
    for (const auto style : {DropStyle::Hop, DropStyle::Flip, DropStyle::Parachute}) {
        for (const float height : {5.0f, 80.0f, 300.0f, 700.0f, 2000.0f}) {
            const DropPlan plan(style, height, 400, 1);
            CHECK(plan.duration() > 0 && plan.duration() < 6);
            CHECK(std::fabs(plan.heightAt(0) - height) < 0.01f);
            CHECK(plan.heightAt(plan.duration()) == 0);
            CHECK(std::fabs(plan.heightAt(plan.duration() * 0.9999f)) < 2);
            float previous = height;
            for (float t = 0; t < plan.duration(); t += 1.0f / 60) {
                const float now = plan.heightAt(t);
                CHECK(now >= -0.01f && std::fabs(now - previous) < 60);
                previous = now;
            }
            CHECK(std::fabs(plan.sidewaysAt(10)) < 251);
        }
    }
    CHECK(DropPlan(DropStyle::Parachute, 500, 0, 1).duration() > 2);
}
} // namespace

int main()
{
    routines();
    events();
    typingAlong();
    companyWhileTyping();
    outOfTheWay();
    physical();
    morning();
    typingDetector();
    apps();
    power();
    drops();
    std::cout << "BehaviorRoutineTests passed (" << line << " checks)\n";
    return 0;
}

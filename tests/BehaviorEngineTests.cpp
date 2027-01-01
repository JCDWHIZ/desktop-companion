// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "behavior/BehaviorEngine.h"

#include <cassert>
#include <chrono>
#include <iostream>

using namespace std::chrono_literals;

int main()
{
    const auto start = BehaviorEngine::TimePoint{};
    BehaviorEngine engine({2600ms, 60s, 2s, 3s, 900ms}, start);

    assert(engine.state() == CompanionState::Waving);
    assert(!engine.update(0s, start + 2s));
    assert(engine.update(3s, start + 3s));
    assert(engine.state() == CompanionState::Idle);

    assert(!engine.update(56s, start + 50s));
    assert(engine.update(57s, start + 60s));
    assert(engine.state() == CompanionState::Drowsy);
    assert(engine.update(60s, start + 63s));
    assert(engine.state() == CompanionState::Sleeping);

    assert(!engine.update(20s, start + 70s));
    assert(engine.update(1s, start + 71s));
    assert(engine.state() == CompanionState::Waking);
    assert(engine.update(1s, start + 72s));
    assert(engine.state() == CompanionState::Waving);

    assert(engine.update(1s, start + 75s));
    assert(engine.state() == CompanionState::Idle);

    assert(engine.handleCommand(BehaviorEngine::Command::Sleep, start + 76s));
    assert(engine.state() == CompanionState::Sleeping);
    assert(!engine.handleCommand(BehaviorEngine::Command::Sleep, start + 77s));
    assert(!engine.update(1s, start + 78s));
    assert(engine.state() == CompanionState::Sleeping);

    assert(engine.handleCommand(BehaviorEngine::Command::Wake, start + 79s));
    assert(engine.state() == CompanionState::Waking);
    assert(engine.update(1s, start + 80s));
    assert(engine.state() == CompanionState::Waving);

    assert(!engine.handleCommand(BehaviorEngine::Command::Wave, start + 81s));
    assert(!engine.update(1s, start + 83s));
    assert(engine.update(1s, start + 84s));
    assert(engine.state() == CompanionState::Idle);

    std::cout << "BehaviorEngineTests passed\n";
    return 0;
}

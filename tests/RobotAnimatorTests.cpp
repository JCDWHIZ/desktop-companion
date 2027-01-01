// The checks are asserts; keep them in optimised builds too.
#undef NDEBUG
#include "character/RedrawGate.h"
#include "character/RobotAnimator.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

using namespace robot;

namespace {
constexpr float frame = 1.0f / 60;

// Checked in every configuration, unlike assert().
void check(bool condition, const char* what, float value = 0)
{
    if (condition) return;
    std::cerr << "RobotAnimatorTests failed: " << what << " (" << value << ")\n";
    std::exit(1);
}

struct Motion { float fastest{}, sharpest{}; int fastestBone{}; float when{}; int sharpestBone{}; float sharpAt{}; };

// Plays a clip while checking that every joint moves continuously.
Motion play(RobotAnimator& animator, AnimationClip clip, float seconds)
{
    Motion worst;
    static std::string history;
    static bool recentlyAirborne = false;
    animator.setClip(clip);
    Skeleton before = animator.skeleton();
    std::array<Vec3, BoneCount> stepBefore{};
    bool first = true;
    for (float t = 0; t < seconds; t += frame) {
        animator.advance(frame);
        const Skeleton now = animator.skeleton();
        for (std::size_t i = 0; i < now.bones.size(); ++i) {
            // Props that are not there cannot be seen to jump.
            if (i >= Chair && (length(now.bones[i].x) < 0.02f || length(before.bones[i].x) < 0.02f)) {
                stepBefore[i] = {};
                continue;
            }
            const Vec3 step = now.bones[i].t - before.bones[i].t;
            // Hands swing at the end of the arm's whole lever, so they may move
            // faster than the body; jerk is held to one limit everywhere.
            const int bone = static_cast<int>(i);
            const bool hand = (bone >= BoneArmL + 2 && bone < BoneArmR) || (bone >= BoneArmR + 2 && bone < BoneLegL);
            const float distance = length(step) * (hand ? 0.20f / 0.26f : 1.0f);
            check(std::isfinite(distance), "finite joints");
            if (distance > worst.fastest) { worst.fastest = distance; worst.fastestBone = bone; worst.when = t; }
            if (const float jerk = length(step - stepBefore[i]); !first && jerk > worst.sharpest) {
                worst.sharpest = jerk; worst.sharpestBone = bone; worst.sharpAt = t;
            }
            stepBefore[i] = step;
        }
        first = false;
        before = now;
    }
    // Somersaults, falls and landings are meant to be fast.
    const bool acrobatic = clip >= AnimationClip::Held || recentlyAirborne;
    recentlyAirborne = clip >= AnimationClip::Held;
    // A full turn in 0.7 s carries the antenna, 2.6 units out, 0.39 per frame.
    const float stepLimit = acrobatic ? 0.48f : 0.20f, jerkLimit = acrobatic ? 0.20f : 0.11f;
    // The robot is 4.4 units tall. A pose swap moves joints 0.5 or more.
    if (worst.fastest >= stepLimit || worst.sharpest >= jerkLimit)
        std::cerr << "clip " << toString(clip) << ", bone " << worst.fastestBone << " at " << worst.when
                  << "s, step " << worst.fastest << ", jerk " << worst.sharpest << " of bone " << worst.sharpestBone << " at " << worst.sharpAt << "s"
                  << "; before it:" << history << '\n';
    history = history.substr(history.size() > 90 ? history.size() - 90 : 0) + ' '
        + std::string(toString(clip)) + ' ' + std::to_string(seconds).substr(0, 4);
    check(worst.fastest < stepLimit, "no joint may jump between frames", worst.fastest);
    check(worst.sharpest < jerkLimit, "no joint may jerk between frames", worst.sharpest);
    return worst;
}

float headHeight(const RobotAnimator& a) { return a.skeleton().bones[Head].point({0, 0.99f, 0}).y; }
} // namespace

int main()
{
    {   // Full daily cycle ends where it should.
        RobotAnimator robot;
        play(robot, AnimationClip::Wave, 1.2f);
        const Skeleton waving = robot.skeleton();
        check(waving.bones[BoneArmL + 2].t.y > waving.bones[BoneArmL].t.y, "waving hand is above the shoulder");
        play(robot, AnimationClip::Idle, 4);
        check(headHeight(robot) > 2.7f, "idle stands upright", headHeight(robot));
        play(robot, AnimationClip::Drowsy, 3);
        play(robot, AnimationClip::Sleep, 5);
        check(robot.isLyingDown() && headHeight(robot) < 1.5f, "sleep lies on the floor", headHeight(robot));
        check(robot.suggestedFrameRate() <= 15, "sleep renders slowly", float(robot.suggestedFrameRate()));
        play(robot, AnimationClip::Wake, 4.5f);
        check(!robot.isLyingDown() && headHeight(robot) > 2.7f, "wake ends standing", headHeight(robot));
    }
    {   // Feet stay planted through ordinary idle life.
        RobotAnimator robot;
        play(robot, AnimationClip::Idle, 2);
        const Vec3 foot = robot.skeleton().bones[BoneLegL + 2].t;
        for (int i = 0; i < 60 * 60; ++i) {
            robot.advance(frame);
            const float slip = length(robot.skeleton().bones[BoneLegL + 2].t - foot);
            check(slip < 0.06f, "idle feet do not slide", slip);
        }
    }
    {   // Hands never sink through the floor on the way down or up.
        RobotAnimator robot;
        play(robot, AnimationClip::Drowsy, 2);
        for (const auto clip : {AnimationClip::Sleep, AnimationClip::Wake}) {
            robot.setClip(clip);
            for (int i = 0; i < 60 * 4; ++i) {
                robot.advance(frame);
                const Skeleton s = robot.skeleton();
                for (const int arm : {static_cast<int>(BoneArmL), static_cast<int>(BoneArmR)}) {
                    const float y = s.bones[static_cast<std::size_t>(arm) + 2].point({0, -0.17f, 0}).y;
                    check(y > 0.05f, "hands stay above the floor", y);
                }
            }
        }
    }
    {   // Furniture appears for seated clips and is gone again afterwards.
        RobotAnimator robot;
        for (const auto clip : {AnimationClip::Read, AnimationClip::Relax, AnimationClip::Type}) {
            play(robot, clip, 4);
            check(robot.pose()[PropChair] > 0.9f, "seated on a chair", robot.pose()[PropChair]);
            check(robot.covers(0, 0.6f) && !robot.covers(2.5f, 6), "hit test follows him");
            play(robot, AnimationClip::Idle, 4);
            check(std::fabs(robot.pose()[PropChair]) < 0.02f && std::fabs(robot.pose()[PropBook]) < 0.02f
                  && std::fabs(robot.pose()[PropLaptop]) < 0.02f, "props are put away");
            check(headHeight(robot) > 2.7f, "stands up again", headHeight(robot));
        }
        for (const auto clip : {AnimationClip::CheckWatch, AnimationClip::Alert, AnimationClip::Charge, AnimationClip::LowBattery}) {
            play(robot, clip, 6);
            play(robot, AnimationClip::Idle, 2);
        }
    }
    {   // Every way down ends upright on both feet, whatever the height.
        for (const auto fall : {AnimationClip::FallHop, AnimationClip::FallFlip, AnimationClip::FallParachute}) {
            for (const float seconds : {0.3f, 0.7f, 1.2f, 4.0f}) {
                // A drop this short is never a somersault.
                if (fall == AnimationClip::FallFlip && seconds < 0.6f) continue;
                RobotAnimator robot;
                play(robot, AnimationClip::Sleep, 4);
                robot.setBodyVelocity(20);
                play(robot, AnimationClip::Held, 1.5f);
                check(std::fabs(robot.pose()[RootRoll]) > 15, "swings when carried", robot.pose()[RootRoll]);
                robot.setBodyVelocity(0);
                robot.setFallDuration(seconds);
                play(robot, fall, seconds);
                const auto& s = robot.skeleton();
                check(s.bones[Head].t.y > s.bones[Pelvis].t.y + 0.5f, "arrives head up", s.bones[Head].t.y);
                play(robot, fall == AnimationClip::FallFlip ? AnimationClip::LandHero : AnimationClip::LandSoft, 1.7f);
                play(robot, AnimationClip::Idle, 2);
                check(headHeight(robot) > 2.7f && std::fabs(robot.pose()[RootRoll]) < 6, "stands after landing", robot.pose()[RootRoll]);
                check(std::fabs(robot.pose()[PropChute]) < 0.02f, "parachute is packed away", robot.pose()[PropChute]);
            }
        }
    }
    {   // Any clip may interrupt any other at any moment.
        std::minstd_rand random(3);
        Motion worst;
        for (unsigned seed = 1; seed <= 12; ++seed) {
            RobotAnimator robot(seed);
            for (int i = 0; i < 60; ++i) {
                const auto clip = static_cast<AnimationClip>(random() % animationClipNames.size());
                const auto run = [&](AnimationClip next, float seconds) {
                    const auto result = play(robot, next, seconds);
                    worst.fastest = std::fmax(worst.fastest, result.fastest);
                    worst.sharpest = std::fmax(worst.sharpest, result.sharpest);
                };
                const float seconds = 0.05f + float(random() % 300) / 100;
                if (clip < AnimationClip::FallHop) { run(clip, seconds); continue; }
                // As in BehaviorEngine: falls start in the hand and landings
                // end a fall, but the hand may catch him again on the way.
                run(AnimationClip::Held, seconds);
                const bool flips = clip == AnimationClip::FallFlip || clip == AnimationClip::LandHero;
                const auto fall = flips ? AnimationClip::FallFlip
                    : random() % 2 ? AnimationClip::FallHop : AnimationClip::FallParachute;
                const float duration = 0.65f + float(random() % 100) / 200;
                robot.setFallDuration(duration);
                if (random() % 3 == 0) { run(fall, duration * float(random() % 100) / 100); run(AnimationClip::Held, 1); continue; }
                run(fall, duration);
                run(flips ? AnimationClip::LandHero : AnimationClip::LandSoft, 0.05f + float(random() % 200) / 100);
            }
        }
        std::cout << "worst frame step " << worst.fastest << ", worst jerk " << worst.sharpest << '\n';
    }
    {   // Frame rate must not change the motion's outcome, and stalls are safe.
        RobotAnimator robot;
        robot.setClip(AnimationClip::Sleep);
        for (int i = 0; i < 150; ++i) robot.advance(1.0f / 15);
        check(robot.isLyingDown(), "reaches sleep at a low frame rate");
        robot.advance(3600);
        check(std::isfinite(headHeight(robot)), "survives a long stall");
    }
    {   // He reads the book: its pages face his eyes and turn one by one.
        RobotAnimator robot;
        play(robot, AnimationClip::Read, 5);
        int turns = 0;
        bool wasTurning = false;
        float across = 0;
        for (int i = 0; i < 60 * 30; ++i) {
            robot.advance(frame);
            const auto& s = robot.skeleton();
            const Vec3 eyes = s.bones[Head].point({0, 0.74f, 0.95f});
            for (const Bone half : {BookL, BookR}) {
                const Transform& board = s.bones[half];
                const Vec3 middle = board.point({half == BookL ? 0.23f : -0.23f, 0, -0.08f});
                const float facing = dot(normalized(board.z) * -1.0f, normalized(eyes - middle));
                check(facing > 0.4f, "the pages face him", facing);
            }
            // The free edge is above the open pages, never behind the cover.
            const bool turning = length(s.bones[PageTip].x) > 0.5f;
            if (turning) {
                const Transform spine = s.bones[BookL] * rotateY(-22);
                const Vec3 edge = s.bones[PageTip].point({0.44f, 0, 0}) - spine.t;
                check(dot(edge, spine.z) < 0, "a sheet turns on his side of the book", dot(edge, spine.z));
                const float now = dot(edge, spine.x);
                check(!wasTurning || now > across - 0.001f, "a sheet turns one way", now - across);
                across = now;
            } else if (wasTurning) {
                ++turns;
                check(across > 0.35f, "a sheet lands on the other side", across);
            }
            wasTurning = turning;
        }
        check(turns >= 3, "turns pages", float(turns));
    }
    {   // Frames may be left out only while the picture on screen is still right.
        constexpr float scale = 32;     // pixels per unit at the default size
        const auto landmarks = [](const Skeleton& s) {
            const auto at = [&](int bone, Vec3 v) { return s.bones[static_cast<std::size_t>(bone)].point(v); };
            return std::array{at(Head, {0, 1.99f, 0}), at(Head, {0, 0.87f, 1.0f}), at(Head, {1.1f, 0.99f, 0}), s.antennaTip,
                              at(BoneArmL + 2, {0, -0.32f, 0}), at(BoneArmR + 2, {0, -0.32f, 0}),
                              at(BoneLegL + 2, {0, 0, 0.55f}), at(BoneLegR + 2, {0, 0, 0.55f}), at(Chest, {0, 0.27f, 0.42f})};
        };
        RobotAnimator still;
        RedrawGate first;
        check(first.admit(still, scale) && !first.admit(still, scale), "draws once while nothing changes");
        check(first.admit(still, scale * 1.25f), "draws again at another size");
        first.reset();
        check(first.admit(still, scale * 1.25f), "draws again when told to");

        for (std::size_t clip = 0; clip < animationClipNames.size(); ++clip) {
            RobotAnimator robot;
            RedrawGate gate;
            auto drawn = landmarks(robot.skeleton());
            float glow = 0, blink = 0;
            int frames = 0, draws = 0;
            robot.setClip(static_cast<AnimationClip>(clip));
            for (; frames < 60 * 40; ++frames) {
                robot.advance(1.0f / 30);
                const auto now = landmarks(robot.skeleton());
                if (gate.admit(robot, scale)) {
                    ++draws;
                    drawn = now;
                    glow = robot.pose()[Glow];
                    blink = robot.pose()[Blink];
                    continue;
                }
                for (std::size_t i = 0; i < now.size(); ++i) {
                    const float off = std::hypot(now[i].x - drawn[i].x, now[i].y - drawn[i].y) * scale;
                    check(off < RedrawGate::tolerance * 1.05f, "a skipped frame looks the same", off);
                }
                check(std::fabs(robot.pose()[Glow] - glow) < 0.03f, "a skipped frame is as bright", robot.pose()[Glow]);
                check(std::fabs(robot.pose()[Blink] - blink) < 0.05f, "a blink is never skipped", robot.pose()[Blink]);
            }
            if (static_cast<AnimationClip>(clip) == AnimationClip::Idle)
                check(draws < frames * 3 / 4, "rests while idle", float(draws));
        }
    }
    std::cout << "RobotAnimatorTests passed\n";
    return 0;
}

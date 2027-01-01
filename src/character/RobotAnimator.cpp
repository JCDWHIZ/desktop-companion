#include "character/RobotAnimator.h"

#include "core/HopTravel.h"

#include <algorithm>
#include <cmath>

namespace robot {
namespace {

// ------------------------------------------------------------ joint character
struct JointFeel { float frequency, damping, lag; };

// Heavy joints lead and settle firmly; light ones trail and overshoot a little.
JointFeel feelOf(int channel) noexcept
{
    if (channel <= Squash) return {2.1f, 0.86f, 0.0f};
    if (channel <= ChestRoll) return {2.3f, 0.80f, 0.02f};
    if (channel <= HeadFree) return {2.2f, 0.74f, 0.05f};
    if (channel < LegL) {
        switch ((channel - ArmL) % (ArmR - ArmL)) {
        case Forward: case Raise: case Twist: case Shrug: return {1.35f, 0.78f, 0.03f};
        case ElbowForward: case ElbowSide: return {1.4f, 0.70f, 0.07f};
        case ForeTwist: return {1.4f, 0.90f, 0.05f};
        case Curl: return {2.6f, 1.0f, 0.10f};
        case ReachX: case ReachY: case ReachZ: case Reach: return {1.2f, 1.0f, 0.0f};
        default: return {1.6f, 0.60f, 0.11f};
        }
    }
    if (channel < EyeW) return {2.6f, 1.0f, 0.0f};
    if (channel < StageYaw) return {4.2f, 0.95f, 0.0f};
    if (channel == FeetFree) return {3.4f, 1.0f, 0.0f};
    if (channel == ThumbUp) return {2.4f, 0.75f, 0.0f};
    if (channel == PropBed || channel == PropBlanket) return {1.5f, 1.0f, 0.0f};
    if (channel >= PropChair) return {2.6f, 0.62f, 0.0f};      // pops in with a little overshoot
    return {1.8f, 1.0f, 0.0f};
}

// Exact step of a damped spring returning to zero; stable for any time step.
void relax(float& x, float& v, JointFeel feel, float dt) noexcept
{
    const float w = 2 * pi * feel.frequency;
    const float z = std::fmin(feel.damping, 0.999f);
    const float wd = w * std::sqrt(1 - z * z);
    const float decay = std::exp(-z * w * dt), c = std::cos(wd * dt), s = std::sin(wd * dt);
    const float b = (v + z * w * x) / wd;
    const float nx = decay * (x * c + b * s);
    v = decay * (v * c - (x * wd + z * w * b) * s);
    x = nx;
}

// ------------------------------------------------------------------ keyframes
struct Key { float time; Pose pose; };
using Track = std::vector<Key>;

// Monotone cubic interpolation: flows through keys without stopping at each
// one and without overshooting authored extremes. Channels are read slightly
// late according to their weight, which gives overlapping action for free.
float sampleChannel(const Track& track, int channel, float time) noexcept
{
    const float t = time - feelOf(channel).lag;
    if (t <= track.front().time) return track.front().pose[channel];
    if (t >= track.back().time) return track.back().pose[channel];
    std::size_t i = 0;
    while (track[i + 1].time < t) ++i;

    const auto slope = [&](std::size_t k) {
        return (track[k + 1].pose[channel] - track[k].pose[channel])
            / (track[k + 1].time - track[k].time);
    };
    const auto tangent = [&](std::size_t k) {
        if (k == 0 || k + 1 == track.size()) return 0.0f;
        const float a = slope(k - 1), b = slope(k);
        return a * b <= 0 ? 0.0f : 2 * a * b / (a + b);
    };
    const float h = track[i + 1].time - track[i].time, u = (t - track[i].time) / h;
    const float u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * track[i].pose[channel] + (u3 - 2 * u2 + u) * h * tangent(i)
        + (3 * u2 - 2 * u3) * track[i + 1].pose[channel] + (u3 - u2) * h * tangent(i + 1);
}

Pose sampleTrack(const Track& track, float time) noexcept
{
    Pose pose;
    for (int c = 0; c < ChannelCount; ++c) pose[c] = sampleChannel(track, c, time);
    return pose;
}

// ---------------------------------------------------------------- expressions
void faceHappy(Pose& p) noexcept
{
    p[EyeW] = 0.24f; p[EyeM] = 0.19f; p[EyeH] = 0.055f; p[EyeTilt] = 0;
    p[BrowY] = 0.05f; p[MouthW] = 0.145f; p[MouthM] = -0.10f; p[MouthH] = 0.105f; p[Blush] = 1;
}
void faceSleepy(Pose& p) noexcept
{
    p[EyeW] = 0.235f; p[EyeM] = -0.085f; p[EyeH] = 0.085f; p[EyeTilt] = -4;
    p[BrowY] = -0.05f; p[BrowTilt] = 22; p[BrowM] = 0.0f;
    p[MouthW] = 0.05f; p[MouthM] = 0; p[MouthH] = 0.035f; p[Glow] = 0.62f;
}
void faceAsleep(Pose& p) noexcept
{
    p[EyeW] = 0.215f; p[EyeM] = -0.150f; p[EyeH] = 0.050f; p[EyeTilt] = 0;
    p[BrowY] = -0.02f; p[BrowTilt] = 12; p[BrowM] = 0.04f;
    p[MouthW] = 0.10f; p[MouthM] = -0.05f; p[MouthH] = 0; p[Glow] = 0.45f;
}
void faceYawn(Pose& p) noexcept
{
    faceHappy(p);
    p[MouthW] = 0.115f; p[MouthM] = 0; p[MouthH] = 0.165f; p[Blush] = 0.3f;
}

void faceSurprised(Pose& p) noexcept
{
    p[EyeW] = 0.205f; p[EyeM] = 0; p[EyeH] = 0.295f; p[EyeTilt] = 0;
    p[BrowY] = 0.09f; p[BrowTilt] = 6; p[MouthW] = 0.062f; p[MouthM] = 0; p[MouthH] = 0.080f;
}
void faceDetermined(Pose& p) noexcept
{
    p[EyeW] = 0.185f; p[EyeM] = -0.02f; p[EyeH] = 0.170f; p[EyeTilt] = 5;
    p[BrowY] = -0.055f; p[BrowTilt] = -17; p[BrowM] = 0.015f; p[MouthW] = 0.13f; p[MouthM] = -0.05f; p[MouthH] = 0;
}
void faceSad(Pose& p) noexcept
{
    p[EyeW] = 0.185f; p[EyeM] = 0; p[EyeH] = 0.150f; p[EyeTilt] = -8;
    p[BrowY] = 0.01f; p[BrowTilt] = 26; p[MouthW] = 0.10f; p[MouthM] = 0.045f; p[MouthH] = 0; p[Glow] = 0.5f;
}
// Quietly attentive, looking down at something in his lap.
void faceFocused(Pose& p) noexcept
{
    p[EyeH] = 0.165f; p[EyeW] = 0.185f; p[GazeY] = -0.075f; p[BrowY] = -0.02f; p[BrowTilt] = 8;
    p[MouthW] = 0.085f; p[MouthM] = -0.03f;
}

void setArms(Pose& p, int offset, float value) noexcept { p[ArmL + offset] = p[ArmR + offset] = value; }
// Plants a wrist at a world position.
void reach(Pose& p, int arm, Vec3 at) noexcept
{
    p[arm + ReachX] = at.x; p[arm + ReachY] = at.y; p[arm + ReachZ] = at.z; p[arm + Reach] = 1;
}
void setLegs(Pose& p, int offset, float value) noexcept { p[LegL + offset] = p[LegR + offset] = value; }

// ------------------------------------------------------------------ key poses
Pose drowsyPose() noexcept
{
    Pose p = standingPose();
    p[RootY] = -0.06f; p[ChestPitch] = 10; p[ChestRoll] = -2; p[ChestYaw] = 4;
    p[HeadPitch] = 6; p[HeadRoll] = -7; p[HeadYaw] = 11;
    setArms(p, Raise, 11); setArms(p, Forward, 14); setArms(p, ElbowForward, 5);
    setArms(p, ElbowSide, -4); setArms(p, Curl, 0.55f); setArms(p, Shrug, -0.05f);
    faceSleepy(p);
    return p;
}

Pose wavePose() noexcept
{
    Pose p = standingPose();
    p[RootX] = -0.05f; p[RootRoll] = 3; p[ChestRoll] = 4; p[ChestYaw] = 6;
    p[HeadRoll] = 9; p[HeadYaw] = 13; p[HeadPitch] = -3;
    p[ArmL + Raise] = 114; p[ArmL + Forward] = 20; p[ArmL + ElbowSide] = 20;
    p[ArmL + ElbowForward] = 12; p[ArmL + ForeTwist] = 0; p[ArmL + WristSide] = 0;
    p[ArmL + Curl] = 0.03f; p[ArmL + Shrug] = 0.05f;
    p[ArmR + Raise] = 30; p[ArmR + ElbowForward] = 24;
    faceHappy(p);
    return p;
}

Pose stretchPose() noexcept
{
    Pose p = standingPose();
    p[RootY] = 0.02f; p[ChestPitch] = -7; p[Squash] = 0.03f;
    p[HeadRoll] = 9; p[HeadYaw] = 13; p[HeadPitch] = -9;
    setArms(p, Raise, 106); setArms(p, Forward, 16); setArms(p, ElbowSide, 10);
    setArms(p, ElbowForward, 4); setArms(p, ForeTwist, 0); setArms(p, WristSide, 0);
    setArms(p, Curl, 1); setArms(p, Shrug, 0.06f);
    setLegs(p, FootX, 0); p[LegL + FootX] = 0.06f; p[LegR + FootX] = -0.06f;
    faceYawn(p);
    return p;
}

Pose crouchPose() noexcept
{
    Pose p = drowsyPose();
    p[RootX] = 0.12f; p[RootY] = -0.40f; p[RootZ] = -0.12f; p[RootPitch] = 14; p[RootRoll] = 8;
    p[ChestPitch] = 18; p[HeadPitch] = 6; p[HeadRoll] = 4; p[HeadYaw] = 4;
    setArms(p, Forward, 24); setArms(p, Raise, 34); setArms(p, ElbowForward, 30);
    reach(p, ArmR, {-0.62f, 0.52f, 0.52f}); reach(p, ArmL, {0.80f, 0.60f, 0.50f});
    setArms(p, Curl, 0.25f); setArms(p, ForeTwist, -90);
    return p;
}

Pose sittingPose() noexcept
{
    Pose p = crouchPose();
    p[RootX] = 0.45f; p[RootY] = -0.70f; p[RootZ] = -0.18f; p[RootPitch] = 0; p[RootRoll] = 30;
    p[RootYaw] = -14; p[ChestPitch] = 8; p[ChestRoll] = 6;
    p[HeadRoll] = 0; p[HeadPitch] = 8; p[HeadYaw] = 2; p[HeadFree] = 0.35f;
    p[ArmR + Raise] = 46; p[ArmR + Forward] = 14; p[ArmR + ElbowForward] = 10; p[ArmR + Curl] = 0.3f;
    p[ArmL + Forward] = 50; p[ArmL + Raise] = 6; p[ArmL + ElbowForward] = 46;
    reach(p, ArmR, {-0.42f, 0.36f, 0.45f}); reach(p, ArmL, {0.42f, 0.30f, 0.80f});
    p[LegL + FootX] = 0.62f; p[LegL + FootZ] = 0.30f; p[LegR + FootX] = 0.95f; p[LegR + FootZ] = 0.22f;
    return p;
}

Pose sleepingPose() noexcept
{
    Pose p = standingPose();
    p[RootX] = 0.92f; p[RootY] = -0.66f; p[RootZ] = -0.42f;
    p[RootYaw] = -26; p[RootRoll] = 78; p[RootPitch] = 0; p[RootSpin] = 18;
    p[ChestPitch] = 10; p[ChestRoll] = -4;
    p[HeadFree] = 1; p[HeadRoll] = 24; p[HeadYaw] = 4; p[HeadPitch] = 5;
    p[HeadX] = -0.30f; p[HeadY] = -0.42f; p[HeadZ] = 0.34f;
    p[ArmR + Raise] = 60; p[ArmR + Forward] = 60; p[ArmR + ElbowForward] = 50;
    p[ArmL + Raise] = 0; p[ArmL + Forward] = 62; p[ArmL + ElbowForward] = 40;
    setArms(p, Curl, 0.8f);
    reach(p, ArmR, {-0.05f, 0.29f, 0.72f}); reach(p, ArmL, {0.28f, 0.27f, 0.98f});
    p[LegL + FootX] = 1.15f; p[LegL + FootY] = 0.10f; p[LegL + FootZ] = 0.16f;
    p[LegR + FootX] = 2.10f; p[LegR + FootY] = 0.0f; p[LegR + FootZ] = 0.15f;
    faceAsleep(p);
    p[PropBed] = p[PropBlanket] = 1;
    return p;
}

Pose seatedPose() noexcept
{
    Pose p = standingPose();
    p[RootY] = -0.34f; p[RootZ] = -0.06f; p[RootPitch] = -5;
    p[ChestPitch] = 2; p[HeadPitch] = 2;
    setLegs(p, FootZ, 0.50f); setLegs(p, FootYaw, 14); setLegs(p, FootX, 0);
    p[LegL + FootX] = 0.02f; p[LegR + FootX] = -0.02f;
    setArms(p, Raise, 24); setArms(p, Forward, 30); setArms(p, ElbowForward, 42);
    p[PropChair] = 1;
    return p;
}

Pose readingPose() noexcept
{
    Pose p = seatedPose();
    // Half turned away, so that the pages he sees can be seen a little too.
    p[StageYaw] = 30; p[HeadYaw] = -6; p[HeadPitch] = 13; p[ChestPitch] = 3;
    p[HoldFrame] = 1;
    reach(p, ArmL, {0.62f, 0.05f, 0.66f}); reach(p, ArmR, {-0.62f, 0.05f, 0.66f});
    setArms(p, ForeTwist, -28); setArms(p, Curl, 0.62f); setArms(p, WristForward, 4);
    faceFocused(p);
    p[PropBook] = 1;
    return p;
}

Pose relaxingPose() noexcept
{
    Pose p = seatedPose();
    p[StageYaw] = -10; p[RootPitch] = -9; p[RootZ] = 0.02f; p[ChestPitch] = -4;
    p[HeadPitch] = -5; p[HeadRoll] = 7; p[HeadYaw] = 6;
    // Arms rest on the chair, one ankle swings.
    setArms(p, Raise, 34); setArms(p, Forward, 34); setArms(p, ElbowForward, 44); setArms(p, Curl, 0.4f);
    setLegs(p, FootZ, 0.66f); setLegs(p, FootY, 0.10f); setLegs(p, FootPitch, -20);
    faceAsleep(p); p[EyeM] = 0.13f; p[EyeW] = 0.21f; p[MouthW] = 0.13f; p[MouthM] = -0.075f; p[Blush] = 0.8f; p[Glow] = 0.9f;
    p[BrowY] = 0.04f; p[BrowTilt] = 12;
    return p;
}

Pose typingPose() noexcept
{
    Pose p = seatedPose();
    p[StageYaw] = -20; p[HeadYaw] = 7; p[HeadPitch] = 10; p[ChestPitch] = 7;
    p[HoldFrame] = 1;
    reach(p, ArmL, {0.36f, 0.24f, 0.44f}); reach(p, ArmR, {-0.36f, 0.24f, 0.44f});
    setArms(p, ForeTwist, -80); setArms(p, Curl, 0.45f); setArms(p, WristForward, -14);
    faceFocused(p);
    p[PropLaptop] = 1;
    return p;
}

// Hanging by the scruff: everything below the head is loose.
Pose heldPose() noexcept
{
    Pose p = standingPose();
    p[FeetFree] = 1; p[RootY] = 0.10f; p[Squash] = 0.035f;
    setLegs(p, FootPitch, 24); setLegs(p, FootY, 0.02f);
    setArms(p, Raise, 58); setArms(p, Forward, 12); setArms(p, ElbowForward, 22); setArms(p, ElbowSide, 14);
    setArms(p, ForeTwist, -20); setArms(p, Curl, 0.25f); setArms(p, Shrug, 0.06f);
    faceSurprised(p);
    return p;
}

Pose tuckedPose() noexcept
{
    Pose p = heldPose();
    p[ChestPitch] = 20; p[HeadPitch] = 14; p[Squash] = -0.03f;
    setLegs(p, FootY, 0.36f); setLegs(p, FootZ, 0.34f); setLegs(p, FootPitch, 10);
    setArms(p, Raise, 26); setArms(p, Forward, 52); setArms(p, ElbowForward, 78); setArms(p, Curl, 1);
    faceDetermined(p);
    return p;
}

Pose parachutePose() noexcept
{
    Pose p = heldPose();
    setArms(p, Raise, 128); setArms(p, Forward, 12); setArms(p, ElbowSide, 26); setArms(p, ElbowForward, 6);
    setArms(p, ForeTwist, 0); setArms(p, Curl, 0.95f);
    setLegs(p, FootPitch, 16);
    faceHappy(p);
    p[PropChute] = 1;
    return p;
}

// One knee and one fist down, the other arm flung back.
Pose heroPose() noexcept
{
    Pose p = standingPose();
    p[RootY] = -0.47f; p[RootX] = 0.04f; p[RootPitch] = 10; p[ChestPitch] = 22; p[ChestYaw] = 14; p[ChestRoll] = 5;
    p[HeadPitch] = 9; p[HeadYaw] = -8;
    p[LegL + FootX] = 0.20f; p[LegL + FootZ] = 0.44f; p[LegL + FootYaw] = 22;
    p[LegR + FootX] = -0.16f; p[LegR + FootZ] = -0.40f; p[LegR + FootPitch] = 38; p[LegR + FootY] = 0.06f;
    reach(p, ArmR, {-0.62f, 0.42f, 0.60f}); p[ArmR + Curl] = 1; p[ArmR + ForeTwist] = -40;
    p[ArmL + Raise] = 84; p[ArmL + Forward] = -34; p[ArmL + ElbowForward] = 6; p[ArmL + ElbowSide] = 6; p[ArmL + Curl] = 1;
    faceDetermined(p);
    return p;
}

const Track& waveTrack()
{
    static const Track track = [] {
        // Anticipation: sink and tuck the arm before throwing it up.
        Pose dip = standingPose();
        dip[RootY] = -0.09f; dip[Squash] = -0.03f; dip[ChestRoll] = -3; dip[HeadRoll] = -5;
        dip[ArmL + Raise] = 14; dip[ArmL + ElbowForward] = 34; dip[ArmR + Raise] = 34;
        dip[Blink] = 0.5f;
        Pose up = wavePose();
        up[RootY] = 0.03f; up[Squash] = 0.035f; up[ArmL + Raise] = 120;
        Pose tail = standingPose();
        tail[HeadRoll] = 4; tail[HeadYaw] = 4;
        return Track{{0.0f, standingPose()}, {0.20f, dip}, {0.70f, up}, {0.95f, wavePose()},
                     {2.50f, wavePose()}, {3.05f, tail}, {3.45f, standingPose()}};
    }();
    return track;
}

const Track& lieDownTrack()
{
    static const Track track = [] {
        Pose lowering = sleepingPose();
        lowering[RootY] = -0.60f; lowering[RootRoll] = 56; lowering[RootX] = 0.72f;
        lowering[HeadY] = -0.10f; lowering[HeadX] = -0.12f; lowering[HeadZ] = 0.15f;
        lowering[HeadRoll] = 14; lowering[HeadFree] = 0.8f;
        Pose settle = sleepingPose();
        settle[HeadY] -= 0.03f; settle[Squash] = -0.02f; settle[HeadRoll] += 3;
        // The bed inflates under his feet as he bends his knees.
        Pose crouch = crouchPose(), sit = sittingPose();
        crouch[PropBed] = sit[PropBed] = 1;
        lowering[PropBlanket] = 0; sit[PropBlanket] = 0;
        return Track{{0.0f, drowsyPose()}, {0.60f, crouch}, {1.15f, sit},
                     {1.75f, lowering}, {2.20f, settle}, {2.65f, sleepingPose()}};
    }();
    return track;
}

const Track& getUpTrack()
{
    static const Track track = [] {
        Pose stir = sleepingPose();
        stir[HeadY] += 0.07f; stir[HeadRoll] -= 6; faceSleepy(stir); stir[Glow] = 0.8f;
        Pose sit = sittingPose();
        sit[HeadPitch] = -2; sit[HeadRoll] = -4;
        Pose crouch = crouchPose();
        crouch[HeadPitch] = -4; crouch[EyeH] = 0.11f; crouch[Glow] = 0.95f;
        Pose rise = standingPose();
        rise[RootY] = 0.02f; rise[Squash] = 0.025f; faceSleepy(rise);
        rise[EyeH] = 0.12f; rise[Glow] = 1;
        sit[PropBed] = crouch[PropBed] = 1; sit[PropBlanket] = 0;
        return Track{{0.0f, sleepingPose()}, {0.40f, stir}, {1.05f, sit}, {1.50f, crouch}, {2.0f, rise}};
    }();
    return track;
}

const Track& stretchTrack()
{
    static const Track track = [] {
        Pose gather = standingPose();
        gather[RootY] = -0.10f; gather[Squash] = -0.03f; gather[ChestPitch] = 9;
        gather[HeadPitch] = 9; setArms(gather, ElbowForward, 60); setArms(gather, Raise, 34);
        faceSleepy(gather); gather[Glow] = 1;
        Pose peak = stretchPose();
        peak[Squash] = 0.05f; peak[ChestPitch] = -10; peak[HeadPitch] = -13;
        Pose relief = standingPose();
        relief[RootY] = -0.05f; relief[Squash] = -0.02f; relief[Blink] = 0.4f;
        return Track{{0.0f, standingPose()}, {0.32f, gather}, {0.85f, stretchPose()}, {1.45f, peak},
                     {1.80f, stretchPose()}, {2.38f, relief}, {2.75f, standingPose()}};
    }();
    return track;
}

Pose shifted(Pose p, int channel, float amount) noexcept { p[channel] += amount; return p; }

// The same pose seen in a mirror.
Pose mirrored(const Pose& p) noexcept
{
    Pose m = p;
    for (int i = 0; i < ArmR - ArmL; ++i) { m[ArmL + i] = p[ArmR + i]; m[ArmR + i] = p[ArmL + i]; }
    for (int i = 0; i < LegR - LegL; ++i) { m[LegL + i] = p[LegR + i]; m[LegR + i] = p[LegL + i]; }
    for (const int c : {RootX + 0, RootYaw + 0, RootRoll + 0, RootSpin + 0, ChestYaw + 0, ChestRoll + 0, HeadYaw + 0, HeadRoll + 0,
                        HeadX + 0, GazeX + 0, MouthX + 0, StageYaw + 0, ArmL + ReachX, ArmR + ReachX, LegL + FootX, LegR + FootX})
        m[c] = -m[c];
    return m;
}

const Track& sitDownTrack()
{
    static const Track track = [] {
        Pose dip = standingPose();
        dip[RootY] = -0.13f; dip[Squash] = -0.035f; dip[HeadPitch] = 5; setArms(dip, Forward, -12);
        // The chair pops up beneath him while he is in the air.
        Pose up = standingPose();
        up[RootY] = 0.40f; up[Squash] = 0.03f; setLegs(up, FootY, 0.40f); setLegs(up, FootZ, 0.26f);
        setArms(up, Raise, 52); setArms(up, ElbowForward, 30); up[PropChair] = 0.7f; up[HeadPitch] = -3;
        Pose land = seatedPose();
        land[Squash] = -0.05f; land[RootY] -= 0.03f; land[HeadPitch] = 8; setArms(land, Raise, 34); land[Blink] = 0.6f;
        return Track{{0.0f, standingPose()}, {0.24f, dip}, {0.54f, up}, {0.86f, land}, {1.12f, seatedPose()}};
    }();
    return track;
}

const Track& standUpTrack()
{
    static const Track track = [] {
        Pose lean = seatedPose();
        lean[ChestPitch] = 17; lean[HeadPitch] = -2; lean[Squash] = -0.04f; setArms(lean, Forward, 4);
        Pose up = standingPose();
        up[RootY] = 0.34f; up[Squash] = 0.03f; setLegs(up, FootY, 0.34f); setLegs(up, FootZ, 0.18f);
        setArms(up, Raise, 50); up[PropChair] = 0.25f;
        Pose land = standingPose();
        land[RootY] = -0.13f; land[Squash] = -0.045f; land[HeadPitch] = 5;
        return Track{{0.0f, seatedPose()}, {0.26f, lean}, {0.58f, up}, {0.88f, land}, {1.15f, standingPose()}};
    }();
    return track;
}

const Track& watchTrack()
{
    static const Track track = [] {
        Pose lift = standingPose();
        lift[HoldFrame] = 1; lift[PropWatch] = 1.2f;
        reach(lift, ArmL, {0.20f, 0.36f, 0.62f}); lift[ArmL + ForeTwist] = -58; lift[ArmL + Curl] = 1;
        lift[ArmL + Raise] = 66; lift[ArmL + Forward] = 26; lift[ArmL + ElbowSide] = -50;
        lift[ChestYaw] = -6; lift[HeadPitch] = 13; lift[HeadYaw] = 9; lift[HeadRoll] = -5;
        faceFocused(lift); lift[GazeX] = 0.05f;
        Pose aha = lift;
        faceSurprised(aha); aha[GazeX] = 0.04f; aha[GazeY] = -0.05f; aha[HeadPitch] = 5; aha[RootY] = 0.03f; aha[MouthM] = -0.05f; aha[MouthW] = 0.1f;
        Pose pleased = standingPose();
        faceHappy(pleased); pleased[HeadRoll] = 6; pleased[RootY] = -0.03f;
        return Track{{0.0f, standingPose()}, {0.62f, lift}, {1.55f, shifted(lift, HeadPitch, 3)}, {1.85f, aha},
                     {2.45f, aha}, {3.05f, pleased}, {3.6f, standingPose()}};
    }();
    return track;
}

const Track& alertTrack()
{
    static const Track track = [] {
        Pose dip = standingPose();
        dip[RootY] = -0.11f; dip[Squash] = -0.04f; faceSurprised(dip);
        Pose hop = standingPose();
        hop[RootY] = 0.30f; hop[Squash] = 0.04f; setLegs(hop, FootY, 0.27f); setLegs(hop, FootPitch, 14);
        setArms(hop, Raise, 66); setArms(hop, Curl, 0.2f); faceSurprised(hop); hop[HeadPitch] = -5;
        Pose land = standingPose();
        land[RootY] = -0.10f; land[Squash] = -0.04f; setArms(land, Raise, 46); faceSurprised(land);
        // Looks up at the news with a hand to his cheek.
        Pose look = standingPose();
        look[HeadYaw] = 17; look[HeadPitch] = -7; look[HeadRoll] = 7; look[ChestYaw] = 7; look[RootX] = 0.04f;
        faceSurprised(look); look[EyeH] = 0.26f; look[MouthM] = -0.055f; look[MouthW] = 0.12f; look[MouthH] = 0.05f;
        look[GazeX] = 0.07f; look[GazeY] = 0.05f;
        look[ArmL + Raise] = 62; look[ArmL + ElbowSide] = 62; look[ArmL + ElbowForward] = 26; look[ArmL + ForeTwist] = 0;
        look[ArmL + Curl] = 0.25f; look[ArmR + Raise] = 32;
        return Track{{0.0f, standingPose()}, {0.16f, dip}, {0.44f, hop}, {0.72f, land}, {1.05f, look},
                     {2.15f, shifted(look, HeadRoll, 3)}, {2.75f, standingPose()}};
    }();
    return track;
}

const Track& chargeTrack()
{
    static const Track track = [] {
        Pose gather = standingPose();
        gather[RootY] = -0.13f; gather[Squash] = -0.045f; gather[ChestPitch] = 9; gather[HeadPitch] = 8;
        setArms(gather, Raise, 34); setArms(gather, ElbowForward, 70); setArms(gather, Curl, 1); gather[Blink] = 0.8f;
        Pose flex = standingPose();
        flex[ChestPitch] = -6; flex[HeadPitch] = -5; flex[Squash] = 0.03f; faceHappy(flex); flex[Glow] = 1.35f;
        setArms(flex, Raise, 84); setArms(flex, Forward, 8); setArms(flex, ElbowSide, 88); setArms(flex, ElbowForward, 8);
        setArms(flex, ForeTwist, -50); setArms(flex, Curl, 1); setArms(flex, Shrug, 0.04f);
        Pose tail = standingPose();
        faceHappy(tail); tail[RootY] = -0.04f; tail[Glow] = 1.15f;
        return Track{{0.0f, standingPose()}, {0.34f, gather}, {0.86f, flex}, {2.10f, flex}, {2.75f, tail}, {3.3f, standingPose()}};
    }();
    return track;
}

const Track& lowBatteryTrack()
{
    static const Track track = [] {
        Pose slump = standingPose();
        slump[RootY] = -0.17f; slump[Squash] = -0.02f; slump[ChestPitch] = 15; slump[HeadPitch] = 10; slump[HeadRoll] = 7;
        setArms(slump, Raise, 9); setArms(slump, Forward, 20); setArms(slump, ElbowForward, 4); setArms(slump, Curl, 0.45f);
        setArms(slump, Shrug, -0.06f); faceSad(slump);
        Pose plead = slump;     // looks up at the viewer, then sinks again
        plead[HeadPitch] = -3; plead[HeadRoll] = 11; plead[EyeH] = 0.22f; plead[EyeW] = 0.19f; plead[RootY] = -0.13f;
        Pose shake = standingPose();
        shake[Blink] = 0.6f; shake[RootY] = -0.05f;
        return Track{{0.0f, standingPose()}, {0.75f, slump}, {1.7f, shifted(slump, HeadPitch, 3)}, {2.3f, plead}, {3.4f, plead},
                     {4.2f, slump}, {4.7f, shake}, {5.15f, standingPose()}};
    }();
    return track;
}

const Track& landSoftTrack()
{
    static const Track track = [] {
        Pose touch = standingPose();
        touch[RootY] = -0.03f; setArms(touch, Raise, 66); faceSurprised(touch);
        Pose squat = standingPose();
        squat[RootY] = -0.32f; squat[Squash] = -0.09f; squat[ChestPitch] = 12; squat[HeadPitch] = 7; squat[Blink] = 0.9f;
        setArms(squat, Raise, 50); setArms(squat, Forward, 22);
        Pose rise = standingPose();
        rise[RootY] = 0.03f; rise[Squash] = 0.03f; faceHappy(rise); setArms(rise, Raise, 34);
        Pose proud = standingPose();
        faceHappy(proud); proud[HeadRoll] = 5;
        return Track{{0.0f, touch}, {0.15f, squat}, {0.27f, shifted(squat, RootY, 0.02f)}, {0.62f, rise}, {0.95f, proud}, {1.35f, proud}, {1.7f, standingPose()}};
    }();
    return track;
}

const Track& landHeroTrack()
{
    static const Track track = [] {
        Pose touch = standingPose();
        touch[RootY] = -0.10f; setArms(touch, Raise, 40); setArms(touch, Forward, 40); faceDetermined(touch);
        Pose impact = heroPose();
        impact[RootY] -= 0.04f; impact[Squash] = -0.07f; impact[HeadPitch] = 14; impact[Blink] = 0.7f;
        Pose reveal = heroPose();       // slowly raises his head
        reveal[HeadPitch] = -19; reveal[HeadYaw] = -10; reveal[HeadRoll] = 4;
        Pose rise = standingPose();
        rise[RootY] = 0.02f; rise[Squash] = 0.03f; faceHappy(rise); rise[HeadRoll] = 6; setArms(rise, Raise, 32);
        return Track{{0.0f, touch}, {0.20f, impact}, {0.52f, heroPose()}, {0.86f, reveal}, {1.20f, reveal}, {1.75f, rise}, {2.25f, standingPose()}};
    }();
    return track;
}

float bell(float t) noexcept { return t <= 0 || t >= 1 ? 0.0f : std::sin(pi * t) * std::sin(pi * t); }

} // namespace

// ------------------------------------------------------------------- playback
RobotAnimator::RobotAnimator(unsigned seed) : shown_(standingPose()), base_(shown_), random_(seed), skeleton_(solve(shown_)) {}

float RobotAnimator::random(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random_);
}

bool RobotAnimator::isLyingDown() const noexcept
{
    return motion_ == Motion::Sleep || (motion_ == Motion::LieDown && motionTime_ > 0.9f)
        || (motion_ == Motion::GetUp && motionTime_ < 1.2f);
}

RobotAnimator::Posture RobotAnimator::postureOf(Motion motion) const noexcept
{
    switch (motion) {
    case Motion::LookOver: case Motion::ThumbsUp: return companySeated_ ? Posture::Seated : Posture::Standing;
    case Motion::Read: case Motion::Relax: case Motion::Type: case Motion::SitDown: return Posture::Seated;
    case Motion::Sleep: case Motion::LieDown: return Posture::Lying;
    case Motion::Held: case Motion::FallHop: case Motion::FallFlip: case Motion::FallParachute:
    case Motion::LandSoft: case Motion::LandHero: return Posture::Airborne;
    default: return Posture::Standing;
    }
}

void RobotAnimator::setClip(AnimationClip clip)
{
    if (clip == clip_) return;
    clip_ = clip;
    if (clip == AnimationClip::Sleep && clock_ == 0) {
        // Nobody has seen him yet: he is already in bed.
        motion_ = Motion::Sleep;
        shown_ = base_ = evaluate(motion_, 0);
        skeleton_ = solve(shown_);
        return;
    }
    route();
}

void RobotAnimator::route()
{
    const Motion wanted = nextMotion();
    // Looking over does not need him to get up or sit down.
    if (wanted == Motion::LookOver || wanted == Motion::ThumbsUp) companySeated_ = postureOf(motion_) == Posture::Seated;
    alertMirrored_ = hasAttention_ && attention_.x < 0;
    const Posture there = postureOf(wanted);
    // Being picked up, falling and landing happen to him whatever he is doing.
    if (there == Posture::Airborne || wanted == Motion::HopAside) {
        begin(wanted);
        if (wanted == Motion::LandSoft || wanted == Motion::LandHero) {
            dustAge_ = 0;
            dustSize_ = wanted == Motion::LandHero ? 1.35f : 0.8f;
        }
        return;
    }
    switch (motion_) {
    case Motion::Sleep:
        if (there != Posture::Lying) begin(Motion::GetUp);
        return;
    case Motion::LieDown:
        if (there == Posture::Lying) return;
        if (motionTime_ > 0.5f) begin(Motion::GetUp, std::fmax(0.35f, 2.0f - motionTime_ * 0.9f));
        else begin(wanted);
        return;
    case Motion::GetUp:
        // Reverse a half-finished get-up from the matching height; anything
        // else waits until he stands.
        if (there == Posture::Lying) begin(Motion::LieDown, std::fmax(0.0f, 2.2f - motionTime_ * 1.1f));
        return;
    case Motion::SitDown:
        if (there != Posture::Seated) begin(Motion::StandUp, std::fmax(0.0f, 1.0f - motionTime_));
        return;
    case Motion::StandUp:
        if (there == Posture::Seated) begin(Motion::SitDown, std::fmax(0.0f, 1.0f - motionTime_));
        return;
    default:
        break;
    }
    if (postureOf(motion_) == Posture::Seated && there != Posture::Seated) begin(Motion::StandUp);
    else if (postureOf(motion_) != Posture::Seated && there == Posture::Seated) begin(Motion::SitDown);
    else if (there == Posture::Lying) begin(Motion::LieDown);
    else begin(wanted);
}

RobotAnimator::Motion RobotAnimator::nextMotion() const noexcept
{
    switch (clip_) {
    case AnimationClip::Neutral: return Motion::Neutral;
    case AnimationClip::Idle: return Motion::Idle;
    case AnimationClip::Wave: return Motion::Wave;
    case AnimationClip::Drowsy: return Motion::Drowsy;
    case AnimationClip::Sleep: return Motion::Sleep;
    case AnimationClip::Wake: return Motion::Stretch;
    case AnimationClip::Read: return Motion::Read;
    case AnimationClip::Relax: return Motion::Relax;
    case AnimationClip::Type: return Motion::Type;
    case AnimationClip::CheckWatch: return Motion::Watch;
    case AnimationClip::Alert: return Motion::Alert;
    case AnimationClip::Charge: return Motion::Charge;
    case AnimationClip::LowBattery: return Motion::LowBattery;
    case AnimationClip::LookOver: return Motion::LookOver;
    case AnimationClip::ThumbsUp: return Motion::ThumbsUp;
    case AnimationClip::HopAside: return Motion::HopAside;
    case AnimationClip::Held: return Motion::Held;
    case AnimationClip::FallHop: return Motion::FallHop;
    case AnimationClip::FallFlip: return Motion::FallFlip;
    case AnimationClip::FallParachute: return Motion::FallParachute;
    case AnimationClip::LandSoft: return Motion::LandSoft;
    case AnimationClip::LandHero: return Motion::LandHero;
    }
    return Motion::Neutral;
}

void RobotAnimator::begin(Motion motion, float time)
{
    motion_ = motion;
    motionTime_ = time;
    constexpr float step = 1.0f / 120;
    const Pose now = evaluate(motion, time), next = evaluate(motion, time + step);
    // After a somersault he is upright again, not 360 degrees away from it.
    base_[RootRoll] -= 360 * std::round((base_[RootRoll] - now[RootRoll]) / 360);
    for (int c = 0; c < ChannelCount; ++c) {
        auto& carry = carry_[static_cast<std::size_t>(c)];
        carry.x = base_[c] - now[c];
        carry.v = velocity_[c] - (next[c] - now[c]) / step;
        // Long arm travel takes longer, as it does for real limbs.
        carry.pace = c >= ArmL && c < LegL ? 1 - 0.38f * smooth(35, 100, std::fabs(carry.x)) : 1.0f;
        // Caught in the middle of a somersault: swing upright, do not snap.
        if (c == RootRoll || c == RootX || c == RootY)
            carry.pace = 1 - 0.48f * smooth(25, 120, std::fabs(base_[RootRoll] - now[RootRoll]));
    }
}

void RobotAnimator::advance(float seconds)
{
    if (seconds <= 0) return;
    // Large gaps (sleeping laptop, debugger) must not fast-forward the motion.
    const float dt = std::fmin(seconds, 0.1f);
    clock_ += dt;
    motionTime_ += dt;

    dustAge_ += dt;

    if (motion_ == Motion::LieDown && motionTime_ >= 2.8f) begin(Motion::Sleep);
    else if ((motion_ == Motion::GetUp && motionTime_ >= 1.95f) || (motion_ == Motion::StandUp && motionTime_ >= 1.15f)) {
        // Standing now, so carry on to whatever is wanted.
        motion_ = Motion::Idle;
        route();
    } else if (motion_ == Motion::SitDown && motionTime_ >= 1.12f) begin(nextMotion());
    else if (motion_ == Motion::Wave && motionTime_ >= 3.5f && clip_ != AnimationClip::Wave) begin(nextMotion());

    updateIdleLife(dt);
    // His eyes follow a moving target with a slight delay.
    attentionNow_ = attentionNow_ + (attention_ - attentionNow_) * (1 - std::exp(-dt * 4.5f));
    {   // Pendulum: his body trails behind the hand that carries him.
        const bool hanging = postureOf(motion_) == Posture::Airborne;
        const float wanted = hanging ? std::clamp(-bodyVelocity_ * 2.2f, -36.0f, 36.0f) : 0.0f;
        swing_.x -= wanted;
        relax(swing_.x, swing_.v, {1.15f, hanging ? 0.30f : 0.8f, 0}, dt);
        swing_.x += wanted;
    }

    const Pose target = evaluate(motion_, motionTime_);
    float peak = 0;
    for (int c = 0; c < ChannelCount; ++c) {
        auto& carry = carry_[static_cast<std::size_t>(c)];
        JointFeel feel = feelOf(c);
        feel.frequency *= carry.pace;
        relax(carry.x, carry.v, feel, dt);
        const float value = target[c] + carry.x;
        // A sheet that has landed starts over on the other side; that is no speed.
        velocity_[c] = c == PageRoot || c == PageEdge ? 0.0f : (value - base_[c]) / dt;
        base_[c] = value;
        // Blinks and expressions read fine at the resting rate; only body
        // movement is worth 60 frames per second.
        const bool angle = !(c <= RootZ || c == Squash || (c >= HeadX && c <= HeadFree) || c >= LegL);
        if (c < EyeW) peak = std::fmax(peak, std::fabs(velocity_[c]) * (angle ? 1.0f / 40 : 1.0f / 0.35f));
    }
    // Lift a foot while a transition is moving it, so it steps, not slides.
    shown_ = base_;
    for (std::size_t i = 0; i < footLift_.size(); ++i) {
        const int leg = i == 0 ? LegL : LegR;
        const float speed = std::hypot(velocity_[leg + FootX], velocity_[leg + FootZ]);
        const float wanted = (1 - clamp01(base_[FeetFree])) * std::fmin(0.10f, std::fmax(0.0f, speed - 0.05f) * 0.09f);
        footLift_[i] += (wanted - footLift_[i]) * (1 - std::exp(-dt * 14));
        shown_[leg + FootY] += footLift_[i];
    }
    activity_ = std::fmax(peak, activity_ * std::exp(-dt * 12));

    updateAntenna(dt);

    const auto ease = [&](float& value, bool on, float rate) {
        value += ((on ? 1.0f : 0.0f) - value) * (1 - std::exp(-dt * rate));
    };
    ease(waveFx_, motion_ == Motion::Wave && motionTime_ > 0.6f && motionTime_ < 2.4f, 9);
    ease(burstFx_, (motion_ == Motion::Wave && motionTime_ > 0.4f && motionTime_ < 1.5f)
             || (motion_ == Motion::Stretch && motionTime_ > 0.8f && motionTime_ < 1.8f), 10);
    ease(sleepFx_, motion_ == Motion::Sleep, 1.5f);
    ease(drowsyFx_, motion_ == Motion::Drowsy, 3);
    ease(noteFx_, motion_ == Motion::Relax, 2);
    ease(alertFx_, motion_ == Motion::Alert && motionTime_ > 0.25f && motionTime_ < 2.0f, 14);
    ease(thumbFx_, motion_ == Motion::ThumbsUp && shown_[ThumbUp] > 0.8f, 9);
    ease(boltFx_, motion_ == Motion::Charge && motionTime_ > 0.55f && motionTime_ < 2.3f, 12);
    ease(batteryFx_, motion_ == Motion::LowBattery && motionTime_ > 0.5f && motionTime_ < 4.2f, 8);
}

int RobotAnimator::suggestedFrameRate() const noexcept
{
    if (activity_ > 0.45f || motion_ == Motion::HopAside || postureOf(motion_) == Posture::Airborne) return 60;
    if (motion_ == Motion::Sleep) return 12;
    return 24;   // slow enough here that a step stays below half a pixel
}

// --------------------------------------------------------------------- motion
void RobotAnimator::layerBreathing(Pose& p, float amount) const noexcept
{
    const float w = 2 * pi * 0.27f * clock_;
    const auto wave = [&](float lag) { return std::sin(w - lag); };
    p[RootY] += amount * 0.022f * (wave(0) - 1);
    p[ChestPitch] -= amount * 1.3f * wave(0.4f);
    p[HeadPitch] += amount * 1.2f * wave(0.9f);
    for (const int arm : {static_cast<int>(ArmL), static_cast<int>(ArmR)}) {
        const float phase = arm == ArmL ? 0.8f : 1.05f;
        p[arm + Shrug] += amount * 0.014f * wave(0.3f);
        p[arm + Raise] += amount * 2.2f * wave(phase);
        p[arm + ElbowForward] += amount * 2.6f * wave(phase + 0.5f);
        p[arm + WristSide] += amount * 2.5f * wave(phase + 0.9f);
    }
    // Slow, never-repeating shift of weight between the feet.
    const float sway = 0.6f * std::sin(0.61f * clock_) + 0.4f * std::sin(0.37f * clock_ + 1.3f);
    p[RootX] += amount * 0.045f * sway;
    p[RootRoll] -= amount * 1.1f * sway;
    p[ChestRoll] += amount * 1.6f * sway;
    p[HeadRoll] += amount * 1.0f * std::sin(0.61f * clock_ - 0.7f);
}

void RobotAnimator::layerGlance(Pose& p) const noexcept
{
    const float t = glanceTime_ / glanceLength_;
    // Eyes arrive first, the head follows and the chest joins in last.
    const float eyes = smooth(0, 0.14f, glanceTime_), head = smooth(0.05f, 0.55f, glanceTime_),
                chest = smooth(0.18f, 0.95f, glanceTime_);
    const auto along = [&](float from, float to, float w) { return from + (to - from) * w; };
    const float headYaw = along(lookFrom_.x, look_.x, head);
    p[HeadYaw] += headYaw;
    p[HeadPitch] += along(lookFrom_.y, look_.y, head);
    p[HeadRoll] += along(lookFrom_.z, look_.z, head);
    p[ChestYaw] += 0.28f * along(lookFrom_.x, look_.x, chest);
    p[GazeX] += 0.0045f * along(lookFrom_.x, look_.x, eyes) + 0.004f * (along(lookFrom_.x, look_.x, eyes) - headYaw);
    p[GazeY] -= 0.006f * along(lookFrom_.y, look_.y, eyes);

    if (glance_ == Glance::Bounce) {
        const float hop = std::fabs(std::sin(2 * pi * t)) * bell(t);
        p[RootY] += 0.10f * hop - 0.05f * bell(t);
        p[Squash] += 0.05f * (hop - 0.5f) * bell(t);
        setArms(p, Raise, p[ArmL + Raise] + 16 * bell(t) + 6 * hop);
        p[MouthM] -= 0.02f * bell(t);
        p[BrowY] += 0.05f * bell(t);
    } else if (glance_ == Glance::Shrug) {
        const float lift = bell(t);
        for (const int arm : {static_cast<int>(ArmL), static_cast<int>(ArmR)}) {
            p[arm + Shrug] += 0.06f * lift;
            p[arm + ElbowForward] += 26 * lift;
            p[arm + ForeTwist] += 26 * lift;
            p[arm + Curl] -= 0.4f * lift;
        }
        p[ChestPitch] -= 3 * lift;
    }
}

// Rotates him about a point above the pelvis, as if held or strapped there.
void RobotAnimator::layerSwing(Pose& p, float pivot) const noexcept
{
    const float a = radians(swing_.x);
    p[RootRoll] += swing_.x;
    p[RootX] += std::sin(a) * pivot;
    p[RootY] += (1 - std::cos(a)) * pivot;
    // Loose parts lag behind the body.
    const float lag = std::clamp(swing_.v * 0.035f, -16.0f, 16.0f);
    p[ChestRoll] -= lag * 0.25f;
    p[HeadRoll] -= swing_.x * 0.35f;
    for (const int leg : {static_cast<int>(LegL), static_cast<int>(LegR)}) p[leg + FootX] -= lag * 0.010f;
    p[ArmL + Raise] += lag; p[ArmR + Raise] -= lag;
}

Vec3 RobotAnimator::facing() const noexcept
{
    // He stands on the lower edge and looks out over the desktop, so targets
    // are treated as lying some way in front of him.
    const float yaw = std::atan2(attentionNow_.x, 8.0f) * 180 / pi, pitch = -std::atan2(attentionNow_.y, 9.0f) * 180 / pi;
    return {std::clamp(yaw, -38.0f, 38.0f), std::clamp(pitch * 0.75f, -22.0f, 10.0f), 0};
}

Pose RobotAnimator::evaluate(Motion motion, float time) const
{
    Pose p;
    float blinkAllowed = 1;
    switch (motion) {
    case Motion::Neutral:
        p = standingPose();
        layerBreathing(p, 0.6f);
        break;
    case Motion::Idle:
        p = standingPose();
        layerBreathing(p, 1);
        layerGlance(p);
        break;
    case Motion::Wave: {
        // While the wave clip stays selected, keep greeting in rounds.
        const float loop = clip_ == AnimationClip::Wave ? std::fmod(time, 4.4f) : time;
        p = sampleTrack(waveTrack(), loop);
        layerBreathing(p, 0.5f);
        const float amount = smooth(0.66f, 1.0f, loop) * (1 - smooth(2.20f, 2.60f, loop));
        const float w = 2 * pi * 1.8f * (loop - 0.5f);
        p[ArmL + Raise] += amount * 4 * std::sin(w);
        p[ArmL + ElbowSide] += amount * 21 * std::sin(w - 0.55f);
        p[ArmL + WristSide] += amount * 17 * std::sin(w - 1.25f);
        p[ChestRoll] += amount * 1.6f * std::sin(w + 0.4f);
        p[HeadRoll] += amount * 2.2f * std::sin(w * 0.5f);
        p[RootY] += amount * 0.018f * std::sin(w * 2);
        blinkAllowed = 1 - smooth(0.2f, 0.5f, loop) * (1 - smooth(2.6f, 2.9f, loop));
        break;
    }
    case Motion::Drowsy: {
        // Nodding off: the head sinks slowly, then catches itself.
        p = drowsyPose();
        layerBreathing(p, 0.8f);
        const float cycle = std::fmod(time, 2.6f) / 2.6f;
        const float nod = smooth(0.05f, 0.72f, cycle) * (1 - smooth(0.76f, 0.90f, cycle));
        p[HeadPitch] += -3 + 11 * nod;
        p[HeadRoll] -= 5 * nod;
        p[ChestPitch] += 4 * nod;
        p[RootY] -= 0.03f * nod;
        p[EyeH] -= 0.035f * nod;
        p[BrowY] += 0.05f * smooth(0.76f, 0.86f, cycle) * (1 - smooth(0.88f, 1, cycle));
        blinkAllowed = 0;
        break;
    }
    case Motion::LieDown:
        p = sampleTrack(lieDownTrack(), time);
        blinkAllowed = 0;
        break;
    case Motion::Sleep: {
        p = sleepingPose();
        const float w = 2 * pi * 0.20f * clock_;
        const float breath = std::sin(w);
        p[ChestPitch] -= 2.2f * breath;
        p[RootRoll] -= 1.5f * breath;
        p[Squash] += 0.010f * breath;
        p[HeadY] += 0.014f * std::sin(w - 0.5f);
        p[HeadRoll] += 0.9f * std::sin(w - 0.6f);
        p[PropBlanket] += 0.018f * breath;
        p[ArmL + Shrug] += 0.02f * breath;
        p[MouthH] += 0.006f * (1 + std::sin(w - 0.4f));
        p[Glow] += 0.16f * breath;
        blinkAllowed = 0;
        break;
    }
    case Motion::GetUp:
        p = sampleTrack(getUpTrack(), time);
        break;
    case Motion::Stretch: {
        p = sampleTrack(stretchTrack(), time);
        const float strain = smooth(0.8f, 1.1f, time) * (1 - smooth(1.5f, 1.8f, time));
        setArms(p, ElbowSide, p[ArmL + ElbowSide] + strain * 1.4f * std::sin(time * 46));
        layerBreathing(p, smooth(1.9f, 2.6f, time));
        break;
    }
    case Motion::SitDown:
        p = sampleTrack(sitDownTrack(), time);
        break;
    case Motion::StandUp:
        p = sampleTrack(standUpTrack(), time);
        break;
    case Motion::Read: {
        p = readingPose();
        layerBreathing(p, 0.55f);
        // Eyes sweep line by line; every page ends with a flick of the hand.
        constexpr float page = 7.5f;
        const float t = std::fmod(time, page), line = std::fmod(t, 1.25f) / 1.25f;
        const float along = line < 0.82f ? line / 0.82f : 1 - smooth(0.82f, 1, line);
        const float reading = 1 - smooth(5.9f, 6.1f, t);
        p[GazeX] += reading * (0.045f - 0.09f * along);
        p[HeadYaw] += reading * (2.0f - 4.0f * along);
        // The hand lifts the free edge and lets go past the middle; the rest of
        // the sheet follows and falls onto the other side by itself.
        if (t < 7.3f) { p[PageEdge] = smooth(6.10f, 7.10f, t); p[PageRoot] = smooth(6.24f, 7.00f, t); }
        const float grip = smooth(5.45f, 6.05f, t) * (1 - smooth(6.72f, 7.40f, t));
        const float around = 4 * grip * (1 - grip);     // past the edge of the book, not through it
        const Vec3 fingers = pageEdge(std::fmin(p[PageEdge], 0.58f), 0.10f) + Vec3{-0.22f, -0.10f, -0.16f};
        p[ArmR + ReachX] += (fingers.x - p[ArmR + ReachX]) * grip - 0.24f * around;
        p[ArmR + ReachY] += (fingers.y - p[ArmR + ReachY]) * grip;
        p[ArmR + ReachZ] += (fingers.z - p[ArmR + ReachZ]) * grip - 0.20f * around;
        p[ArmR + Curl] -= 0.25f * grip;
        // He follows the page with his eyes.
        const float follow = bell((t - 6.0f) / 1.2f);
        p[HeadYaw] += follow * (-4 + 8 * p[PageEdge]);
        // Now and then something is funny.
        const float chapter = std::fmod(time, page * 3);
        const float laugh = smooth(16.5f, 16.8f, chapter) * (1 - smooth(18.6f, 19.0f, chapter));
        if (laugh > 0) {
            Pose happy = p;
            faceHappy(happy);
            for (int c = EyeW; c <= Blush; ++c) p[c] += (happy[c] - p[c]) * laugh;
            p[HeadPitch] -= 11 * laugh;
            p[RootY] += laugh * 0.016f * std::sin(chapter * 26);
            p[HeadRoll] += laugh * 5;
        }
        break;
    }
    case Motion::Relax: {
        p = relaxingPose();
        layerBreathing(p, 0.9f);
        const float beat = 2 * pi * 0.8f * time;     // humming along
        p[HeadRoll] += 4.5f * std::sin(beat * 0.5f);
        p[HeadPitch] += 1.6f * std::sin(beat);
        p[LegL + FootPitch] += 13 * std::sin(beat);
        p[LegL + FootYaw] += 7 * std::sin(beat * 0.5f);
        p[LegR + FootPitch] -= 6 * std::sin(beat);
        p[ArmL + WristForward] += 7 * std::sin(beat);
        blinkAllowed = 0;
        break;
    }
    case Motion::Type: {
        p = typingPose();
        layerBreathing(p, 0.6f);
        // Bursts of keys with short pauses to think.
        const float burst = smooth(-0.35f, 0.0f, std::sin(time * 0.9f) + 0.55f * std::sin(time * 2.3f + 1));
        const float w = 2 * pi * 3.1f * time;
        p[ArmL + ReachY] += burst * 0.040f * std::sin(w); p[ArmR + ReachY] += burst * 0.040f * std::sin(w + 2.6f);
        p[ArmL + ReachX] += burst * 0.05f * std::sin(w * 0.31f); p[ArmR + ReachX] += burst * 0.05f * std::sin(w * 0.27f + 2);
        p[ChestRoll] += burst * 0.7f * std::sin(w * 0.5f);
        p[HeadPitch] += burst * 1.1f * std::sin(w * 0.5f) - (1 - burst) * 5;
        p[HeadRoll] += (1 - burst) * 6;
        p[GazeX] += 0.03f * std::sin(time * 1.7f);
        p[GazeY] += (1 - burst) * 0.07f;
        break;
    }
    case Motion::Watch: {
        const float t = clip_ == AnimationClip::CheckWatch ? std::fmod(time, 5.0f) : time;
        p = sampleTrack(watchTrack(), t);
        layerBreathing(p, 0.6f);
        break;
    }
    case Motion::Alert: {
        const float t = std::fmod(time, 4.0f);
        p = sampleTrack(alertTrack(), t);
        if (alertMirrored_) p = mirrored(p);
        if (hasAttention_) {
            // Turn to where it really is.
            const float at = smooth(0.72f, 1.1f, t) * (1 - smooth(2.15f, 2.7f, t));
            const Vec3 look = facing();
            p[HeadYaw] += at * 0.85f * (look.x - (alertMirrored_ ? -17.0f : 17.0f));
            p[HeadPitch] += at * 0.7f * (look.y + 7);
        }
        layerBreathing(p, 0.5f);
        break;
    }
    case Motion::LookOver:
    case Motion::ThumbsUp: {
        const bool thumb = motion == Motion::ThumbsUp;
        const float t = std::fmod(time, thumb ? 4.6f : 5.0f);
        p = companySeated_ ? typingPose() : standingPose();
        layerBreathing(p, 0.7f);
        const float back = thumb ? 1 - smooth(1.0f, 1.45f, t) : 1 - smooth(4.4f, 4.9f, t);
        const float look = smooth(0.02f, 0.5f, t) * back, eyes = smooth(0, 0.16f, t) * back;
        // Curious: eyes first, then the head, leaning in a little.
        const Vec3 to = facing();
        const float yaw = to.x - p[StageYaw] * 0.9f;
        Pose curious = standingPose();
        curious[EyeH] = 0.235f; curious[BrowY] = 0.045f; curious[BrowTilt] = 9;
        curious[GazeX] = 0.0035f * to.x; curious[GazeY] = -0.0045f * to.y;
        curious[MouthW] = 0.105f; curious[MouthM] = -0.05f;
        for (int c = EyeW; c <= Glow; ++c) p[c] += (curious[c] - p[c]) * eyes;
        p[HeadYaw] += (yaw - p[HeadYaw]) * look;
        p[HeadPitch] += (to.y - p[HeadPitch]) * look;
        p[HeadRoll] += look * 5 * (to.x < 0 ? 1.0f : -1.0f);
        p[ChestYaw] += look * 0.22f * yaw;
        p[ChestPitch] += look * 3;
        if (!thumb) {
            // Mm-hm: two small nods.
            const float nod = smooth(1.25f, 1.4f, t) * (1 - smooth(2.1f, 2.3f, t));
            p[HeadPitch] += nod * 5 * std::sin(2 * pi * 2.1f * (t - 1.25f));
            break;
        }
        // Then a thumbs up for the user, with a small bounce.
        const float up = smooth(1.0f, 1.42f, t) * (1 - smooth(3.0f, 3.45f, t));
        Pose cheer = p;
        faceHappy(cheer);
        cheer[HeadYaw] = -p[StageYaw] * 0.85f - 3; cheer[HeadPitch] = -4; cheer[HeadRoll] = -8;
        cheer[HoldFrame] = 1; cheer[ThumbUp] = 1;
        cheer[ArmL + Raise] = 34; cheer[ArmL + Forward] = 10; cheer[ArmL + ElbowForward] = 40; cheer[ArmL + ElbowSide] = 30;
        cheer[ArmL + Curl] = 1; cheer[ArmL + WristForward] = 0; cheer[ArmL + WristSide] = 0;
        reach(cheer, ArmL, {1.20f, 0.20f, 0.36f});
        const float smile = smooth(1.0f, 1.25f, t) * (1 - smooth(3.1f, 3.5f, t));
        for (int c = 0; c < ChannelCount; ++c) p[c] += (cheer[c] - p[c]) * (c >= EyeW && c <= Glow ? smile : up);
        const float pump = up * std::exp(-std::fmax(t - 1.4f, 0.0f) * 1.6f) * std::sin(2 * pi * 2.0f * (t - 1.42f));
        p[ArmL + ReachY] += 0.055f * pump;
        p[RootY] += 0.02f * pump;
        blinkAllowed = 1 - smile;
        break;
    }
    case Motion::HopAside: {
        using namespace HopTiming;
        const float t = std::fmod(time, period);
        p = standingPose();
        const float s = clamp01((t - liftOff) / (touchDown - liftOff));
        const float air = bell(s);
        const float rest = t > touchDown ? t - touchDown : t + period - touchDown;
        const float squat = bell(rest / (period - touchDown + liftOff));
        p[StageYaw] = heading_ * 34;
        p[HeadYaw] = -heading_ * 8;
        p[RootY] = 0.44f * air - 0.13f * squat;
        p[Squash] = 0.035f * air - 0.045f * squat;
        setLegs(p, FootY, 0.42f * air); setLegs(p, FootZ, 0.10f * air); setLegs(p, FootPitch, 10 * air);
        setArms(p, Raise, 34 + 12 * air); setArms(p, Forward, 10 - 8 * air); setArms(p, ElbowForward, 34);
        p[ChestPitch] = 5 + 5 * squat; p[HeadPitch] = 3 - 5 * air;
        faceSurprised(p); p[MouthM] = -0.05f; p[MouthW] = 0.09f; p[EyeH] = 0.265f;
        blinkAllowed = 0;
        break;
    }
    case Motion::Charge: {
        const float t = std::fmod(time, 4.4f);
        p = sampleTrack(chargeTrack(), t);
        layerBreathing(p, 0.4f);
        const float power = smooth(0.8f, 1.1f, t) * (1 - smooth(2.0f, 2.4f, t)), w = 2 * pi * 2.1f * (t - 0.8f);
        p[Glow] += power * 0.25f * std::sin(w);
        setArms(p, ElbowSide, p[ArmL + ElbowSide] + power * 5 * std::sin(w));
        p[RootY] += power * 0.03f * std::sin(w);
        p[ChestPitch] -= power * 1.5f * std::sin(w);
        break;
    }
    case Motion::LowBattery: {
        const float t = std::fmod(time, 6.2f);
        p = sampleTrack(lowBatteryTrack(), t);
        layerBreathing(p, 0.7f);
        const float weak = smooth(0.5f, 1.0f, t) * (1 - smooth(4.2f, 4.7f, t));
        p[Glow] -= weak * 0.28f * smooth(0.2f, 0.9f, std::sin(t * 7.3f) * std::sin(t * 3.1f));
        break;
    }
    case Motion::Held: {
        p = heldPose();
        // Startled first, then he decides that this is fun.
        const float joy = smooth(0.9f, 1.4f, time);
        Pose happy = p;
        faceHappy(happy);
        happy[EyeW] = 0.20f; happy[EyeM] = 0; happy[EyeH] = 0.25f;
        for (int c = EyeW; c <= Blush; ++c) p[c] += (happy[c] - p[c]) * joy;
        const float kick = 2 * pi * 1.15f * time, strength = 0.45f + 0.55f * std::sin(time * 0.8f) * std::sin(time * 0.8f);
        p[LegL + FootZ] += strength * 0.15f * std::sin(kick); p[LegR + FootZ] -= strength * 0.15f * std::sin(kick);
        p[LegL + FootY] += strength * 0.05f * (1 + std::sin(kick + 1)); p[LegR + FootY] += strength * 0.05f * (1 - std::sin(kick + 1));
        p[LegL + FootPitch] += strength * 14 * std::sin(kick + 0.6f); p[LegR + FootPitch] -= strength * 14 * std::sin(kick + 0.6f);
        setArms(p, Raise, p[ArmL + Raise] + 7 * std::sin(time * 2 * pi * 0.9f));
        layerSwing(p, 1.9f);
        break;
    }
    case Motion::FallHop:
        p = heldPose();
        setArms(p, Raise, 96); setLegs(p, FootY, 0.12f);
        layerSwing(p, 1.0f);
        break;
    case Motion::FallFlip: {
        // Tuck, one full turn about his middle, then open up for the landing.
        const float phase = clamp01(time / fallDuration_);
        const float tuck = smooth(0.02f, 0.28f, phase) * (1 - smooth(0.54f, 0.97f, phase));
        const Pose loose = heldPose(), ball = tuckedPose();
        for (int c = 0; c < ChannelCount; ++c) p[c] = loose[c] + (ball[c] - loose[c]) * tuck;
        const float spin = 0.5f * smooth(0.04f, 0.92f, phase) + 0.5f * clamp01((phase - 0.06f) / 0.86f);
        const float a = 2 * pi * spin;
        constexpr float middle = 1.05f;
        p[RootRoll] += 360 * spin;
        p[RootX] += std::sin(a) * middle;
        p[RootY] += (1 - std::cos(a)) * middle;
        blinkAllowed = 0;
        break;
    }
    case Motion::FallParachute: {
        const float open = smooth(0.24f, 0.62f, time);
        const Pose loose = heldPose(), hanging = parachutePose();
        for (int c = 0; c < ChannelCount; ++c) p[c] = loose[c] + (hanging[c] - loose[c]) * open;
        p[PropChute] = open * (1 + 0.14f * bell((time - 0.45f) / 0.5f));
        // The canopy catches him with a tug, then he sways below it.
        const float tug = bell((time - 0.36f) / 0.55f);
        p[Squash] += 0.06f * tug; p[RootY] += 0.12f * tug;
        const float settle = smooth(0.5f, 1.2f, time), sway = 2 * pi * 0.42f * (time - 0.5f);
        p[RootRoll] += settle * 6 * std::sin(sway);
        p[RootX] += settle * 0.20f * std::sin(sway);
        p[HeadRoll] -= settle * 4 * std::sin(sway - 0.4f);
        p[ChestYaw] += settle * 7 * std::sin(sway * 0.6f);
        const float kick = settle * std::sin(2 * pi * 0.9f * time);
        p[LegL + FootZ] += 0.13f * kick; p[LegR + FootZ] -= 0.13f * kick;
        p[LegL + FootPitch] += 9 * kick; p[LegR + FootPitch] -= 9 * kick;
        // Reaches for the ground with his feet at the end.
        const float ready = smooth(fallDuration_ - 0.55f, fallDuration_ - 0.1f, time);
        setLegs(p, FootPitch, p[LegL + FootPitch] * (1 - ready));
        layerSwing(p, 1.4f);
        break;
    }
    case Motion::LandSoft:
        p = sampleTrack(landSoftTrack(), time);
        layerBreathing(p, smooth(1.2f, 1.8f, time));
        break;
    case Motion::LandHero:
        p = sampleTrack(landHeroTrack(), time);
        layerBreathing(p, smooth(1.6f, 2.3f, time));
        break;
    }

    const float blink = blinkTime_ < 0.20f
        ? smooth(0, 0.06f, blinkTime_) * (1 - smooth(0.09f, 0.20f, blinkTime_)) : 0.0f;
    p[Blink] = std::fmax(p[Blink], blink * blinkAllowed);
    return p;
}

void RobotAnimator::updateIdleLife(float dt)
{
    blinkTime_ += dt;
    nextBlink_ -= dt;
    if (nextBlink_ <= 0) {
        blinkTime_ = 0;
        nextBlink_ = random(0, 1) < 0.16f ? 0.26f : random(2.2f, 5.4f);
    }

    glanceTime_ += dt;
    if (motion_ != Motion::Idle) {
        nextGlance_ = 1.4f;
        glance_ = Glance::None;
        lookFrom_ = look_ = {};
        glanceTime_ = 10;
        return;
    }
    nextGlance_ -= dt;
    if (nextGlance_ > 0) return;

    lookFrom_ = look_;
    glanceTime_ = 0;
    const float dice = random(0, 1);
    if (dice < 0.42f) {
        glance_ = Glance::Look;
        const float side = look_.x > 4 ? -1.0f : look_.x < -4 ? 1.0f : random(0, 1) < 0.5f ? -1.0f : 1.0f;
        look_ = {side * random(12, 27), random(-9, 7), side * random(-2, 6)};
        // Just as often he checks what the pointer is up to.
        if (hasAttention_ && random(0, 1) < 0.5f) {
            attentionNow_ = attention_;
            look_ = facing();
            look_.z = random(-3, 3);
        }
        nextGlance_ = random(1.5f, 3.2f);
    } else if (dice < 0.62f) {
        glance_ = Glance::Tilt;
        look_ = {random(-8, 8), random(-4, 3), (random(0, 1) < 0.5f ? -1.0f : 1.0f) * random(8, 13)};
        nextGlance_ = random(1.6f, 3.0f);
    } else {
        // Return to the viewer, sometimes with a small flourish.
        glance_ = dice > 0.92f ? Glance::Bounce : dice > 0.84f ? Glance::Shrug : Glance::None;
        look_ = {};
        nextGlance_ = random(3.0f, 6.5f);
    }
    glanceLength_ = glance_ == Glance::Bounce ? 1.3f : 1.5f;
    // People blink as they redirect their gaze.
    if (std::fabs(look_.x - lookFrom_.x) > 12) { blinkTime_ = 0; nextBlink_ = random(2.5f, 5.0f); }
}

void RobotAnimator::updateAntenna(float dt)
{
    // The bulb is a mass on a springy stalk, dragged around by the head.
    skeleton_ = solve(shown_);
    const Vec3 rest = skeleton_.antennaTip;
    if (!antennaReady_) { antennaPosition_ = rest; antennaVelocity_ = {}; antennaReady_ = true; }
    Vec3 offset = antennaPosition_ - rest;
    constexpr JointFeel stalk{2.7f, 0.17f, 0};
    relax(offset.x, antennaVelocity_.x, stalk, dt);
    relax(offset.y, antennaVelocity_.y, stalk, dt);
    relax(offset.z, antennaVelocity_.z, stalk, dt);
    const float reach = length(offset);
    if (reach > 0.45f) offset = offset * (0.45f / reach);
    antennaPosition_ = rest + offset;
    // The stalk gets stiffer the further it bends, so it never hits a stop.
    if (reach > 1e-4f) offset = offset * (0.20f * std::tanh(std::fmin(reach, 0.45f) / 0.20f) / std::fmin(reach, 0.45f));
    const Transform& head = skeleton_.bones[Head];
    constexpr float degreesPerUnit = 150;
    bendAntenna(skeleton_, {dot(offset, head.z) * degreesPerUnit, -dot(offset, head.x) * degreesPerUnit});
}

// -------------------------------------------------------------------- effects
std::vector<FxQuad> RobotAnimator::effects() const
{
    const Skeleton& s = skeleton_;
    std::vector<FxQuad> quads;
    quads.reserve(20);
    const float glow = shown_[Glow];
    const Vec3 pelvis = s.bones[Pelvis].t, head = s.bones[Head].point({0, 0.99f, 0});

    // Contact shadow spans whatever is over the floor and fades with height.
    const float left = std::fmin(pelvis.x - 0.75f, head.x - 1.1f * clamp01(1.9f - head.y));
    const float right = std::fmax(pelvis.x + 0.75f, std::fmax(s.bones[BoneLegL + 2].t.x, s.bones[BoneLegR + 2].t.x) + 0.42f);
    quads.push_back({{(left + right) / 2, 0.02f, 0}, (right - left) / 2 + 0.12f, 0.15f, 0, FxQuad::Shadow,
                     0.55f * (1 - clamp01(shown_[FeetFree]))});
    if (shown_[PropChair] > 0.02f || shown_[PropBed] > 0.02f) {
        const bool bed = shown_[PropBed] > shown_[PropChair];
        const float size = clamp01(bed ? shown_[PropBed] : shown_[PropChair]);
        quads.push_back({{bed ? 0.42f : 0.0f, 0.02f, 0}, (bed ? 2.35f : 1.25f) * size, 0.17f, 0, FxQuad::Shadow, 0.5f * size});
    }

    const float flicker = 1 + 0.05f * std::sin(clock_ * 2.1f);
    quads.push_back({s.antennaTip, 0.52f, 0.52f, 0, FxQuad::Halo, 0.62f * glow * flicker});
    const Transform& chest = s.bones[Chest];
    const float facing = clamp01(chest.z.z * 1.4f - 0.2f) * smooth(0.45f, 0.85f, chest.y.y);
    quads.push_back({chest.point({0, 0.27f, 0.42f}), 0.44f, 0.44f, 0, FxQuad::Halo, 0.42f * glow * facing
                     * (1 - clamp01(shown_[PropBook] + shown_[PropLaptop] + shown_[PropWatch]))});
    for (const int ear : {static_cast<int>(EarL), static_cast<int>(EarR)}) {
        const Transform& e = s.bones[static_cast<std::size_t>(ear)];
        const float side = ear == EarL ? 1.0f : -1.0f;
        quads.push_back({e.point({side * 0.2f, 0, 0}), 0.60f, 0.72f, 0, FxQuad::Halo,
                         0.34f * glow * clamp01(e.x.z * side * 1.6f + 0.05f)});
    }

    if (burstFx_ > 0.01f) {
        const float pop = 0.10f * std::sin(clock_ * 9);
        const Vec3 centre = head + Vec3{0.25f, 0.15f, 0.6f};
        for (int i = 0; i < 3; ++i) {
            const float a = 58.0f - 21.0f * static_cast<float>(i), r = 1.62f + pop * 0.4f + 0.12f * burstFx_;
            quads.push_back({centre + Vec3{std::cos(radians(a)) * r, std::sin(radians(a)) * r, 0},
                             0.15f, 0.055f, a, FxQuad::Dash, burstFx_ * 0.9f});
        }
    }
    if (waveFx_ > 0.01f) {
        const Transform& hand = s.bones[BoneArmL + 2];
        const float beat = 0.55f + 0.45f * std::sin(2 * pi * 1.8f * (motionTime_ - 0.5f) * 2);
        for (int i = 0; i < 2; ++i) {
            const float r = 0.36f + 0.13f * static_cast<float>(i);
            quads.push_back({hand.point({0.02f, -0.16f, 0}) + Vec3{0.0f, -0.10f, 0}, r, r, -28, FxQuad::Arc,
                             waveFx_ * beat * (i == 0 ? 0.9f : 0.6f)});
        }
    }
    if (drowsyFx_ > 0.01f) {
        for (int i = 0; i < 3; ++i) {
            const float phase = std::fmod(clock_ * 0.45f + static_cast<float>(i) / 3, 1.0f);
            const float r = 0.05f + 0.07f * phase;
            quads.push_back({head + Vec3{0.80f + 0.45f * phase, -0.95f + 0.25f * phase, 0.5f}, r, r, 0,
                             FxQuad::Bubble, drowsyFx_ * bell(phase)});
        }
    }
    if (sleepFx_ > 0.01f) {
        for (int i = 0; i < 3; ++i) {
            const float phase = std::fmod(clock_ * 0.17f + static_cast<float>(i) / 3, 1.0f);
            const float r = 0.10f + 0.16f * phase;
            quads.push_back({head + Vec3{0.55f + 0.75f * phase + 0.07f * std::sin(phase * 9), 1.05f + 1.35f * phase, 0.4f},
                             r, r, 8 * std::sin(phase * 7), FxQuad::Letter,
                             sleepFx_ * smooth(0, 0.18f, phase) * (1 - smooth(0.7f, 1, phase))});
        }
    }
    if (noteFx_ > 0.01f) {
        for (int i = 0; i < 2; ++i) {
            const float phase = std::fmod(clock_ * 0.28f + static_cast<float>(i) / 2, 1.0f);
            const float side = i == 0 ? 1.0f : -1.0f;
            quads.push_back({head + Vec3{side * (1.25f + 0.35f * phase) + 0.10f * std::sin(phase * 10), 0.25f + 1.0f * phase, 0.5f},
                             0.21f, 0.27f, 10 * std::sin(phase * 8), FxQuad::Note,
                             noteFx_ * smooth(0, 0.2f, phase) * (1 - smooth(0.7f, 1, phase))});
        }
    }
    const auto symbol = [&](FxQuad::Kind kind, float amount, Vec3 offset, float w, float h, float tilt) {
        if (amount > 0.01f) quads.push_back({head + offset + Vec3{0, 0.05f * std::sin(clock_ * 5), 0.8f},
                                             w * (0.4f + 0.6f * amount), h * (0.4f + 0.6f * amount), tilt, kind, amount});
    };
    // On the side he looks to; the antenna needs some extra room.
    symbol(FxQuad::Exclamation, alertFx_, {alertMirrored_ ? -1.25f : 0.98f, 1.45f, 0}, 0.36f, 0.48f, alertMirrored_ ? 10.0f : -10.0f);
    symbol(FxQuad::Bolt, boltFx_, {1.38f, 1.05f, 0}, 0.36f, 0.50f, -8);
    symbol(FxQuad::Bolt, boltFx_ * 0.8f, {-1.42f, 0.95f, 0}, 0.27f, 0.38f, 12);
    if (thumbFx_ > 0.01f) {
        const Vec3 tip = s.bones[BoneArmL + 12].point({0, -0.10f, 0});
        for (int i = 0; i < 3; ++i) {
            const float a = 62.0f - 36.0f * static_cast<float>(i), r = 0.26f + 0.13f * thumbFx_;
            quads.push_back({tip + Vec3{std::cos(radians(a)) * r, std::sin(radians(a)) * r, 0.2f},
                             0.10f, 0.040f, a, FxQuad::Dash, thumbFx_ * 0.95f});
        }
    }
    symbol(FxQuad::Battery, batteryFx_, {1.15f, 1.38f, 0}, 0.52f, 0.37f, 0);
    if (const float t = dustAge_ / 0.75f; t < 1) {
        for (int i = 0; i < 6; ++i) {
            const float side = i % 2 ? 1.0f : -1.0f, rank = static_cast<float>(i / 2);
            const float out = 1 - (1 - t) * (1 - t);
            const float r = dustSize_ * (0.13f + 0.17f * out) * (1 - 0.18f * rank);
            quads.push_back({{side * (0.50f + dustSize_ * out * (0.55f + 0.32f * rank)), 0.10f + r * 0.7f + 0.20f * rank * out, 0.75f},
                             r, r, side * 40 * out, FxQuad::Dust, 0.75f * (1 - smooth(0.35f, 1, t))});
        }
    }
    return quads;
}

bool RobotAnimator::covers(float x, float y) const noexcept
{
    const auto& bones = skeleton_.bones;
    // Distance to a segment, seen from the front.
    const auto near = [&](Vec3 a, Vec3 b, float radius) {
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float t = clamp01(((x - a.x) * dx + (y - a.y) * dy) / std::fmax(dx * dx + dy * dy, 1e-6f));
        return std::hypot(x - a.x - dx * t, y - a.y - dy * t) <= radius;
    };
    const Vec3 crown = bones[Head].point({0, 0.99f, 0});
    if (near(crown, crown, 1.22f) || near(bones[EarL].t, bones[EarR].t, 0.45f)
        || near(bones[Pelvis].t, bones[Chest].point({0, 0.5f, 0}), 0.60f)
        || near(crown, skeleton_.antennaTip, 0.20f)) return true;
    for (const std::size_t leg : {std::size_t{BoneLegL}, std::size_t{BoneLegR}})
        if (near(bones[leg].t, bones[leg + 1].t, 0.26f) || near(bones[leg + 1].t, bones[leg + 2].t, 0.38f)) return true;
    for (const std::size_t arm : {std::size_t{BoneArmL}, std::size_t{BoneArmR}})
        if (near(bones[arm].t, bones[arm + 1].t, 0.20f) || near(bones[arm + 1].t, bones[arm + 2].point({0, -0.2f, 0}), 0.26f)) return true;
    if (shown_[PropChair] > 0.5f && std::fabs(x) < 1.0f && y > 0 && y < 1.55f) return true;
    return shown_[PropBed] > 0.5f && x > -1.75f && x < 2.6f && y > 0 && y < (x > 0.2f ? 1.0f : 0.3f);
}

} // namespace robot

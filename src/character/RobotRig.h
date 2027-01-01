#pragma once

#include "character/RobotMath.h"

#include <array>
#include <cstddef>

namespace robot {

// Every animatable degree of freedom. Angles are degrees, distances are model
// units (the robot is about 4.4 units tall). Arm values are mirrored, so the
// same number means the same gesture on either side.
enum Channel : int {
    RootX, RootY, RootZ, RootYaw, RootPitch, RootRoll, RootSpin, Squash,
    ChestPitch, ChestYaw, ChestRoll,
    HeadPitch, HeadYaw, HeadRoll, HeadX, HeadY, HeadZ,
    HeadFree,                       // 0: follows the chest, 1: world oriented
    ArmL,                           // robot's left, which is the viewer's right
    ArmR = ArmL + 14,
    LegL = ArmR + 14,
    LegR = LegL + 6,
    EyeW = LegR + 6, EyeM, EyeH, EyeTilt, Blink, GazeX, GazeY,
    BrowY, BrowTilt, BrowM,
    MouthW, MouthM, MouthH, MouthX, Blush, Glow,
    StageYaw,                       // turns the robot and his furniture together
    FeetFree,                       // 0: feet planted in the world, 1: they hang from the body
    HoldFrame,                      // 0: Reach is a world position, 1: relative to the chest
    ThumbUp,                        // left hand: 1 is an upright thumb on a closed fist
    // The sheet being turned, from his right (0) to his left (1): the edge at
    // the spine and the free edge, which leads and lags to bend it.
    PageRoot, PageEdge,
    // Props: 0 is absent, 1 full size.
    PropChair, PropBook, PropLaptop, PropBed, PropBlanket, PropChute, PropWatch,
    ChannelCount,
};

// Offsets from ArmL / ArmR.
inline constexpr int Forward = 0, Raise = 1, Twist = 2, ElbowForward = 3, ElbowSide = 4,
                     ForeTwist = 5, WristForward = 6, WristSide = 7, Curl = 8, Shrug = 9;
// Position of the wrist (see HoldFrame), and how strongly to hold it there.
inline constexpr int ReachX = 10, ReachY = 11, ReachZ = 12, Reach = 13;
// Offsets from LegL / LegR. The foot is an inverse-kinematics target.
inline constexpr int FootX = 0, FootY = 1, FootZ = 2, FootYaw = 3, FootPitch = 4, FootRoll = 5;

struct Pose {
    std::array<float, ChannelCount> v{};
    float& operator[](int channel) noexcept { return v[static_cast<std::size_t>(channel)]; }
    float operator[](int channel) const noexcept { return v[static_cast<std::size_t>(channel)]; }
};

// Bone order matches assets/character/robot/build_mesh.py.
enum Bone : int {
    Pelvis, Chest, Head, Antenna1, Antenna2, EarL, EarR,
    BoneArmL = 7, BoneArmR = 20, BoneLegL = 33, BoneLegR = 36,
    PadL = 39, PadR = 40, ArmholeL = 41, ArmholeR = 42,
    Chair = 43, BookL, BookR, Laptop, LaptopLid, Bed, Blanket, Chute, Watch, Page, PageTip,
    BoneCount,
};

// The bed raises the floor he stands and lies on by this much.
inline constexpr float bedHeight = 0.24f;

// The part of the world that is shown, in model units. Everything he does,
// parachute included, fits inside; the floor sits just above the lower edge.
namespace View {
inline constexpr float width = 5.4f, height = 7.4f, floorMargin = 0.24f;
}

// Where the free edge of a sheet is, in the frame of the chest that holds the
// book: `turn` as for PageEdge, `height` along the edge from its middle.
[[nodiscard]] Vec3 pageEdge(float turn, float height) noexcept;

struct AntennaBend { float x{}, z{}; };

struct Skeleton {
    std::array<Transform, BoneCount> bones;
    Vec3 antennaTip;        // centre of the bulb
};

// The relaxed standing pose every clip is authored from.
[[nodiscard]] Pose standingPose() noexcept;
[[nodiscard]] Skeleton solve(const Pose& pose) noexcept;
// Bends the already solved antenna; nothing else depends on it.
void bendAntenna(Skeleton& skeleton, AntennaBend bend) noexcept;

} // namespace robot

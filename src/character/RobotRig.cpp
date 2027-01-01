#include "character/RobotRig.h"

#include <algorithm>

namespace robot {
namespace {
constexpr float thighLength = 0.40f;
constexpr float shinLength = 0.37f;
constexpr float upperLength = 0.41f;
constexpr float foreLength = 0.44f;
constexpr float ankleHeight = 0.235f;
constexpr float pelvisHeight = 1.08f;
constexpr Vec3 antennaMid{-0.045f, 0.145f, 0.0f};
constexpr Vec3 bulbCentre{-0.235f, 0.345f, 0.0f};

Transform limb(Vec3 origin, Vec3 towards, Vec3 hinge) noexcept
{
    const Vec3 y = normalized(origin - towards);
    const Vec3 x = normalized(hinge - y * dot(hinge, y));
    return {x, y, cross(x, y), origin};
}

float mix(float a, float b, float w) noexcept { return a + (b - a) * w; }
// The open book leans back in his hands so that its pages face his eyes.
Transform bookInChest() noexcept { return translation({0, 0.25f, 1.04f}) * rotateX(42); }
constexpr float bookOpening = 22;       // degrees each half is folded towards him
Transform sheet(float turn) noexcept
{
    return translation({0, 0, -0.085f}) * rotateY(mix(180 - bookOpening, bookOpening, clamp01(turn)));
}
float groundOf(const Pose& p) noexcept { return bedHeight * clamp01(p[PropBed]); }

void solveArm(Skeleton& s, const Pose& p, int channel, int bone, float side,
              int pad, int armhole) noexcept
{
    const auto c = [&](int offset) { return p[channel + offset]; };
    const Transform socket = s.bones[Chest]
        * translation({side * 0.585f, 0.50f + c(Shrug), 0});
    s.bones[static_cast<std::size_t>(armhole)] = socket;
    // The pad only follows part of the lift, as a real shoulder guard would.
    s.bones[static_cast<std::size_t>(pad)] = socket
        * rotateZ(side * c(Raise) * 0.55f) * rotateX(-c(Forward) * 0.5f);

    auto* b = &s.bones[static_cast<std::size_t>(bone)];
    b[0] = socket * rotateZ(side * c(Raise)) * rotateX(-c(Forward)) * rotateY(side * c(Twist));
    b[1] = b[0] * translation({0, -upperLength, 0}) * rotateZ(side * c(ElbowSide))
        * rotateX(-c(ElbowForward)) * rotateY(side * c(ForeTwist));

    if (const float reach = clamp01(c(Reach)); reach > 0) {
        // Pull the wrist towards a world target, keeping the elbow on the side
        // the gesture already placed it.
        const Vec3 shoulder = b[0].t, elbow = b[1].t, wrist = b[1].point({0, -foreLength, 0});
        const Vec3 wanted{c(ReachX), c(ReachY), c(ReachZ)};
        const Vec3 inWorld = wanted + Vec3{0, groundOf(p), 0};
        const Vec3 target = inWorld + (s.bones[Chest].point(wanted) - inWorld) * clamp01(p[HoldFrame]);
        const Vec3 goal = wrist + (target - wrist) * reach;
        const Vec3 dir = normalized(goal - shoulder);
        const float d = std::fmin(std::fmax(length(goal - shoulder), 0.12f), (upperLength + foreLength) * 0.998f);
        const float along = (upperLength * upperLength - foreLength * foreLength + d * d) / (2 * d);
        const float out = std::sqrt(std::fmax(upperLength * upperLength - along * along, 0.0f));
        Vec3 pole = elbow - shoulder;
        pole = normalized(pole - dir * dot(pole, dir));
        const Vec3 newElbow = shoulder + dir * along + pole * out, newWrist = shoulder + dir * d;
        b[0] = shortestArc(normalized(elbow - shoulder), normalized(newElbow - shoulder)) * b[0];
        b[0].t = shoulder;
        b[1] = shortestArc(normalized(wrist - elbow), normalized(newWrist - newElbow)) * b[1];
        b[1].t = newElbow;
    }
    b[2] = b[1] * translation({0, -foreLength, 0}) * rotateZ(side * c(WristSide))
        * rotateX(-c(WristForward));

    const float thumbUp = side > 0 ? clamp01(p[ThumbUp]) : 0.0f;
    if (thumbUp > 0) {
        // Roll the fist until the thumb side faces the sky.
        const Vec3 up{0, 1, 0};
        Transform fist = b[2];
        fist.x = normalized(up - fist.y * dot(up, fist.y)) * side;
        fist.z = cross(fist.x, fist.y);
        const Vec3 at = b[2].t;
        // Drawn larger while it matters: he is small on the screen.
        const float size = 1 + 0.32f * thumbUp;
        b[2] = blendRotation(b[2], fist, thumbUp) * scaling({size, size, size});
        b[2].t = at;
    }

    constexpr float fingerX[4]{0.135f, 0.047f, -0.043f, -0.130f};
    constexpr float fingerLength[4]{0.125f, 0.140f, 0.130f, 0.105f};
    const float curl = c(Curl);
    for (int i = 0; i < 4; ++i) {
        // The little finger leads slightly so the fist closes like a ripple.
        const float k = clamp01(curl * (1.0f + 0.06f * static_cast<float>(i)));
        const float spread = fingerX[i] * 95.0f * (1 - k);
        b[3 + 2 * i] = b[2] * translation({side * fingerX[i], -0.285f, 0.01f})
            * rotateZ(side * spread) * rotateX(-(6 + 84 * k));
        b[4 + 2 * i] = b[3 + 2 * i] * translation({0, -fingerLength[i], 0}) * rotateX(-(6 + 94 * k));
    }
    b[11] = b[2] * translation({side * 0.155f, -0.10f, 0.05f})
        * rotateZ(side * mix(52 - 62 * curl, 92, thumbUp)) * rotateX(-mix(10 + 62 * curl, 0, thumbUp))
        * scaling({1 + 0.45f * thumbUp, 1 + 0.30f * thumbUp, 1 + 0.45f * thumbUp});
    b[12] = b[11] * translation({0, -0.11f, 0}) * rotateZ(side * mix(-14 - 40 * curl, 8, thumbUp));
}

void solveLeg(Skeleton& s, const Pose& p, int channel, int bone, float side) noexcept
{
    const auto c = [&](int offset) { return p[channel + offset]; };
    const Transform& pelvis = s.bones[Pelvis];
    const Vec3 hip = pelvis.point({side * 0.275f, -0.10f, 0});
    const Vec3 rest{side * 0.355f + c(FootX), ankleHeight + c(FootY), c(FootZ)};
    const Transform turn = rotateY(side * c(FootYaw)) * rotateZ(side * c(FootRoll)) * rotateX(c(FootPitch));
    const float loose = clamp01(p[FeetFree]);
    const Vec3 planted = rest + Vec3{0, groundOf(p), 0};
    Vec3 ankle = planted + (pelvis.point(rest - Vec3{0, pelvisHeight, 0}) - planted) * loose;
    Transform hanging = pelvis * turn;
    const Transform foot = loose > 0 ? blendRotation(turn, hanging, loose) : turn;

    // Two-bone inverse kinematics. If the target is out of reach the foot is
    // lifted towards the hip instead of tearing the leg.
    Vec3 delta = ankle - hip;
    const Vec3 dir = normalized(delta);
    const float d = std::fmin(std::fmax(length(delta), 0.16f), (thighLength + shinLength) * 0.998f);
    ankle = hip + dir * d;
    const float along = (thighLength * thighLength - shinLength * shinLength + d * d) / (2 * d);
    const float out = std::sqrt(std::fmax(thighLength * thighLength - along * along, 0.0f));
    // Knees point forward when standing and up towards the chest when folded.
    // Mixing in the body's up axis keeps that change continuous.
    // With the foot behind him, as when kneeling, up would point back along the
    // leg and the knee could flip, so it only counts for a foot in front.
    const float ahead = smooth(-0.30f, 0.05f, dot(delta, pelvis.z));
    const Vec3 forward = normalized(pelvis.z + foot.z * 0.6f + pelvis.y * (0.9f * ahead) + pelvis.x * (side * 0.25f));
    const Vec3 pole = normalized(forward - dir * dot(forward, dir));
    const Vec3 knee = hip + dir * along + pole * out;
    const Vec3 hinge = normalized(cross(pole, dir));

    auto* b = &s.bones[static_cast<std::size_t>(bone)];
    b[0] = limb(hip, knee, hinge);
    b[1] = limb(knee, ankle, hinge);
    b[2] = foot;
    b[2].t = ankle;
}
void solveProps(Skeleton& s, const Pose& p) noexcept
{
    const auto uniform = [](float size) {
        // A sliver instead of zero keeps every matrix invertible.
        const float k = std::fmax(size, 0.001f);
        return scaling({k, k, k});
    };
    const Transform& chest = s.bones[Chest];
    s.bones[Chair] = uniform(p[PropChair]);

    const Transform book = chest * bookInChest() * uniform(p[PropBook]);
    s.bones[BookL] = book * rotateY(bookOpening);
    s.bones[BookR] = book * rotateY(-bookOpening);
    // Lying flat on either side a sheet is one of many and need not be drawn.
    const float root = p[PageRoot], edge = p[PageEdge];
    const bool turning = std::fmax(root, edge) > 0.004f && std::fmin(root, edge) < 0.996f;
    s.bones[Page] = book * sheet(root) * uniform(turning ? 1.0f : 0.0f);
    s.bones[PageTip] = book * sheet(edge) * uniform(turning ? 1.0f : 0.0f);

    s.bones[Laptop] = chest * translation({0, 0.02f, 0.66f}) * uniform(p[PropLaptop]);
    // Opens as it arrives.
    s.bones[LaptopLid] = s.bones[Laptop] * translation({0, 0.03f, 0.31f})
        * rotateX(-80 + 96 * smooth(0.35f, 1.0f, p[PropLaptop]));

    const float bed = std::fmax(p[PropBed], 0.001f);
    s.bones[Bed] = translation({0.42f, 0, -0.10f}) * scaling({0.4f + 0.6f * std::fmin(bed, 1.0f), bed, 0.4f + 0.6f * std::fmin(bed, 1.0f)});
    if (p[PropBed] <= 0.004f) s.bones[Bed] = translation({0.42f, 0, -0.10f}) * uniform(0);
    // Pulled up from the foot end.
    const float cover = std::fmax(p[PropBlanket], 0.001f);
    s.bones[Blanket] = translation({2.45f, groundOf(p), -0.10f})
        * scaling({cover, std::fmin(cover * 1.6f, 0.6f + 0.4f * cover), std::fmin(cover * 2, 0.5f + 0.5f * cover)})
        * translation({-2.05f, 0, 0});

    // Harness point between the shoulders; the canopy leans half as much as he does.
    Transform chute = blendRotation(chest, Transform{}, 0.5f);
    chute.t = chest.point({0, 0.55f, -0.30f});
    const float open = std::clamp(p[PropChute], 0.001f, 1.04f);     // stay inside the view
    s.bones[Chute] = chute * scaling({open * open, open, open * open});

    // The dial turns around the wrist to stay readable.
    Transform wrist = s.bones[BoneArmL + 1];
    const Vec3 viewer{0, 0.3f, 1};
    wrist.z = normalized(viewer - wrist.y * dot(viewer, wrist.y));
    wrist.x = cross(wrist.y, wrist.z);
    s.bones[Watch] = wrist * translation({0, -0.41f, 0})
        * uniform(p[PropWatch]) * translation({0, 0.41f, 0});
}
} // namespace

Vec3 pageEdge(float turn, float height) noexcept
{
    return (bookInChest() * sheet(turn)).point({0.44f, height, 0});
}

Pose standingPose() noexcept
{
    Pose p;
    for (const int arm : {static_cast<int>(ArmL), static_cast<int>(ArmR)}) {
        p[arm + Raise] = 21;
        p[arm + Forward] = 2;
        p[arm + ElbowSide] = -5;
        p[arm + ElbowForward] = 16;
        p[arm + ForeTwist] = -62;
        p[arm + WristSide] = -4;
        p[arm + Curl] = 0.92f;
        // Inactive until Reach is raised, but parked beside the body so the
        // hand never detours when a pose starts using it.
        p[arm + ReachX] = arm == ArmL ? 0.85f : -0.85f;
        p[arm + ReachY] = 0.65f;
        p[arm + ReachZ] = 0.35f;
    }
    p[LegL + FootYaw] = p[LegR + FootYaw] = 10;
    p[EyeW] = 0.175f;
    p[EyeH] = 0.255f;
    p[BrowM] = 0.045f;
    p[BrowTilt] = 16;
    p[MouthW] = 0.135f;
    p[MouthM] = -0.062f;
    p[Glow] = 1;
    return p;
}

Skeleton solve(const Pose& p) noexcept
{
    Skeleton s;
    const float stretch = 1 + p[Squash];
    const Transform squash = scaling({1 / std::sqrt(stretch), stretch, 1 / std::sqrt(stretch)});

    s.bones[Pelvis] = translation({p[RootX], pelvisHeight + p[RootY] + groundOf(p), p[RootZ]}) * rotateY(p[RootYaw])
        * rotateZ(p[RootRoll]) * rotateX(p[RootPitch]) * rotateY(p[RootSpin]);
    s.bones[Chest] = s.bones[Pelvis] * translation({0, 0.14f, 0}) * rotateY(p[ChestYaw])
        * rotateZ(p[ChestRoll]) * rotateX(p[ChestPitch]);

    const Vec3 neck = s.bones[Chest].point({0, 0.79f, 0});
    Transform base = blendRotation(s.bones[Chest], Transform{}, clamp01(p[HeadFree]));
    base.t = neck + Vec3{p[HeadX], p[HeadY], p[HeadZ]};
    const Transform head = base * rotateZ(p[HeadRoll]) * rotateY(p[HeadYaw]) * rotateX(p[HeadPitch]);
    s.bones[Head] = head;
    s.bones[EarL] = head * translation({1.05f, 0.67f, 0.06f}) * rotateY(-27);
    s.bones[EarR] = head * translation({-1.05f, 0.67f, 0.06f}) * rotateY(27);

    solveArm(s, p, ArmL, BoneArmL, 1, PadL, ArmholeL);
    solveArm(s, p, ArmR, BoneArmR, -1, PadR, ArmholeR);
    solveLeg(s, p, LegL, BoneLegL, 1);
    solveLeg(s, p, LegR, BoneLegR, -1);

    solveProps(s, p);

    const Transform stage = rotateY(p[StageYaw]) * squash;
    for (int i = 0; i < Chair; ++i) s.bones[static_cast<std::size_t>(i)] = stage * s.bones[static_cast<std::size_t>(i)];
    // Furniture does not squash with him, what he carries does.
    for (int i = Chair; i < BoneCount; ++i) {
        auto& bone = s.bones[static_cast<std::size_t>(i)];
        bone = (i == Chair || i == Bed || i == Blanket ? rotateY(p[StageYaw]) : stage) * bone;
    }
    bendAntenna(s, {});
    return s;
}

void bendAntenna(Skeleton& s, AntennaBend antenna) noexcept
{
    const Transform bend = rotateZ(antenna.z * 0.5f) * rotateX(antenna.x * 0.5f);
    s.bones[Antenna1] = s.bones[Head] * translation({-0.46f, 1.90f, -0.05f}) * bend;
    s.bones[Antenna2] = s.bones[Antenna1] * translation(antennaMid) * bend
        * translation(antennaMid * -1.0f);
    s.antennaTip = s.bones[Antenna2].point(bulbCentre);
}

} // namespace robot

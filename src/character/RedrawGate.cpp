#include "character/RedrawGate.h"

#include <cmath>
#include <utility>

namespace robot {
namespace {
// Middle and half size of a part around its joint, rounded up from the mesh.
struct Extent { Vec3 middle, half; };

constexpr Extent extentOf(int bone) noexcept
{
    switch (bone) {
    case Pelvis: return {{0, 0, 0}, {0.50f, 0.22f, 0.37f}};
    case Chest: return {{0, 0.40f, 0}, {0.53f, 0.57f, 0.43f}};
    case Head: return {{0, 0.99f, 0}, {1.14f, 1.01f, 1.03f}};
    case Antenna1: case Antenna2: return {{-0.1f, 0.2f, 0}, {0.30f, 0.35f, 0.16f}};
    case EarL: case EarR: return {{0, 0, 0}, {0.30f, 0.54f, 0.54f}};
    case Chair: return {{0, 0.78f, -0.2f}, {0.98f, 0.79f, 0.58f}};
    case BookL: case BookR: case Laptop: return {{0, 0, 0}, {0.53f, 0.35f, 0.33f}};
    case Page: case PageTip: return {{0.23f, 0, 0}, {0.23f, 0.30f, 0.02f}};
    case LaptopLid: return {{0, 0.33f, 0}, {0.53f, 0.34f, 0.04f}};
    case Bed: return {{0, 0.25f, 0}, {2.13f, 0.27f, 0.87f}};
    case Blanket: return {{0.9f, 0.64f, 0}, {1.19f, 0.63f, 0.91f}};
    case Chute: return {{0, 2.3f, 0}, {2.16f, 2.27f, 1.71f}};
    case Watch: return {{0, -0.4f, 0}, {0.20f, 0.17f, 0.27f}};
    default: break;
    }
    if (bone >= BoneLegL && bone < PadL) return {{0, -0.12f, 0.1f}, {0.36f, 0.35f, 0.48f}};
    if (bone >= PadL) return {{0, 0, 0}, {0.24f, 0.25f, 0.25f}};
    const int part = (bone - BoneArmL) % (BoneArmR - BoneArmL);
    return part < 3 ? Extent{{0, -0.21f, 0}, {0.21f, 0.27f, 0.21f}} : Extent{{0, -0.06f, 0}, {0.08f, 0.14f, 0.08f}};
}

float across(Vec3 v) noexcept { return std::hypot(v.x, v.y); }
bool absent(const Transform& bone) noexcept { return std::fabs(bone.x.x) + std::fabs(bone.x.y) + std::fabs(bone.x.z) < 0.02f; }
} // namespace

bool RedrawGate::bodyMoved(const Skeleton& now, float limit) const noexcept
{
    for (int i = 0; i < BoneCount; ++i) {
        const auto &a = skeleton_.bones[static_cast<std::size_t>(i)], &b = now.bones[static_cast<std::size_t>(i)];
        if (absent(a) && absent(b)) continue;
        const Extent e = extentOf(i);
        // The corner that travels furthest, as seen from the front.
        const Vec3 middle = b.point(e.middle) - a.point(e.middle), x = b.x - a.x, y = b.y - a.y, z = b.z - a.z;
        const float dx = std::fabs(middle.x) + std::fabs(x.x) * e.half.x + std::fabs(y.x) * e.half.y + std::fabs(z.x) * e.half.z;
        const float dy = std::fabs(middle.y) + std::fabs(x.y) * e.half.x + std::fabs(y.y) * e.half.y + std::fabs(z.y) * e.half.z;
        if (std::hypot(dx, dy) > limit) return true;
    }
    return across(now.antennaTip - skeleton_.antennaTip) > limit;
}

bool RedrawGate::faceMoved(const Pose& now, float limit) const noexcept
{
    const auto change = [&](int channel) { return std::fabs(now[channel] - pose_[channel]); };
    for (const int channel : {EyeW, EyeM, EyeH, GazeX, GazeY, BrowY, BrowM, MouthW, MouthM, MouthH, MouthX})
        if (change(channel) > limit) return true;
    // Closing the lids travels the height of an eye; tilting moves its ends.
    if (change(Blink) * 0.25f > limit || radians(std::fmax(change(EyeTilt), change(BrowTilt))) * 0.2f > limit) return true;
    return change(Glow) > 0.02f || change(Blush) > 0.04f;
}

bool RedrawGate::effectsMoved(const std::vector<FxQuad>& now, float limit) const noexcept
{
    if (now.size() != effects_.size()) return true;
    for (std::size_t i = 0; i < now.size(); ++i) {
        const auto &a = effects_[i], &b = now[i];
        if (a.kind != b.kind || std::fabs(a.alpha - b.alpha) > 0.02f) return true;
        if (std::fmax(a.alpha, b.alpha) < 0.004f) continue;
        // Shadows and glows are blurred, so they may lag a little more.
        const float slack = b.kind == FxQuad::Shadow || b.kind == FxQuad::Halo ? 2.0f : 1.0f;
        const float grown = std::fmax(std::fabs(a.halfWidth - b.halfWidth), std::fabs(a.halfHeight - b.halfHeight));
        const float turned = radians(std::fabs(a.rotation - b.rotation)) * std::fmax(b.halfWidth, b.halfHeight);
        if (across(b.centre - a.centre) + grown + turned > limit * slack) return true;
    }
    return false;
}

bool RedrawGate::admit(const RobotAnimator& animator, float pixelsPerUnit)
{
    const float limit = tolerance / std::fmax(pixelsPerUnit, 1.0f);
    auto effects = animator.effects();
    if (drawn_ && pixelsPerUnit == pixelsPerUnit_ && !bodyMoved(animator.skeleton(), limit)
        && !faceMoved(animator.pose(), limit) && !effectsMoved(effects, limit)) return false;
    drawn_ = true;
    pixelsPerUnit_ = pixelsPerUnit;
    skeleton_ = animator.skeleton();
    pose_ = animator.pose();
    effects_ = std::move(effects);
    return true;
}

} // namespace robot

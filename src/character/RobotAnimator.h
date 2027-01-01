#pragma once

#include "animation/AnimationClip.h"
#include "character/RobotRig.h"

#include <array>
#include <random>
#include <vector>

namespace robot {

// Billboard drawn around the character. Kinds match shaders/fx.frag.
struct FxQuad {
    enum Kind : int { Shadow, Halo, Letter, Arc, Dash, Bubble, Exclamation, Bolt, Battery, Dust, Note };
    Vec3 centre;
    float halfWidth{};
    float halfHeight{};
    float rotation{};     // degrees
    Kind kind{Shadow};
    float alpha{};
};

// Turns semantic clips into continuous motion.
//
// Clips are authored as key poses plus procedural layers. When the active
// motion changes, the difference between what is on screen and the new motion
// (in both position and velocity) is captured and released through a damped
// spring per joint. Any clip can therefore interrupt any other at any moment
// without a pop, and light joints settle later than heavy ones.
class RobotAnimator final {
public:
    explicit RobotAnimator(unsigned seed = 7);

    void setClip(AnimationClip clip);
    void advance(float seconds);
    // Seconds from letting go to touching the ground, for the falling clips.
    void setFallDuration(float seconds) noexcept { fallDuration_ = seconds > 0.05f ? seconds : 0.05f; }
    // Sideways speed of his window in units per second; makes him swing.
    void setBodyVelocity(float x) noexcept { bodyVelocity_ = x; }
    // What he looks at when he looks at something: units right of and above
    // the middle of his head.
    void setAttention(float x, float y) noexcept { attention_ = {x, y, 0}; hasAttention_ = true; }
    // Direction of the next hops: -1 left, 1 right.
    void setHeading(float heading) noexcept { heading_ = heading < 0 ? -1.0f : 1.0f; }

    [[nodiscard]] const Pose& pose() const noexcept { return shown_; }
    [[nodiscard]] const Skeleton& skeleton() const noexcept { return skeleton_; }
    [[nodiscard]] std::vector<FxQuad> effects() const;
    [[nodiscard]] bool isLyingDown() const noexcept;
    // Whether a point in the plane he stands in lies on him or his furniture.
    [[nodiscard]] bool covers(float x, float y) const noexcept;
    // Frames per second worth drawing right now; lower when little is moving.
    [[nodiscard]] int suggestedFrameRate() const noexcept;

private:
    enum class Motion {
        Neutral, Idle, Wave, Drowsy, LieDown, Sleep, GetUp, Stretch,
        SitDown, StandUp, Read, Relax, Type,
        Watch, Alert, Charge, LowBattery,
        LookOver, ThumbsUp,             // standing or seated, as he was
        HopAside,
        Held, FallHop, FallFlip, FallParachute, LandSoft, LandHero,
    };
    enum class Posture { Standing, Seated, Lying, Airborne };
    enum class Glance { None, Look, Tilt, Bounce, Shrug };

    struct Spring { float x{}, v{}, pace{1}; };

    [[nodiscard]] Motion nextMotion() const noexcept;
    [[nodiscard]] Posture postureOf(Motion motion) const noexcept;
    // Head yaw and pitch, in degrees, that face the point of attention.
    [[nodiscard]] Vec3 facing() const noexcept;
    // Heads for the selected clip, sitting down or getting up on the way.
    void route();
    void layerSwing(Pose& pose, float pivot) const noexcept;
    [[nodiscard]] Pose evaluate(Motion motion, float time) const;
    void begin(Motion motion, float time = 0);
    void layerBreathing(Pose& pose, float amount) const noexcept;
    void layerGlance(Pose& pose) const noexcept;
    void updateIdleLife(float seconds);
    void updateAntenna(float seconds);
    [[nodiscard]] float random(float low, float high);

    AnimationClip clip_{AnimationClip::Neutral};
    Motion motion_{Motion::Neutral};
    float motionTime_{};
    float fallDuration_{0.8f};
    float bodyVelocity_{};
    float heading_{1};
    Vec3 attention_, attentionNow_;
    bool hasAttention_{false};
    bool companySeated_{false};
    bool alertMirrored_{false};
    Spring swing_;                  // degrees
    float clock_{};

    Pose shown_;                    // what is drawn
    Pose base_;                     // shown_ without the foot lift
    Pose velocity_;                 // of base_
    std::array<float, 2> footLift_{};
    std::array<Spring, ChannelCount> carry_{};
    float activity_{};

    std::minstd_rand random_;
    float nextBlink_{1.8f};
    float blinkTime_{10};
    float nextGlance_{1.6f};
    Glance glance_{Glance::None};
    float glanceTime_{};
    float glanceLength_{1};
    Vec3 glanceTarget_;           // yaw, pitch, roll
    Vec3 lookFrom_;
    Vec3 look_;

    Skeleton skeleton_;
    Vec3 antennaPosition_;
    Vec3 antennaVelocity_;
    bool antennaReady_{false};

    float waveFx_{}, burstFx_{}, sleepFx_{}, drowsyFx_{}, noteFx_{}, alertFx_{}, thumbFx_{}, boltFx_{}, batteryFx_{};
    float dustAge_{10}, dustSize_{1};
};

} // namespace robot

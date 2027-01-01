#include "app/CompanionController.h"

#include "app/DropController.h"
#include "app/InputRegionController.h"
#include "app/WindowPlacementController.h"
#include "core/AppAwareness.h"
#include "core/CompanionConfig.h"
#include "core/WindowPlacementPolicy.h"

#include <QCursor>
#include <QDate>
#include <QGuiApplication>
#include <QQuickItem>
#include <QRandomGenerator>
#include <QScreen>
#include <QSettings>
#include <QWindow>

using namespace std::chrono_literals;

namespace {
// Windows reports physical pixels, Qt places windows in logical ones. A
// screen's origin is the same in both.
QPoint toLogical(int x, int y)
{
    for (const auto* screen : QGuiApplication::screens()) {
        const QPoint origin = screen->geometry().topLeft();
        const qreal ratio = screen->devicePixelRatio();
        if (QRect(origin, screen->geometry().size() * ratio).contains(x, y))
            return origin + (QPointF(x - origin.x(), y - origin.y()) / ratio).toPoint();
    }
    return {x, y};
}
} // namespace

CompanionController::CompanionController(QObject* parent)
    : QObject(parent),
      preferences_(Preferences::load()),
      activityMonitor_(createSystemActivityMonitor()),
      systemStateMonitor_(createSystemStateMonitor()),
      signals_(createSystemSignals()),
      placement_(new WindowPlacementController(this)),
      drop_(new DropController(placement_, this)),
      inputRegion_(new InputRegionController(this)),
      behaviorEngine_({
          CompanionConfig::greetingDuration,
          std::chrono::minutes{preferences_.sleepAfterMinutes},
          CompanionConfig::wakeActivityWindow,
          CompanionConfig::drowsyDuration,
          CompanionConfig::wakeDuration,
          CompanionConfig::landingDuration,
          true,
          QRandomGenerator::global()->generate(),
      })
{
    QSettings settings;
    savedX_ = settings.value(QStringLiteral("window/x"), -1).toInt();
    paused_ = settings.value(QStringLiteral("companion/paused"), false).toBool();
    clickThroughEnabled_ = settings.value(
        QStringLiteral("companion/clickThroughEnabled"), false).toBool();

    connect(&behaviorTimer_, &QTimer::timeout, this, &CompanionController::updateBehavior);
    connect(&typingTimer_, &QTimer::timeout, this, &CompanionController::updateTyping);
    connect(&awarenessTimer_, &QTimer::timeout, this, &CompanionController::updateAwareness);
    connect(systemStateMonitor_.get(), &SystemStateMonitor::availabilityChanged,
            this, [this](bool available) { setSystemSuspended(!available); });
    connect(placement_, &WindowPlacementController::placementRecovered,
            this, &CompanionController::windowPositionRecovered);

    connect(drop_, &DropController::pickedUp, this, [this] {
        inputRegion_->setCaptured(true);
        home_.reset();      // wherever he is put now is his place
        command(BehaviorEngine::Command::PickUp);
    });
    connect(drop_, &DropController::dropped, this, [this](DropStyle style, double seconds) {
        inputRegion_->setCaptured(false);
        dropStyle_ = style;
        fallDuration_ = seconds;
        emit fallDurationChanged();
        command(BehaviorEngine::Command::Drop);
    });
    connect(drop_, &DropController::landed, this, [this] { command(BehaviorEngine::Command::Land); });

    connect(drop_, &DropController::arrived, this, [this] { command(BehaviorEngine::Command::Arrive); });

    // The first start of the day begins in bed.
    const auto today = QDate::currentDate();
    if (settings.value(QStringLiteral("companion/lastStart")).toDate() != today) {
        settings.setValue(QStringLiteral("companion/lastStart"), today);
        static_cast<void>(behaviorEngine_.handleCommand(BehaviorEngine::Command::MorningRoutine));
    }

    applyPreferences();
    synchronizeAnimation();
    updateAwareness();
    behaviorTimer_.start(static_cast<int>(CompanionConfig::behaviorTick.count()));
    awarenessTimer_.start(static_cast<int>(CompanionConfig::awarenessTick.count()));
}

CompanionController::~CompanionController() = default;

QString CompanionController::state() const
{
    const auto stateName = toString(behaviorEngine_.state());
    return QString::fromLatin1(stateName.data(), static_cast<qsizetype>(stateName.size()));
}

QString CompanionController::animationClip() const
{
    const auto clipName = toString(animationController_.activeClip());
    return QString::fromLatin1(clipName.data(), static_cast<qsizetype>(clipName.size()));
}

bool CompanionController::isPaused() const noexcept
{
    return paused_;
}

bool CompanionController::isSystemSuspended() const noexcept
{
    return systemSuspended_;
}

bool CompanionController::isEffectivelyPaused() const noexcept
{
    return paused_ || systemSuspended_;
}

bool CompanionController::isClickThroughEnabled() const noexcept
{
    return clickThroughEnabled_;
}

int CompanionController::savedX() const noexcept
{
    return savedX_;
}

void CompanionController::saveWindowPosition(int x)
{
    // Making way for a banner is not a new place to live.
    if (x == savedX_ || drop_->isBusy() || home_) {
        return;
    }
    savedX_ = x;
    QSettings().setValue(QStringLiteral("window/x"), savedX_);
}

void CompanionController::request(BehaviorEngine::Command requested, const QString& name)
{
    emit commandRequested(name);
    command(requested);
}

void CompanionController::command(BehaviorEngine::Command requested)
{
    if (benchmarkClipPinned_) {
        return;
    }
    const auto previousState = behaviorEngine_.state();
    static_cast<void>(behaviorEngine_.handleCommand(requested));
    publishStateIfChanged(previousState);
}

void CompanionController::setPaused(bool paused)
{
    if (paused_ == paused) {
        return;
    }

    const auto wasEffectivelyPaused = isEffectivelyPaused();
    paused_ = paused;
    QSettings settings;
    settings.setValue(QStringLiteral("companion/paused"), paused_);
    emit pausedChanged();

    if (wasEffectivelyPaused != isEffectivelyPaused()) {
        emit effectivePausedChanged();
    }
}

void CompanionController::setClickThroughEnabled(bool enabled)
{
    if (clickThroughEnabled_ == enabled) {
        return;
    }

    clickThroughEnabled_ = enabled;
    QSettings settings;
    settings.setValue(QStringLiteral("companion/clickThroughEnabled"), clickThroughEnabled_);
    inputRegion_->setClickThrough(enabled);
    emit clickThroughEnabledChanged();
}

void CompanionController::attachWindow(QObject* window, QObject* character)
{
    auto* companionWindow = qobject_cast<QWindow*>(window);
    if (!companionWindow) {
        return;
    }

    window_ = companionWindow;
    placement_->attachToWindow(companionWindow);
    drop_->attachToWindow(companionWindow);
    systemStateMonitor_->attachToWindow(companionWindow);
    inputRegion_->attach(companionWindow, qobject_cast<QQuickItem*>(character));
    inputRegion_->setClickThrough(clickThroughEnabled_);
}

void CompanionController::ensureWindowVisible() { placement_->ensureWindowVisible(); }

void CompanionController::pickUp() { drop_->pickUp(); }

void CompanionController::release() { drop_->release(); }

void CompanionController::setPreferences(const Preferences& preferences)
{
    if (preferences == preferences_) {
        return;
    }
    preferences_ = preferences;
    preferences_.save();
    applyPreferences();
    emit preferencesChanged();
}

void CompanionController::applyPreferences()
{
    drop_->setScale(preferences_.scale());
    // His feet stand on the edge; the strip with his shadow lies below it.
    placement_->setGroundOverlap(qRound(preferences_.unit() * CompanionConfig::groundOverlap));
    behaviorEngine_.setQuiet(preferences_.quiet);
    behaviorEngine_.setSleepAfter(std::chrono::minutes{preferences_.sleepAfterMinutes});

    if (preferences_.reactToTyping && !typingTimer_.isActive()) {
        typingTimer_.start(static_cast<int>(CompanionConfig::typingTick.count()));
    } else if (!preferences_.reactToTyping) {
        typingTimer_.stop();
        typingDetector_.reset();
        behaviorEngine_.setTyping(false);
    }
    if (!preferences_.appAwareness) {
        behaviorEngine_.setMood(BehaviorEngine::Mood::None);
    }
}

bool CompanionController::pinAnimationClipForBenchmark(const QString& clipName)
{
    const auto clip = animationClipFromName(clipName.trimmed().toLower().toStdString());
    if (!clip) {
        return false;
    }

    benchmarkClipPinned_ = true;
    behaviorTimer_.stop();
    animationController_.force({*clip, AnimationPriority::Critical, false,
                                AnimationClip::Neutral});
    emit animationClipChanged();
    return true;
}

void CompanionController::updateBehavior()
{
    if (benchmarkClipPinned_ || isEffectivelyPaused()) {
        return;
    }

    updateNotification();
    const auto previousState = behaviorEngine_.state();
    static_cast<void>(behaviorEngine_.update(activityMonitor_->idleDuration()));
    publishStateIfChanged(previousState);
    updateAttention();
}

void CompanionController::updateTyping()
{
    if (isEffectivelyPaused()) {
        return;
    }
    const auto pointer = signals_->pointer();
    typingDetector_.add({signals_->lastInputTick(), pointer.x, pointer.y, pointer.buttonDown},
                        BehaviorEngine::Clock::now());
    behaviorEngine_.setTyping(typingDetector_.isTyping());
}

void CompanionController::updateNotification()
{
    const auto now = BehaviorEngine::Clock::now();
    const auto area = preferences_.reactToNotifications ? signals_->notificationArea() : std::nullopt;
    if (area) {
        const QRect banner(toLogical(area->left, area->top), toLogical(area->right - 1, area->bottom - 1));
        if (!banner_) behaviorEngine_.post(BehaviorEngine::Event::Notification, now);
        banner_ = banner;
        lastBanner_ = banner.center();
    } else if (banner_) {
        banner_.reset();
        bannerGoneAt_ = now;
    }
    if (!window_ || drop_->isBusy()) return;

    if (banner_) {
        // Is it about to cover him? Then he hops to where he can see it.
        const double unit = preferences_.unit();
        const int half = qRound(unit * CompanionConfig::bodyHalfWidth), middle = window_->x() + window_->width() / 2;
        const int height = qRound(unit * CompanionConfig::bodyHeight);
        const int ground = placement_->groundPosition().y() + window_->height();
        const auto* screen = QGuiApplication::screenAt({middle, ground - height});
        if (!screen) return;
        const QRect room = screen->availableGeometry();
        const auto target = stepAside({middle - half, ground - height, 2 * half, height},
                                      {banner_->x(), banner_->y(), banner_->width(), banner_->height()},
                                      {room.x(), room.y(), room.width(), room.height()},
                                      CompanionConfig::bannerGap, window_->width() / 2);
        const int from = window_->x();
        if (target && hopTo(*target - window_->width() / 2) && !home_) home_ = from;
    } else if (home_ && now - bannerGoneAt_ > 2500ms && behaviorEngine_.state() == CompanionState::Idle) {
        if (hopTo(*home_)) home_.reset();
    }
}

bool CompanionController::hopTo(int x)
{
    if (x == window_->x()) return true;
    const int heading = x < window_->x() ? -1 : 1;
    if (heading != heading_) {
        heading_ = heading;
        emit headingChanged();
    }
    command(BehaviorEngine::Command::StepAside);
    if (behaviorEngine_.state() != CompanionState::SteppingAside) return false;
    drop_->hopTo(x);
    return true;
}

// Where he looks when he looks at something. Follows the state he is in.
void CompanionController::updateAttention()
{
    if (!window_) return;
    QPoint target;
    switch (behaviorEngine_.state()) {
    case CompanionState::Alerted:
        target = lastBanner_;
        break;
    case CompanionState::LookingOver:
    case CompanionState::Approving: {
        const auto place = signals_->writingPlace();
        target = place ? toLogical(place->x, place->y) : QCursor::pos();
        break;
    }
    case CompanionState::Idle:
        target = QCursor::pos();
        break;
    default:
        return;
    }
    const double unit = preferences_.unit();
    const QPointF head(window_->x() + window_->width() / 2.0,
                       window_->y() + window_->height() - unit * CompanionConfig::headHeight);
    const QPointF offset((target.x() - head.x()) / unit, (head.y() - target.y()) / unit);
    if ((offset - attention_).manhattanLength() < 0.15) return;
    attention_ = offset;
    emit attentionChanged();
}

void CompanionController::updateAwareness()
{
    if (isEffectivelyPaused()) {
        return;
    }
    using Event = BehaviorEngine::Event;

    if (preferences_.reactToPower) {
        const auto power = signals_->power();
        switch (powerWatcher_.add(power.hasBattery, power.pluggedIn, power.percent)) {
        case PowerWatcher::Change::ChargerConnected: behaviorEngine_.post(Event::ChargerConnected); break;
        case PowerWatcher::Change::BatteryLow: behaviorEngine_.post(Event::BatteryLow); break;
        case PowerWatcher::Change::None: break;
        }
    }

    // Calls, games and presentations make him keep still. That much is known
    // without looking at which program is running.
    auto mood = signals_->isUserBusy() ? BehaviorEngine::Mood::Focus : BehaviorEngine::Mood::None;
    if (preferences_.appAwareness && mood == BehaviorEngine::Mood::None) {
        // The name is reduced to a category here and then forgotten.
        switch (categorizeApp(signals_->foregroundExecutable(), preferences_.deniedList())) {
        case AppCategory::Working: mood = BehaviorEngine::Mood::Working; break;
        case AppCategory::Watching: mood = BehaviorEngine::Mood::Watching; break;
        case AppCategory::Focus: mood = BehaviorEngine::Mood::Focus; break;
        case AppCategory::Unknown: break;
        }
    }
    behaviorEngine_.setMood(mood);
}

void CompanionController::setSystemSuspended(bool suspended)
{
    if (systemSuspended_ == suspended) {
        return;
    }

    const auto wasEffectivelyPaused = isEffectivelyPaused();
    systemSuspended_ = suspended;
    emit systemSuspendedChanged();

    if (wasEffectivelyPaused != isEffectivelyPaused()) {
        emit effectivePausedChanged();
    }

    if (!benchmarkClipPinned_ && !systemSuspended_ && !paused_) {
        command(BehaviorEngine::Command::Wake);
    }
}

void CompanionController::publishStateIfChanged(CompanionState previousState)
{
    if (previousState != behaviorEngine_.state()) {
        updateAttention();      // before the clip that uses it
        synchronizeAnimation();
        emit stateChanged();
    }
}

AnimationClip CompanionController::clipForState() const noexcept
{
    switch (behaviorEngine_.state()) {
    case CompanionState::Waving: return AnimationClip::Wave;
    case CompanionState::Idle: return AnimationClip::Idle;
    case CompanionState::Drowsy: return AnimationClip::Drowsy;
    case CompanionState::Sleeping: return AnimationClip::Sleep;
    case CompanionState::Waking: return AnimationClip::Wake;
    case CompanionState::Reading: return AnimationClip::Read;
    case CompanionState::Relaxing: return AnimationClip::Relax;
    case CompanionState::Typing: return AnimationClip::Type;
    case CompanionState::CheckingWatch: return AnimationClip::CheckWatch;
    case CompanionState::Alerted: return AnimationClip::Alert;
    case CompanionState::Charging: return AnimationClip::Charge;
    case CompanionState::LowBattery: return AnimationClip::LowBattery;
    case CompanionState::LookingOver: return AnimationClip::LookOver;
    case CompanionState::Approving: return AnimationClip::ThumbsUp;
    case CompanionState::SteppingAside: return AnimationClip::HopAside;
    case CompanionState::Held: return AnimationClip::Held;
    case CompanionState::Falling:
        switch (dropStyle_) {
        case DropStyle::Hop: return AnimationClip::FallHop;
        case DropStyle::Flip: return AnimationClip::FallFlip;
        case DropStyle::Parachute: return AnimationClip::FallParachute;
        }
        break;
    case CompanionState::Landing:
        return dropStyle_ == DropStyle::Flip ? AnimationClip::LandHero : AnimationClip::LandSoft;
    }
    return AnimationClip::Neutral;
}

void CompanionController::synchronizeAnimation()
{
    const auto clip = clipForState();
    if (!benchmarkClipPinned_ && animationController_.activeClip() != clip) {
        animationController_.force({clip, AnimationPriority::State, true, AnimationClip::Neutral});
        emit animationClipChanged();
    }
}

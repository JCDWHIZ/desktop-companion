#pragma once

#include "animation/AnimationController.h"
#include "behavior/BehaviorEngine.h"
#include "core/DropPhysics.h"
#include "core/PowerWatcher.h"
#include "core/Preferences.h"
#include "core/TypingDetector.h"
#include "platform/SystemActivityMonitor.h"
#include "platform/SystemSignals.h"
#include "platform/SystemStateMonitor.h"

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QRect>
#include <QTimer>
#include <QWindow>

#include <memory>
#include <optional>

class DropController;
class InputRegionController;
class WindowPlacementController;

class CompanionController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString animationClip READ animationClip NOTIFY animationClipChanged)
    Q_PROPERTY(qreal fallDuration READ fallDuration NOTIFY fallDurationChanged)
    Q_PROPERTY(QPointF attention READ attention NOTIFY attentionChanged)
    Q_PROPERTY(int heading READ heading NOTIFY headingChanged)
    Q_PROPERTY(bool paused READ isPaused NOTIFY pausedChanged)
    Q_PROPERTY(bool systemSuspended READ isSystemSuspended NOTIFY systemSuspendedChanged)
    Q_PROPERTY(bool effectivePaused READ isEffectivelyPaused NOTIFY effectivePausedChanged)
    Q_PROPERTY(bool clickThroughEnabled READ isClickThroughEnabled NOTIFY clickThroughEnabledChanged)
    Q_PROPERTY(int windowWidth READ windowWidth NOTIFY preferencesChanged)
    Q_PROPERTY(int windowHeight READ windowHeight NOTIFY preferencesChanged)
    Q_PROPERTY(int savedX READ savedX CONSTANT)

public:
    explicit CompanionController(QObject* parent = nullptr);
    ~CompanionController() override;

    [[nodiscard]] QString state() const;
    [[nodiscard]] QString animationClip() const;
    [[nodiscard]] qreal fallDuration() const noexcept { return fallDuration_; }
    [[nodiscard]] QPointF attention() const noexcept { return attention_; }
    [[nodiscard]] int heading() const noexcept { return heading_; }
    [[nodiscard]] bool isPaused() const noexcept;
    [[nodiscard]] bool isSystemSuspended() const noexcept;
    [[nodiscard]] bool isEffectivelyPaused() const noexcept;
    [[nodiscard]] bool isClickThroughEnabled() const noexcept;
    [[nodiscard]] int windowWidth() const noexcept { return preferences_.windowWidth(); }
    [[nodiscard]] int windowHeight() const noexcept { return preferences_.windowHeight(); }
    [[nodiscard]] int savedX() const noexcept;
    [[nodiscard]] QRect windowGeometry() const { return window_ ? window_->geometry() : QRect(); }

    [[nodiscard]] const Preferences& preferences() const noexcept { return preferences_; }
    void setPreferences(const Preferences& preferences);

    Q_INVOKABLE void saveWindowPosition(int x);
    void setPaused(bool paused);
    void setClickThroughEnabled(bool enabled);
    Q_INVOKABLE void attachWindow(QObject* window, QObject* character);
    Q_INVOKABLE void ensureWindowVisible();
    // The pointer position is read only while he is carried.
    Q_INVOKABLE void pickUp();
    Q_INVOKABLE void release();
    // `name` is only used for the local log.
    void request(BehaviorEngine::Command command, const QString& name);
    [[nodiscard]] bool pinAnimationClipForBenchmark(const QString& clipName);

signals:
    void stateChanged();
    void animationClipChanged();
    void fallDurationChanged();
    void attentionChanged();
    void headingChanged();
    void pausedChanged();
    void systemSuspendedChanged();
    void effectivePausedChanged();
    void clickThroughEnabledChanged();
    void preferencesChanged();
    void commandRequested(const QString& command);
    void windowPositionRecovered();
    // He was double-clicked.
    void chatRequested();

private:
    void updateBehavior();
    void updateTyping();
    void updateAwareness();
    void updateNotification();
    void updateAttention();
    [[nodiscard]] bool hopTo(int x);
    void setSystemSuspended(bool suspended);
    void applyPreferences();
    void command(BehaviorEngine::Command command);
    void publishStateIfChanged(CompanionState previousState);
    void synchronizeAnimation();
    [[nodiscard]] AnimationClip clipForState() const noexcept;

    Preferences preferences_;
    std::unique_ptr<SystemActivityMonitor> activityMonitor_;
    std::unique_ptr<SystemStateMonitor> systemStateMonitor_;
    std::unique_ptr<SystemSignals> signals_;
    WindowPlacementController* placement_;
    DropController* drop_;
    InputRegionController* inputRegion_;
    BehaviorEngine behaviorEngine_;
    AnimationController animationController_;
    TypingDetector typingDetector_;
    PowerWatcher powerWatcher_;
    QTimer behaviorTimer_;
    QTimer typingTimer_;
    QTimer awarenessTimer_;
    DropStyle dropStyle_{DropStyle::Hop};
    qreal fallDuration_{1};
    QPointer<QWindow> window_;
    QPointF attention_;
    int heading_{1};
    std::optional<QRect> banner_;           // logical pixels, while one is showing
    QPoint lastBanner_;
    BehaviorEngine::TimePoint bannerGoneAt_{};
    std::optional<int> home_;               // where he stood before he made way
    bool paused_{false};
    bool systemSuspended_{false};
    bool clickThroughEnabled_{false};
    bool benchmarkClipPinned_{false};
    int savedX_{-1};
};

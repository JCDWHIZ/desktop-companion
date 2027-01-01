#pragma once

#include "character/RedrawGate.h"
#include "character/RobotAnimator.h"

#include <QElapsedTimer>
#include <QQuickRhiItem>
#include <QTimer>
#include <qqmlintegration.h>

// Draws the companion robot inside a Qt Quick scene. Animation runs on the GUI
// thread at the rate the animator asks for; the render thread only uploads the
// resulting joint matrices, and only when they would look different.
class RobotItem : public QQuickRhiItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString animationClip READ animationClip WRITE setAnimationClip NOTIFY animationClipChanged)
    Q_PROPERTY(bool paused READ isPaused WRITE setPaused NOTIFY pausedChanged)
    // How long the current fall takes, so that a somersault ends at the ground.
    Q_PROPERTY(qreal fallDuration READ fallDuration WRITE setFallDuration NOTIFY fallDurationChanged)
    // What he may look at: model units right of and above his head.
    Q_PROPERTY(QPointF attention READ attention WRITE setAttention NOTIFY attentionChanged)
    // Direction in which he hops: -1 left, 1 right.
    Q_PROPERTY(int heading READ heading WRITE setHeading NOTIFY headingChanged)
    Q_PROPERTY(bool manual READ isManual WRITE setManual NOTIFY manualChanged)

public:
    explicit RobotItem(QQuickItem* parent = nullptr);

    [[nodiscard]] QString animationClip() const { return clipName_; }
    void setAnimationClip(const QString& name);
    [[nodiscard]] bool isPaused() const noexcept { return paused_; }
    void setPaused(bool paused);
    [[nodiscard]] qreal fallDuration() const noexcept { return fallDuration_; }
    void setFallDuration(qreal seconds);
    [[nodiscard]] QPointF attention() const noexcept { return attention_; }
    void setAttention(const QPointF& point);
    [[nodiscard]] int heading() const noexcept { return heading_; }
    void setHeading(int heading);
    // Only the robot and his furniture count, not the empty space around him.
    [[nodiscard]] bool contains(const QPointF& point) const override;
    // Manual mode leaves time to the caller, for deterministic previews.
    [[nodiscard]] bool isManual() const noexcept { return manual_; }
    void setManual(bool manual);
    Q_INVOKABLE void step(qreal seconds);

    [[nodiscard]] const robot::RobotAnimator& animator() const noexcept { return animator_; }

signals:
    void animationClipChanged();
    void pausedChanged();
    void manualChanged();
    void fallDurationChanged();
    void attentionChanged();
    void headingChanged();

protected:
    QQuickRhiItemRenderer* createRenderer() override;
    void itemChange(ItemChange change, const ItemChangeData& data) override;

private:
    void tick();
    void followWindow(float seconds);
    void updateTimer();

    robot::RobotAnimator animator_;
    robot::RedrawGate redraw_;
    QString clipName_{QStringLiteral("neutral")};
    QTimer timer_;
    QElapsedTimer elapsed_;
    QPointF windowPosition_;
    bool hasWindowPosition_{false};
    qreal fallDuration_{1};
    QPointF attention_;
    int heading_{1};
    bool paused_{false};
    bool manual_{false};
};

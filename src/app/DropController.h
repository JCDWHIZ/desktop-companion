#pragma once

#include "core/DropPhysics.h"
#include "core/HopTravel.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QTimer>

#include <array>

class QWindow;
class WindowPlacementController;

// Moves the window while he is carried by the pointer and while he falls back
// to the ground. How he looks meanwhile is up to the animation.
class DropController final : public QObject {
    Q_OBJECT

public:
    explicit DropController(WindowPlacementController* placement, QObject* parent = nullptr);

    void attachToWindow(QWindow* window);
    void setScale(double scale) noexcept { scale_ = static_cast<float>(scale); }

    void pickUp();
    void release();
    // Hops along the ground until the window's left edge is at x.
    void hopTo(int x);
    [[nodiscard]] bool isBusy() const noexcept { return phase_ != Phase::Resting; }

signals:
    void pickedUp();
    void dropped(DropStyle style, double seconds);
    void landed(DropStyle style);
    void arrived();

private:
    enum class Phase { Resting, Carried, Falling, Hopping };
    struct Sample { QPoint pointer; float at{}; };

    void step();
    void finish();
    [[nodiscard]] float seconds() const;

    WindowPlacementController* placement_;
    QPointer<QWindow> window_;
    QTimer timer_;
    QElapsedTimer clock_;
    Phase phase_{Phase::Resting};
    float scale_{1};
    QPoint windowAtPress_, pointerAtPress_;
    std::array<Sample, 8> trail_{};     // recent pointer positions, for throwing
    std::size_t trailLength_{0};
    DropPlan plan_;
    HopTravel travel_;
    QPoint start_, ground_;
};

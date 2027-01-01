#include "app/DropController.h"

#include "app/WindowPlacementController.h"

#include <QCursor>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QScreen>
#include <QWindow>

#include <algorithm>

DropController::DropController(WindowPlacementController* placement, QObject* parent)
    : QObject(parent), placement_(placement)
{
    timer_.setInterval(1000 / 60);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &DropController::step);
}

void DropController::attachToWindow(QWindow* window) { window_ = window; }

float DropController::seconds() const { return static_cast<float>(clock_.nsecsElapsed()) / 1e9f; }

void DropController::pickUp()
{
    if (!window_ || phase_ == Phase::Carried) return;
    phase_ = Phase::Carried;
    placement_->setSuspended(true);
    windowAtPress_ = window_->position();
    pointerAtPress_ = QCursor::pos();
    trailLength_ = 0;
    clock_.start();
    timer_.start();
    emit pickedUp();
}

void DropController::release()
{
    if (!window_ || phase_ != Phase::Carried) return;
    step();
    start_ = window_->position();
    ground_ = placement_->groundPosition();
    const float height = static_cast<float>(std::max(ground_.y() - start_.y(), 0));

    // Speed over the last tenth of a second decides how far he is thrown.
    float speed = 0;
    if (trailLength_ > 1) {
        const auto count = std::min(trailLength_, trail_.size());
        const Sample& last = trail_[(trailLength_ - 1) % trail_.size()];
        const Sample& first = trail_[(trailLength_ - count) % trail_.size()];
        if (last.at - first.at > 0.02f)
            speed = static_cast<float>(last.pointer.x() - first.pointer.x()) / (last.at - first.at);
    }
    speed = std::clamp(speed * 0.6f, -900 * scale_, 900 * scale_);

    const auto chance = static_cast<float>(QRandomGenerator::global()->generateDouble());
    plan_ = DropPlan(chooseDropStyle(height, scale_, chance), height, speed, scale_);
    phase_ = Phase::Falling;
    clock_.start();
    emit dropped(plan_.style(), static_cast<double>(plan_.duration()));
    if (plan_.duration() < 0.05f) finish();
}

void DropController::hopTo(int x)
{
    if (!window_ || phase_ != Phase::Resting) return;
    phase_ = Phase::Hopping;
    placement_->setSuspended(true);
    travel_ = HopTravel(static_cast<float>(window_->x()), static_cast<float>(x), scale_);
    clock_.start();
    timer_.start();
}

void DropController::step()
{
    if (!window_) { timer_.stop(); return; }

    if (phase_ == Phase::Hopping) {
        window_->setPosition(qRound(travel_.at(seconds())), window_->y());
        if (seconds() >= travel_.duration()) finish();
        return;
    }

    if (phase_ == Phase::Carried) {
        const QPoint pointer = QCursor::pos();
        trail_[trailLength_++ % trail_.size()] = {pointer, seconds()};
        QPoint wanted = windowAtPress_ + pointer - pointerAtPress_;
        // The ground is solid.
        wanted.setY(std::min(wanted.y(), placement_->groundPosition().y()));
        window_->setPosition(wanted);
        return;
    }

    const float t = seconds();
    if (t >= plan_.duration()) { finish(); return; }
    // Bounded by the screen he was dropped on. Let go half outside, he drifts
    // back in on the way down.
    const float drift = std::min(1.0f, t / std::min(0.6f, plan_.duration()));
    int x = start_.x() + qRound(plan_.sidewaysAt(t));
    if (const auto* screen = QGuiApplication::screenAt({ground_.x() + window_->width() / 2, ground_.y()})) {
        const QRect area = screen->availableGeometry();
        const int inside = std::clamp(x, area.left(), std::max(area.left(), area.right() + 1 - window_->width()));
        const bool startedInside = start_.x() >= area.left() && start_.x() + window_->width() <= area.right() + 1;
        x = startedInside ? inside : x + qRound(static_cast<float>(inside - x) * drift * drift * (3 - 2 * drift));
    }
    window_->setPosition(x, ground_.y() - qRound(plan_.heightAt(t)));
}

void DropController::finish()
{
    timer_.stop();
    const bool hopped = phase_ == Phase::Hopping;
    phase_ = Phase::Resting;
    placement_->setSuspended(false);
    placement_->ensureWindowVisible();
    if (hopped) emit arrived();
    else emit landed(plan_.style());
}

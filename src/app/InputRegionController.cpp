#include "app/InputRegionController.h"

#include "platform/WindowInput.h"

#include <QCursor>
#include <QQuickItem>
#include <QWindow>

namespace {
constexpr int restingInterval = 120, nearbyInterval = 30;
}

InputRegionController::InputRegionController(QObject* parent) : QObject(parent)
{
    timer_.setInterval(restingInterval);
    connect(&timer_, &QTimer::timeout, this, &InputRegionController::update);
}

void InputRegionController::attach(QWindow* window, QQuickItem* character)
{
    window_ = window;
    character_ = character;
    update();
    timer_.start();
}

void InputRegionController::setClickThrough(bool enabled)
{
    clickThrough_ = enabled;
    update();
}

void InputRegionController::setCaptured(bool captured)
{
    captured_ = captured;
    update();
}

void InputRegionController::update()
{
    if (!window_ || !window_->isVisible()) return;
    const QPoint at = QCursor::pos() - window_->position();
    const bool nearby = QRect(QPoint(), window_->size()).adjusted(-60, -60, 60, 60).contains(at);
    const bool hit = character_ ? character_->contains(character_->mapFromScene(at)) : true;
    setWindowInputTransparent(window_, clickThrough_ || (!captured_ && !hit));
    const int interval = nearby ? nearbyInterval : restingInterval;
    if (timer_.interval() != interval) timer_.setInterval(interval);
}

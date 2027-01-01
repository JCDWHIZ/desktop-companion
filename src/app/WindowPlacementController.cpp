#include "app/WindowPlacementController.h"

#include "core/WindowPlacementPolicy.h"

#include <QGuiApplication>
#include <QScreen>
#include <QTimer>
#include <QWindow>

#include <vector>

WindowPlacementController::WindowPlacementController(QObject* parent)
    : QObject(parent)
{
    connect(qGuiApp, &QGuiApplication::screenAdded,
            this, [this](QScreen* screen) {
                watchScreen(screen);
                scheduleRecovery();
            });
    connect(qGuiApp, &QGuiApplication::screenRemoved,
            this, [this] { scheduleRecovery(); });

    for (auto* screen : QGuiApplication::screens()) {
        watchScreen(screen);
    }
}

void WindowPlacementController::attachToWindow(QWindow* window)
{
    if (window_ == window) {
        return;
    }

    window_ = window;
    if (!window_) {
        return;
    }

    connect(window_, &QWindow::screenChanged,
            this, [this] { scheduleRecovery(); });
    connect(window_, &QObject::destroyed,
            this, [this] { window_ = nullptr; });
    scheduleRecovery();
}

void WindowPlacementController::ensureWindowVisible()
{
    if (!window_ || suspended_) {
        return;
    }

    const auto ground = groundPosition();
    if (ground != window_->position()) {
        window_->setPosition(ground);
        emit placementRecovered();
    }
}

QPoint WindowPlacementController::groundPosition() const
{
    if (!window_) {
        return {};
    }

    const auto screens = QGuiApplication::screens();
    if (screens.empty()) {
        return window_->position();
    }

    std::vector<WindowPlacementRect> availableScreens;
    availableScreens.reserve(screens.size());

    std::size_t primaryScreenIndex = 0;
    const auto* primaryScreen = QGuiApplication::primaryScreen();
    const auto screenCount = static_cast<std::size_t>(screens.size());
    for (std::size_t index = 0; index < screenCount; ++index) {
        const auto geometry = screens[index]->availableGeometry();
        availableScreens.push_back({
            geometry.x(), geometry.y(), geometry.width(), geometry.height(),
        });
        if (screens[index] == primaryScreen) {
            primaryScreenIndex = index;
        }
    }

    const auto geometry = window_->geometry();
    const WindowPlacementRect windowRect{
        geometry.x(), geometry.y(), geometry.width(), geometry.height(),
    };
    const auto screenIndex = selectBestScreen(
        windowRect, availableScreens, primaryScreenIndex);
    const auto placed = placeOnGround(
        windowRect, availableScreens[screenIndex], groundOverlap_);
    return {placed.x, placed.y};
}

void WindowPlacementController::watchScreen(QScreen* screen)
{
    connect(screen, &QScreen::availableGeometryChanged,
            this, [this] { scheduleRecovery(); });
    connect(screen, &QScreen::geometryChanged,
            this, [this] { scheduleRecovery(); });
}

void WindowPlacementController::scheduleRecovery()
{
    if (recoveryScheduled_) {
        return;
    }

    recoveryScheduled_ = true;
    QTimer::singleShot(0, this, [this] {
        recoveryScheduled_ = false;
        ensureWindowVisible();
    });
}

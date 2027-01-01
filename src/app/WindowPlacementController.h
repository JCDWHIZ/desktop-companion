#pragma once

#include <QObject>
#include <QPoint>
#include <QPointer>

class QScreen;
class QWindow;

class WindowPlacementController final : public QObject {
    Q_OBJECT

public:
    explicit WindowPlacementController(QObject* parent = nullptr);

    void attachToWindow(QWindow* window);
    // Puts the window on the ground of the screen it is mostly on.
    void ensureWindowVisible();
    [[nodiscard]] QPoint groundPosition() const;
    // While he is carried or falling, somebody else moves the window.
    void setSuspended(bool suspended) noexcept { suspended_ = suspended; }
    void setGroundOverlap(int pixels) noexcept { groundOverlap_ = pixels; }

signals:
    void placementRecovered();

private:
    void watchScreen(QScreen* screen);
    void scheduleRecovery();

    QPointer<QWindow> window_;
    bool recoveryScheduled_{false};
    bool suspended_{false};
    int groundOverlap_{0};
};

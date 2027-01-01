#pragma once

#include "platform/SystemStateMonitor.h"

#include <QAbstractNativeEventFilter>
#include <QPointer>

class QWindow;

class WindowsSystemStateMonitor final : public SystemStateMonitor,
                                        public QAbstractNativeEventFilter {
public:
    WindowsSystemStateMonitor();
    ~WindowsSystemStateMonitor() override;

    void attachToWindow(QWindow* window) override;
    bool nativeEventFilter(const QByteArray& eventType,
                           void* message,
                           qintptr* result) override;

private:
    void unregisterNotifications();
    void updateAvailability();

    QPointer<QWindow> window_;
    void* windowHandle_{nullptr};
    void* powerNotification_{nullptr};
    bool sessionLocked_{false};
    bool displayAvailable_{true};
    bool available_{true};
};

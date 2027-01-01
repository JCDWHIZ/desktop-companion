#include "platform/windows/WindowsSystemStateMonitor.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <Wtsapi32.h>

#include <QCoreApplication>
#include <QWindow>

#include <cstring>

WindowsSystemStateMonitor::WindowsSystemStateMonitor()
{
    QCoreApplication::instance()->installNativeEventFilter(this);
}

WindowsSystemStateMonitor::~WindowsSystemStateMonitor()
{
    unregisterNotifications();
    QCoreApplication::instance()->removeNativeEventFilter(this);
}

void WindowsSystemStateMonitor::attachToWindow(QWindow* window)
{
    if (window_ == window && windowHandle_) {
        return;
    }

    unregisterNotifications();
    window_ = window;
    if (!window_) {
        return;
    }

    const auto handle = reinterpret_cast<HWND>(window_->winId());
    windowHandle_ = handle;
    WTSRegisterSessionNotification(handle, NOTIFY_FOR_THIS_SESSION);
    powerNotification_ = RegisterPowerSettingNotification(
        handle, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);

    connect(window_, &QObject::destroyed, this, [this] {
        unregisterNotifications();
        window_ = nullptr;
    });
}

bool WindowsSystemStateMonitor::nativeEventFilter(const QByteArray& eventType,
                                                   void* message,
                                                   qintptr* result)
{
    Q_UNUSED(result);

    if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG") {
        return false;
    }

    const auto* nativeMessage = static_cast<MSG*>(message);
    if (reinterpret_cast<void*>(nativeMessage->hwnd) != windowHandle_) {
        return false;
    }

    if (nativeMessage->message == WM_WTSSESSION_CHANGE) {
        if (nativeMessage->wParam == WTS_SESSION_LOCK) {
            sessionLocked_ = true;
            updateAvailability();
        } else if (nativeMessage->wParam == WTS_SESSION_UNLOCK) {
            sessionLocked_ = false;
            updateAvailability();
        }
        return false;
    }

    if (nativeMessage->message == WM_POWERBROADCAST) {
        if (nativeMessage->wParam == PBT_APMSUSPEND) {
            displayAvailable_ = false;
            updateAvailability();
        } else if (nativeMessage->wParam == PBT_APMRESUMESUSPEND) {
            displayAvailable_ = true;
            updateAvailability();
        } else if (nativeMessage->wParam == PBT_POWERSETTINGCHANGE) {
            const auto* setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(
                nativeMessage->lParam);
            if (setting && IsEqualGUID(setting->PowerSetting, GUID_CONSOLE_DISPLAY_STATE)
                && setting->DataLength >= sizeof(DWORD)) {
                DWORD state{};
                std::memcpy(&state, setting->Data, sizeof(state));
                displayAvailable_ = state != 0;
                updateAvailability();
            }
        }
    }

    return false;
}

void WindowsSystemStateMonitor::unregisterNotifications()
{
    if (powerNotification_) {
        UnregisterPowerSettingNotification(
            static_cast<HPOWERNOTIFY>(powerNotification_));
        powerNotification_ = nullptr;
    }

    if (windowHandle_) {
        WTSUnRegisterSessionNotification(static_cast<HWND>(windowHandle_));
        windowHandle_ = nullptr;
    }
}

void WindowsSystemStateMonitor::updateAvailability()
{
    const auto nextAvailability = !sessionLocked_ && displayAvailable_;
    if (available_ == nextAvailability) {
        return;
    }

    available_ = nextAvailability;
    emit availabilityChanged(available_);
}

#include "platform/GlobalShortcut.h"

#include <QCoreApplication>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace {
constexpr int shortcutId = 0x4A43;
}

GlobalShortcut::GlobalShortcut(QObject* parent) : QObject(parent)
{
    QCoreApplication::instance()->installNativeEventFilter(this);
}

GlobalShortcut::~GlobalShortcut()
{
    setEnabled(false);
    if (auto* application = QCoreApplication::instance()) application->removeNativeEventFilter(this);
}

bool GlobalShortcut::setEnabled(bool enabled)
{
    if (enabled == enabled_) return true;
    if (!enabled) {
        UnregisterHotKey(nullptr, shortcutId);
        enabled_ = false;
        return true;
    }
    enabled_ = RegisterHotKey(nullptr, shortcutId, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE) != 0;
    return enabled_;
}

bool GlobalShortcut::nativeEventFilter(const QByteArray&, void* message, qintptr*)
{
    const auto* native = static_cast<MSG*>(message);
    if (native->message != WM_HOTKEY || native->wParam != shortcutId) return false;
    emit pressed();
    return true;
}
#else
GlobalShortcut::GlobalShortcut(QObject* parent) : QObject(parent) {}
GlobalShortcut::~GlobalShortcut() = default;
bool GlobalShortcut::setEnabled(bool enabled) { return !enabled; }
bool GlobalShortcut::nativeEventFilter(const QByteArray&, void*, qintptr*) { return false; }
#endif

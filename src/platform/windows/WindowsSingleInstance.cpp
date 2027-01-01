#include "platform/SingleInstance.h"

#include <QDeadlineTimer>
#include <QThread>
#include <QWinEventNotifier>

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace {
// "Local" keeps every signed-in user's robot apart.
std::wstring eventName(const QString& name, const char* purpose)
{
    return QStringLiteral("Local\\%1.%2").arg(name, QLatin1StringView(purpose)).toStdWString();
}
} // namespace

// Windows drops the events with the last process that holds them, so a crash
// never blocks the next start.
struct SingleInstance::Handles {
    HANDLE settings{};
    HANDLE quit{};
    bool first{true};
};

SingleInstance::SingleInstance(const QString& name, QObject* parent)
    : QObject(parent), handles_(std::make_unique<Handles>())
{
    handles_->settings = CreateEventW(nullptr, FALSE, FALSE, eventName(name, "settings").c_str());
    handles_->first = GetLastError() != ERROR_ALREADY_EXISTS;
    handles_->quit = CreateEventW(nullptr, FALSE, FALSE, eventName(name, "quit").c_str());
    if (!handles_->first) return;

    const auto listen = [this](HANDLE handle, void (SingleInstance::*signal)()) {
        if (!handle) return;
        auto* notifier = new QWinEventNotifier(handle, this);
        connect(notifier, &QWinEventNotifier::activated, this, signal);
    };
    listen(handles_->settings, &SingleInstance::settingsRequested);
    listen(handles_->quit, &SingleInstance::quitRequested);
}

SingleInstance::~SingleInstance()
{
    // Notifiers must let go before their handles close.
    qDeleteAll(findChildren<QWinEventNotifier*>());
    if (handles_->settings) CloseHandle(handles_->settings);
    if (handles_->quit) CloseHandle(handles_->quit);
}

bool SingleInstance::isFirst() const noexcept { return handles_->first; }
void SingleInstance::requestSettings() { SetEvent(handles_->settings); }
void SingleInstance::requestQuit() { SetEvent(handles_->quit); }

bool SingleInstance::waitUntilGone(int milliseconds, const QString& name)
{
    const auto wanted = eventName(name, "settings");
    for (const QDeadlineTimer deadline(milliseconds);;) {
        const HANDLE running = OpenEventW(SYNCHRONIZE, FALSE, wanted.c_str());
        if (!running) return true;
        CloseHandle(running);
        if (deadline.hasExpired()) return false;
        QThread::msleep(50);
    }
}

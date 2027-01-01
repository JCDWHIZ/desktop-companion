#include "platform/windows/WindowsSystemSignals.h"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <dwmapi.h>
#include <shellapi.h>

#include <array>
#include <cwchar>
#include <string_view>

namespace {
// File name of the program that owns a window; empty if Windows refuses.
std::wstring executableOf(HWND window)
{
    DWORD process{};
    GetWindowThreadProcessId(window, &process);
    const HANDLE handle = process ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process) : nullptr;
    if (!handle) return {};
    std::array<wchar_t, 1024> path{};
    DWORD length = static_cast<DWORD>(path.size());
    const bool known = QueryFullProcessImageNameW(handle, 0, path.data(), &length) != 0;
    CloseHandle(handle);
    if (!known) return {};
    const std::wstring_view full(path.data(), length);
    return std::wstring(full.substr(full.find_last_of(L'\\') + 1));
}
} // namespace

std::uint32_t WindowsSystemSignals::lastInputTick() const noexcept
{
    LASTINPUTINFO info{sizeof(LASTINPUTINFO), 0};
    return GetLastInputInfo(&info) ? info.dwTime : 0;
}

SystemSignals::Pointer WindowsSystemSignals::pointer() const noexcept
{
    POINT at{};
    GetCursorPos(&at);
    // Mouse buttons only. Keyboard keys are never queried.
    const auto down = [](int button) { return (GetAsyncKeyState(button) & 0x8000) != 0; };
    return {at.x, at.y, down(VK_LBUTTON) || down(VK_RBUTTON) || down(VK_MBUTTON)};
}

SystemSignals::Power WindowsSystemSignals::power() const noexcept
{
    SYSTEM_POWER_STATUS status{};
    if (!GetSystemPowerStatus(&status) || status.BatteryFlag == 255 || (status.BatteryFlag & 128)) return {};
    return {true, status.ACLineStatus == 1,
            status.BatteryLifePercent <= 100 ? static_cast<int>(status.BatteryLifePercent) : -1};
}

std::optional<SystemSignals::Area> WindowsSystemSignals::notificationArea() const noexcept
{
    // Banners live in one shell window at the edge of the screen that Windows
    // keeps cloaked while it is empty. Being shown is all that is looked at.
    // Notifications that go straight to the action centre are not noticed.
    for (HWND window = nullptr;
         (window = FindWindowExW(nullptr, window, L"Windows.UI.Core.CoreWindow", nullptr)) != nullptr;) {
        DWORD cloaked = 1;
        RECT area{};
        if (!IsWindowVisible(window)
            || FAILED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) || cloaked
            || !GetWindowRect(window, &area)) continue;
        const LONG width = area.right - area.left, height = area.bottom - area.top;
        // Start, search and the action centre reach the full height or are wider.
        if (width < 200 || width > 900 || height < 40 || height > 700) continue;
        MONITORINFO monitor{};
        monitor.cbSize = sizeof monitor;
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) continue;
        if (area.right < monitor.rcWork.right - 40) continue;
        if (_wcsicmp(executableOf(window).c_str(), L"ShellExperienceHost.exe") == 0)
            return Area{area.left, area.top, area.right, area.bottom};
    }
    return std::nullopt;
}

std::optional<SystemSignals::Point> WindowsSystemSignals::writingPlace() const noexcept
{
    GUITHREADINFO info{};
    info.cbSize = sizeof info;
    if (GetGUIThreadInfo(0, &info) && info.hwndCaret) {
        POINT caret{info.rcCaret.left, (info.rcCaret.top + info.rcCaret.bottom) / 2};
        if (ClientToScreen(info.hwndCaret, &caret)) return Point{caret.x, caret.y};
    }
    // Many programs, browsers among them, draw their own text cursor.
    RECT area{};
    const HWND front = GetForegroundWindow();
    if (!front || !GetWindowRect(front, &area)) return std::nullopt;
    POINT pointer{};
    if (GetCursorPos(&pointer) && PtInRect(&area, pointer)) return Point{pointer.x, pointer.y};
    return Point{(area.left + area.right) / 2, (area.top + area.bottom) / 2};
}

bool WindowsSystemSignals::isUserBusy() const noexcept
{
    QUERY_USER_NOTIFICATION_STATE state{};
    if (FAILED(SHQueryUserNotificationState(&state))) return false;
    return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE;
}

std::string WindowsSystemSignals::foregroundExecutable() const
{
    const HWND window = GetForegroundWindow();
    if (!window) return {};
    const std::wstring name = executableOf(window);
    std::string result;
    // Names outside ASCII are in no category anyway.
    for (const wchar_t c : name) result.push_back(c < 128 ? static_cast<char>(c) : '?');
    return result;
}

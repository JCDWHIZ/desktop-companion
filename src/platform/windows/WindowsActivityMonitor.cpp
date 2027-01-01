#include "platform/windows/WindowsActivityMonitor.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <cstdint>

std::chrono::seconds WindowsActivityMonitor::idleDuration() const noexcept
{
    LASTINPUTINFO lastInput{};
    lastInput.cbSize = sizeof(LASTINPUTINFO);

    if (!GetLastInputInfo(&lastInput)) {
        return std::chrono::seconds{0};
    }

    const auto currentTick = static_cast<std::uint64_t>(GetTickCount64());
    const auto lastInputTick = static_cast<std::uint64_t>(lastInput.dwTime);

    // LASTINPUTINFO exposes a 32-bit tick value. Subtracting as DWORD handles
    // its wraparound correctly for the short idle intervals used here.
    const auto elapsedMilliseconds = static_cast<DWORD>(
        static_cast<DWORD>(currentTick) - static_cast<DWORD>(lastInputTick));

    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::milliseconds{elapsedMilliseconds});
}

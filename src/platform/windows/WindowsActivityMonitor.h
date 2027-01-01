#pragma once

#include "platform/SystemActivityMonitor.h"

class WindowsActivityMonitor final : public SystemActivityMonitor {
public:
    [[nodiscard]] std::chrono::seconds idleDuration() const noexcept override;
};

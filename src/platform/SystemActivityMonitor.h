#pragma once

#include <chrono>
#include <memory>

class SystemActivityMonitor {
public:
    virtual ~SystemActivityMonitor() = default;
    [[nodiscard]] virtual std::chrono::seconds idleDuration() const noexcept = 0;
};

[[nodiscard]] std::unique_ptr<SystemActivityMonitor> createSystemActivityMonitor();

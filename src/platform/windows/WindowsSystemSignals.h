#pragma once

#include "platform/SystemSignals.h"

class WindowsSystemSignals final : public SystemSignals {
public:
    [[nodiscard]] std::uint32_t lastInputTick() const noexcept override;
    [[nodiscard]] Pointer pointer() const noexcept override;
    [[nodiscard]] Power power() const noexcept override;
    [[nodiscard]] std::optional<Area> notificationArea() const noexcept override;
    [[nodiscard]] std::optional<Point> writingPlace() const noexcept override;
    [[nodiscard]] bool isUserBusy() const noexcept override;
    [[nodiscard]] std::string foregroundExecutable() const override;
};

#include "platform/SystemSignals.h"

#if defined(_WIN32)
#include "platform/windows/WindowsSystemSignals.h"
#else
namespace {
class FallbackSystemSignals final : public SystemSignals {
public:
    [[nodiscard]] std::uint32_t lastInputTick() const noexcept override { return 0; }
    [[nodiscard]] Pointer pointer() const noexcept override { return {}; }
    [[nodiscard]] Power power() const noexcept override { return {}; }
    [[nodiscard]] std::optional<Area> notificationArea() const noexcept override { return std::nullopt; }
    [[nodiscard]] std::optional<Point> writingPlace() const noexcept override { return std::nullopt; }
    [[nodiscard]] bool isUserBusy() const noexcept override { return false; }
    [[nodiscard]] std::string foregroundExecutable() const override { return {}; }
};
} // namespace
#endif

std::unique_ptr<SystemSignals> createSystemSignals()
{
#if defined(_WIN32)
    return std::make_unique<WindowsSystemSignals>();
#else
    return std::make_unique<FallbackSystemSignals>();
#endif
}

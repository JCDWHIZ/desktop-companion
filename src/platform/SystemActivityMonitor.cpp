#include "platform/SystemActivityMonitor.h"

#ifdef _WIN32
#include "platform/windows/WindowsActivityMonitor.h"
#else
namespace {
class FallbackActivityMonitor final : public SystemActivityMonitor {
public:
    [[nodiscard]] std::chrono::seconds idleDuration() const noexcept override
    {
        return std::chrono::seconds{0};
    }
};
} // namespace
#endif

std::unique_ptr<SystemActivityMonitor> createSystemActivityMonitor()
{
#ifdef _WIN32
    return std::make_unique<WindowsActivityMonitor>();
#else
    return std::make_unique<FallbackActivityMonitor>();
#endif
}

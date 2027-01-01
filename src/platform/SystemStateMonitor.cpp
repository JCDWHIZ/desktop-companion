#include "platform/SystemStateMonitor.h"

#ifdef _WIN32
#include "platform/windows/WindowsSystemStateMonitor.h"
#else
namespace {
class FallbackSystemStateMonitor final : public SystemStateMonitor {
public:
    using SystemStateMonitor::SystemStateMonitor;

    void attachToWindow(QWindow*) override
    {
    }
};
} // namespace
#endif

std::unique_ptr<SystemStateMonitor> createSystemStateMonitor()
{
#ifdef _WIN32
    return std::make_unique<WindowsSystemStateMonitor>();
#else
    return std::make_unique<FallbackSystemStateMonitor>();
#endif
}

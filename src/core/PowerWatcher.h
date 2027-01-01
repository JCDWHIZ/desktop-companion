#pragma once

// Turns power readings into the two moments worth reacting to.
class PowerWatcher final {
public:
    enum class Change { None, ChargerConnected, BatteryLow };

    static constexpr int lowPercent = 20, recoveredPercent = 25;

    Change add(bool hasBattery, bool pluggedIn, int percent) noexcept
    {
        if (!hasBattery) return Change::None;
        const bool connected = known_ && pluggedIn && !pluggedIn_;
        pluggedIn_ = pluggedIn;
        known_ = true;
        // Once per discharge, however much the reading wobbles.
        if (pluggedIn || percent >= recoveredPercent) warned_ = false;
        if (connected) return Change::ChargerConnected;
        if (!pluggedIn && percent >= 0 && percent <= lowPercent && !warned_) {
            warned_ = true;
            return Change::BatteryLow;
        }
        return Change::None;
    }

private:
    bool known_{false}, pluggedIn_{false}, warned_{false};
};

#pragma once
#include "core/Vehicle.hpp"

namespace sp {

/// Hourly tariff + dynamic surge pricing + EV charging + concessions.
class PricingEngine {
public:
    static constexpr SimTime kGracePeriod = 15 * 60;
    static constexpr double kEvChargePerHour = 30.0;
    static constexpr int kDailyCapHours = 10;

    [[nodiscard]] double hourlyRate(VehicleType t) const;
    [[nodiscard]] double surgeFor(double occupancy) const;
    [[nodiscard]] FeeBreakdown compute(const Ticket& t, SimTime exitTime) const;
};

}  // namespace sp

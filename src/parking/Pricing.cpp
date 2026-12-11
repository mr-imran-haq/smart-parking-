#include "parking/Pricing.hpp"

#include <algorithm>
#include <cmath>

namespace sp {

double PricingEngine::hourlyRate(VehicleType t) const {
    switch (t) {
        case VehicleType::Motorbike: return 20;
        case VehicleType::Car: return 50;
        case VehicleType::SUV: return 70;
        case VehicleType::EV: return 50;
        case VehicleType::Truck: return 120;
        case VehicleType::Ambulance: return 0;
    }
    return 50;
}

double PricingEngine::surgeFor(double occupancy) const {
    if (occupancy >= 0.90) return 1.5;
    if (occupancy >= 0.75) return 1.25;
    return 1.0;
}

FeeBreakdown PricingEngine::compute(const Ticket& t, SimTime exitTime) const {
    FeeBreakdown f;
    const SimTime stay = std::max<SimTime>(0, exitTime - t.entry);
    if (t.vehicle.priority == Priority::Emergency || t.vehicle.type == VehicleType::Ambulance) {
        f.note = "Emergency vehicle - free";
        return f;
    }
    if (stay <= kGracePeriod) {
        f.note = "Within 15 min grace period";
        return f;
    }
    f.hours = static_cast<long>(std::ceil(stay / 3600.0));
    const double rate = hourlyRate(t.vehicle.type);
    const long days = f.hours / 24, rest = f.hours % 24;
    f.base = days * kDailyCapHours * rate + std::min<long>(rest, kDailyCapHours) * rate;  // daily cap
    f.surgeExtra = f.base * (t.surge - 1.0);
    if (t.slotType == SlotType::EV) f.evCharge = f.hours * kEvChargePerHour;

    const double parking = f.base + f.surgeExtra;
    if (t.vehicle.priority == Priority::Accessible) {
        f.discount = parking * 0.5;
        f.note = "Accessible concession 50%";
    } else if (t.vehicle.priority == Priority::VIP) {
        f.discount = parking * 0.2;
        f.note = "VIP member 20%";
    }
    f.total = std::round((parking - f.discount + f.evCharge) * 100.0) / 100.0;
    return f;
}

}  // namespace sp

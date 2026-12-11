#pragma once
#include "core/Types.hpp"

#include <string>

namespace sp {

struct Vehicle {
    std::string plate;
    VehicleType type{VehicleType::Car};
    Priority priority{Priority::Normal};
};

struct FeeBreakdown {
    long hours = 0;
    double base = 0, surgeExtra = 0, evCharge = 0, discount = 0, total = 0;
    std::string note;
};

struct Ticket {
    long id = 0;
    Vehicle vehicle;
    int slotId = -1;
    std::string slotLabel;
    SlotType slotType{SlotType::Regular};
    int distance = 0;      // metres from the entrance gate
    SimTime entry = 0;
    SimTime exit = -1;
    SimTime waited = 0;    // time spent in the waiting queue
    double surge = 1.0;    // dynamic-pricing multiplier locked at entry
    FeeBreakdown fee;

    [[nodiscard]] bool active() const { return exit < 0; }
    [[nodiscard]] SimTime stay(SimTime now) const { return (active() ? now : exit) - entry; }
};

}  // namespace sp

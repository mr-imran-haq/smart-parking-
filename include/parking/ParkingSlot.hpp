#pragma once
#include "core/Types.hpp"

#include <string>

namespace sp {

struct ParkingSlot {
    int id = 0;
    int level = 0;
    int index = 0;
    SlotType type{SlotType::Regular};
    int distance = 0;
    bool occupied = false;
    std::string plate;
    VehicleType vehicle{VehicleType::Car};

    [[nodiscard]] std::string label() const {
        char buf[64];
        std::snprintf(buf, sizeof buf, "L%d-%c%02d", level, symbol(type), index + 1);
        return buf;
    }
};

}  // namespace sp

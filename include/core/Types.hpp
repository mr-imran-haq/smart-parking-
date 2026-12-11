#pragma once
#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace sp {

/// Simulated time in seconds since Day 1, 00:00.
using SimTime = long long;

enum class VehicleType { Motorbike, Car, SUV, EV, Truck, Ambulance };
enum class SlotType { Bike, Compact, Regular, Large, EV, Accessible };
/// Lower value = served first.
enum class Priority { Emergency = 0, Accessible = 1, VIP = 2, Normal = 3 };

inline constexpr std::array<VehicleType, 6> kVehicleTypes{VehicleType::Motorbike, VehicleType::Car, VehicleType::SUV,
                                                          VehicleType::EV, VehicleType::Truck, VehicleType::Ambulance};
inline constexpr std::array<SlotType, 6> kSlotTypes{SlotType::Bike, SlotType::Compact, SlotType::Regular,
                                                    SlotType::Large, SlotType::EV, SlotType::Accessible};
inline constexpr std::array<Priority, 4> kPriorities{Priority::Emergency, Priority::Accessible, Priority::VIP,
                                                     Priority::Normal};

constexpr std::string_view toString(VehicleType t) {
    switch (t) {
        case VehicleType::Motorbike: return "Motorbike";
        case VehicleType::Car: return "Car";
        case VehicleType::SUV: return "SUV";
        case VehicleType::EV: return "EV";
        case VehicleType::Truck: return "Truck";
        case VehicleType::Ambulance: return "Ambulance";
    }
    return "?";
}

constexpr std::string_view toString(SlotType t) {
    switch (t) {
        case SlotType::Bike: return "Bike";
        case SlotType::Compact: return "Compact";
        case SlotType::Regular: return "Regular";
        case SlotType::Large: return "Large";
        case SlotType::EV: return "EV-Charge";
        case SlotType::Accessible: return "Accessible";
    }
    return "?";
}

constexpr std::string_view toString(Priority p) {
    switch (p) {
        case Priority::Emergency: return "EMERGENCY";
        case Priority::Accessible: return "Accessible";
        case Priority::VIP: return "VIP";
        case Priority::Normal: return "Normal";
    }
    return "?";
}

constexpr char symbol(SlotType t) {
    switch (t) {
        case SlotType::Bike: return 'B';
        case SlotType::Compact: return 'C';
        case SlotType::Regular: return 'R';
        case SlotType::Large: return 'L';
        case SlotType::EV: return 'E';
        case SlotType::Accessible: return 'A';
    }
    return '?';
}

constexpr char symbol(VehicleType t) {
    switch (t) {
        case VehicleType::Motorbike: return 'm';
        case VehicleType::Car: return 'c';
        case VehicleType::SUV: return 's';
        case VehicleType::EV: return 'e';
        case VehicleType::Truck: return 'T';
        case VehicleType::Ambulance: return '+';
    }
    return '?';
}

/// Which slot types a vehicle may use, in order of preference (best fit first).
inline std::vector<SlotType> preferredSlots(VehicleType v, Priority p) {
    std::vector<SlotType> r;
    const bool accessible = p == Priority::Accessible &&
                            (v == VehicleType::Car || v == VehicleType::SUV || v == VehicleType::EV);
    if (accessible) r.push_back(SlotType::Accessible);
    switch (v) {
        case VehicleType::Motorbike: r.insert(r.end(), {SlotType::Bike, SlotType::Compact, SlotType::Regular}); break;
        case VehicleType::Car: r.insert(r.end(), {SlotType::Compact, SlotType::Regular, SlotType::Large}); break;
        case VehicleType::SUV: r.insert(r.end(), {SlotType::Regular, SlotType::Large}); break;
        case VehicleType::EV:
            r.insert(r.end(), {SlotType::EV, SlotType::Compact, SlotType::Regular, SlotType::Large});
            break;
        case VehicleType::Truck: r.push_back(SlotType::Large); break;
        case VehicleType::Ambulance: r.insert(r.end(), {SlotType::Large, SlotType::Regular}); break;
    }
    return r;
}

inline std::string formatClock(SimTime t) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "Day %lld %02lld:%02lld:%02lld", t / 86400 + 1, (t % 86400) / 3600,
                  (t % 3600) / 60, t % 60);
    return buf;
}

inline std::string formatHM(SimTime t) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%02lld:%02lld", (t % 86400) / 3600, (t % 3600) / 60);
    return buf;
}

inline std::string formatDuration(SimTime s) {
    char buf[64];
    if (s >= 3600) std::snprintf(buf, sizeof buf, "%lldh %02lldm", s / 3600, (s % 3600) / 60);
    else std::snprintf(buf, sizeof buf, "%lldm %02llds", s / 60, s % 60);
    return buf;
}

}  // namespace sp

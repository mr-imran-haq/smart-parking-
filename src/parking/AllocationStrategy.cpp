#include "parking/AllocationStrategy.hpp"

#include "parking/ParkingLot.hpp"

#include <tuple>

namespace sp {
namespace {

/// Smallest slot type that fits; nearest slot inside that type. Saves big slots for big vehicles.
class BestFitStrategy final : public AllocationStrategy {
public:
    std::optional<int> choose(const ParkingLot& lot, const Vehicle& v) const override {
        for (SlotType t : preferredSlots(v.type, v.priority)) {
            const auto& free = lot.freeSlots(t);
            if (!free.empty()) return free.begin()->second;  // O(log n) ordered set: nearest first
        }
        return std::nullopt;
    }
    std::string_view name() const override { return "Best-Fit"; }
    std::string_view description() const override { return "Smallest fitting slot type, nearest first"; }
};

/// Closest slot to the entrance among every type the vehicle fits.
class NearestStrategy final : public AllocationStrategy {
public:
    std::optional<int> choose(const ParkingLot& lot, const Vehicle& v) const override {
        std::optional<std::pair<int, int>> best;
        for (SlotType t : preferredSlots(v.type, v.priority)) {
            const auto& free = lot.freeSlots(t);
            if (!free.empty() && (!best || *free.begin() < *best)) best = *free.begin();
        }
        return best ? std::optional<int>(best->second) : std::nullopt;
    }
    std::string_view name() const override { return "Nearest"; }
    std::string_view description() const override { return "Shortest walk to the gate, any fitting type"; }
};

/// Spreads load across levels (least-occupied level first), then best fit.
class BalancedStrategy final : public AllocationStrategy {
public:
    std::optional<int> choose(const ParkingLot& lot, const Vehicle& v) const override {
        using Key = std::tuple<double, int, int>;  // level occupancy, type rank, distance
        std::optional<std::pair<Key, int>> best;
        const auto types = preferredSlots(v.type, v.priority);
        for (int rank = 0; rank < static_cast<int>(types.size()); ++rank) {
            for (const auto& [distance, id] : lot.freeSlots(types[rank])) {
                Key key{lot.levelOccupancy(lot.slot(id).level), rank, distance};
                if (!best || key < best->first) best = {key, id};
            }
        }
        return best ? std::optional<int>(best->second) : std::nullopt;
    }
    std::string_view name() const override { return "Level-Balanced"; }
    std::string_view description() const override { return "Least-busy level first, spreads traffic"; }
};

}  // namespace

std::unique_ptr<AllocationStrategy> makeStrategy(StrategyKind kind) {
    switch (kind) {
        case StrategyKind::BestFit: return std::make_unique<BestFitStrategy>();
        case StrategyKind::Nearest: return std::make_unique<NearestStrategy>();
        case StrategyKind::Balanced: return std::make_unique<BalancedStrategy>();
    }
    return std::make_unique<BestFitStrategy>();
}

}  // namespace sp

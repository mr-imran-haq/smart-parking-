#pragma once
#include "core/Vehicle.hpp"

#include <memory>
#include <optional>
#include <string_view>

namespace sp {

class ParkingLot;

/// Strategy pattern: how a free slot is chosen for an arriving vehicle.
class AllocationStrategy {
public:
    virtual ~AllocationStrategy() = default;
    [[nodiscard]] virtual std::optional<int> choose(const ParkingLot& lot, const Vehicle& v) const = 0;
    [[nodiscard]] virtual std::string_view name() const = 0;
    [[nodiscard]] virtual std::string_view description() const = 0;
};

enum class StrategyKind { BestFit, Nearest, Balanced };
inline constexpr StrategyKind kStrategies[] = {StrategyKind::BestFit, StrategyKind::Nearest, StrategyKind::Balanced};

[[nodiscard]] std::unique_ptr<AllocationStrategy> makeStrategy(StrategyKind kind);

}  // namespace sp

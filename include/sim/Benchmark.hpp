#pragma once
#include "sim/Simulation.hpp"

#include <vector>

namespace sp {

/// Runs several identical-seed simulations in parallel (std::async) for fair A/B comparison.
std::vector<SimSummary> compareStrategies(SimConfig base);
std::vector<SimSummary> compareSignals(SimConfig base);

}  // namespace sp

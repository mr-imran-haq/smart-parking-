#pragma once
#include "sim/Simulation.hpp"

#include <atomic>
#include <mutex>
#include <string>

namespace sp {

/// Real-time dashboard: a render thread advances & draws the simulation while the
/// main thread reads keyboard commands. Shared state is guarded by a mutex.
class LiveView {
public:
    explicit LiveView(Simulation& sim) : sim_(sim) {}
    void run();

    static std::string renderLot(const ParkingLot& lot);
    static std::string renderJunction(const TrafficIntersection& j, SimTime now);

private:
    void renderLoop();
    std::string frame() const;

    Simulation& sim_;
    mutable std::mutex mtx_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> paused_{false};
    std::atomic<int> speed_{1};
};

}  // namespace sp

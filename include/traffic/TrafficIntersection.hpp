#pragma once
#include "core/Vehicle.hpp"

#include <array>
#include <deque>
#include <string_view>
#include <vector>

namespace sp {

enum class Approach { North = 0, South = 1, East = 2, West = 3 };
enum class Phase { NSGreen, NSYellow, EWGreen, EWYellow };

constexpr std::string_view toString(Approach a) {
    switch (a) {
        case Approach::North: return "North";
        case Approach::South: return "South";
        case Approach::East: return "East";
        case Approach::West: return "West";
    }
    return "?";
}

constexpr std::string_view toString(Phase p) {
    switch (p) {
        case Phase::NSGreen: return "N-S GREEN";
        case Phase::NSYellow: return "N-S YELLOW";
        case Phase::EWGreen: return "E-W GREEN";
        case Phase::EWYellow: return "E-W YELLOW";
    }
    return "?";
}

struct TrafficCar {
    long id = 0;
    Vehicle vehicle;
    SimTime arrival = 0;
    bool toParking = false;
};

struct SignalConfig {
    bool adaptive = true;
    SimTime fixedGreen = 30;
    SimTime minGreen = 10;
    SimTime maxGreen = 60;
    SimTime yellow = 4;
    SimTime perCar = 2;   // extra green seconds per queued car (adaptive)
    SimTime headway = 2;  // one car per lane every N seconds
};

struct TrafficStats {
    long arrived = 0, crossed = 0, preemptions = 0, extensions = 0;
    SimTime totalWait = 0, maxWait = 0;
    std::size_t maxQueue = 0;
    [[nodiscard]] double avgWait() const { return crossed ? static_cast<double>(totalWait) / crossed : 0; }
};

/// 4-way signalised junction with adaptive green time and emergency-vehicle pre-emption.
class TrafficIntersection {
public:
    explicit TrafficIntersection(SignalConfig cfg = {}) : cfg_(cfg) {}

    void enqueue(TrafficCar car, Approach from);
    /// Advance one simulated second; returns the cars that crossed the junction.
    std::vector<TrafficCar> step(SimTime now);

    [[nodiscard]] Phase phase() const { return phase_; }
    [[nodiscard]] SimTime remaining(SimTime now) const { return phaseEnd_ < 0 ? 0 : std::max<SimTime>(0, phaseEnd_ - now); }
    [[nodiscard]] std::size_t queueLength(Approach a) const { return lanes_[static_cast<std::size_t>(a)].size(); }
    [[nodiscard]] bool hasEmergency(Approach a) const;
    [[nodiscard]] const TrafficStats& stats() const { return stats_; }
    [[nodiscard]] const SignalConfig& config() const { return cfg_; }
    [[nodiscard]] bool isGreen(Approach a) const;
    [[nodiscard]] bool isYellow(Approach a) const;

private:
    [[nodiscard]] std::size_t axisQueue(bool ns) const;
    [[nodiscard]] bool axisEmergency(bool ns) const;
    [[nodiscard]] SimTime greenDuration(bool ns) const;

    SignalConfig cfg_;
    std::array<std::deque<TrafficCar>, 4> lanes_;
    Phase phase_ = Phase::NSGreen;
    SimTime phaseEnd_ = -1;
    TrafficStats stats_;
};

}  // namespace sp

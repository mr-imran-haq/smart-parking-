#pragma once
#include "parking/ParkingLot.hpp"
#include "traffic/TrafficIntersection.hpp"

#include <cstdint>
#include <deque>
#include <queue>
#include <random>
#include <string>
#include <variant>
#include <vector>

namespace sp {

struct SimConfig {
    unsigned seed = 42;
    double hours = 3.0;
    int startHour = 7;  // 07:00 -> morning rush included
    StrategyKind strategy = StrategyKind::BestFit;
    bool adaptiveSignals = true;
    double parkingShare = 0.14;  // share of traffic that turns into the car park
    double meanStayMin = 45;
    double patienceMin = 15;
};

// ---- Discrete-event payloads (std::variant + std::visit) ----
struct TrafficArrival {};
struct ParkingDeparture { std::string plate; };
using EventPayload = std::variant<TrafficArrival, ParkingDeparture>;

struct Event {
    SimTime time = 0;
    std::uint64_t seq = 0;  // tie-breaker keeps ordering deterministic
    EventPayload payload;
};

struct EventLater {
    bool operator()(const Event& a, const Event& b) const {
        return a.time != b.time ? a.time > b.time : a.seq > b.seq;
    }
};

struct SimSummary {
    std::string label;
    LotStats lot;
    TrafficStats traffic;
    double avgOccupancy = 0;
    int capacity = 0;
};

/// Event-driven city-block simulation: traffic junction feeding a multi-level car park.
class Simulation {
public:
    explicit Simulation(SimConfig cfg);
    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;

    void advanceTo(SimTime target);
    void runToEnd() { advanceTo(end_); }
    void injectEmergency();
    void setRushBoost(bool on) { rushBoost_ = on; }

    [[nodiscard]] bool finished() const { return now_ >= end_; }
    [[nodiscard]] bool rushBoost() const { return rushBoost_; }
    [[nodiscard]] SimTime now() const { return now_; }
    [[nodiscard]] SimTime start() const { return start_; }
    [[nodiscard]] SimTime end() const { return end_; }
    [[nodiscard]] double arrivalsPerMinute(SimTime t) const;
    [[nodiscard]] const ParkingLot& lot() const { return lot_; }
    [[nodiscard]] const TrafficIntersection& junction() const { return junction_; }
    [[nodiscard]] const std::deque<std::string>& log() const { return log_; }
    [[nodiscard]] const SimConfig& config() const { return cfg_; }
    [[nodiscard]] double averageOccupancy() const { return samples_ ? occupancySum_ / samples_ : 0; }
    [[nodiscard]] SimSummary summary(std::string label) const;

private:
    void schedule(SimTime t, EventPayload p) { events_.push({t, seq_++, std::move(p)}); }
    void scheduleNextArrival();
    void onArrival();
    void onDeparture(const std::string& plate);
    void handleCrossed(const TrafficCar& car);
    void scheduleStay(const Ticket& t);
    void addLog(SimTime t, const std::string& msg);
    Vehicle randomVehicle();
    std::string randomPlate();
    Approach randomApproach();

    SimConfig cfg_;
    std::mt19937 rng_;
    SimTime start_, now_, end_;
    ParkingLot lot_;
    TrafficIntersection junction_;
    std::priority_queue<Event, std::vector<Event>, EventLater> events_;
    std::deque<std::string> log_;
    std::uint64_t seq_ = 0;
    long carId_ = 0;
    bool rushBoost_ = false;
    double occupancySum_ = 0;
    long samples_ = 0;
};

}  // namespace sp

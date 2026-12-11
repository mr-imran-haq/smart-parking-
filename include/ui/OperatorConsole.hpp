#pragma once
#include "parking/ParkingLot.hpp"
#include "sim/Simulation.hpp"

#include <random>

namespace sp {

/// Interactive gate-operator console: manual parking with a controllable simulated clock.
class OperatorConsole {
public:
    OperatorConsole();
    void run();

private:
    void parkVehicle();
    void exitVehicle();
    void findVehicle();
    void showLot();
    void showQueue();
    void advanceClock();
    void changeStrategy();
    void tariff();
    void reports();
    void exportData();
    void randomArrivals();
    void liveSimulation();
    void strategyBenchmark();
    void signalBenchmark();
    static SimConfig askSimConfig(bool askHours);
    static void printSummaries(const std::vector<SimSummary>& s);
    void printReceipt(const Ticket& t) const;
    [[nodiscard]] std::string banner() const;

    ParkingLot lot_;
    SimTime clock_ = 8 * 3600;  // Day 1 08:00
    std::mt19937 rng_{2026};
};

}  // namespace sp

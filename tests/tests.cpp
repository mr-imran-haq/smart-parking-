// Lightweight self-contained test suite (no framework needed): `make test`
#include "parking/ParkingLot.hpp"
#include "sim/Simulation.hpp"
#include "traffic/TrafficIntersection.hpp"

#include <cmath>
#include <iostream>
#include <string>

using namespace sp;

static int failures = 0, passed = 0;
#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (cond) ++passed;                                                          \
        else { ++failures; std::cerr << "FAIL " << __FILE__ << ':' << __LINE__ << "  " #cond "\n"; } \
    } while (0)

static Vehicle car(const std::string& p, VehicleType t = VehicleType::Car, Priority pr = Priority::Normal) {
    return {p, t, pr};
}

static void testBestFitPrefersSmallestSlot() {
    ParkingLot lot;
    auto bike = lot.park(car("B1", VehicleType::Motorbike), 0);
    CHECK(bike.status == ParkResult::Status::Parked && bike.ticket->slotType == SlotType::Bike);
    auto c = lot.park(car("C1"), 0);
    CHECK(c.ticket->slotType == SlotType::Compact);
    auto truck = lot.park(car("T1", VehicleType::Truck), 0);
    CHECK(truck.ticket->slotType == SlotType::Large);
    auto acc = lot.park(car("A1", VehicleType::Car, Priority::Accessible), 0);
    CHECK(acc.ticket->slotType == SlotType::Accessible);
    auto ev = lot.park(car("E1", VehicleType::EV), 0);
    CHECK(ev.ticket->slotType == SlotType::EV);
}

static void testNearestFirstInsideType() {
    ParkingLot lot;
    auto a = lot.park(car("C1"), 0);
    auto b = lot.park(car("C2"), 0);
    CHECK(a.ticket->distance < b.ticket->distance);
    CHECK(a.ticket->slotLabel.rfind("L0", 0) == 0);
}

static void testDuplicatePlateRejected() {
    ParkingLot lot;
    lot.park(car("X1"), 0);
    CHECK(lot.park(car("X1"), 10).status == ParkResult::Status::Rejected);
}

static void testPriorityQueueOrderAndServe() {
    LotLayout tiny{1, {{SlotType::Large, 1}}};
    ParkingLot lot(tiny);
    CHECK(lot.park(car("T0", VehicleType::Truck), 0).status == ParkResult::Status::Parked);
    lot.park(car("N1", VehicleType::Truck), 1);
    lot.park(car("V1", VehicleType::Truck, Priority::VIP), 2);
    lot.park(car("AMB", VehicleType::Ambulance, Priority::Emergency), 3);
    auto q = lot.waitingSnapshot();
    CHECK(q.size() == 3);
    CHECK(q[0].vehicle.plate == "AMB" && q[1].vehicle.plate == "V1" && q[2].vehicle.plate == "N1");
    CHECK(lot.depart("T0", 60).has_value());
    auto served = lot.serveWaiting(60);
    CHECK(served.size() == 1 && served[0].vehicle.plate == "AMB");
}

static void testNoHeadOfLineBlocking() {
    LotLayout tiny{1, {{SlotType::Large, 1}, {SlotType::Bike, 1}}};
    ParkingLot lot(tiny);
    lot.park(car("T0", VehicleType::Truck), 0);
    lot.park(car("M0", VehicleType::Motorbike), 0);
    lot.park(car("T1", VehicleType::Truck, Priority::VIP), 1);  // waits for Large
    lot.park(car("M1", VehicleType::Motorbike), 2);             // waits for Bike
    lot.depart("M0", 100);
    auto served = lot.serveWaiting(100);
    CHECK(served.size() == 1 && served[0].vehicle.plate == "M1");  // truck must not block the bike
    CHECK(lot.isWaiting("T1"));
}

static void testDriversGiveUp() {
    LotLayout tiny{1, {{SlotType::Compact, 1}}};
    ParkingLot lot(tiny);
    lot.setPatience(600);
    lot.park(car("C0"), 0);
    lot.park(car("C1"), 0);
    CHECK(lot.purgeExpired(599) == 0);
    CHECK(lot.purgeExpired(600) == 1);
    CHECK(lot.stats().abandoned == 1 && !lot.isWaiting("C1"));
}

static void testPricing() {
    PricingEngine p;
    Ticket t;
    t.vehicle = car("P1");
    t.entry = 0;
    CHECK(p.compute(t, 10 * 60).total == 0);                    // grace period
    CHECK(std::abs(p.compute(t, 61 * 60).total - 100) < 1e-9);  // 2 h x 50
    t.surge = 1.5;
    CHECK(std::abs(p.compute(t, 30 * 60).total - 75) < 1e-9);   // surge
    t.surge = 1.0;
    t.vehicle.priority = Priority::VIP;
    CHECK(std::abs(p.compute(t, 30 * 60).total - 40) < 1e-9);   // 20% off
    t.vehicle.priority = Priority::Normal;
    CHECK(std::abs(p.compute(t, 48 * 3600).total - 1000) < 1e-9);  // daily cap: 2 x 10 h x 50
    t.vehicle = car("AMB", VehicleType::Ambulance, Priority::Emergency);
    CHECK(p.compute(t, 5 * 3600).total == 0);
}

static void testEmergencyPreemption() {
    TrafficIntersection j;
    j.step(1);
    CHECK(j.phase() == Phase::NSGreen);
    for (int i = 0; i < 5; ++i) j.enqueue({i, car("N" + std::to_string(i)), 1, false}, Approach::North);
    j.enqueue({99, car("AMB", VehicleType::Ambulance, Priority::Emergency), 2, true}, Approach::East);
    j.step(3);
    CHECK(j.stats().preemptions == 1);
    CHECK(j.phase() == Phase::NSYellow);
    bool ambulanceCrossed = false;
    for (SimTime t = 4; t < 40 && !ambulanceCrossed; ++t)
        for (const auto& c : j.step(t)) ambulanceCrossed |= c.vehicle.plate == "AMB";
    CHECK(ambulanceCrossed);
}

static void testSimulationDeterministic() {
    SimConfig cfg;
    cfg.hours = 1;
    Simulation a(cfg), b(cfg);
    a.runToEnd();
    b.runToEnd();
    CHECK(a.lot().stats().parked == b.lot().stats().parked);
    CHECK(a.junction().stats().crossed == b.junction().stats().crossed);
    CHECK(a.lot().occupied() <= a.lot().capacity());
}

int main() {
    testBestFitPrefersSmallestSlot();
    testNearestFirstInsideType();
    testDuplicatePlateRejected();
    testPriorityQueueOrderAndServe();
    testNoHeadOfLineBlocking();
    testDriversGiveUp();
    testPricing();
    testEmergencyPreemption();
    testSimulationDeterministic();
    std::cout << (failures ? "\033[31m" : "\033[32m") << passed << " checks passed, " << failures << " failed\033[0m\n";
    return failures ? 1 : 0;
}

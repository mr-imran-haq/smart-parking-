#include "sim/Simulation.hpp"

#include <algorithm>
#include <cstdio>

namespace sp {

namespace {
template <class... Ts> struct Overloaded : Ts... { using Ts::operator()...; };
template <class... Ts> Overloaded(Ts...) -> Overloaded<Ts...>;
}  // namespace

Simulation::Simulation(SimConfig cfg)
    : cfg_(cfg),
      rng_(cfg.seed),
      start_(static_cast<SimTime>(cfg.startHour) * 3600),
      now_(start_),
      end_(start_ + static_cast<SimTime>(cfg.hours * 3600)),
      lot_(LotLayout::standard(), cfg.strategy),
      junction_(SignalConfig{cfg.adaptiveSignals}) {
    lot_.setPatience(static_cast<SimTime>(cfg_.patienceMin * 60));
    lot_.setListener([this](SimTime t, const std::string& m) { addLog(t, m); });
    scheduleNextArrival();
}

void Simulation::addLog(SimTime t, const std::string& msg) {
    log_.push_back(formatHM(t) + "  " + msg);
    if (log_.size() > 9) log_.pop_front();
}

double Simulation::arrivalsPerMinute(SimTime t) const {
    const int hour = static_cast<int>((t % 86400) / 3600);
    double rate = 4.0;                                                            // night / off-peak
    if ((hour >= 8 && hour < 10) || (hour >= 17 && hour < 19)) rate = 13.0;       // rush hours
    else if (hour >= 7 && hour < 20) rate = 8.0;                                  // daytime
    return rushBoost_ ? rate * 1.6 : rate;
}

void Simulation::scheduleNextArrival() {
    // Poisson process: exponential inter-arrival times
    std::exponential_distribution<double> gap(arrivalsPerMinute(now_) / 60.0);
    schedule(now_ + std::max<SimTime>(1, static_cast<SimTime>(gap(rng_))), TrafficArrival{});
}

Approach Simulation::randomApproach() {
    // Unbalanced demand (busy main road N-S) is what makes adaptive signals shine.
    std::discrete_distribution<int> d({35, 30, 20, 15});
    return static_cast<Approach>(d(rng_));
}

std::string Simulation::randomPlate() {
    static constexpr const char* kSeries[] = {"GA", "KHA", "GHA", "CHA", "THA", "BA"};
    std::uniform_int_distribution<int> s(0, 5), n(1000, 9999), m(11, 99);
    char buf[32];
    std::snprintf(buf, sizeof buf, "DM-%s-%02d-%04d", kSeries[s(rng_)], m(rng_), n(rng_));
    return buf;
}

Vehicle Simulation::randomVehicle() {
    static constexpr VehicleType kTypes[] = {VehicleType::Car, VehicleType::Motorbike, VehicleType::SUV,
                                             VehicleType::EV, VehicleType::Truck, VehicleType::Ambulance};
    std::discrete_distribution<int> type({50, 20, 12, 10, 6, 2});
    std::uniform_real_distribution<double> u(0, 1);
    Vehicle v{randomPlate(), kTypes[type(rng_)], Priority::Normal};
    if (v.type == VehicleType::Ambulance) v.priority = Priority::Emergency;
    else if (const double r = u(rng_); r < 0.05) v.priority = Priority::Accessible;
    else if (r < 0.13) v.priority = Priority::VIP;
    return v;
}

void Simulation::onArrival() {
    std::bernoulli_distribution parks(cfg_.parkingShare);
    TrafficCar car{++carId_, randomVehicle(), now_, false};
    car.toParking = car.vehicle.type == VehicleType::Ambulance || parks(rng_);
    junction_.enqueue(std::move(car), randomApproach());
    scheduleNextArrival();
}

void Simulation::injectEmergency() {
    TrafficCar car{++carId_, Vehicle{randomPlate(), VehicleType::Ambulance, Priority::Emergency}, now_, true};
    const Approach from = randomApproach();
    addLog(now_, "SIREN ambulance " + car.vehicle.plate + " approaching from " + std::string(toString(from)));
    junction_.enqueue(std::move(car), from);
}

void Simulation::scheduleStay(const Ticket& t) {
    const double mean = t.vehicle.type == VehicleType::Ambulance ? 20.0 : cfg_.meanStayMin;
    std::exponential_distribution<double> stay(1.0 / (mean * 60.0));
    schedule(now_ + std::max<SimTime>(300, static_cast<SimTime>(stay(rng_))), ParkingDeparture{t.vehicle.plate});
}

void Simulation::handleCrossed(const TrafficCar& car) {
    if (!car.toParking) return;
    ParkResult r = lot_.park(car.vehicle, now_);
    if (r.status == ParkResult::Status::Parked) scheduleStay(*r.ticket);
}

void Simulation::onDeparture(const std::string& plate) {
    if (lot_.depart(plate, now_))
        for (const Ticket& t : lot_.serveWaiting(now_)) scheduleStay(t);
}

void Simulation::advanceTo(SimTime target) {
    target = std::min(target, end_);
    while (now_ < target) {
        ++now_;
        while (!events_.empty() && events_.top().time <= now_) {
            Event e = events_.top();
            events_.pop();
            std::visit(Overloaded{
                           [this](const TrafficArrival&) { onArrival(); },
                           [this](const ParkingDeparture& d) { onDeparture(d.plate); },
                       },
                       e.payload);
        }
        for (const TrafficCar& car : junction_.step(now_)) handleCrossed(car);
        if (now_ % 30 == 0 && lot_.purgeExpired(now_) > 0)
            for (const Ticket& t : lot_.serveWaiting(now_)) scheduleStay(t);
        if (now_ % 60 == 0) {
            occupancySum_ += lot_.occupancy();
            ++samples_;
        }
    }
}

SimSummary Simulation::summary(std::string label) const {
    return {std::move(label), lot_.stats(), junction_.stats(), averageOccupancy(), lot_.capacity()};
}

}  // namespace sp

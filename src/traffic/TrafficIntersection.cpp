#include "traffic/TrafficIntersection.hpp"

#include <algorithm>

namespace sp {

namespace {
constexpr bool isNS(Approach a) { return a == Approach::North || a == Approach::South; }
}

void TrafficIntersection::enqueue(TrafficCar car, Approach from) {
    auto& lane = lanes_[static_cast<std::size_t>(from)];
    lane.push_back(std::move(car));
    ++stats_.arrived;
    stats_.maxQueue = std::max(stats_.maxQueue, lane.size());
}

bool TrafficIntersection::hasEmergency(Approach a) const {
    const auto& lane = lanes_[static_cast<std::size_t>(a)];
    return std::any_of(lane.begin(), lane.end(),
                       [](const TrafficCar& c) { return c.vehicle.priority == Priority::Emergency; });
}

std::size_t TrafficIntersection::axisQueue(bool ns) const {
    return ns ? queueLength(Approach::North) + queueLength(Approach::South)
              : queueLength(Approach::East) + queueLength(Approach::West);
}

bool TrafficIntersection::axisEmergency(bool ns) const {
    return ns ? hasEmergency(Approach::North) || hasEmergency(Approach::South)
              : hasEmergency(Approach::East) || hasEmergency(Approach::West);
}

SimTime TrafficIntersection::greenDuration(bool ns) const {
    if (!cfg_.adaptive) return cfg_.fixedGreen;
    const auto wanted = cfg_.minGreen + cfg_.perCar * static_cast<SimTime>(axisQueue(ns));
    return std::clamp(wanted, cfg_.minGreen, cfg_.maxGreen);
}

bool TrafficIntersection::isGreen(Approach a) const {
    return (phase_ == Phase::NSGreen && isNS(a)) || (phase_ == Phase::EWGreen && !isNS(a));
}

bool TrafficIntersection::isYellow(Approach a) const {
    return (phase_ == Phase::NSYellow && isNS(a)) || (phase_ == Phase::EWYellow && !isNS(a));
}

std::vector<TrafficCar> TrafficIntersection::step(SimTime now) {
    if (phaseEnd_ < 0) phaseEnd_ = now + greenDuration(true);

    const bool green = phase_ == Phase::NSGreen || phase_ == Phase::EWGreen;
    const bool nsActive = phase_ == Phase::NSGreen || phase_ == Phase::NSYellow;

    // Emergency pre-emption: an ambulance on the red axis cuts the current green short.
    if (green && axisEmergency(!nsActive) && !axisEmergency(nsActive) && phaseEnd_ > now) {
        phaseEnd_ = now;
        ++stats_.preemptions;
    }

    if (now >= phaseEnd_) {
        switch (phase_) {
            case Phase::NSGreen:
            case Phase::EWGreen:
                // Adaptive "green extension": nobody waits on the other axis, keep flowing.
                if (cfg_.adaptive && axisQueue(!nsActive) == 0 && axisQueue(nsActive) > 0) {
                    phaseEnd_ = now + std::max(cfg_.perCar, std::min<SimTime>(cfg_.maxGreen / 2,
                                                   cfg_.perCar * static_cast<SimTime>(axisQueue(nsActive))));
                    ++stats_.extensions;
                } else {
                    phase_ = nsActive ? Phase::NSYellow : Phase::EWYellow;
                    phaseEnd_ = now + cfg_.yellow;
                }
                break;
            case Phase::NSYellow:
                phase_ = Phase::EWGreen;
                phaseEnd_ = now + greenDuration(false);
                break;
            case Phase::EWYellow:
                phase_ = Phase::NSGreen;
                phaseEnd_ = now + greenDuration(true);
                break;
        }
    }

    std::vector<TrafficCar> crossed;
    if ((phase_ == Phase::NSGreen || phase_ == Phase::EWGreen) && now % cfg_.headway == 0) {
        const bool ns = phase_ == Phase::NSGreen;
        for (Approach a : {ns ? Approach::North : Approach::East, ns ? Approach::South : Approach::West}) {
            auto& lane = lanes_[static_cast<std::size_t>(a)];
            if (lane.empty()) continue;
            // Other drivers pull over: an emergency vehicle in the lane goes first.
            auto it = std::find_if(lane.begin(), lane.end(),
                                   [](const TrafficCar& c) { return c.vehicle.priority == Priority::Emergency; });
            if (it == lane.end()) it = lane.begin();
            TrafficCar car = std::move(*it);
            lane.erase(it);
            const SimTime wait = now - car.arrival;
            ++stats_.crossed;
            stats_.totalWait += wait;
            stats_.maxWait = std::max(stats_.maxWait, wait);
            crossed.push_back(std::move(car));
        }
    }
    return crossed;
}

}  // namespace sp

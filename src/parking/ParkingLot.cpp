#include "parking/ParkingLot.hpp"

#include <algorithm>
#include <stdexcept>

namespace sp {

LotLayout LotLayout::standard() {
    return {3,
            {{SlotType::Accessible, 2},
             {SlotType::EV, 2},
             {SlotType::Compact, 4},
             {SlotType::Regular, 6},
             {SlotType::Large, 2},
             {SlotType::Bike, 4}}};
}

ParkingLot::ParkingLot(const LotLayout& layout, StrategyKind kind) : strategy_(makeStrategy(kind)) {
    for (SlotType t : kSlotTypes) free_[t];  // every type has a (possibly empty) set
    for (int level = 0; level < layout.levels; ++level) {
        int index = 0, perLevel = 0;
        for (const auto& [type, count] : layout.perLevel) {
            for (int i = 0; i < count; ++i, ++index) {
                ParkingSlot s;
                s.id = static_cast<int>(slots_.size());
                s.level = level;
                s.index = index;
                s.type = type;
                s.distance = 10 + level * 60 + index * 4;  // ramps make upper levels farther
                free_[type].insert({s.distance, s.id});
                slots_.push_back(s);
                ++perLevel;
            }
        }
        levelCapacity_.push_back(perLevel);
        levelOccupied_.push_back(0);
    }
}

void ParkingLot::emit(SimTime t, const std::string& msg) const {
    if (listener_) listener_(t, msg);
}

void ParkingLot::setStrategy(StrategyKind kind) { strategy_ = makeStrategy(kind); }

double ParkingLot::levelOccupancy(int level) const {
    const auto l = static_cast<std::size_t>(level);
    return levelCapacity_[l] ? static_cast<double>(levelOccupied_[l]) / levelCapacity_[l] : 1.0;
}

Ticket ParkingLot::occupy(const Vehicle& v, int slotId, SimTime now, SimTime waited) {
    ParkingSlot& s = slots_.at(static_cast<std::size_t>(slotId));
    if (s.occupied) throw std::logic_error("slot already occupied");

    Ticket t;
    t.id = nextTicket_++;
    t.vehicle = v;
    t.slotId = s.id;
    t.slotLabel = s.label();
    t.slotType = s.type;
    t.distance = s.distance;
    t.entry = now;
    t.waited = waited;
    t.surge = pricing_.surgeFor(occupancy());  // price locked at entry

    s.occupied = true;
    s.plate = v.plate;
    s.vehicle = v.type;
    free_[s.type].erase({s.distance, s.id});
    ++levelOccupied_[static_cast<std::size_t>(s.level)];
    ++occupied_;

    stats_.peakOccupied = std::max(stats_.peakOccupied, occupied_);
    ++stats_.parked;
    ++stats_.parkedByType[v.type];
    stats_.totalDistance += s.distance;
    active_[v.plate] = t;
    emit(now, "IN   " + v.plate + " -> " + t.slotLabel + (waited ? " (waited " + formatDuration(waited) + ")" : ""));
    return t;
}

ParkResult ParkingLot::park(const Vehicle& v, SimTime now) {
    if (v.plate.empty()) return {ParkResult::Status::Rejected, std::nullopt, "Plate number is required"};
    if (active_.count(v.plate) || waitingPlates_.count(v.plate))
        return {ParkResult::Status::Rejected, std::nullopt, v.plate + " is already inside or in the queue"};

    if (auto id = strategy_->choose(*this, v)) {
        Ticket t = occupy(v, *id, now, 0);
        return {ParkResult::Status::Parked, t, "Parked at " + t.slotLabel};
    }

    // No fitting slot: join the priority waiting queue (emergencies are never turned away)
    if (waiting_.size() >= queueCapacity_ && v.priority != Priority::Emergency) {
        ++stats_.rejected;
        emit(now, "FULL " + v.plate + " turned away (queue full)");
        return {ParkResult::Status::Rejected, std::nullopt, "Lot and waiting queue are full"};
    }
    waiting_.push({v, now, now + patience_, seq_++});
    waitingPlates_.insert(v.plate);
    ++stats_.queued;
    const auto snap = waitingSnapshot();
    const auto pos = std::find_if(snap.begin(), snap.end(), [&](const auto& w) { return w.vehicle.plate == v.plate; });
    const long position = static_cast<long>(pos - snap.begin()) + 1;
    emit(now, "WAIT " + v.plate + " queued #" + std::to_string(position) + " [" + std::string(toString(v.priority)) + "]");
    return {ParkResult::Status::Queued, std::nullopt, "No fitting slot. Waiting queue position #" + std::to_string(position)};
}

std::optional<Ticket> ParkingLot::depart(const std::string& plate, SimTime now) {
    auto it = active_.find(plate);
    if (it == active_.end()) return std::nullopt;
    Ticket t = it->second;
    active_.erase(it);

    ParkingSlot& s = slots_.at(static_cast<std::size_t>(t.slotId));
    s.occupied = false;
    s.plate.clear();
    free_[s.type].insert({s.distance, s.id});
    --levelOccupied_[static_cast<std::size_t>(s.level)];
    --occupied_;

    t.exit = now;
    t.fee = pricing_.compute(t, now);
    ++stats_.departed;
    stats_.revenue += t.fee.total;
    stats_.revenueByType[t.vehicle.type] += t.fee.total;
    stats_.totalStay += t.stay(now);
    history_.push_back(t);
    char fee[32];
    std::snprintf(fee, sizeof fee, "%.0f", t.fee.total);
    emit(now, "OUT  " + plate + " from " + t.slotLabel + "  Tk " + fee);
    return t;
}

bool ParkingLot::cancelWaiting(const std::string& plate, SimTime now) {
    if (!waitingPlates_.count(plate)) return false;
    decltype(waiting_) rebuilt;
    while (!waiting_.empty()) {
        if (waiting_.top().vehicle.plate != plate) rebuilt.push(waiting_.top());
        waiting_.pop();
    }
    waiting_ = std::move(rebuilt);
    waitingPlates_.erase(plate);
    emit(now, "LEFT " + plate + " left the queue");
    return true;
}

std::vector<Ticket> ParkingLot::serveWaiting(SimTime now) {
    purgeExpired(now);
    std::vector<Ticket> served;
    std::vector<WaitingVehicle> skipped;  // no head-of-line blocking: a truck waiting must not block a bike
    while (!waiting_.empty() && occupied_ < capacity()) {
        WaitingVehicle w = waiting_.top();
        waiting_.pop();
        if (auto id = strategy_->choose(*this, w.vehicle)) {
            waitingPlates_.erase(w.vehicle.plate);
            ++stats_.servedFromQueue;
            stats_.totalWait += now - w.arrival;
            served.push_back(occupy(w.vehicle, *id, now, now - w.arrival));
        } else {
            skipped.push_back(std::move(w));
        }
    }
    for (auto& w : skipped) waiting_.push(std::move(w));
    return served;
}

int ParkingLot::purgeExpired(SimTime now) {
    int removed = 0;
    decltype(waiting_) kept;
    while (!waiting_.empty()) {
        const WaitingVehicle& w = waiting_.top();
        if (w.deadline <= now && w.vehicle.priority != Priority::Emergency) {
            waitingPlates_.erase(w.vehicle.plate);
            ++stats_.abandoned;
            ++removed;
            emit(now, "GAVE UP " + w.vehicle.plate + " after " + formatDuration(now - w.arrival));
        } else {
            kept.push(w);
        }
        waiting_.pop();
    }
    waiting_ = std::move(kept);
    return removed;
}

std::optional<Ticket> ParkingLot::findActive(const std::string& plate) const {
    auto it = active_.find(plate);
    return it == active_.end() ? std::nullopt : std::optional<Ticket>(it->second);
}

std::vector<WaitingVehicle> ParkingLot::waitingSnapshot() const {
    auto copy = waiting_;
    std::vector<WaitingVehicle> out;
    out.reserve(copy.size());
    while (!copy.empty()) {
        out.push_back(copy.top());
        copy.pop();
    }
    return out;
}

std::vector<Ticket> ParkingLot::activeTickets() const {
    std::vector<Ticket> out;
    out.reserve(active_.size());
    for (const auto& [plate, t] : active_) out.push_back(t);
    std::sort(out.begin(), out.end(), [](const Ticket& a, const Ticket& b) { return a.slotId < b.slotId; });
    return out;
}

}  // namespace sp

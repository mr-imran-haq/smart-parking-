#pragma once
#include "parking/AllocationStrategy.hpp"
#include "parking/ParkingSlot.hpp"
#include "parking/Pricing.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sp {

struct LotLayout {
    int levels = 3;
    std::vector<std::pair<SlotType, int>> perLevel;  // slot order inside a level = distance order
    static LotLayout standard();
};

struct ParkResult {
    enum class Status { Parked, Queued, Rejected };
    Status status;
    std::optional<Ticket> ticket;
    std::string message;
};

struct WaitingVehicle {
    Vehicle vehicle;
    SimTime arrival = 0;
    SimTime deadline = 0;  // driver leaves (reneges) after this
    std::uint64_t seq = 0;
};

/// priority_queue comparator: Emergency > Accessible > VIP > Normal, then first-come-first-served.
struct WaitingOrder {
    bool operator()(const WaitingVehicle& a, const WaitingVehicle& b) const {
        if (a.vehicle.priority != b.vehicle.priority) return a.vehicle.priority > b.vehicle.priority;
        if (a.arrival != b.arrival) return a.arrival > b.arrival;
        return a.seq > b.seq;
    }
};

struct LotStats {
    long parked = 0, departed = 0, queued = 0, servedFromQueue = 0, rejected = 0, abandoned = 0;
    double revenue = 0;
    SimTime totalStay = 0, totalWait = 0;
    long long totalDistance = 0;
    int peakOccupied = 0;
    std::map<VehicleType, long> parkedByType;
    std::map<VehicleType, double> revenueByType;

    [[nodiscard]] double avgStayMin() const { return departed ? totalStay / 60.0 / departed : 0; }
    [[nodiscard]] double avgWaitMin() const { return servedFromQueue ? totalWait / 60.0 / servedFromQueue : 0; }
    [[nodiscard]] double avgDistance() const { return parked ? static_cast<double>(totalDistance) / parked : 0; }
};

class ParkingLot {
public:
    using Listener = std::function<void(SimTime, const std::string&)>;
    using FreeSet = std::set<std::pair<int, int>>;  // (distance, slotId) -> nearest slot is begin()

    explicit ParkingLot(const LotLayout& layout = LotLayout::standard(), StrategyKind kind = StrategyKind::BestFit);

    ParkResult park(const Vehicle& v, SimTime now);
    std::optional<Ticket> depart(const std::string& plate, SimTime now);
    bool cancelWaiting(const std::string& plate, SimTime now);
    std::vector<Ticket> serveWaiting(SimTime now);
    int purgeExpired(SimTime now);

    void setStrategy(StrategyKind kind);
    void setListener(Listener l) { listener_ = std::move(l); }
    void setPatience(SimTime s) { patience_ = s; }
    void setQueueCapacity(std::size_t c) { queueCapacity_ = c; }

    [[nodiscard]] std::string_view strategyName() const { return strategy_->name(); }
    [[nodiscard]] const std::vector<ParkingSlot>& slots() const { return slots_; }
    [[nodiscard]] const ParkingSlot& slot(int id) const { return slots_.at(static_cast<std::size_t>(id)); }
    [[nodiscard]] const FreeSet& freeSlots(SlotType t) const { return free_.at(t); }
    [[nodiscard]] int capacity() const { return static_cast<int>(slots_.size()); }
    [[nodiscard]] int occupied() const { return occupied_; }
    [[nodiscard]] double occupancy() const { return slots_.empty() ? 0 : static_cast<double>(occupied_) / slots_.size(); }
    [[nodiscard]] int levels() const { return static_cast<int>(levelCapacity_.size()); }
    [[nodiscard]] double levelOccupancy(int level) const;
    [[nodiscard]] int freeCount(SlotType t) const { return static_cast<int>(free_.at(t).size()); }
    [[nodiscard]] std::optional<Ticket> findActive(const std::string& plate) const;
    [[nodiscard]] bool isWaiting(const std::string& plate) const { return waitingPlates_.count(plate) > 0; }
    [[nodiscard]] std::vector<WaitingVehicle> waitingSnapshot() const;
    [[nodiscard]] std::size_t waitingCount() const { return waiting_.size(); }
    [[nodiscard]] std::vector<Ticket> activeTickets() const;
    [[nodiscard]] const std::vector<Ticket>& history() const { return history_; }
    [[nodiscard]] const LotStats& stats() const { return stats_; }
    [[nodiscard]] const PricingEngine& pricing() const { return pricing_; }

private:
    Ticket occupy(const Vehicle& v, int slotId, SimTime now, SimTime waited);
    void emit(SimTime t, const std::string& msg) const;

    std::vector<ParkingSlot> slots_;
    std::map<SlotType, FreeSet> free_;
    std::vector<int> levelOccupied_, levelCapacity_;
    std::unordered_map<std::string, Ticket> active_;
    std::priority_queue<WaitingVehicle, std::vector<WaitingVehicle>, WaitingOrder> waiting_;
    std::unordered_set<std::string> waitingPlates_;
    std::vector<Ticket> history_;
    std::unique_ptr<AllocationStrategy> strategy_;
    PricingEngine pricing_;
    LotStats stats_;
    Listener listener_;
    long nextTicket_ = 1001;
    std::uint64_t seq_ = 0;
    SimTime patience_ = 15 * 60;
    std::size_t queueCapacity_ = 20;
    int occupied_ = 0;
};

}  // namespace sp

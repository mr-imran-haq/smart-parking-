#include "ui/OperatorConsole.hpp"

#include "sim/Benchmark.hpp"
#include "sim/LiveView.hpp"
#include "ui/Console.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>

namespace sp {

using namespace ui;
using namespace ui::color;

namespace {
std::string fmt(double v, int prec = 1) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.*f", prec, v);
    return buf;
}

std::string upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

template <typename E, std::size_t N>
E chooseEnum(const std::string& prompt, const std::array<E, N>& values) {
    std::vector<std::string> names;
    for (E v : values) names.emplace_back(toString(v));
    return values[static_cast<std::size_t>(choose(prompt, names))];
}
}  // namespace

OperatorConsole::OperatorConsole() {
    lot_.setListener([](SimTime t, const std::string& m) {
        std::cout << gray << "  log " << formatHM(t) << "  " << m << reset << '\n';
    });
}

std::string OperatorConsole::banner() const {
    std::ostringstream o;
    o << " Clock " << bold << formatClock(clock_) << reset << "   Occupancy " << ui::bar(lot_.occupancy(), 20) << ' '
      << lot_.occupied() << '/' << lot_.capacity() << "   Queue " << lot_.waitingCount() << "   Strategy "
      << lot_.strategyName();
    return o.str();
}

void OperatorConsole::run() {
    Menu("SMART PARKING - OPERATOR CONSOLE", [this] { return banner(); })
        .add("Vehicle entry (park)", [this] { parkVehicle(); })
        .add("Vehicle exit (bill)", [this] { exitVehicle(); })
        .add("Find vehicle by plate", [this] { findVehicle(); })
        .add("Lot map & occupancy", [this] { showLot(); })
        .add("Priority waiting queue", [this] { showQueue(); })
        .add("Advance clock", [this] { advanceClock(); })
        .add("Change allocation strategy", [this] { changeStrategy(); })
        .add("Tariff & fee estimate", [this] { tariff(); })
        .add("Reports & analytics", [this] { reports(); })
        .add("Export report + tickets CSV", [this] { exportData(); })
        .add("Generate random arrivals (demo)", [this] { randomArrivals(); })
        .add(std::string(green) + "LIVE real-time city simulation" + reset, [this] { liveSimulation(); })
        .add("Benchmark: allocation strategies", [this] { strategyBenchmark(); })
        .add("Benchmark: fixed vs adaptive signals", [this] { signalBenchmark(); })
        .run("Exit");
}

void OperatorConsole::parkVehicle() {
    Vehicle v;
    v.plate = upper(readNonEmpty("Plate number (e.g. DM-GA-11-2233)"));
    v.type = chooseEnum("Vehicle type", kVehicleTypes);
    v.priority = v.type == VehicleType::Ambulance ? Priority::Emergency : chooseEnum("Priority", kPriorities);
    const ParkResult r = lot_.park(v, clock_);
    switch (r.status) {
        case ParkResult::Status::Parked: {
            const Ticket& t = *r.ticket;
            ok("Ticket #" + std::to_string(t.id) + "  ->  slot " + t.slotLabel + " (" + std::string(toString(t.slotType)) +
               ", " + std::to_string(t.distance) + " m from gate)");
            if (t.surge > 1.0) warn("Surge pricing active: x" + fmt(t.surge, 2) + " (lot is busy)");
            break;
        }
        case ParkResult::Status::Queued: warn(r.message); break;
        case ParkResult::Status::Rejected: err(r.message); break;
    }
}

void OperatorConsole::printReceipt(const Ticket& t) const {
    const std::string line(46, '=');
    std::cout << cyan << line << reset << "\n" << bold << "            SMART PARKING RECEIPT" << reset << "\n"
              << cyan << line << reset << '\n';
    std::printf(" Ticket   : #%ld\n Plate    : %s (%s, %s)\n Slot     : %s\n", t.id, t.vehicle.plate.c_str(),
                std::string(toString(t.vehicle.type)).c_str(), std::string(toString(t.vehicle.priority)).c_str(),
                t.slotLabel.c_str());
    std::printf(" In / Out : %s -> %s\n Duration : %s  (billed %ld h)\n", formatHM(t.entry).c_str(),
                formatHM(t.exit).c_str(), formatDuration(t.stay(t.exit)).c_str(), t.fee.hours);
    std::cout << " " << std::string(44, '-') << '\n';
    std::printf(" %-28s %14s\n", "Parking", money(t.fee.base).c_str());
    if (t.fee.surgeExtra > 0) std::printf(" %-28s %14s\n", ("Surge x" + fmt(t.surge, 2)).c_str(), money(t.fee.surgeExtra).c_str());
    if (t.fee.evCharge > 0) std::printf(" %-28s %14s\n", "EV charging", money(t.fee.evCharge).c_str());
    if (t.fee.discount > 0) std::printf(" %-28s %14s\n", "Discount", ("-" + money(t.fee.discount)).c_str());
    std::cout << " " << std::string(44, '-') << '\n' << bold;
    std::printf(" %-28s %14s\n", "TOTAL", money(t.fee.total).c_str());
    std::cout << reset;
    if (!t.fee.note.empty()) std::cout << gray << " Note: " << t.fee.note << reset << '\n';
    std::cout << cyan << line << reset << '\n';
}

void OperatorConsole::exitVehicle() {
    const std::string plate = upper(readNonEmpty("Plate number"));
    if (lot_.cancelWaiting(plate, clock_)) {
        info(plate + " removed from the waiting queue (no charge).");
        return;
    }
    auto t = lot_.depart(plate, clock_);
    if (!t) {
        err("No parked vehicle with plate " + plate);
        return;
    }
    printReceipt(*t);
    const auto served = lot_.serveWaiting(clock_);
    for (const Ticket& s : served) ok("Queue served: " + s.vehicle.plate + " -> " + s.slotLabel);
}

void OperatorConsole::findVehicle() {
    const std::string plate = upper(readNonEmpty("Plate number"));
    if (auto t = lot_.findActive(plate)) {
        Table({"Field", "Value"})
            .row({"Ticket", "#" + std::to_string(t->id)})
            .row({"Slot", t->slotLabel + " (" + std::string(toString(t->slotType)) + ")"})
            .row({"Walk from gate", std::to_string(t->distance) + " m"})
            .row({"Entered", formatClock(t->entry)})
            .row({"Parked for", formatDuration(t->stay(clock_))})
            .row({"Fee if leaving now", money(lot_.pricing().compute(*t, clock_).total)})
            .print();
    } else if (lot_.isWaiting(plate)) {
        warn(plate + " is in the waiting queue.");
    } else {
        err("Vehicle not found.");
    }
}

void OperatorConsole::showLot() {
    std::cout << '\n' << LiveView::renderLot(lot_) << '\n';
    Table t({"Slot type", "Free", "Total"});
    for (SlotType st : kSlotTypes) {
        const auto total = std::count_if(lot_.slots().begin(), lot_.slots().end(),
                                         [st](const ParkingSlot& s) { return s.type == st; });
        t.row({std::string(toString(st)), std::to_string(lot_.freeCount(st)), std::to_string(total)});
    }
    t.print();
    if (confirm("List parked vehicles?")) {
        Table v({"Slot", "Plate", "Type", "Priority", "Since", "Duration"});
        for (const Ticket& tk : lot_.activeTickets())
            v.row({tk.slotLabel, tk.vehicle.plate, std::string(toString(tk.vehicle.type)),
                   std::string(toString(tk.vehicle.priority)), formatHM(tk.entry), formatDuration(tk.stay(clock_))});
        v.print();
    }
}

void OperatorConsole::showQueue() {
    lot_.purgeExpired(clock_);
    Table t({"#", "Plate", "Type", "Priority", "Waiting", "Gives up in"});
    int n = 1;
    for (const auto& w : lot_.waitingSnapshot())
        t.row({std::to_string(n++), w.vehicle.plate, std::string(toString(w.vehicle.type)),
               std::string(toString(w.vehicle.priority)), formatDuration(clock_ - w.arrival),
               w.vehicle.priority == Priority::Emergency ? "never" : formatDuration(w.deadline - clock_)});
    t.print();
    info("Order: EMERGENCY > Accessible > VIP > Normal, then first come first served.");
}

void OperatorConsole::advanceClock() {
    const int minutes = readInt("Advance by how many minutes", 1, 24 * 60);
    clock_ += minutes * 60;
    const int gone = lot_.purgeExpired(clock_);
    ok("Clock is now " + formatClock(clock_));
    if (gone) warn(std::to_string(gone) + " driver(s) gave up waiting.");
}

void OperatorConsole::changeStrategy() {
    std::vector<std::string> names;
    for (StrategyKind k : kStrategies) {
        auto s = makeStrategy(k);
        names.push_back(std::string(s->name()) + "  - " + std::string(s->description()));
    }
    const StrategyKind k = kStrategies[choose("Strategy", names)];
    lot_.setStrategy(k);
    ok("Allocation strategy: " + std::string(lot_.strategyName()));
}

void OperatorConsole::tariff() {
    Table t({"Vehicle", "Per hour"});
    for (VehicleType v : kVehicleTypes) t.row({std::string(toString(v)), money(lot_.pricing().hourlyRate(v))});
    t.print();
    std::cout << "  - First 15 minutes free (grace period)\n"
              << "  - Dynamic surge locked at entry: x1.25 at 75% occupancy, x1.5 at 90%\n"
              << "  - EV charging slot: +Tk 30/hour\n"
              << "  - Accessible 50% off, VIP members 20% off, emergency vehicles free\n"
              << "  - Daily cap: 10 billable hours per 24 h\n";
    if (confirm("Estimate a fee?")) {
        Ticket tk;
        tk.vehicle.type = chooseEnum("Vehicle type", kVehicleTypes);
        tk.vehicle.priority = chooseEnum("Priority", kPriorities);
        tk.slotType = confirm("EV charging slot?") ? SlotType::EV : SlotType::Regular;
        tk.surge = lot_.pricing().surgeFor(lot_.occupancy());
        const SimTime stay = readInt("Stay in minutes", 1, 7 * 24 * 60) * 60LL;
        info("Estimated fee: " + money(lot_.pricing().compute(tk, stay).total) + " (current surge x" + fmt(tk.surge, 2) + ")");
    }
}

void OperatorConsole::reports() {
    const LotStats& s = lot_.stats();
    header("ANALYTICS");
    Table({"Metric", "Value"})
        .row({"Current occupancy", std::to_string(lot_.occupied()) + "/" + std::to_string(lot_.capacity())})
        .row({"Peak occupancy", std::to_string(s.peakOccupied)})
        .row({"Vehicles parked", std::to_string(s.parked)})
        .row({"Vehicles exited", std::to_string(s.departed)})
        .row({"Queued / served from queue", std::to_string(s.queued) + " / " + std::to_string(s.servedFromQueue)})
        .row({"Gave up waiting", std::to_string(s.abandoned)})
        .row({"Turned away (full)", std::to_string(s.rejected)})
        .row({"Average stay", fmt(s.avgStayMin()) + " min"})
        .row({"Average queue wait", fmt(s.avgWaitMin()) + " min"})
        .row({"Average walk from gate", fmt(s.avgDistance()) + " m"})
        .row({"Revenue", money(s.revenue)})
        .print();

    std::cout << bold << "\n Level occupancy\n" << reset;
    for (int l = 0; l < lot_.levels(); ++l)
        std::cout << "  L" << l << "  " << ui::bar(lot_.levelOccupancy(l), 30) << ' ' << fmt(lot_.levelOccupancy(l) * 100, 0) << "%\n";

    std::cout << bold << "\n By vehicle type\n" << reset;
    Table t({"Type", "Parked", "Revenue"});
    for (VehicleType v : kVehicleTypes) {
        const auto p = s.parkedByType.count(v) ? s.parkedByType.at(v) : 0L;
        const auto r = s.revenueByType.count(v) ? s.revenueByType.at(v) : 0.0;
        if (p) t.row({std::string(toString(v)), std::to_string(p), money(r)});
    }
    t.print();
}

void OperatorConsole::exportData() {
    namespace fs = std::filesystem;
    fs::create_directories("reports");
    const LotStats& s = lot_.stats();
    {
        std::ofstream csv("reports/tickets.csv");
        csv << "ticket,plate,vehicle,priority,slot,entry,exit,minutes,waited_min,surge,fee\n";
        for (const Ticket& t : lot_.history())
            csv << t.id << ',' << t.vehicle.plate << ',' << toString(t.vehicle.type) << ',' << toString(t.vehicle.priority)
                << ',' << t.slotLabel << ',' << formatClock(t.entry) << ',' << formatClock(t.exit) << ','
                << t.stay(t.exit) / 60 << ',' << t.waited / 60 << ',' << t.surge << ',' << t.fee.total << '\n';
    }
    {
        std::ofstream rep("reports/summary.txt");
        rep << "SMART PARKING - SUMMARY REPORT\nGenerated at simulated time " << formatClock(clock_) << "\n\n"
            << "Strategy           : " << lot_.strategyName() << "\n"
            << "Capacity           : " << lot_.capacity() << "\nPeak occupancy     : " << s.peakOccupied << "\n"
            << "Vehicles parked    : " << s.parked << "\nVehicles exited    : " << s.departed << "\n"
            << "Served from queue  : " << s.servedFromQueue << "\nGave up waiting    : " << s.abandoned << "\n"
            << "Turned away        : " << s.rejected << "\nAverage stay (min) : " << fmt(s.avgStayMin()) << "\n"
            << "Average wait (min) : " << fmt(s.avgWaitMin()) << "\nRevenue            : " << money(s.revenue) << "\n";
    }
    ok("Saved " + fs::absolute("reports/summary.txt").string());
    ok("Saved " + fs::absolute("reports/tickets.csv").string() + " (" + std::to_string(lot_.history().size()) + " tickets)");
}

void OperatorConsole::randomArrivals() {
    const int n = readInt("How many random vehicles", 1, 200);
    std::discrete_distribution<int> type({20, 50, 12, 10, 6, 2});
    std::discrete_distribution<int> prio({0, 5, 10, 85});
    std::uniform_int_distribution<int> num(1000, 9999);
    int parked = 0, queued = 0, rejected = 0;
    for (int i = 0; i < n; ++i) {
        Vehicle v{"DM-GA-" + std::to_string(num(rng_)), kVehicleTypes[static_cast<std::size_t>(type(rng_))],
                  kPriorities[static_cast<std::size_t>(prio(rng_))]};
        if (v.type == VehicleType::Ambulance) v.priority = Priority::Emergency;
        switch (lot_.park(v, clock_).status) {
            case ParkResult::Status::Parked: ++parked; break;
            case ParkResult::Status::Queued: ++queued; break;
            case ParkResult::Status::Rejected: ++rejected; break;
        }
    }
    ok(std::to_string(parked) + " parked, " + std::to_string(queued) + " queued, " + std::to_string(rejected) + " rejected.");
}

SimConfig OperatorConsole::askSimConfig(bool askHours) {
    SimConfig cfg;
    info("Press Enter to keep the default shown in [brackets].");
    auto num = [](const std::string& prompt, double def) {
        const std::string s = readLine(prompt + " [" + fmt(def, 0) + "]");
        try { return s.empty() ? def : std::stod(s); } catch (...) { return def; }
    };
    cfg.seed = static_cast<unsigned>(num("Random seed", cfg.seed));
    cfg.startHour = std::clamp(static_cast<int>(num("Start hour (0-23)", cfg.startHour)), 0, 23);
    if (askHours) cfg.hours = std::clamp(num("Duration in hours", cfg.hours), 0.5, 24.0);
    return cfg;
}

void OperatorConsole::liveSimulation() {
    SimConfig cfg = askSimConfig(true);
    std::vector<std::string> names;
    for (StrategyKind k : kStrategies) names.emplace_back(makeStrategy(k)->name());
    cfg.strategy = kStrategies[choose("Allocation strategy", names)];
    cfg.adaptiveSignals = choose("Signal control", {"Adaptive (smart)", "Fixed 30s cycle"}) == 0;

    Simulation sim(cfg);
    LiveView(sim).run();
    clearScreen();
    printSummaries({sim.summary(std::string(sim.lot().strategyName()) + (cfg.adaptiveSignals ? " + adaptive" : " + fixed"))});
}

void OperatorConsole::printSummaries(const std::vector<SimSummary>& list) {
    header("SIMULATION RESULTS");
    std::vector<std::string> head{"Metric"};
    for (const auto& s : list) head.push_back(s.label);
    Table t(head);
    auto addRow = [&](const std::string& name, auto getter) {
        std::vector<std::string> r{name};
        for (const auto& s : list) r.push_back(getter(s));
        t.row(r);
    };
    addRow("Vehicles parked", [](const SimSummary& s) { return std::to_string(s.lot.parked); });
    addRow("Served from queue", [](const SimSummary& s) { return std::to_string(s.lot.servedFromQueue); });
    addRow("Gave up waiting", [](const SimSummary& s) { return std::to_string(s.lot.abandoned); });
    addRow("Turned away", [](const SimSummary& s) { return std::to_string(s.lot.rejected); });
    addRow("Avg occupancy", [](const SimSummary& s) { return fmt(s.avgOccupancy * 100) + "%"; });
    addRow("Avg queue wait", [](const SimSummary& s) { return fmt(s.lot.avgWaitMin()) + " min"; });
    addRow("Avg walk distance", [](const SimSummary& s) { return fmt(s.lot.avgDistance()) + " m"; });
    addRow("Revenue (exited)", [](const SimSummary& s) { return money(s.lot.revenue); });
    addRow("Junction: cars crossed", [](const SimSummary& s) { return std::to_string(s.traffic.crossed); });
    addRow("Junction: avg wait", [](const SimSummary& s) { return fmt(s.traffic.avgWait()) + " s"; });
    addRow("Junction: max wait", [](const SimSummary& s) { return std::to_string(s.traffic.maxWait) + " s"; });
    addRow("Junction: max queue", [](const SimSummary& s) { return std::to_string(s.traffic.maxQueue); });
    addRow("Ambulance pre-emptions", [](const SimSummary& s) { return std::to_string(s.traffic.preemptions); });
    t.print();
}

void OperatorConsole::strategyBenchmark() {
    SimConfig cfg = askSimConfig(true);
    info("Running 3 simulations in parallel with identical traffic (same seed)...");
    printSummaries(compareStrategies(cfg));
    info("Best-Fit keeps large slots free for trucks/SUVs; Nearest minimises walking; Balanced spreads load.");
}

void OperatorConsole::signalBenchmark() {
    SimConfig cfg = askSimConfig(true);
    info("Running fixed vs adaptive signal control in parallel with identical traffic...");
    const auto r = compareSignals(cfg);
    printSummaries(r);
    const double fixedWait = r[0].traffic.avgWait(), adaptiveWait = r[1].traffic.avgWait();
    if (fixedWait > 0)
        ok("Adaptive signals changed average junction wait by " + fmt((adaptiveWait - fixedWait) / fixedWait * 100) + "%");
}

}  // namespace sp

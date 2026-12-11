#include "sim/LiveView.hpp"

#include "ui/Console.hpp"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <thread>

namespace sp {

using namespace ui::color;

namespace {
constexpr int kSpeeds[] = {5, 20, 60, 180, 600};  // simulated seconds per frame
constexpr const char* kSpeedNames[] = {"1x", "4x", "12x", "36x", "120x"};
constexpr auto kFrame = std::chrono::milliseconds(250);

std::string light(const TrafficIntersection& j, Approach a) {
    if (j.isGreen(a)) return std::string(green) + "(G)" + reset;
    if (j.isYellow(a)) return std::string(yellow) + "(Y)" + reset;
    return std::string(red) + "(R)" + reset;
}

std::string queueBar(const TrafficIntersection& j, Approach a) {
    const std::size_t n = j.queueLength(a);
    std::string s = j.hasEmergency(a) ? std::string(bgRed) + "+" + reset : "";
    s += std::string(n > 15 ? red : n > 7 ? yellow : gray) + std::string(std::min<std::size_t>(n, 18), '=') + reset;
    return s + " " + std::to_string(n);
}
}  // namespace

std::string LiveView::renderLot(const ParkingLot& lot) {
    std::ostringstream o;
    o << bold << " PARKING LOT" << reset << gray << "   (letter = free slot type, coloured = occupied vehicle)\n" << reset;
    int level = -1;
    for (const ParkingSlot& s : lot.slots()) {
        if (s.level != level) {
            if (level >= 0) {
                char pct[16];
                std::snprintf(pct, sizeof pct, " %3.0f%%", lot.levelOccupancy(level) * 100);
                o << "  " << ui::bar(lot.levelOccupancy(level), 10) << pct << '\n';
            }
            level = s.level;
            o << "  L" << level << " ";
        }
        if (s.occupied) {
            const char* bg = s.vehicle == VehicleType::Ambulance ? bgRed : bgGreen;
            o << bg << ' ' << symbol(s.vehicle) << ' ' << reset;
        } else {
            o << dim << '[' << symbol(s.type) << ']' << reset;
        }
    }
    char pct[16];
    std::snprintf(pct, sizeof pct, " %3.0f%%", lot.levelOccupancy(level) * 100);
    o << "  " << ui::bar(lot.levelOccupancy(level), 10) << pct << '\n';
    o << gray << "  Slots: A=Accessible E=EV C=Compact R=Regular L=Large B=Bike | "
      << "Vehicles: c=car m=bike s=SUV e=EV T=truck +=ambulance\n" << reset;
    return o.str();
}

std::string LiveView::renderJunction(const TrafficIntersection& j, SimTime now) {
    std::ostringstream o;
    o << bold << " TRAFFIC JUNCTION" << reset << "  phase: " << bold << toString(j.phase()) << reset << " ("
      << j.remaining(now) << "s)  mode: " << (j.config().adaptive ? std::string(green) + "ADAPTIVE" : std::string(yellow) + "FIXED")
      << reset << '\n';
    o << "                 North " << light(j, Approach::North) << " " << queueBar(j, Approach::North) << '\n';
    o << "  West " << light(j, Approach::West) << " " << queueBar(j, Approach::West) << "\n"
      << "                    " << cyan << "[ + ]" << reset << "  -> car park gate\n";
    o << "  East " << light(j, Approach::East) << " " << queueBar(j, Approach::East) << '\n';
    o << "                 South " << light(j, Approach::South) << " " << queueBar(j, Approach::South) << '\n';
    return o.str();
}

std::string LiveView::frame() const {
    const ParkingLot& lot = sim_.lot();
    const TrafficIntersection& j = sim_.junction();
    const LotStats& ls = lot.stats();
    const TrafficStats& ts = j.stats();
    std::ostringstream o;

    const double progress = static_cast<double>(sim_.now() - sim_.start()) / (sim_.end() - sim_.start());
    o << cyan << bold << " SMART CITY PARKING & TRAFFIC  " << reset << formatClock(sim_.now()) << "  speed "
      << kSpeedNames[speed_.load()] << (paused_ ? std::string(yellow) + "  PAUSED" + reset : "")
      << (sim_.rushBoost() ? std::string(red) + "  RUSH x1.6" + reset : "") << '\n';
    o << " progress " << ui::bar(progress, 30) << "  strategy: " << lot.strategyName() << "  demand: "
      << static_cast<int>(sim_.arrivalsPerMinute(sim_.now())) << " cars/min\n\n";

    o << renderLot(lot) << '\n' << renderJunction(j, sim_.now()) << '\n';

    o << bold << " WAITING QUEUE" << reset << " (" << lot.waitingCount() << ")  ";
    int shown = 0;
    for (const auto& w : lot.waitingSnapshot()) {
        if (shown++ == 5) { o << "..."; break; }
        const char* c = w.vehicle.priority == Priority::Emergency ? red
                        : w.vehicle.priority == Priority::Normal  ? gray : yellow;
        o << c << symbol(w.vehicle.type) << ':' << toString(w.vehicle.priority) << reset << "  ";
    }
    o << "\n\n";

    char kpi[512];
    std::snprintf(kpi, sizeof kpi,
                  " Occupancy %3d/%-3d  Parked %-4ld Served-from-queue %-4ld Gave-up %-3ld Turned-away %-3ld\n"
                  " Revenue %-12s Avg stay %5.1f min  Avg queue wait %4.1f min\n"
                  " Junction: crossed %-5ld avg wait %5.1fs  max queue %-3zu  ambulance pre-emptions %ld\n",
                  lot.occupied(), lot.capacity(), ls.parked, ls.servedFromQueue, ls.abandoned, ls.rejected,
                  ui::money(ls.revenue).c_str(), ls.avgStayMin(), ls.avgWaitMin(), ts.crossed, ts.avgWait(),
                  ts.maxQueue, ts.preemptions);
    o << kpi << '\n' << bold << " EVENTS" << reset << '\n';
    for (const auto& line : sim_.log()) o << gray << "  " << line << reset << '\n';
    o << '\n' << cyan << " [+] faster  [-] slower  [p] pause  [a] ambulance  [r] rush hour  [q] quit" << reset
      << "   (type + Enter)\n> " << std::flush;
    return o.str();
}

void LiveView::renderLoop() {
    while (!stop_) {
        std::string f;
        bool done;
        {
            std::lock_guard<std::mutex> lock(mtx_);
            if (!paused_) sim_.advanceTo(sim_.now() + kSpeeds[speed_.load()]);
            f = frame();
            done = sim_.finished();
        }
        std::cout << "\033[H\033[2J" << f << std::flush;
        if (done) {
            std::cout << green << bold << "\n Simulation complete! Press Enter for the summary." << reset << std::flush;
            stop_ = true;
            break;
        }
        std::this_thread::sleep_for(kFrame);
    }
}

void LiveView::run() {
    std::thread worker(&LiveView::renderLoop, this);
    std::string cmd;
    while (std::getline(std::cin, cmd)) {
        if (stop_) break;
        if (cmd == "q" || cmd == "Q") { stop_ = true; break; }
        if (cmd == "+") speed_ = std::min(speed_.load() + 1, 4);
        else if (cmd == "-") speed_ = std::max(speed_.load() - 1, 0);
        else if (cmd == "p") paused_ = !paused_;
        else if (cmd == "a") { std::lock_guard<std::mutex> lock(mtx_); sim_.injectEmergency(); }
        else if (cmd == "r") { std::lock_guard<std::mutex> lock(mtx_); sim_.setRushBoost(!sim_.rushBoost()); }
    }
    stop_ = true;
    worker.join();
}

}  // namespace sp

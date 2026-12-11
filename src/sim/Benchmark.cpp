#include "sim/Benchmark.hpp"

#include <future>

namespace sp {

namespace {
SimSummary runOne(SimConfig cfg, std::string label) {
    Simulation sim(cfg);
    sim.runToEnd();
    return sim.summary(std::move(label));
}
}  // namespace

std::vector<SimSummary> compareStrategies(SimConfig base) {
    std::vector<std::future<SimSummary>> jobs;
    for (StrategyKind k : kStrategies) {
        SimConfig cfg = base;
        cfg.strategy = k;
        jobs.push_back(std::async(std::launch::async, runOne, cfg, std::string(makeStrategy(k)->name())));
    }
    std::vector<SimSummary> out;
    for (auto& j : jobs) out.push_back(j.get());
    return out;
}

std::vector<SimSummary> compareSignals(SimConfig base) {
    SimConfig fixed = base, adaptive = base;
    fixed.adaptiveSignals = false;
    adaptive.adaptiveSignals = true;
    auto a = std::async(std::launch::async, runOne, fixed, std::string("Fixed 30s cycle"));
    auto b = std::async(std::launch::async, runOne, adaptive, std::string("Adaptive"));
    return {a.get(), b.get()};
}

}  // namespace sp

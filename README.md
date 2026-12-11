<div align="center">

```
   ____                       _     ____            _    _
  / ___| _ __ ___   __ _ _ __| |_  |  _ \ __ _ _ __| | _(_)_ __   __ _
  \___ \| '_ ` _ \ / _` | '__| __| | |_) / _` | '__| |/ / | '_ \ / _` |
   ___) | | | | | | (_| | |  | |_  |  __/ (_| | |  |   <| | | | | (_| |
  |____/|_| |_| |_|\__,_|_|   \__| |_|   \__,_|_|  |_|\_\_|_| |_|\__, |
                         & Traffic Management System             |___/
```

### A real-time, event-driven simulation of a smart city block — adaptive traffic signals feeding a priority-aware, multi-level car park

![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.16%2B-064F8C?style=for-the-badge&logo=cmake&logoColor=white)
![Threads](https://img.shields.io/badge/Concurrency-std%3A%3Athread-6E40C9?style=for-the-badge)
![Dependencies](https://img.shields.io/badge/Dependencies-zero-2EA44F?style=for-the-badge)
![Tests](https://img.shields.io/badge/Tests-31%20passing-brightgreen?style=for-the-badge)
![License](https://img.shields.io/badge/License-Proprietary-red?style=for-the-badge)

**[Overview](#-overview)** · **[Features](#-features)** · **[Algorithms](#-algorithms--data-structures)** · **[Results](#-benchmark-results)** · **[Quick Start](#-quick-start)** · **[Modern C++](#-modern-c-showcase)**

</div>

---

## 🚦 Overview

Cars arrive at a 4-way junction following a **Poisson process** whose rate changes with the time of day. The signal controller decides who moves. Some cars turn into a **60-slot, 3-level car park**, where an allocation strategy picks the best slot. When the lot is full, drivers join a **priority waiting queue** — and if they wait too long, they give up and leave.

All of this runs on a **discrete-event simulation engine** and is drawn live in the terminal by a dedicated render thread, while you inject ambulances, trigger rush hour or change the speed in real time.

Everything is pure standard C++17. No external libraries, no GUI toolkit, no game engine.

> **Headline result:** with identical traffic (same random seed), the adaptive signal controller cut average junction wait from **14.1 s to 9.1 s (−35%)** and the worst-case wait from **72 s to 56 s** compared to a fixed 30-second cycle.

<br>

## ✨ Features

<table>
<tr>
<td width="50%" valign="top">

### 🅿️ Smart Parking
- 6 slot types: **Bike, Compact, Regular, Large, EV-charging, Accessible**
- 6 vehicle types with fit rules (a truck needs a Large slot, a bike can use anything small)
- **3 pluggable allocation strategies**, switchable at runtime
- **Priority waiting queue**: Emergency › Accessible › VIP › Normal, then FIFO
- Drivers **give up** after a patience timeout (reneging)
- Accessible bays reserved for accessible-permit holders only

</td>
<td width="50%" valign="top">

### 🚥 Traffic Management
- 4-approach signalised junction (N, S, E, W)
- **Adaptive green time** proportional to queue length
- **Green extension** when the cross street is empty
- 🚑 **Emergency pre-emption**: an ambulance on a red approach cuts the current green short
- Other drivers "pull over" so the ambulance leaves its lane first
- Fixed-cycle mode for A/B comparison

</td>
</tr>
<tr>
<td width="50%" valign="top">

### 💰 Dynamic Pricing
- Per-vehicle hourly tariff
- **15-minute free grace period**
- **Surge pricing** locked at entry: ×1.25 at 75% occupancy, ×1.5 at 90%
- EV charging surcharge
- Concessions: Accessible 50%, VIP 20%, emergency vehicles free
- Daily fee cap

</td>
<td width="50%" valign="top">

### 📊 Simulation & Analytics
- **Live dashboard** with colour-coded lot map, junction view and event feed
- Keyboard control while running: speed, pause, ambulance, rush hour
- **Parallel A/B benchmarks** (`std::async`) for strategies and signals
- Fully **deterministic** — same seed, same result
- Reports + CSV export of every ticket
- Operator console with a controllable clock for manual testing

</td>
</tr>
</table>

<br>

## 🖥️ The Live Dashboard

A real frame captured from the running program (colours removed):

```text
 SMART CITY PARKING & TRAFFIC  Day 1 08:00:00  speed 120x
 progress ##############################  strategy: Best-Fit  demand: 13 cars/min

 PARKING LOT   (letter = free slot type, coloured = occupied vehicle)
  L0  c  c  e  e  c  c  c  c  s  s  c  c  s  s  T  T  m  m  m  m   ########## 100%
  L1  c  c  e [E] c  c  c  c  s  e  c  c  s  +  T  T  m  m [B][B]  #########.  85%
  L2 [A][A][E] e  c  c [C] c  s  c [R][R] c [R] c  s [B][B][B][B]  #####.....  45%
  Slots: A=Accessible E=EV C=Compact R=Regular L=Large B=Bike | Vehicles: c=car m=bike s=SUV e=EV T=truck +=ambulance

 TRAFFIC JUNCTION  phase: N-S YELLOW (3s)  mode: ADAPTIVE
                 North (Y)  0
  West (R)  0
                    [ + ]  -> car park gate
  East (R)  0
                 South (Y)  0

 Occupancy  46/60   Parked 94   Served-from-queue 15   Gave-up 0   Turned-away 0
 Revenue Tk 710.00    Avg stay  16.0 min  Avg queue wait  1.5 min
 Junction: crossed 513   avg wait   8.0s  max queue 5    ambulance pre-emptions 7

 EVENTS
  07:56  IN   DM-THA-76-2696 -> L1-L16 (waited 2m 15s)
  07:57  OUT  DM-KHA-62-6700 from L1-C05  Tk 40
  07:59  IN   DM-THA-84-8334 -> L1-R13

 [+] faster  [-] slower  [p] pause  [a] ambulance  [r] rush hour  [q] quit
```

Notice how **Best-Fit filled level 0 first** (nearest to the gate) and kept the Large slots for trucks (`T`) and the ambulance (`+`).

<br>

## 🏗️ Architecture

```mermaid
flowchart LR
    subgraph ENGINE["⏱️ Discrete-Event Engine"]
        EQ[("Event min-heap<br/>priority_queue&lt;Event&gt;")]
        GEN["Poisson arrival<br/>generator"]
    end

    subgraph CITY["🏙️ City Model"]
        J["TrafficIntersection<br/>adaptive + pre-emption"]
        L["ParkingLot<br/>slot index + waiting queue"]
        S{{"AllocationStrategy<br/>BestFit · Nearest · Balanced"}}
        P["PricingEngine"]
    end

    subgraph VIEW["🖥️ Presentation"]
        LV["LiveView<br/>render thread"]
        OC["OperatorConsole<br/>menus"]
        BM["Benchmark<br/>std::async"]
    end

    GEN -->|TrafficArrival| EQ
    EQ -->|"arrival"| J
    J -->|"crossed & turning in"| L
    L --> S
    L --> P
    L -->|"schedule ParkingDeparture"| EQ
    LV -. "mutex" .-> ENGINE
    OC --> L
    BM --> ENGINE
```

### One simulated second

```mermaid
sequenceDiagram
    participant E as Event queue
    participant J as Junction
    participant L as ParkingLot
    loop every simulated second
        E->>E: pop all events with time ≤ now
        Note over E: TrafficArrival → enqueue car on N/S/E/W<br/>ParkingDeparture → free slot, bill, serve queue
        E->>J: step(now)
        J->>J: pre-empt for ambulance? phase change? release cars
        J->>L: cars that turn into the car park
        alt free fitting slot
            L->>E: schedule departure (exponential stay)
        else lot full
            L->>L: push into priority waiting queue
        end
        L->>L: every 30 s purge drivers who gave up
    end
```

<br>

## 🧮 Algorithms & Data Structures

| Problem | Solution | Complexity |
|---|---|---|
| Find the nearest free slot of a type | `std::map<SlotType, std::set<pair<distance, id>>>` — `begin()` is always the closest | **O(log n)** park / free |
| Who gets the next freed slot | `std::priority_queue` with a custom comparator (priority, then arrival, then sequence number) | **O(log q)** push / pop |
| A waiting truck must not block a waiting bike | Pop in priority order, set aside vehicles that don't fit, push them back | no head-of-line blocking |
| Ordering future events | Min-heap of `Event` keyed by `(time, seq)`; `seq` makes ties deterministic | **O(log e)** |
| Realistic arrivals | Exponential inter-arrival times (Poisson process), rate depends on hour of day | — |
| Realistic stays | Exponentially distributed parking duration | — |
| Unbalanced traffic | `std::discrete_distribution` (N 35%, S 30%, E 20%, W 15%) | — |
| Signal timing | `green = clamp(minGreen + perCar × axisQueue, minGreen, maxGreen)` | O(1) per tick |

### Allocation strategies (Strategy pattern)

| Strategy | Rule | Best for |
|---|---|---|
| **Best-Fit** | Smallest slot type that fits, nearest first | Keeping big bays free for big vehicles |
| **Nearest** | Closest slot of *any* fitting type | Shortest walk for each driver |
| **Level-Balanced** | Least-occupied level first, then best fit | Spreading ramp traffic and wear |

<br>

## 📈 Benchmark Results

Both benchmarks are built into the app (menu options 13 and 14). Each runs its variants **in parallel threads with the same seed**, so every variant sees exactly the same cars at exactly the same moments. Numbers below: seed 42, 07:00–10:00 (covers morning rush).

### Fixed vs adaptive signals

| Metric | Fixed 30 s cycle | Adaptive | Change |
|---|---:|---:|---:|
| Average junction wait | 14.1 s | **9.1 s** | **−35.3%** |
| Maximum junction wait | 72 s | **56 s** | −22% |
| Longest queue | 10 cars | **8 cars** | −20% |
| Drivers who gave up at the car park | 53 | **39** | −26% |
| Turned away (car-park queue full) | **22** | 56 | +155% |
| Parking revenue | Tk 6,757.50 | **Tk 7,321.50** | +8.3% |

> Not everything improves: adaptive signals deliver cars to the car-park gate faster, so during rush hour its waiting queue fills up sooner and more cars are turned away. Fixing the junction moves the bottleneck to the car park, which is a real effect traffic engineers see too.

### Allocation strategies

| Metric | Best-Fit | Nearest | Level-Balanced |
|---|---:|---:|---:|
| Average walk from gate | **104.5 m** | 112.4 m | 113.0 m |
| Average queue wait | 7.0 min | **6.6 min** | 7.6 min |
| Average occupancy | 80.0% | 80.6% | **80.9%** |
| Revenue | Tk 7,321.50 | **Tk 7,901.25** | Tk 7,470.75 |

> Counter-intuitive finding: **Nearest did not give the shortest average walk**. A likely reason: by grabbing nearby Large and Regular bays for small cars, it pushes later SUVs and trucks to upper levels. Best-Fit, which saves big bays for big vehicles, ended up with the lowest average distance overall.

<br>

## 🚀 Quick Start

**Requirements:** a C++17 compiler — GCC 9+, Clang 10+ or MSVC 2019+. Nothing else.

```bash
git clone https://github.com/mr-imran-haq/smart-parking.git
cd smart-parking
```

| Platform | Build & run |
|---|---|
| 🐧 Linux / 🍎 macOS | `make run` &nbsp;·&nbsp; or &nbsp;`./build.sh` |
| 🪟 Windows (MinGW / MSYS2) | Double-click `build.bat` |
| 🔧 CMake (any OS, incl. Visual Studio) | `cmake -B build && cmake --build build --config Release` |
| 🧪 Unit tests | `make test` &nbsp;·&nbsp; or &nbsp;`ctest --test-dir build` |

### Try this in 60 seconds

1. Choose **12 — LIVE real-time city simulation**, press Enter for all defaults, pick *Best-Fit* and *Adaptive*.
2. Type `+` and Enter a few times to speed up.
3. Type `a` and Enter to send an ambulance, and watch the signal switch and the ambulance jump the parking queue.
4. Type `r` and Enter for rush hour, and watch the queue build and drivers give up.
5. Back in the menu, run **14 — fixed vs adaptive signals** to see the numbers side by side.

<br>

## 🧪 Testing

A dependency-free test suite (`tests/tests.cpp`, **31 checks**) covers the behaviour that matters most:

- Best-fit picks the smallest fitting slot type, and nearest first within that type
- Duplicate plates are rejected
- Waiting-queue order: Emergency › VIP › Normal
- **No head-of-line blocking**: a freed bike bay goes to a waiting bike even when a truck is ahead in the queue
- Drivers give up exactly at their patience deadline
- Pricing: grace period, surge, VIP discount, daily cap, free emergency vehicles
- Ambulance pre-emption flips the signal and the ambulance crosses
- **Determinism**: two simulations with the same seed produce identical results

<br>

## ⚙️ Modern C++ Showcase

| Feature | Where | Purpose |
|---|---|---|
| `std::variant` + `std::visit` + overloaded lambdas | `Simulation::advanceTo` | Type-safe event payloads without inheritance |
| `std::priority_queue` with custom comparators | `ParkingLot`, `Simulation` | Waiting queue and event queue |
| Ordered `std::set` of pairs | slot index | O(log n) nearest-free-slot lookup |
| `std::thread`, `std::mutex`, `std::atomic` | `LiveView` | Render thread + responsive keyboard thread |
| `std::async` / `std::future` | `Benchmark` | Run A/B simulations in parallel |
| `<random>`: `mt19937`, exponential, Bernoulli, discrete | `Simulation` | Statistically realistic traffic |
| `std::optional` | allocation, lookups | Explicit "no slot / not found" |
| `std::unique_ptr` + virtual interface | `AllocationStrategy` | Strategy pattern, swappable at runtime |
| `constexpr` functions & `std::string_view` | `Types.hpp` | Zero-cost enum names and symbols |
| `enum class` | everywhere | Strongly typed domain |
| Structured bindings | iteration over maps/sets | Readable loops |
| Class template argument deduction | `Overloaded{...}` | Visitor helper |
| `[[nodiscard]]` | queries | Ignored results become compiler warnings |
| `std::filesystem` | report export | Portable file handling |
| RAII, rule-of-zero, deleted copy | `Simulation`, locks | Safe resource handling |

<br>

## 📁 Project Structure

```
smart-parking/
├── include/
│   ├── core/       Types.hpp (enums, fit rules, time formatting) · Vehicle.hpp (Vehicle, Ticket)
│   ├── parking/    ParkingSlot · ParkingLot · AllocationStrategy · Pricing
│   ├── traffic/    TrafficIntersection
│   ├── sim/        Simulation · Benchmark · LiveView
│   └── ui/         Console · OperatorConsole
├── src/            implementations, mirroring include/
├── tests/          tests.cpp — dependency-free unit tests
├── CMakeLists.txt  library + app + tests (CTest)
├── Makefile        make / make run / make test
├── build.sh        Linux / macOS one-shot build
└── build.bat       Windows one-shot build
```

The simulation core is compiled as a **static library** (`smartparking_core`), so the console app, the tests, and any future GUI or REST front end all link against the same engine.

<br>

## 🧩 Engineering Decisions

<details>
<summary><b>Why a discrete-event engine instead of a simple loop with sleeps?</b></summary>
<br>
Simulated time is decoupled from wall-clock time. The same engine can run three hours of traffic in a fraction of a second for benchmarks, or slowly for the live view, and it gives identical results either way. That is what makes fair A/B comparisons possible.
</details>

<details>
<summary><b>Why lock the surge price at entry?</b></summary>
<br>
A driver should know the price when they enter, not be surprised because the lot got busy while they were shopping. The multiplier is stored on the ticket and used at exit.
</details>

<details>
<summary><b>How is the live view thread-safe?</b></summary>
<br>
The render thread advances and draws the simulation inside a <code>std::mutex</code>. The main thread blocks on keyboard input, and only takes the same lock for commands that change simulation state (ambulance, rush hour). Speed and pause are <code>std::atomic</code>, so they need no lock. Blocking <code>std::getline</code> keeps input handling portable without any OS-specific raw-keyboard code.
</details>

<details>
<summary><b>Why can't emergency vehicles be turned away or give up?</b></summary>
<br>
When the queue is full, normal vehicles are rejected, but an ambulance is always admitted to the queue, always goes to the front, and is never purged for impatience. Safety-critical traffic should never be dropped by a capacity limit.
</details>

<br>

## 🗺️ Roadmap

- [ ] Multiple junctions forming a road grid (green-wave coordination)
- [ ] Reservation / pre-booking with time windows
- [ ] Licence-plate recognition stub feeding the gate
- [ ] Save and restore lot state (JSON)
- [ ] Reinforcement-learning signal controller to compare against the adaptive rule
- [ ] Web dashboard via a small REST layer over the same core library

<br>

## 📄 License & Copyright

This project is proprietary software. All rights are reserved by **Md. Imranul Haque**.
Viewing this public repository does not grant permission to copy, modify,
redistribute, or commercially use the original project materials.

See [`LICENSE`](LICENSE) for the full terms. Third-party materials remain
subject to their respective owners' licenses and terms.

<div align="center">
<br>

**Built with C++ by [Md. Imranul Haque](https://github.com/mr-imran-haq)**

If you found this interesting, a ⭐ would be appreciated!

</div>

---

## 👤 Author

**Md. Imranul Haque**  
GitHub: [@mr-imran-haq](https://github.com/mr-imran-haq)  
Repository: [github.com/mr-imran-haq/smart-parking-](https://github.com/mr-imran-haq/smart-parking-)

## 📌 Project Information

A C++17 event-driven simulation of a smart-city traffic intersection connected to a multi-level parking facility, featuring adaptive traffic signals, priority-aware allocation, dynamic pricing, live simulation, and benchmarks.

**Technology:** C++17 · CMake 3.16+ · Standard Library · Threads

The project is designed as a standalone C++ application and uses the C++ standard library and threading facilities.

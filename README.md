# Electric Bus Vehicle and Crew Scheduling

English | [中文](README_zh.md)

1. [The problem](#the-problem)
2. [Qingdao dataset](#qingdao-dataset)
3. [Algorithms and changes](#algorithms-and-changes)
4. [Setting up the environment](#setting-up-the-environment)
5. [Running the schedulers](#running-the-schedulers)
6. [Results web page](#results-web-page)
7. [Project structure](#project-structure)
8. [Licenses](#licenses)

## The problem

Bus planning usually has five steps. This project does the last two (Ceder & Wilson, 1986):

| Step | What it decides | Done here |
|---|---|---|
| 1. Network design | Which routes exist and where they stop | No, routes come from the data |
| 2. Frequency setting | How often each route runs | No |
| 3. Timetabling | When each trip leaves and arrives | No, the data gives the trips |
| 4. Vehicle scheduling | Which trips each bus runs, in order, and when it charges | Yes |
| 5. Driver scheduling | Which pieces of work each driver takes | Yes |

Given one day of bus trips, schedule the buses, then the drivers.

- Buses: one bus per trip, battery never below its minimum. Fewest buses first, then fewest empty kilometres.
- Drivers: each bus's day is cut into pieces, one driver per piece, following working-hour and break rules, at the lowest cost.

Buses and drivers can either work across routes or stay on one route.

## Qingdao dataset

The dataset comes from [GitHub](https://github.com/Andygqun/A-genetic-algorithm-with-trip-adjustment-strategy-for-multi-depot-electric-bus-vehicle-scheduling-pr). It holds one day of real timetables for 5 bus routes in Qingdao (4, 59, 60, 803, k1). The original files are in `data/qingdao/extracted/`, unchanged:

- `Timetables of the 7 problem instances.xlsx`: timetables of the 7 problems.
- `Parameters of the 7 problem instances.docx`: route and depot information, and empty-driving distances between terminals and from depots to terminals.

Split into four levels. The number is roughly the trips per day:

| Level | Trips | Routes |
|---|---|---|
| 100 | 106 | 59 |
| 200 | 224 | 4 |
| 400 | 452 | 4, 59, 60 |
| 800 | 782 | 4, 59, 60, 803, k1 |

## Algorithms and changes

- **Vehicle scheduling**: [ElectricalVSP-ColumnGeneration](https://github.com/axelparmentier/ElectricalVSP-ColumnGeneration), column generation with diving.
  - It needed the commercial solver CPLEX, now replaced by the free HiGHS. The original code is unchanged: `parmentier_highs/highs_shim/ilcplex/ilocplex.h` has the same name as the CPLEX header and provides the CPLEX classes the code uses (`IloModel`, `IloCplex` and so on), but solves with HiGHS. The original code includes this file when built, so CPLEX is not needed.
  - With one route per bus, each route is scheduled separately in parallel and then merged ([pipeline/vehicle.py](pipeline/vehicle.py#L74-L85)).
- **Driver scheduling**: [BDSP](https://github.com/NGSSistemas/BDSP), construction plus tabu search.
  - Rewritten from Python to C++ (`ngs_cpp/`). Same results, hundreds of times faster on one core. After building, compare the two with the command below. It prints `ALL SAME` if they match:

    ```bash
    environment/venv/bin/python ngs_cpp/test/compare.py
    ```

  - With one route per driver, each route is scheduled separately in parallel and then merged ([pipeline/driver.py](pipeline/driver.py#L47-L54)).

## Setting up the environment

```bash
environment/setup.sh          # Python environment and HiGHS
parmentier_highs/build.sh     # bus scheduler
ngs_cpp/build.sh              # driver scheduler
```

## Running the schedulers

Give the levels, or none for all four:

```bash
environment/venv/bin/python run.py 400 800                        # free routes
environment/venv/bin/python run.py 400 800 --fixed-vehicle-route  # one route per bus
environment/venv/bin/python run.py 400 800 --fixed-driver-route   # one route per driver
environment/venv/bin/python run.py --all-combinations             # all levels and combinations
```

Results go to `data/results/`.

## Results web page

Online: [English](https://rayliangg.github.io/electric-bus-vehicle-and-crew-scheduling/demo/index_en.html), [中文](https://rayliangg.github.io/electric-bus-vehicle-and-crew-scheduling/demo/index.html).

Or open [demo/index.html](demo/index.html) (Chinese) or [demo/index_en.html](demo/index_en.html) (English) from the repo in a browser.

- Pick a level, then click one of the four route rules to choose whether buses and drivers stay on one route. Each shows its buses, drivers and km. Levels 100 and 200 have a single route, so there is nothing to choose.
- See which trips each bus runs and which pieces each driver takes.
- Point at a bar to mark that bus or driver in both charts. Click to keep it marked and list its trips or pieces of work, press Esc to clear. The arrow keys and Enter work too.
- Click the number for "over 9 h" (from leaving the depot to returning) or "over 4 h straight" (no gap of 30 min or more) to mark the drivers it counts.

After running `run.py` again, update the pages with:

```bash
environment/venv/bin/python demo/build.py
```

## Project structure

```
├── run.py              main program
├── pipeline/           vehicle and driver scheduling steps
├── common/             data loading, cutting pieces of work
├── environment/        environment setup
├── data/               input data and results
├── demo/               results pages (index.html Chinese, index_en.html English)
├── parmentier_highs/   vehicle scheduler
└── ngs_cpp/            driver scheduler
```

## Licenses

[ElectricalVSP-ColumnGeneration](parmentier_highs/LICENSE) (MIT), [HiGHS](https://highs.dev) (MIT), [BDSP](https://github.com/NGSSistemas/BDSP) by NGS Sistemas, and [Qingdao bus data](https://github.com/Andygqun/A-genetic-algorithm-with-trip-adjustment-strategy-for-multi-depot-electric-bus-vehicle-scheduling-pr).
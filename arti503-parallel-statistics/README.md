# Sequential and Parallel Computation of Descriptive Statistics on Large Numerical Datasets

ARTI 503 – Parallel Computer Architecture and Programming · Group 1
College of Computer Science and Information Technology, Imam Abdulrahman Bin Faisal University
Instructor: Dr. Rabab Alkhalifa

**Team:** Shahd Algharyafe (Leader) · Dima Alabido · Amjad Alobaid · Leena Alibrahim · Reem AlTheeb · Fatima Almustafa · Sarah Alsubaie · Rawan Alqattan

---

## Overview

The programs compute the **mean, standard deviation, minimum, maximum and median** of
100 million random numbers, first sequentially and then in parallel with **OpenMP** (C++17).
The experiments show:

1. what goes wrong when threads update shared variables without protection (race conditions),
2. how lock, critical, atomic and reduction fix it, and how much each one costs,
3. how the speed-up and efficiency change with 1, 2, 4 and 8 threads.

**Dataset (same on every machine):** `std::mt19937_64`, seed 42, uniform values in [0, 1000), N = 100,000,000.

**Design choices**

- Standard deviation uses the **two-pass** method (population std). Welford's single-pass method
  depends on the previous iteration, so it cannot be split across threads.
- The **median** stays sequential (`std::nth_element`) in every version.
- Each experiment is repeated 5 times (race: 3 times) and the average time is reported.
  Data generation is not timed.

## Repository structure

```
arti503-parallel-statistics/
├── README.md
├── src/
│   ├── sequential/
│   │   ├── stats_seq.cpp                  # baseline (two-pass std)
│   │   └── stats_seq_stage1_welford.cpp   # Stage 1 version (Welford), kept for reference
│   └── parallel/
│       ├── stats_race.cpp                 # no synchronisation (race conditions)
│       ├── stats_lock.cpp                 # omp_lock_t and #pragma omp critical
│       ├── stats_reduction_atomic.cpp     # #pragma omp atomic and reduction(+/min/max)
│       └── stats_speedup.cpp              # all versions, 1/2/4/8 threads, speed-up & efficiency
├── scripts/
│   ├── run_all.sh                         # build + run everything (Linux / macOS / MSYS2)
│   ├── run_all.bat                        # build + run everything (Windows cmd)
│   └── plot_results.py                    # speed-up and efficiency charts
├── results/
│   ├── assignment2/                       # CSV results reported in Assignment 2
│   ├── raw/                               # new runs from run_all are written here
│   └── figures/                           # charts from plot_results.py
└── docs/
    └── hardware.md                        # machines used for each experiment
```

## Programs

| File | Experiment | Output |
|---|---|---|
| `src/sequential/stats_seq.cpp` | Sequential baseline: reference values and time of each operation | console (+ `CSV,` line) |
| `src/parallel/stats_race.cpp` | Task 2 – parallel version with **no** synchronisation | console (`CSV,` lines) |
| `src/parallel/stats_lock.cpp` | Task 3 – lock and critical, per iteration vs per thread | `lock_results.csv` |
| `src/parallel/stats_reduction_atomic.cpp` | Task 3 – atomic (per iteration / per thread) and reduction | `atomic_reduction_results.csv` |
| `src/parallel/stats_speedup.cpp` | Task 4 – scalability of all versions with 1, 2, 4, 8 threads | `speedup_results.csv` |

All programs take the same arguments: `[N] [reps] [seed]`. The lock, atomic/reduction and
speed-up programs take a fourth one, `[N_per_iteration]` (default 10,000,000): the size used
for the per-iteration versions, which are very slow at 100 million values.

## Build and run

**Windows (MSYS2 / MinGW g++)**

```bat
g++ -O2 -std=c++17 -fopenmp src\sequential\stats_seq.cpp -o stats_seq.exe
stats_seq.exe 100000000 5 42
```

or everything at once:

```bat
scripts\run_all.bat
```

**Linux**

```bash
bash scripts/run_all.sh              # N = 100000000, reps = 5
bash scripts/run_all.sh 10000000 3   # smaller and faster test
```

**macOS (Apple clang + Homebrew libomp)**

```bash
brew install libomp
CXX=clang++ OMPFLAGS="-Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include -L$(brew --prefix libomp)/lib -lomp" bash scripts/run_all.sh
```

**Charts**

```bash
pip install matplotlib
python scripts/plot_results.py
```

## Results (Assignment 2)

Reference values (N = 100,000,000, seed 42):
mean 500.032985 · std 288.671886 · min 0.000013 · max 999.999991 · median 500.028947

**Race condition** (`stats_race.cpp`, Intel Core i7-8565U): without synchronisation the mean is wrong.

| Threads | 1 | 2 | 4 | 8 |
|---|---|---|---|---|
| Computed mean | 500.03 ✔ | 250.01 ✘ | 125.02 ✘ | 62.50 ✘ |

**Speed-up** (`stats_speedup.cpp`, Apple M1, 8 cores; mean + std + min + max, sequential time 0.564 s)

| Version | 2 threads | 4 threads | 8 threads | Efficiency at 8 |
|---|---|---|---|---|
| Lock – per thread | 1.94× | 3.73× | 5.85× | 73.2 % |
| Critical – per thread | 1.94× | 3.73× | 5.78× | 72.2 % |
| Atomic – per thread | 1.94× | 3.73× | 5.87× | 73.4 % |
| Reduction | 1.94× | 3.73× | 5.58× | 69.8 % |

When the lock or critical section protects **every** addition (per iteration), the program becomes
much slower than the sequential one (on the Apple M4, lock with 8 threads: 17.9 s vs 0.025 s for
10 million values).

**Main finding:** where you synchronise matters more than how. Each thread should work on its own
partial result and combine it once. The median stays sequential, so by Amdahl's law it limits the
speed-up of the whole program.

Machines used: see [`docs/hardware.md`](docs/hardware.md). Because the experiments ran on different
laptops, each speed-up is calculated against the sequential time of the same laptop.

## Links

- Video: [YouTube link]
- Poster: [add `docs/poster.pdf`]
- Report: [add link or PDF]

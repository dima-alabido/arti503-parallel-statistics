# Sequential and Parallel Computation of Descriptive Statistics on Large Numerical Datasets: A Performance Comparison

ARTI 503 – Parallel Computer Architecture and Programming · Group 1
College of Computer Science and Information Technology, Imam Abdulrahman Bin Faisal University
Instructor: Dr. Rabab Alkhalifa

**Team:** Shahd Algharyafe (Leader) · Dima Alabido · Amjad Alobaid · Leena Alibrahim · Reem AlTheeb · Fatima Almustafa · Sarah Alsubaie · Rawan Alqattan

**Final paper:** [docs/ARTI503_Stage3_Paper.pdf](docs/ARTI503_Stage3_Paper.pdf) · **Project video:** https://youtu.be/Wl5Fiuj_Ea4 · **Poster:** [docs/poster.pdf](docs/poster.pdf)

---

## Overview

The programs compute five descriptive statistics – **mean, standard deviation, minimum, maximum and
median** – of large arrays of random numbers, first sequentially and then in parallel with
**OpenMP** (C++17). The project was carried out in three stages:

1. **Stage 1 – sequential baseline:** the five statistics and the time of each one on the members' laptops.
2. **Assignment 2 – synchronisation:** an unsynchronised version (race conditions) and four ways of
   protecting the shared variables – lock, critical, atomic and the reduction clause – placed either
   on every iteration or once per thread.
3. **Stage 3 – scalability:** speed-up, efficiency and scalability with 1, 2, 4 and 8 threads on
   1, 10 and 100 million values, on two CPU architectures (Apple ARM64 and Intel x86-64), and a
   parallel version of the median.

## Dataset and design choices

- **Dataset:** 64-bit doubles drawn uniformly from [0, 1000) with `std::mt19937_64` and seed 42, so
  every program and machine processes the same values. Input sizes: 1,000,000, 10,000,000 and
  100,000,000. Data generation is not timed.
- **Standard deviation:** two-pass method (population standard deviation). Welford's single-pass
  method, used in Stage 1, depends on the previous iteration and cannot be split between threads.
- **Median:** it cannot be built from per-thread partial results, so it is not part of the
  synchronisation comparison. The sequential median (`std::nth_element`) is the baseline. Stage 3
  adds an exact **parallel median** based on histogram selection: private per-thread histograms of
  65,536 buckets, then `std::nth_element` on the single bucket that holds the middle value.
- **Timing:** `omp_get_wtime()`; one warm-up run, then the average of 5 runs (race version: 3 runs).
- **Correctness:** every parallel result is compared with the sequential reference. The minimum,
  maximum and median must be identical; the mean and standard deviation may differ by a relative
  10⁻⁹, because a parallel sum adds the values in a different order.

## Repository structure

```
arti503-parallel-statistics/
├── README.md
├── src/
│   ├── sequential/
│   │   ├── stats_seq.cpp                  # sequential baseline (two-pass standard deviation)
│   │   └── stats_seq_stage1_welford.cpp   # Stage 1 version (Welford), kept for reference
│   └── parallel/
│       ├── stats_race.cpp                 # no synchronisation (race conditions)
│       ├── stats_lock.cpp                 # omp_lock_t and #pragma omp critical
│       ├── stats_reduction_atomic.cpp     # #pragma omp atomic and reduction(+/min/max)
│       └── stats_speedup.cpp              # all versions and the parallel median, 1/2/4/8 threads, 3 input sizes
├── scripts/
│   ├── run_all.sh                         # build and run every experiment (Linux / macOS / MSYS2)
│   ├── run_all.bat                        # build and run every experiment (Windows)
│   └── plot_results.py                    # speed-up, efficiency, scalability and machine charts
├── results/
│   ├── assignment2/                       # results reported in Assignment 2
│   ├── raw/                               # Stage 3 results (one file per machine)
│   └── figures/                           # charts made by plot_results.py
└── docs/
    ├── final_report.pdf                   # Stage 3 final paper
    ├── hardware.md                        # machines used in each stage
    └── poster.pdf                         # project poster
```

## Programs

| File | Experiment | Output |
|---|---|---|
| `src/sequential/stats_seq.cpp` | Sequential baseline: reference values and time of each statistic | console |
| `src/parallel/stats_race.cpp` | Parallel version with no synchronisation | console |
| `src/parallel/stats_lock.cpp` | Lock and critical, per iteration and per thread | `lock_results.csv` |
| `src/parallel/stats_reduction_atomic.cpp` | Atomic (per iteration and per thread) and reduction | `atomic_reduction_results.csv` |
| `src/parallel/stats_speedup.cpp` | All versions and the parallel median with 1, 2, 4 and 8 threads on 1, 10 and 100 million values | `speedup_results_<machine>.csv` |

The first four programs take `[N] [reps] [seed]`; the lock and atomic/reduction programs also take
`[N_per_iteration]` (default 10,000,000), the size used for the very slow per-iteration versions.
`stats_speedup` takes `[sizes] [reps] [seed] [N_per_iteration] [--name=machine]`; with no arguments it
runs all three input sizes and saves `speedup_results.csv`.

## Building and running

A C++17 compiler with OpenMP is needed: `g++` on Linux and Windows (MSYS2 MinGW-w64), or Apple clang
with Homebrew `libomp` on macOS.

```bash
# Linux / Windows (MSYS2 g++)
mkdir -p bin
g++ -O2 -std=c++17 -fopenmp src/parallel/stats_speedup.cpp -o bin/stats_speedup
./bin/stats_speedup --name=my_machine

# macOS (Apple clang + libomp)
clang++ -O2 -std=c++17 -Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include \
        -L$(brew --prefix libomp)/lib -lomp src/parallel/stats_speedup.cpp -o bin/stats_speedup
```

The other programs are built the same way. `scripts/run_all.sh` (or `run_all.bat`) builds and runs
every experiment and writes the results to `results/raw/`. The charts are made with
`python scripts/plot_results.py` (needs `matplotlib`), which reads every
`results/raw/speedup_results*.csv` file and saves the charts in `results/figures/`.

## Results

Reference values (N = 100,000,000, seed 42):
mean 500.032985 · std 288.671886 · min 0.000013 · max 999.999991 · median 500.028947

### Assignment 2

**Race condition** (`stats_race.cpp`, Intel Core i7-8565U): without synchronisation the mean is wrong.

| Threads | 1 | 2 | 4 | 8 |
|---|---|---|---|---|
| Computed mean (first run) | 500.03 ✔ | 250.01 ✘ | 125.02 ✘ | 62.49 ✘ |

**Speed-up** (`stats_speedup.cpp`, Apple M1, N = 100,000,000; mean + std + min + max, sequential time 0.564 s)

| Version | 2 threads | 4 threads | 8 threads | Efficiency at 8 |
|---|---|---|---|---|
| Lock – per thread | 1.94× | 3.73× | 5.85× | 73.2 % |
| Critical – per thread | 1.94× | 3.73× | 5.78× | 72.2 % |
| Atomic – per thread | 1.94× | 3.73× | 5.87× | 73.4 % |
| Reduction | 1.94× | 3.73× | 5.58× | 69.8 % |

When the lock or critical section protects every addition (per iteration), the program becomes much
slower than the sequential one (Apple M4, lock with 8 threads: 17.9 s vs 0.025 s for 10 million values).

### Stage 3

`stats_speedup.cpp` was run on one machine of each architecture
(`results/raw/speedup_results_Sarah_appleM1.csv` and `results/raw/speedup_results_reem_windows11.csv`).
Every parallel result, including the parallel median, matched the sequential reference.

**Reduction version, N = 100,000,000**

| Machine | Architecture | Sequential time (mean + std + min + max) | 2 threads | 4 threads | 8 threads | Efficiency at 8 |
|---|---|---|---|---|---|---|
| Apple M1 | ARM64 | 0.564 s | 1.94× | 3.73× | 5.72× | 71.5 % |
| Intel Core 7 150U | x86-64 | 0.408 s | 1.71× | 2.70× | 4.04× | 50.5 % |

![Speed-up of the reduction version on each machine](results/figures/speedup_machines.png)

**Parallel median, N = 100,000,000**

| Machine | Sequential median | Parallel median, 8 threads | Against `std::nth_element` | Relative (1 → 8 threads) |
|---|---|---|---|---|
| Apple M1 | 0.690 s | 0.060 s | 11.50× | 5.11× |
| Intel Core 7 150U | 0.607 s | 0.174 s | 3.49× | 4.40× |

On the Apple M1 the histogram method was already 2.25× faster than `std::nth_element` with one
thread, so the relative speed-up (one thread to eight) is the measure of the parallel gain.

Charts for each machine (speed-up, efficiency and scalability across input sizes) are in
[`results/figures/`](results/figures/).

### Main findings

- Without synchronisation the results are wrong: with p threads the mean was about 1/p of the correct value.
- Where synchronisation is placed matters more than which construct is used: protecting every update
  is far slower than the sequential code, while a private result per thread combined once makes lock,
  critical, atomic and reduction perform almost the same.
- The speed-up stays below the number of threads because the loops are limited by memory bandwidth
  and both laptops mix performance and efficiency cores.
- In Assignment 2 the sequential median limited the whole program by Amdahl's law; the parallel
  median in Stage 3 removes most of this limit.

Machines used in each stage: see [`docs/hardware.md`](docs/hardware.md). Because the experiments ran
on different laptops, each speed-up is calculated against the sequential time of the same laptop.

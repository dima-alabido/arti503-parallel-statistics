# Sequential and Parallel Computation of Descriptive Statistics on Large Numerical Datasets

ARTI 503 – Parallel Computer Architecture and Programming · Group 1
College of Computer Science and Information Technology, Imam Abdulrahman Bin Faisal University
Instructor: Dr. Rabab Alkhalifa

**Team:** Shahd Algharyafe (Leader) · Dima Alabido · Amjad Alobaid · Leena Alibrahim · Reem AlTheeb · Fatima Almustafa · Sarah Alsubaie · Rawan Alqattan

---

## Quick start for Stage 3 – every member does only this

You only need to run **one program** on your laptop and upload **one file**. The rest of this README is
reference material.

**Before you start (once):**
- Ask the repository owner to add you as a collaborator on GitHub, and accept the invitation e-mail.
- Install **Git** (git-scm.com) and make sure your compiler works:
  - Windows: the MSYS2 `g++` from Assignment 2 (`g++ --version` should print a version).
  - macOS: run `xcode-select --install` and `brew install libomp` in Terminal.
- Plug your laptop in, set it to performance mode, and close other programs.

Choose a short name for your machine, with no spaces, for example `dima_ultra7`, `sarah_m1` or `leena_m4`,
and use it instead of `NAME` below.

**Windows** (VS Code terminal or PowerShell):

```bat
git clone https://github.com/dima-alabido/arti503-parallel-statistics.git
cd arti503-parallel-statistics
mkdir bin
g++ -O2 -std=c++17 -fopenmp src\parallel\stats_speedup.cpp -o bin\stats_speedup.exe
.\bin\stats_speedup.exe --name=NAME
move speedup_results_NAME.csv results\raw\
git add results/raw
git commit -m "Stage 3 results: NAME"
git push
```

**macOS** (Terminal):

```bash
git clone https://github.com/dima-alabido/arti503-parallel-statistics.git
cd arti503-parallel-statistics
mkdir bin
clang++ -O2 -std=c++17 -Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include \
        -L$(brew --prefix libomp)/lib -lomp src/parallel/stats_speedup.cpp -o bin/stats_speedup
./bin/stats_speedup --name=NAME
mv speedup_results_NAME.csv results/raw/
git add results/raw
git commit -m "Stage 3 results: NAME"
git push
```

The program runs for several minutes and prints tables while it works; wait until it prints
`Saved: speedup_results_NAME.csv`.

**If something goes wrong:**
- *"Please tell me who you are"* when you commit: run these two lines once (use the e-mail of your
  GitHub account), then commit again:
  `git config --global user.name "Your Name"` and `git config --global user.email "you@example.com"`
- *A sign-in window opens* when you push: sign in with your GitHub account.
- *`git push` is rejected*: run `git pull`, then `git push` again.
- *`g++` or `clang++` is not found*: the compiler is not installed or not in PATH (see "Before you start").

**Finally:** add a row for your laptop (CPU model, number of cores and RAM) to `docs/hardware.md` and push it, or send these details to the repository owner.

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
- The **median** cannot be built from per-thread partial results, so it is not part of the
  synchronisation comparison. The sequential median (`std::nth_element`) is the baseline, and
  `stats_speedup.cpp` also runs a **parallel median** (histogram-based selection: private
  per-thread histograms, then `nth_element` on the one bucket that holds the middle value).
  It must return exactly the same value as the sequential median.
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
│       └── stats_speedup.cpp              # all versions, 1/2/4/8 threads, 3 input sizes: speed-up & efficiency
├── scripts/
│   ├── run_all.sh                         # build + run everything (Linux / macOS / MSYS2)
│   ├── run_all.bat                        # build + run everything (Windows cmd)
│   └── plot_results.py                    # speed-up, efficiency, scalability and machine charts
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
| `src/parallel/stats_speedup.cpp` | Task 4 / Stage 3 – all versions with 1, 2, 4, 8 threads on 1, 10 and 100 million values | `speedup_results_<machine>.csv` |

The programs take the arguments `[N] [reps] [seed]`. The lock and atomic/reduction programs take a
fourth one, `[N_per_iteration]` (default 10,000,000): the size used for the per-iteration versions,
which are very slow at 100 million values.

`stats_speedup` takes `[sizes] [reps] [seed] [N_per_iteration] [--name=machine]`. With no arguments
it runs all three input sizes (1, 10 and 100 million) and saves everything in one file; `--name=intel_i7`
saves it as `speedup_results_intel_i7.csv`. A list of sizes can also be given, e.g., `1000000,10000000`.

## Which files do I need? (Stage 3)

Only **one program has to be run** in Stage 3: `stats_speedup.cpp`. The other programs were already run
in Assignment 2, and their results are saved in `results/assignment2/`.

| File | Run it in Stage 3? | What to do with it |
|---|---|---|
| `src/parallel/stats_speedup.cpp` | **Yes – every member, once** | Gives the sequential baseline, the sequential and parallel median, the parallel times, speed-up, efficiency and correctness for 1, 10 and 100 million values |
| `src/sequential/stats_seq.cpp` | No | Describe it in the methodology (Section 3.2); link it in the appendix |
| `src/parallel/stats_race.cpp` | No | Use `results/assignment2/race_results.csv` in the results (Section 4.2) |
| `src/parallel/stats_lock.cpp` | No | Use `results/assignment2/lock_results.csv` in Section 4.2 |
| `src/parallel/stats_reduction_atomic.cpp` | No | Use `results/assignment2/atomic_reduction_results.csv` in Section 4.2 |
| `src/sequential/stats_seq_stage1_welford.cpp` | No | Stage 1 version, kept for reference only |
| `scripts/plot_results.py` | Yes – once, after all results are pushed | Makes all the charts for the paper |
| `scripts/run_all.sh` / `run_all.bat` | No (optional) | Re-runs every experiment; not needed for Stage 3 |

**Your steps as a member**

1. Clone the repository and open it in VS Code (see *Working together* below).
2. Build and run `stats_speedup` on your laptop with your machine name (Getting started, step 5).
3. Move your file `speedup_results_<machine>.csv` to `results/raw/`.
4. Commit and push it.
5. When all members have pushed their files, one member runs `python scripts/plot_results.py` and pushes the charts.

## Getting started

### 1. Requirements

- **Git** – check with `git --version` (download from git-scm.com if needed)
- **A C++ compiler with OpenMP**
  - Windows: MSYS2 MinGW-w64 `g++` (check with `g++ --version`)
  - macOS: Apple clang + Homebrew `libomp` (`brew install libomp`), or Homebrew `g++`
  - Linux: `g++`
- **VS Code** (recommended) with the C/C++ extension
- **Python + matplotlib** (only for the charts): `pip install matplotlib`

### 2. Clone the repository

In a terminal:

```bash
git clone https://github.com/dima-alabido/arti503-parallel-statistics.git
cd arti503-parallel-statistics
```

Or in VS Code: **Source Control → Clone Repository**, paste `https://github.com/dima-alabido/arti503-parallel-statistics`, choose a folder, then **Open**.

### 3. Open the project in VS Code

**File → Open Folder** → choose `arti503-parallel-statistics`, then open a terminal: **Terminal → New Terminal**.

### 4. Build and run one program

Create the `bin` folder once:

```bash
mkdir bin
```

**Windows (MSYS2 g++, VS Code terminal)**

```bat
g++ -O2 -std=c++17 -fopenmp src\sequential\stats_seq.cpp -o bin\stats_seq.exe
.\bin\stats_seq.exe 10000000 3
```

**Linux**

```bash
g++ -O2 -std=c++17 -fopenmp src/sequential/stats_seq.cpp -o bin/stats_seq
./bin/stats_seq 10000000 3
```

**macOS (Apple clang + libomp)**

```bash
clang++ -O2 -std=c++17 -Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include \
        -L$(brew --prefix libomp)/lib -lomp src/sequential/stats_seq.cpp -o bin/stats_seq
./bin/stats_seq 10000000 3
```

Every other program is built the same way; only the path and the name change
(e.g., `src/parallel/stats_race.cpp` → `bin/stats_race`).

> **Note:** the VS Code **Run (▷)** button does not add `-fopenmp`, so the parallel programs fail to
> build with it. Use the terminal commands above.

### 5. Stage 3 experiment (every member)

Build and run the speed-up program once on your laptop. Use a short name for your machine:

```bat
g++ -O2 -std=c++17 -fopenmp src\parallel\stats_speedup.cpp -o bin\stats_speedup.exe
.\bin\stats_speedup.exe --name=intel_i7
```

(macOS / Linux: build as in step 4, then `./bin/stats_speedup --name=apple_m1`.)

It runs every version with 1, 2, 4 and 8 threads on 1, 10 and 100 million values (5 runs each) and
saves all the results in `speedup_results_intel_i7.csv`. Move this file to `results/raw/` and push it
(see *Working together* below). Close other programs while it runs; it can take several minutes.

### 6. Run all experiments (optional)

```bash
bash scripts/run_all.sh [N] [reps] [N_iter] [machine]        # Linux / macOS / MSYS2 bash
scripts\run_all.bat [N] [reps] [N_iter] [machine]            # Windows cmd / PowerShell
```

Defaults: N = 100000000, reps = 5, N_iter = 10000000. N is used by the sequential, race, lock and
atomic/reduction programs; the speed-up program always runs the three input sizes.
A quick test: `scripts\run_all.bat 10000000 3`.
On macOS, set the compiler first:

```bash
CXX=clang++ OMPFLAGS="-Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include -L$(brew --prefix libomp)/lib -lomp" bash scripts/run_all.sh
```

The new CSV files are written to `results/raw/` (the Assignment 2 results in `results/assignment2/` are not changed).

### 7. Make the charts

```bash
python scripts/plot_results.py
```

It reads every `results/raw/speedup_results*.csv` file (or the Assignment 2 file if there is none) and
saves the charts in `results/figures/`:

| Chart | Shows |
|---|---|
| `speedup_<machine>.png` | Speed-up of every version on one machine (largest N) |
| `efficiency_<machine>.png` | Efficiency of every version on one machine (largest N) |
| `scalability_<machine>.png` | Speed-up of the reduction version for each input size |
| `speedup_machines.png` | Speed-up of the reduction version on every machine (2+ files) |

## Working together (Git workflow)

**First time only**

1. **Clone the repository** to your laptop:

   ```bash
   git clone https://github.com/dima-alabido/arti503-parallel-statistics.git
   ```

   (VS Code: **Source Control → Clone Repository**, paste the URL, choose a folder.)
2. **Open the folder in VS Code:** **File → Open Folder** → `arti503-parallel-statistics`.

**Every time you work**

3. **Get the latest changes** before you start:

   ```bash
   git pull
   ```

   (VS Code: **Source Control → … → Pull**.)
4. **Make your changes** – edit only the files of your own part.
5. **Save them in Git** with a short message:

   ```bash
   git add .
   git commit -m "Add Stage 3 results for Intel i7"
   ```

   (VS Code: write the message in **Source Control** and click **Commit**.)
6. **Upload them:**

   ```bash
   git push
   ```

   (VS Code: **Sync Changes**.)

Rules:

- Do not upload build files (`bin/`, `.exe`); `.gitignore` already skips them.
- Put new results in `results/raw/` with your machine in the file name, e.g., `speedup_results_intel_i7.csv`.
- If `git push` is rejected, run `git pull` first, then push again.

## Results (Assignment 2)

Reference values (N = 100,000,000, seed 42):
mean 500.032985 · std 288.671886 · min 0.000013 · max 999.999991 · median 500.028947

**Race condition** (`stats_race.cpp`): without synchronisation the mean is wrong.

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
partial result and combine it once. In Assignment 2 the median stayed sequential, so by Amdahl's
law it limited the speed-up of the whole program; Stage 3 adds a parallel median.

Machines used: see [`docs/hardware.md`](docs/hardware.md). Because the experiments ran on different
laptops, each speed-up is calculated against the sequential time of the same laptop.

## Links

- Video: [ARTI 503 Group 1 – project video on YouTube](https://youtu.be/Wl5Fiuj_Ea4)
- Poster: [Poster (PDF)](docs/poster.pdf)
- Report: [add link or PDF]

#!/usr/bin/env bash
# Build every program and run all experiments (Linux / macOS / MSYS2 bash).
# Usage:  bash scripts/run_all.sh [N] [reps] [N_iter] [machine]
#         defaults: N = 100000000, reps = 5, N_iter = 10000000 (size for the slow per-iteration versions)
#         machine: short name used in the speed-up file name, e.g. apple_m1
#         (the speed-up program always runs N = 1, 10 and 100 million)
# Note: the CSV files in results/raw/ are overwritten with the new run.
# macOS (Apple clang + Homebrew libomp):
#   CXX=clang++ OMPFLAGS="-Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include -L$(brew --prefix libomp)/lib -lomp" bash scripts/run_all.sh
set -e
cd "$(dirname "$0")/.."

N=${1:-100000000}
REPS=${2:-5}
SEED=42
N_ITER=${3:-10000000}      # smaller size for the slow per-iteration versions
if [ "$N_ITER" -gt "$N" ]; then N_ITER=$N; fi
CXX=${CXX:-g++}
OMPFLAGS=${OMPFLAGS:--fopenmp}
FLAGS="-O2 -std=c++17 $OMPFLAGS"

mkdir -p bin results/raw
echo "== Building =="
for f in src/sequential/stats_seq.cpp src/parallel/*.cpp; do
    name=$(basename "$f" .cpp)
    echo "  $name"
    $CXX $f -o bin/$name $FLAGS
done

cd results/raw
echo "== 1. Sequential baseline =="
../../bin/stats_seq $N $REPS $SEED | tee seq_output.txt

echo "== 2. Race condition =="
../../bin/stats_race $N 3 $SEED | tee race_output.txt
echo "threads,run,mean,std,min,max,matches_reference,t_mean,t_std,t_min,t_max,t_total" > race_results.csv
grep '^CSV,' race_output.txt | sed 's/^CSV,//' >> race_results.csv

echo "== 3a. Lock / critical =="
../../bin/stats_lock $N $REPS $SEED $N_ITER | tee lock_output.txt

echo "== 3b. Atomic / reduction =="
../../bin/stats_reduction_atomic $N $REPS $SEED $N_ITER | tee atomic_reduction_output.txt

echo "== 4. Scalability (speed-up and efficiency) =="
NAME_ARG=""
if [ -n "$4" ]; then NAME_ARG="--name=$4"; fi
../../bin/stats_speedup all $REPS $SEED 10000000 $NAME_ARG | tee speedup_output.txt

echo "Done. Results are in results/raw/"

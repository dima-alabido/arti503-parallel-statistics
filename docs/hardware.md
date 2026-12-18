# Hardware used

| Member | CPU | Cores | Logical processors | RAM | OS | Used for |
|---|---|---|---|---|---|---|
| Dima Alabido | Intel Core Ultra 7 255H @ 2.00 GHz | 16 | 16 | 32 GB | Windows 11 | Sequential baseline |
| Rawan Alqattan | Intel Core i7-8565U @ 1.80 GHz | 4 | 8 | 16 GB | Windows 11 Pro | Race condition (`race_results.csv`) |
| Sarah Alsubaie | Apple M1 (4 performance + 4 efficiency cores) | 8 | 8 | 8 GB | macOS Tahoe | Speed-up (`speedup_results.csv`) |
| Leena Alibrahim | Apple M4 | [fill] | [fill] | [fill] | macOS | Lock / critical (`lock_results.csv`) |
| Reem AlTheeb | Intel Core 7 150U  | 10 | 12  | 16 GB   | Windows 11  | Atomic / reduction (`atomic_reduction_results.csv`) |

Compiler: g++ with `-O2 -std=c++17 -fopenmp` (Windows: MSYS2 MinGW-w64; macOS: [fill: Homebrew GCC or clang + libomp]).
Timer: `omp_get_wtime()`.

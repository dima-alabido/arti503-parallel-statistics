# Hardware used

| Member | CPU | Architecture | Cores / logical processors | RAM | OS | Stage 1 | Assignment 2 | Stage 3 |
|---|---|---|---|---|---|---|---|---|
| Shahd Algharyafe | Intel Core Ultra 5 125H | x86-64 | 14 / 18 | 16 GB | Windows 11 | Sequential baseline | – | – |
| Dima Alabido | Intel Core Ultra 7 255H | x86-64 | 16 / 16 | 32 GB | Windows 11 | Sequential baseline | Sequential baseline | – |
| Amjad Alobaid | Intel Core Ultra 5 125H | x86-64 | 14 / 18 | 16 GB | Windows 11 | Sequential baseline | – | – |
| Leena Alibrahim | Apple M4 | ARM64 | 10 / 10 | 16 GB | macOS 15.7.3 | Sequential baseline | Lock / critical (`lock_results.csv`) | – |
| Reem AlTheeb | Intel Core 7 150U (2 performance + 8 efficiency cores) | x86-64 | 10 / 12 | 16 GB | Windows 11 | Sequential baseline | Atomic / reduction (`atomic_reduction_results.csv`) | Benchmark (`speedup_results_reem_windows11.csv`) |
| Fatima Almustafa | Apple M4 | ARM64 | 10 / 10 | 16 GB | macOS 15.7.3 | Sequential baseline | – | – |
| Sarah Alsubaie | Apple M1 (4 performance + 4 efficiency cores) | ARM64 | 8 / 8 | 8 GB | macOS Tahoe | Sequential baseline | Speed-up (`speedup_results.csv`) | Benchmark (`speedup_results_Sarah_appleM1.csv`) |
| Rawan Alqattan | Intel Core i7-8565U | x86-64 | 4 / 8 | 16 GB | Windows 11 Pro | Sequential baseline | Race condition (`race_results.csv`) | – |

Compiler: `-O2 -std=c++17` with OpenMP – MSYS2 MinGW-w64 `g++` with libgomp on Windows; Apple clang
with Homebrew libomp on macOS.
Timer: `omp_get_wtime()` (Stage 1: `std::chrono`).

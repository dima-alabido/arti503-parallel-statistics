@echo off
REM Build every program and run all experiments on Windows (MSYS2 g++ in PATH).
REM Usage:  scripts\run_all.bat [N] [reps] [N_iter] [machine]
REM         defaults: N = 100000000, reps = 5, N_iter = 10000000
REM         machine: short name used in the speed-up file name, e.g. intel_i7
REM         (the speed-up program always runs N = 1, 10 and 100 million)
REM Note: the CSV files in results\raw\ are overwritten with the new run.
setlocal
cd /d "%~dp0\.."

set N=%1
if "%N%"=="" set N=100000000
set REPS=%2
if "%REPS%"=="" set REPS=5
set SEED=42
set N_ITER=%3
if "%N_ITER%"=="" set N_ITER=10000000
set FLAGS=-O2 -std=c++17 -fopenmp

if not exist bin mkdir bin
if not exist results\raw mkdir results\raw

echo == Building ==
g++ %FLAGS% src\sequential\stats_seq.cpp -o bin\stats_seq.exe || goto :error
for %%f in (src\parallel\*.cpp) do (
    echo   %%~nf
    g++ %FLAGS% %%f -o bin\%%~nf.exe || goto :error
)

cd results\raw
echo == 1. Sequential baseline ==
..\..\bin\stats_seq.exe %N% %REPS% %SEED% > seq_output.txt
type seq_output.txt

echo == 2. Race condition ==
..\..\bin\stats_race.exe %N% 3 %SEED% > race_output.txt
type race_output.txt
echo threads,run,mean,std,min,max,matches_reference,t_mean,t_std,t_min,t_max,t_total> race_results.csv
for /f "tokens=1* delims=," %%a in ('findstr /b "CSV," race_output.txt') do echo %%b>> race_results.csv

echo == 3a. Lock / critical ==
..\..\bin\stats_lock.exe %N% %REPS% %SEED% %N_ITER%

echo == 3b. Atomic / reduction ==
..\..\bin\stats_reduction_atomic.exe %N% %REPS% %SEED% %N_ITER%

echo == 4. Scalability ==
set NAME_ARG=
if not "%4"=="" set NAME_ARG=--name=%4
..\..\bin\stats_speedup.exe all %REPS% %SEED% 10000000 %NAME_ARG%

echo Done. Results are in results\raw\
goto :eof

:error
echo Build failed. Check that MSYS2 g++ is in PATH (g++ --version).
exit /b 1

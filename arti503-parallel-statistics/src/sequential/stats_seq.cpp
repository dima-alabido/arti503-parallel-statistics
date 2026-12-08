// ARTI 503 - Assignment 2 - Student 1: Sequential version (baseline)
// Computes mean, standard deviation, minimum, maximum and median
// of N random doubles, and reports the average time of each operation.
//
// Compile (works without OpenMP):   g++ -O2 -std=c++17 stats_seq.cpp -o stats_seq
// Compile (uses omp_get_wtime()):  g++ -O2 -std=c++17 -fopenmp stats_seq.cpp -o stats_seq
// Run:  ./stats_seq [N] [reps] [seed]      (default: N = 100000000, reps = 5, seed = 42)

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#ifdef _OPENMP
#include <omp.h>
#endif

// Wall-clock timer: omp_get_wtime() when compiled with -fopenmp
// (same timer as the parallel versions), otherwise std::chrono.
static double now_sec() {
#ifdef _OPENMP
    return omp_get_wtime();
#else
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
}

static const char* timer_name() {
#ifdef _OPENMP
    return "omp_get_wtime()";
#else
    return "std::chrono::steady_clock";
#endif
}

double compute_mean(const std::vector<double>& d) {
    double sum = 0.0;
    for (size_t i = 0; i < d.size(); ++i) sum += d[i];
    return sum / d.size();
}

// Two-pass method: pass 1 computes the mean, pass 2 sums (x - mean)^2.
// Same method as the parallel versions, so the comparison is fair.
double compute_std(const std::vector<double>& d) {
    double mean = compute_mean(d);                 // pass 1
    double ss = 0.0;
    for (size_t i = 0; i < d.size(); ++i) {        // pass 2
        double diff = d[i] - mean;
        ss += diff * diff;
    }
    return std::sqrt(ss / d.size());               // population standard deviation
}

double compute_min(const std::vector<double>& d) {
    double m = d[0];
    for (size_t i = 1; i < d.size(); ++i) if (d[i] < m) m = d[i];
    return m;
}

double compute_max(const std::vector<double>& d) {
    double m = d[0];
    for (size_t i = 1; i < d.size(); ++i) if (d[i] > m) m = d[i];
    return m;
}

// Median: copy the data, then std::nth_element (kept sequential).
double compute_median(const std::vector<double>& d) {
    std::vector<double> tmp(d);
    size_t n = tmp.size(), mid = n / 2;
    std::nth_element(tmp.begin(), tmp.begin() + mid, tmp.end());
    double hi = tmp[mid];
    if (n % 2 == 1) return hi;
    double lo = *std::max_element(tmp.begin(), tmp.begin() + mid);
    return (lo + hi) / 2.0;
}

void run(size_t N, int reps, unsigned long long seed) {
    // Data generation (NOT included in the measured time)
    std::mt19937_64 gen(seed);
    std::uniform_real_distribution<double> dist(0.0, 1000.0);
    std::vector<double> data(N);
    for (size_t i = 0; i < N; ++i) data[i] = dist(gen);

    std::vector<double> tm(reps), ts(reps), tn(reps), tx(reps), td(reps), tt(reps);
    double mean = 0, sd = 0, mn = 0, mx = 0, med = 0;

    for (int r = 0; r < reps; ++r) {
        double t0 = now_sec(); mean = compute_mean(data);
        double t1 = now_sec(); sd   = compute_std(data);
        double t2 = now_sec(); mn   = compute_min(data);
        double t3 = now_sec(); mx   = compute_max(data);
        double t4 = now_sec(); med  = compute_median(data);
        double t5 = now_sec();
        tm[r] = t1 - t0; ts[r] = t2 - t1; tn[r] = t3 - t2;
        tx[r] = t4 - t3; td[r] = t5 - t4; tt[r] = t5 - t0;
    }
    auto avg = [](const std::vector<double>& v) {
        double s = 0; for (double x : v) s += x; return s / v.size(); };

    std::printf("N=%zu reps=%d seed=%llu timer=%s\n", N, reps, seed, timer_name());
    std::printf("Results: mean=%.6f std=%.6f min=%.6f max=%.6f median=%.6f\n", mean, sd, mn, mx, med);
    std::printf("Average time (s): mean=%.6f std=%.6f min=%.6f max=%.6f median=%.6f total=%.6f\n",
                avg(tm), avg(ts), avg(tn), avg(tx), avg(td), avg(tt));
    // CSV columns: N,mean,std,min,max,median,total
    std::printf("CSV,%zu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n\n",
                N, avg(tm), avg(ts), avg(tn), avg(tx), avg(td), avg(tt));
}

int main(int argc, char** argv) {
    size_t N = (argc > 1) ? std::strtoull(argv[1], nullptr, 10) : 100000000ULL;
    int reps = (argc > 2) ? std::atoi(argv[2]) : 5;
    unsigned long long seed = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 42ULL;
    run(N, reps, seed);
    return 0;
}

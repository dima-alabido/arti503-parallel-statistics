// ============================================================================
// ARTI 503 - Stage 1 - Group 1 (kept for reference)
// First sequential version, used in the Stage 1 report.
// It computes the standard deviation with Welford's single-pass method.
// Replaced in Assignment 2 by stats_seq.cpp (two-pass method), because the
// Welford loop depends on the previous iteration and cannot be split across threads.
//
// Build:  g++ -O2 -std=c++17 stats_seq_stage1_welford.cpp -o stats_seq_stage1
// Run:    ./stats_seq_stage1 [N] [reps] [seed]
// ============================================================================
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

using Clock = std::chrono::high_resolution_clock;
static double secs(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double>(b - a).count();
}

double compute_mean(const std::vector<double>& d) {
    double sum = 0.0;
    for (size_t i = 0; i < d.size(); ++i) sum += d[i];
    return sum / d.size();
}

// Welford's single-pass algorithm 
double compute_std(const std::vector<double>& d) {
    double mean = 0.0, m2 = 0.0;
    size_t n = 0;
    for (size_t i = 0; i < d.size(); ++i) {
        ++n;
        double delta = d[i] - mean;
        mean += delta / n;
        m2 += delta * (d[i] - mean);
    }
    return std::sqrt(m2 / n);  // population standard deviation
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
    std::mt19937_64 gen(seed);
    std::uniform_real_distribution<double> dist(0.0, 1000.0);
    std::vector<double> data(N);
    for (size_t i = 0; i < N; ++i) data[i] = dist(gen);

    std::vector<double> tm(reps), ts(reps), tn(reps), tx(reps), td(reps), tt(reps);
    double mean = 0, sd = 0, mn = 0, mx = 0, med = 0;

    for (int r = 0; r < reps; ++r) {
        auto t0 = Clock::now(); mean = compute_mean(data);   auto t1 = Clock::now();
        sd   = compute_std(data);                            auto t2 = Clock::now();
        mn   = compute_min(data);                            auto t3 = Clock::now();
        mx   = compute_max(data);                            auto t4 = Clock::now();
        med  = compute_median(data);                         auto t5 = Clock::now();
        tm[r] = secs(t0, t1); ts[r] = secs(t1, t2); tn[r] = secs(t2, t3);
        tx[r] = secs(t3, t4); td[r] = secs(t4, t5); tt[r] = secs(t0, t5);
    }
    auto avg = [&](const std::vector<double>& v) {
        double s = 0; for (double x : v) s += x; return s / v.size(); };

    std::printf("N=%zu reps=%d seed=%llu\n", N, reps, seed);
    std::printf("Results: mean=%.6f std=%.6f min=%.6f max=%.6f median=%.6f\n", mean, sd, mn, mx, med);
    std::printf("Average time (s): mean=%.6f median=%.6f std=%.6f min=%.6f max=%.6f total=%.6f\n",
                avg(tm), avg(td), avg(ts), avg(tn), avg(tx), avg(tt));

    // N,mean,median,std,min,max,total 
    std::printf("CSV,%zu,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n\n", N, avg(tm), avg(td), avg(ts), avg(tn), avg(tx), avg(tt));
}

int main(int argc, char** argv) {
    int reps = (argc > 2) ? std::atoi(argv[2]) : 5;
    unsigned long long seed = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 42ULL;
    if (argc > 1) {                       
        run(std::strtoull(argv[1], nullptr, 10), reps, seed);
    } else {                              
        for (size_t N : {1000000ULL, 10000000ULL, 100000000ULL}) run(N, reps, seed);
    }
    return 0;
}

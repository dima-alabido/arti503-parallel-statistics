// ARTI 503 - Assignment 2 - Student 3: Race Condition Experiment
// UNSYNCHRONISED parallel version of the statistics program.
//
// Same data as the sequential baseline (src/sequential/stats_seq.cpp):
//   std::mt19937_64(seed), uniform_real_distribution(0.0, 1000.0), N values.
//
// The threads update the SHARED variables below with NO synchronisation
// (no critical, no atomic, no reduction), so updates can be lost:
//   sum      -> mean                 (sum += d[i]       : read-modify-write)
//   ss       -> standard deviation   (ss  += diff*diff  : read-modify-write)
//   mn / mx  -> minimum / maximum    (if (d[i] < mn) mn = d[i] : check-then-act)
// The median is kept sequential (as in the baseline), so it has no race.
//
// Compile:  g++ -O2 -std=c++17 -fopenmp stats_race.cpp -o stats_race
// Run:      ./stats_race [N] [runs] [seed]   (default: N = 100000000, runs = 3, seed = 42)
// Output:   console table; the lines starting with "CSV," can be saved as race_results.csv

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>
#include <omp.h>

// ---------- correct sequential reference (same method as stats_seq.cpp) ----------
struct Stats { double mean, sd, mn, mx; };

Stats reference(const std::vector<double>& d) {
    double sum = 0.0;
    for (size_t i = 0; i < d.size(); ++i) sum += d[i];
    double mean = sum / d.size();
    double ss = 0.0;
    for (size_t i = 0; i < d.size(); ++i) { double diff = d[i] - mean; ss += diff * diff; }
    double mn = d[0], mx = d[0];
    for (size_t i = 1; i < d.size(); ++i) { if (d[i] < mn) mn = d[i]; if (d[i] > mx) mx = d[i]; }
    return { mean, std::sqrt(ss / d.size()), mn, mx };
}

// ---------- UNSYNCHRONISED parallel functions (race conditions) ----------
double race_mean(const std::vector<double>& d) {
    double sum = 0.0;                                   // shared
    long n = (long)d.size();
    #pragma omp parallel for shared(sum)
    for (long i = 0; i < n; ++i)
        sum += d[i];                                    // RACE on sum
    return sum / n;
}

double race_std(const std::vector<double>& d) {
    double mean = race_mean(d);                         // pass 1 (also racy)
    double ss = 0.0;                                    // shared
    long n = (long)d.size();
    #pragma omp parallel for shared(ss)
    for (long i = 0; i < n; ++i) {
        double diff = d[i] - mean;
        ss += diff * diff;                              // RACE on ss
    }
    return std::sqrt(ss / n);
}

double race_min(const std::vector<double>& d) {
    double mn = d[0];                                   // shared
    long n = (long)d.size();
    #pragma omp parallel for shared(mn)
    for (long i = 1; i < n; ++i)
        if (d[i] < mn) mn = d[i];                       // RACE on mn (check-then-act)
    return mn;
}

double race_max(const std::vector<double>& d) {
    double mx = d[0];                                   // shared
    long n = (long)d.size();
    #pragma omp parallel for shared(mx)
    for (long i = 1; i < n; ++i)
        if (d[i] > mx) mx = d[i];                       // RACE on mx (check-then-act)
    return mx;
}

int main(int argc, char** argv) {
    size_t N = (argc > 1) ? std::strtoull(argv[1], nullptr, 10) : 100000000ULL;
    int runs = (argc > 2) ? std::atoi(argv[2]) : 3;
    unsigned long long seed = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 42ULL;
    const int threads[] = {1, 2, 4, 8};

    // Data generation (NOT included in the measured time) - same as baseline
    std::mt19937_64 gen(seed);
    std::uniform_real_distribution<double> dist(0.0, 1000.0);
    std::vector<double> data(N);
    for (size_t i = 0; i < N; ++i) data[i] = dist(gen);

    Stats ref = reference(data);
    std::printf("N=%zu runs=%d seed=%llu cores=%d timer=omp_get_wtime()\n",
                N, runs, seed, omp_get_num_procs());
    std::printf("Reference: mean=%.6f std=%.6f min=%.6f max=%.6f\n\n",
                ref.mean, ref.sd, ref.mn, ref.mx);
    std::printf("%-7s %-3s %-12s %-12s %-10s %-11s %-9s %-10s %-10s %-10s %-10s %-10s\n",
                "Threads", "Run", "Mean", "Std", "Min", "Max", "Matches?",
                "t_mean", "t_std", "t_min", "t_max", "t_total");

    std::string out;
    for (int p : threads) {
        omp_set_num_threads(p);
        for (int r = 1; r <= runs; ++r) {
            double t0 = omp_get_wtime(); double mean = race_mean(data);
            double t1 = omp_get_wtime(); double sd   = race_std(data);
            double t2 = omp_get_wtime(); double mn   = race_min(data);
            double t3 = omp_get_wtime(); double mx   = race_max(data);
            double t4 = omp_get_wtime();

            // small tolerance: a different summation order can change the last digits
            bool ok = std::fabs(mean - ref.mean) / ref.mean < 1e-9 &&
                      std::fabs(sd - ref.sd) / ref.sd < 1e-9 &&
                      mn == ref.mn && mx == ref.mx;

            std::printf("%-7d %-3d %-12.6f %-12.6f %-10.6f %-11.6f %-9s %-10.6f %-10.6f %-10.6f %-10.6f %-10.6f\n",
                        p, r, mean, sd, mn, mx, ok ? "YES" : "NO",
                        t1 - t0, t2 - t1, t3 - t2, t4 - t3, t4 - t0);

            char line[256];
            std::snprintf(line, sizeof line, "CSV,%d,%d,%.6f,%.6f,%.6f,%.6f,%s,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                          p, r, mean, sd, mn, mx, ok ? "yes" : "no",
                          t1 - t0, t2 - t1, t3 - t2, t4 - t3, t4 - t0);
            out += line;
        }
    }
    // CSV columns: threads,run,mean,std,min,max,matches,t_mean,t_std,t_min,t_max,t_total
    std::printf("\n%s", out.c_str());
    return 0;
}

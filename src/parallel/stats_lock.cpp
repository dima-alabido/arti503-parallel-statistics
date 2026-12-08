// ============================================================================
// ARTI 503 - Assignment 2 - Group 1
// Student 4: Critical / Lock Synchronisation  (Leena Adel Alibrahim)
//
// Parallel (OpenMP) versions of mean, standard deviation (two-pass, population),
// minimum and maximum, where every shared variable is protected by either
//   - an OpenMP lock        (omp_lock_t + omp_set_lock / omp_unset_lock), or
//   - a critical section    (#pragma omp critical)
//
// Two places to protect are compared:
//   (A) PER ITERATION : lock/critical around the shared update on EVERY element.
//                       Correct, but threads wait for each other N times.
//   (B) PER THREAD    : each thread works on a private local variable, then
//                       updates the shared variable ONCE inside lock/critical.
//
// Same dataset as stats_seq.cpp: N doubles, uniform [0, 1000), mt19937_64, seed 42.
// Median is not parallelised here (kept sequential, see report Section 2.2).
//
// Build (Windows / MSYS2 g++):   g++ -O2 -std=c++17 -fopenmp stats_lock.cpp -o stats_lock
// Build (macOS, Homebrew libomp):
//   clang++ -O2 -std=c++17 -Xpreprocessor -fopenmp -I$(brew --prefix libomp)/include
//           -L$(brew --prefix libomp)/lib -lomp stats_lock.cpp -o stats_lock
//   (one line; or with Homebrew GCC: g++-15 -O2 -std=c++17 -fopenmp stats_lock.cpp -o stats_lock)
//
// Run:  ./stats_lock [N] [reps] [seed] [N_per_iteration]
//       defaults: N = 100000000, reps = 5, seed = 42, N_per_iteration = 10000000
//       (per-iteration versions are run on a smaller N because they take minutes
//        at 100M; set N_per_iteration = N to run everything on the same size)
// ============================================================================
#include <omp.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <string>
#include <vector>

using Vec = std::vector<double>;
static const double INF = std::numeric_limits<double>::infinity();

struct Stats { double mean, sd, mn, mx; };
struct Times { double mean, sd, mn, mx, total; };

// ----------------------------------------------------------------------------
// Sequential reference (two-pass std, population) - used for correctness
// ----------------------------------------------------------------------------
double seq_mean(const Vec& d) {
    double sum = 0.0;
    for (size_t i = 0; i < d.size(); ++i) sum += d[i];
    return sum / d.size();
}
double seq_std(const Vec& d) {
    double mean = seq_mean(d), sq = 0.0;
    for (size_t i = 0; i < d.size(); ++i) { double x = d[i] - mean; sq += x * x; }
    return std::sqrt(sq / d.size());
}
double seq_min(const Vec& d) { double m = d[0]; for (size_t i = 1; i < d.size(); ++i) if (d[i] < m) m = d[i]; return m; }
double seq_max(const Vec& d) { double m = d[0]; for (size_t i = 1; i < d.size(); ++i) if (d[i] > m) m = d[i]; return m; }

// ============================================================================
// (A1) LOCK - PER ITERATION
// ============================================================================
double lock_iter_mean(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double sum = 0.0;                                   // SHARED
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        omp_set_lock(lock);                             // enter
        sum += d[i];                                    // protected read-modify-write
        omp_unset_lock(lock);                           // leave
    }
    return sum / n;
}
double lock_iter_std(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double mean = lock_iter_mean(d, lock);              // pass 1
    double sq = 0.0;                                    // SHARED
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        double x = d[i] - mean;                         // private work outside the lock
        omp_set_lock(lock);
        sq += x * x;                                    // protected
        omp_unset_lock(lock);
    }
    return std::sqrt(sq / n);
}
double lock_iter_min(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double mn = INF;                                    // SHARED
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        omp_set_lock(lock);
        if (d[i] < mn) mn = d[i];                       // protected check-then-update
        omp_unset_lock(lock);
    }
    return mn;
}
double lock_iter_max(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double mx = -INF;                                   // SHARED
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        omp_set_lock(lock);
        if (d[i] > mx) mx = d[i];                       // protected check-then-update
        omp_unset_lock(lock);
    }
    return mx;
}

// ============================================================================
// (A2) CRITICAL - PER ITERATION
// ============================================================================
double crit_iter_mean(const Vec& d) {
    const long n = (long)d.size();
    double sum = 0.0;
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        #pragma omp critical
        sum += d[i];
    }
    return sum / n;
}
double crit_iter_std(const Vec& d) {
    const long n = (long)d.size();
    double mean = crit_iter_mean(d);
    double sq = 0.0;
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        double x = d[i] - mean;
        #pragma omp critical
        sq += x * x;
    }
    return std::sqrt(sq / n);
}
double crit_iter_min(const Vec& d) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        #pragma omp critical
        { if (d[i] < mn) mn = d[i]; }
    }
    return mn;
}
double crit_iter_max(const Vec& d) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel for
    for (long i = 0; i < n; ++i) {
        #pragma omp critical
        { if (d[i] > mx) mx = d[i]; }
    }
    return mx;
}

// ============================================================================
// (B1) LOCK - PER THREAD (private local value, one locked update per thread)
// ============================================================================
double lock_thread_mean(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double sum = 0.0;                                   // SHARED
    #pragma omp parallel
    {
        double local = 0.0;                             // PRIVATE to each thread
        #pragma omp for
        for (long i = 0; i < n; ++i) local += d[i];
        omp_set_lock(lock);
        sum += local;                                   // one protected update per thread
        omp_unset_lock(lock);
    }
    return sum / n;
}
double lock_thread_std(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double mean = lock_thread_mean(d, lock);
    double sq = 0.0;
    #pragma omp parallel
    {
        double local = 0.0;
        #pragma omp for
        for (long i = 0; i < n; ++i) { double x = d[i] - mean; local += x * x; }
        omp_set_lock(lock);
        sq += local;
        omp_unset_lock(lock);
    }
    return std::sqrt(sq / n);
}
double lock_thread_min(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel
    {
        double local = INF;                             // INF: safe even if a thread gets no iterations
        #pragma omp for
        for (long i = 0; i < n; ++i) if (d[i] < local) local = d[i];
        omp_set_lock(lock);
        if (local < mn) mn = local;
        omp_unset_lock(lock);
    }
    return mn;
}
double lock_thread_max(const Vec& d, omp_lock_t* lock) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel
    {
        double local = -INF;
        #pragma omp for
        for (long i = 0; i < n; ++i) if (d[i] > local) local = d[i];
        omp_set_lock(lock);
        if (local > mx) mx = local;
        omp_unset_lock(lock);
    }
    return mx;
}

// ============================================================================
// (B2) CRITICAL - PER THREAD
// ============================================================================
double crit_thread_mean(const Vec& d) {
    const long n = (long)d.size();
    double sum = 0.0;
    #pragma omp parallel
    {
        double local = 0.0;
        #pragma omp for
        for (long i = 0; i < n; ++i) local += d[i];
        #pragma omp critical
        sum += local;
    }
    return sum / n;
}
double crit_thread_std(const Vec& d) {
    const long n = (long)d.size();
    double mean = crit_thread_mean(d);
    double sq = 0.0;
    #pragma omp parallel
    {
        double local = 0.0;
        #pragma omp for
        for (long i = 0; i < n; ++i) { double x = d[i] - mean; local += x * x; }
        #pragma omp critical
        sq += local;
    }
    return std::sqrt(sq / n);
}
double crit_thread_min(const Vec& d) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel
    {
        double local = INF;
        #pragma omp for
        for (long i = 0; i < n; ++i) if (d[i] < local) local = d[i];
        #pragma omp critical
        { if (local < mn) mn = local; }
    }
    return mn;
}
double crit_thread_max(const Vec& d) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel
    {
        double local = -INF;
        #pragma omp for
        for (long i = 0; i < n; ++i) if (d[i] > local) local = d[i];
        #pragma omp critical
        { if (local > mx) mx = local; }
    }
    return mx;
}

// ----------------------------------------------------------------------------
// Harness
// ----------------------------------------------------------------------------
enum Version { SEQ, LOCK_ITER, CRIT_ITER, LOCK_THREAD, CRIT_THREAD };
static const char* NAMES[] = {"Sequential (two-pass)", "Lock - per iteration",
                              "Critical - per iteration", "Lock - per thread",
                              "Critical - per thread"};

Stats run_once(Version v, const Vec& d, omp_lock_t* lock, Times& t) {
    Stats s{};
    double t0 = omp_get_wtime();
    switch (v) {
        case SEQ:         s.mean = seq_mean(d); break;
        case LOCK_ITER:   s.mean = lock_iter_mean(d, lock); break;
        case CRIT_ITER:   s.mean = crit_iter_mean(d); break;
        case LOCK_THREAD: s.mean = lock_thread_mean(d, lock); break;
        case CRIT_THREAD: s.mean = crit_thread_mean(d); break;
    }
    double t1 = omp_get_wtime();
    switch (v) {
        case SEQ:         s.sd = seq_std(d); break;
        case LOCK_ITER:   s.sd = lock_iter_std(d, lock); break;
        case CRIT_ITER:   s.sd = crit_iter_std(d); break;
        case LOCK_THREAD: s.sd = lock_thread_std(d, lock); break;
        case CRIT_THREAD: s.sd = crit_thread_std(d); break;
    }
    double t2 = omp_get_wtime();
    switch (v) {
        case SEQ:         s.mn = seq_min(d); break;
        case LOCK_ITER:   s.mn = lock_iter_min(d, lock); break;
        case CRIT_ITER:   s.mn = crit_iter_min(d); break;
        case LOCK_THREAD: s.mn = lock_thread_min(d, lock); break;
        case CRIT_THREAD: s.mn = crit_thread_min(d); break;
    }
    double t3 = omp_get_wtime();
    switch (v) {
        case SEQ:         s.mx = seq_max(d); break;
        case LOCK_ITER:   s.mx = lock_iter_max(d, lock); break;
        case CRIT_ITER:   s.mx = crit_iter_max(d); break;
        case LOCK_THREAD: s.mx = lock_thread_max(d, lock); break;
        case CRIT_THREAD: s.mx = crit_thread_max(d); break;
    }
    double t4 = omp_get_wtime();
    t = {t1 - t0, t2 - t1, t3 - t2, t4 - t3, t4 - t0};
    return s;
}

// Mean/std: the parallel sum adds the numbers in a different order, so the last
// digits can differ slightly from the sequential result (floating-point
// rounding, not a race). A relative tolerance of 1e-9 is used. Min/max must match exactly.
bool correct(const Stats& s, const Stats& r) {
    auto close = [](double a, double b) { return std::fabs(a - b) <= 1e-9 * std::fabs(b); };
    return close(s.mean, r.mean) && close(s.sd, r.sd) && s.mn == r.mn && s.mx == r.mx;
}

Vec make_data(size_t N, unsigned long long seed) {       // identical to stats_seq.cpp
    std::mt19937_64 gen(seed);
    std::uniform_real_distribution<double> dist(0.0, 1000.0);
    Vec data(N);
    for (size_t i = 0; i < N; ++i) data[i] = dist(gen);
    return data;
}

void benchmark(const Vec& d, int reps, const std::vector<Version>& versions, FILE* csv) {
    const int threads_list[] = {1, 2, 4, 8};
    omp_lock_t lock;
    omp_init_lock(&lock);

    // Reference values + sequential baseline on this N
    Times tt; Stats ref = run_once(SEQ, d, &lock, tt);   // also serves as warm-up
    Times seq_avg{0, 0, 0, 0, 0};
    for (int r = 0; r < reps; ++r) {
        run_once(SEQ, d, &lock, tt);
        seq_avg.mean += tt.mean / reps; seq_avg.sd += tt.sd / reps;
        seq_avg.mn += tt.mn / reps; seq_avg.mx += tt.mx / reps; seq_avg.total += tt.total / reps;
    }
    std::printf("\n--- N = %zu, reps = %d ---\n", d.size(), reps);
    std::printf("Reference: mean=%.6f std=%.6f min=%.6f max=%.6f\n", ref.mean, ref.sd, ref.mn, ref.mx);
    std::printf("%-26s %7s %8s %10s %10s %10s %10s %11s %8s\n", "Version", "Threads", "Correct",
                "Mean(s)", "Std(s)", "Min(s)", "Max(s)", "Total(s)", "Speedup");
    std::printf("%-26s %7d %8s %10.6f %10.6f %10.6f %10.6f %11.6f %8.2f\n", NAMES[SEQ], 1, "Yes",
                seq_avg.mean, seq_avg.sd, seq_avg.mn, seq_avg.mx, seq_avg.total, 1.0);
    std::fprintf(csv, "%zu,%s,1,Yes,%.6f,%.6f,%.6f,%.6f,%.6f,1.00,%.6f,%.6f,%.6f,%.6f\n", d.size(),
                 NAMES[SEQ], seq_avg.mean, seq_avg.sd, seq_avg.mn, seq_avg.mx, seq_avg.total,
                 ref.mean, ref.sd, ref.mn, ref.mx);

    for (Version v : versions) {
        for (int th : threads_list) {
            omp_set_num_threads(th);
            Times avg{0, 0, 0, 0, 0};
            bool ok = true; Stats last{};
            for (int r = 0; r < reps; ++r) {
                last = run_once(v, d, &lock, tt);
                ok = ok && correct(last, ref);
                avg.mean += tt.mean / reps; avg.sd += tt.sd / reps;
                avg.mn += tt.mn / reps; avg.mx += tt.mx / reps; avg.total += tt.total / reps;
            }
            double sp = seq_avg.total / avg.total;
            std::printf("%-26s %7d %8s %10.6f %10.6f %10.6f %10.6f %11.6f %8.2f\n", NAMES[v], th,
                        ok ? "Yes" : "NO", avg.mean, avg.sd, avg.mn, avg.mx, avg.total, sp);
            std::fprintf(csv, "%zu,%s,%d,%s,%.6f,%.6f,%.6f,%.6f,%.6f,%.2f,%.6f,%.6f,%.6f,%.6f\n",
                         d.size(), NAMES[v], th, ok ? "Yes" : "No", avg.mean, avg.sd, avg.mn,
                         avg.mx, avg.total, sp, last.mean, last.sd, last.mn, last.mx);
            std::fflush(stdout); std::fflush(csv);
        }
    }
    omp_destroy_lock(&lock);
}

int main(int argc, char** argv) {
    size_t N      = (argc > 1) ? std::strtoull(argv[1], nullptr, 10) : 100000000ULL;
    int reps      = (argc > 2) ? std::atoi(argv[2]) : 5;
    unsigned long long seed = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 42ULL;
    size_t N_iter = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 10000000ULL;

    std::printf("Student 4 - Critical / Lock synchronisation (OpenMP)\n");
    std::printf("Logical processors available: %d | seed = %llu\n", omp_get_num_procs(), seed);

    FILE* csv = std::fopen("lock_results.csv", "w");
    std::fprintf(csv, "N,version,threads,correct,mean_s,std_s,min_s,max_s,total_s,speedup,"
                      "out_mean,out_std,out_min,out_max\n");

    // Per-thread versions on the main size
    { Vec d = make_data(N, seed); benchmark(d, reps, {LOCK_THREAD, CRIT_THREAD}, csv); }
    // Per-iteration versions (very slow) on N_iter
    if (N_iter > 0) { Vec d = make_data(N_iter, seed); benchmark(d, reps, {LOCK_ITER, CRIT_ITER}, csv); }

    std::fclose(csv);
    std::printf("\nSaved: lock_results.csv\n");
    return 0;
}

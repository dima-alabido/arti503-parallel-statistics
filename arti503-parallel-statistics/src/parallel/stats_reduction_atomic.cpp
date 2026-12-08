// ============================================================================
// ARTI 503 - Assignment 2 - Group 1
// Student 5: Reduction / Atomic Synchronisation  (Reem Naif AlTheeb)
//
// Parallel (OpenMP) mean, standard deviation (two-pass, population), minimum
// and maximum, protected with:
//   - #pragma omp atomic  : PER ITERATION (every addition) and PER THREAD
//                           (local value, one atomic update per thread)
//   - reduction(+/min/max): OpenMP gives each thread a private copy and
//                           combines them once at the end
// (OpenMP atomic has no min/max update, so the per-thread min/max use critical.)
//
// Same dataset as src/sequential/stats_seq.cpp: uniform [0, 1000), mt19937_64, seed 42.
// Median is kept sequential (not part of this program).
//
// Build:  g++ -O2 -std=c++17 -fopenmp stats_reduction_atomic.cpp -o stats_reduction_atomic
// Run:    ./stats_reduction_atomic [N] [reps] [seed] [N_per_iteration]
//         defaults: N = 100000000, reps = 5, seed = 42, N_per_iteration = 10000000
// Output: console table + atomic_reduction_results.csv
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


double seq_mean(const Vec& d) {
    double sum = 0.0;
    for (size_t i = 0; i < d.size(); ++i) sum += d[i];
    return sum / d.size();
}
double seq_std(const Vec& d) {
    double mean = seq_mean(d), ss = 0.0;
    for (size_t i = 0; i < d.size(); ++i) { double x = d[i] - mean; ss += x * x; }
    return std::sqrt(ss / d.size());
}
double seq_min(const Vec& d) { double m = d[0]; for (size_t i = 1; i < d.size(); ++i) if (d[i] < m) m = d[i]; return m; }
double seq_max(const Vec& d) { double m = d[0]; for (size_t i = 1; i < d.size(); ++i) if (d[i] > m) m = d[i]; return m; }


double atomic_iter_mean(const Vec& d) {
    const long n = (long)d.size();
    double sum = 0.0;                                   
    #pragma omp parallel for schedule(static)
    for (long i = 0; i < n; ++i) {
        #pragma omp atomic
        sum += d[i];                                    
    }
    return sum / n;
}
double atomic_iter_std(const Vec& d) {
    const long n = (long)d.size();
    double mean = atomic_iter_mean(d);                  
    double ss = 0.0;                                    
    #pragma omp parallel for schedule(static)
    for (long i = 0; i < n; ++i) {
        double x = d[i] - mean;                         
        #pragma omp atomic
        ss += x * x;                                    
    }
    return std::sqrt(ss / n);
}

double atomic_min(const Vec& d) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel
    {
        double local = INF;                             
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) if (d[i] < local) local = d[i];
        #pragma omp critical
        { if (local < mn) mn = local; }
    }
    return mn;
}
double atomic_max(const Vec& d) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel
    {
        double local = -INF;
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) if (d[i] > local) local = d[i];
        #pragma omp critical
        { if (local > mx) mx = local; }
    }
    return mx;
}


double atomic_thread_mean(const Vec& d) {
    const long n = (long)d.size();
    double sum = 0.0;                                  
    #pragma omp parallel
    {
        double local = 0.0;                             
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) local += d[i];
        #pragma omp atomic
        sum += local;                                   
    }
    return sum / n;
}
double atomic_thread_std(const Vec& d) {
    const long n = (long)d.size();
    double mean = atomic_thread_mean(d);
    double ss = 0.0;
    #pragma omp parallel
    {
        double local = 0.0;
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) { double x = d[i] - mean; local += x * x; }
        #pragma omp atomic
        ss += local;
    }
    return std::sqrt(ss / n);
}

double red_mean(const Vec& d) {
    const long n = (long)d.size();
    double sum = 0.0;
    #pragma omp parallel for schedule(static) reduction(+:sum)
    for (long i = 0; i < n; ++i) sum += d[i];
    return sum / n;
}
double red_std(const Vec& d) {
    const long n = (long)d.size();
    double mean = red_mean(d);                          
    double ss = 0.0;
    #pragma omp parallel for schedule(static) reduction(+:ss)
    for (long i = 0; i < n; ++i) { double x = d[i] - mean; ss += x * x; }   
    return std::sqrt(ss / n);
}
double red_min(const Vec& d) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel for schedule(static) reduction(min:mn)
    for (long i = 0; i < n; ++i) if (d[i] < mn) mn = d[i];
    return mn;
}
double red_max(const Vec& d) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel for schedule(static) reduction(max:mx)
    for (long i = 0; i < n; ++i) if (d[i] > mx) mx = d[i];
    return mx;
}


enum Version { SEQ, ATOMIC_ITER, ATOMIC_THREAD, REDUCTION };
static const char* NAMES[] = {"Sequential (two-pass)", "Atomic - per iteration",
                              "Atomic - per thread", "Reduction"};

Stats run_once(Version v, const Vec& d, Times& t) {
    Stats s{};
    double t0 = omp_get_wtime();
    switch (v) {
        case SEQ:           s.mean = seq_mean(d); break;
        case ATOMIC_ITER:   s.mean = atomic_iter_mean(d); break;
        case ATOMIC_THREAD: s.mean = atomic_thread_mean(d); break;
        case REDUCTION:     s.mean = red_mean(d); break;
    }
    double t1 = omp_get_wtime();
    switch (v) {
        case SEQ:           s.sd = seq_std(d); break;
        case ATOMIC_ITER:   s.sd = atomic_iter_std(d); break;
        case ATOMIC_THREAD: s.sd = atomic_thread_std(d); break;
        case REDUCTION:     s.sd = red_std(d); break;
    }
    double t2 = omp_get_wtime();
    switch (v) {
        case SEQ:           s.mn = seq_min(d); break;
        case ATOMIC_ITER:
        case ATOMIC_THREAD: s.mn = atomic_min(d); break;
        case REDUCTION:     s.mn = red_min(d); break;
    }
    double t3 = omp_get_wtime();
    switch (v) {
        case SEQ:           s.mx = seq_max(d); break;
        case ATOMIC_ITER:
        case ATOMIC_THREAD: s.mx = atomic_max(d); break;
        case REDUCTION:     s.mx = red_max(d); break;
    }
    double t4 = omp_get_wtime();
    t = {t1 - t0, t2 - t1, t3 - t2, t4 - t3, t4 - t0};
    return s;
}

bool correct(const Stats& s, const Stats& r) {
    auto close = [](double a, double b) { return std::fabs(a - b) <= 1e-9 * std::fabs(b); };
    return close(s.mean, r.mean) && close(s.sd, r.sd) && s.mn == r.mn && s.mx == r.mx;
}

Vec make_data(size_t N, unsigned long long seed) {       
    std::mt19937_64 gen(seed);
    std::uniform_real_distribution<double> dist(0.0, 1000.0);
    Vec data(N);
    for (size_t i = 0; i < N; ++i) data[i] = dist(gen);
    return data;
}

void benchmark(const Vec& d, int reps, const std::vector<Version>& versions, FILE* csv) {
    const int threads_list[] = {1, 2, 4, 8};


    Times tt; Stats ref = run_once(SEQ, d, tt);         
    Times seq_avg{0, 0, 0, 0, 0};
    for (int r = 0; r < reps; ++r) {
        run_once(SEQ, d, tt);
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
            run_once(v, d, tt);                          
            Times avg{0, 0, 0, 0, 0};
            bool ok = true; Stats last{};
            for (int r = 0; r < reps; ++r) {
                last = run_once(v, d, tt);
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
}

int main(int argc, char** argv) {
    size_t N      = (argc > 1) ? std::strtoull(argv[1], nullptr, 10) : 100000000ULL;
    int reps      = (argc > 2) ? std::atoi(argv[2]) : 5;
    unsigned long long seed = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 42ULL;
    size_t N_iter = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 10000000ULL;

    std::printf("Student 5 - Reduction / Atomic synchronisation (OpenMP)\n");
    std::printf("Logical processors available: %d | seed = %llu\n", omp_get_num_procs(), seed);

    FILE* csv = std::fopen("atomic_reduction_results.csv", "w");
    if (!csv) { std::printf("Cannot create atomic_reduction_results.csv\n"); return 1; }
    std::fprintf(csv, "N,version,threads,correct,mean_s,std_s,min_s,max_s,total_s,speedup,"
                      "out_mean,out_std,out_min,out_max\n");

    { Vec d = make_data(N, seed); benchmark(d, reps, {ATOMIC_THREAD, REDUCTION}, csv); }
    // Per-iteration atomic (slow) on N_iter
    if (N_iter > 0) { Vec d = make_data(N_iter, seed); benchmark(d, reps, {ATOMIC_ITER}, csv); }

    std::fclose(csv);
    std::printf("\nSaved: atomic_reduction_results.csv\n");
    return 0;
}

// ============================================================================
// ARTI 503 - Assignment 2 / Stage 3 - Group 1
// Scalability: speed-up and efficiency of all synchronised versions
//
// For each input size N (default: 1 million, 10 million and 100 million values)
// it runs lock, critical, atomic (per thread) and reduction with 1, 2, 4 and 8
// threads, then the slow per-iteration versions once on N_per_iteration.
// For each run it checks the results against the sequential reference and
// computes:
//   speed-up    S(p) = T_seq / T(p)
//   efficiency  E(p) = S(p) / p * 100%
//   relative    S_rel(p) = T(1 thread) / T(p)
// It also times the median: the sequential median (std::nth_element) is the
// baseline, and the parallel median (histogram-based selection, par_median)
// runs with 1, 2, 4 and 8 threads and must return exactly the same value.
//
// Same dataset as src/sequential/stats_seq.cpp: uniform [0, 1000), mt19937_64, seed 42.
//
// Build:  g++ -O2 -std=c++17 -fopenmp stats_speedup.cpp -o stats_speedup
// Run:    ./stats_speedup [sizes] [reps] [seed] [N_per_iteration] [--name=machine]
//         sizes: "all" (default = 1000000,10000000,100000000), one N, or a list
//                such as 1000000,10000000
//         defaults: reps = 5, seed = 42, N_per_iteration = 10000000
//         --name=intel_i7 saves the file as speedup_results_intel_i7.csv
// Examples:
//         ./stats_speedup --name=intel_i7                  (all sizes, recommended)
//         ./stats_speedup 1000000,10000000 3 --name=test   (quick test)
// Output: console tables + speedup_results[_name].csv (all sizes in one file;
//         the column median_s on the sequential row is the sequential median
//         time; the "Median - parallel (histogram)" rows hold the parallel
//         median time, speed-up and efficiency)
// ============================================================================
#include <omp.h>

#include <algorithm>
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

enum Sync { LOCK, CRITICAL, ATOMIC };

// ----------------------------------------------------------------------------
// Sequential reference
// ----------------------------------------------------------------------------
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

// Median of a copy (population median; average of the two middle values if N is even).
double seq_median_inplace(Vec& c) {
    const size_t n = c.size(), mid = n / 2;
    std::nth_element(c.begin(), c.begin() + mid, c.end());
    double hi = c[mid];
    if (n % 2 == 1) return hi;
    double lo = *std::max_element(c.begin(), c.begin() + mid);
    return 0.5 * (lo + hi);
}

// ----------------------------------------------------------------------------
// Parallel median: histogram-based selection (exact, same value as above)
//   1) parallel min and max (reduction)
//   2) every thread counts its values in a PRIVATE histogram of B buckets;
//      the private histograms are then added bucket by bucket, each thread
//      owning a range of buckets -> no shared writes, no lock/critical/atomic
//   3) a prefix sum over the B counts finds the bucket holding rank n/2
//      (and n/2 - 1 when n is even)
//   4) the values of that bucket (about n/B of them) are gathered in parallel
//      and std::nth_element runs on this small set only
// The data are only read, so no copy of the vector is needed.
// ----------------------------------------------------------------------------
static const int MED_BUCKETS = 65536;

double par_median(const Vec& d) {
    const long n = (long)d.size();
    double mn = INF, mx = -INF;
    #pragma omp parallel for schedule(static) reduction(min:mn) reduction(max:mx)
    for (long i = 0; i < n; ++i) { if (d[i] < mn) mn = d[i]; if (d[i] > mx) mx = d[i]; }
    if (mn == mx) return mn;

    const int B = MED_BUCKETS;
    const double scale = B / (mx - mn);
    // monotonic: a larger value never lands in a smaller bucket, so ranks are kept
    auto bucket = [=](double x) { int b = (int)((x - mn) * scale); return b < B ? b : B - 1; };

    const int T = omp_get_max_threads();
    std::vector<long> hist((size_t)T * B, 0), cnt(B, 0);
    #pragma omp parallel
    {
        long* h = &hist[(size_t)omp_get_thread_num() * B];       // this thread's histogram
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) h[bucket(d[i])]++;
        #pragma omp for schedule(static)                         // combine (implicit barrier above)
        for (int b = 0; b < B; ++b) {
            long s = 0;
            for (int t = 0; t < T; ++t) s += hist[(size_t)t * B + b];
            cnt[b] = s;
        }
    }

    const long k_hi = n / 2, k_lo = (n % 2 == 0) ? n / 2 - 1 : k_hi;
    long before = 0, before_lo = 0;
    int b_lo = -1, b_hi = B - 1;
    for (int b = 0; b < B; ++b) {
        if (b_lo < 0 && before + cnt[b] > k_lo) { b_lo = b; before_lo = before; }
        if (before + cnt[b] > k_hi) { b_hi = b; break; }
        before += cnt[b];
    }

    Vec g;                                                       // values of buckets b_lo..b_hi
    #pragma omp parallel
    {
        Vec local;
        #pragma omp for schedule(static) nowait
        for (long i = 0; i < n; ++i) {
            int b = bucket(d[i]);
            if (b >= b_lo && b <= b_hi) local.push_back(d[i]);
        }
        #pragma omp critical                                     // once per thread
        g.insert(g.end(), local.begin(), local.end());
    }

    const long r_hi = k_hi - before_lo, r_lo = k_lo - before_lo;
    std::nth_element(g.begin(), g.begin() + r_hi, g.end());
    double hi = g[r_hi];
    if (r_lo == r_hi) return hi;
    double lo = *std::max_element(g.begin(), g.begin() + r_hi);
    return 0.5 * (lo + hi);
}

// ----------------------------------------------------------------------------
// Protected updates of a shared variable
// ----------------------------------------------------------------------------
inline void add_shared(double& s, double v, Sync m, omp_lock_t* lk) {
    if (m == LOCK) {
        omp_set_lock(lk); s += v; omp_unset_lock(lk);
    } else if (m == CRITICAL) {
        #pragma omp critical
        s += v;
    } else {
        #pragma omp atomic
        s += v;
    }
}
// omp atomic has no portable min/max update, so ATOMIC falls back to critical here.
inline void min_shared(double& s, double v, Sync m, omp_lock_t* lk) {
    if (m == LOCK) {
        omp_set_lock(lk); if (v < s) s = v; omp_unset_lock(lk);
    } else {
        #pragma omp critical
        { if (v < s) s = v; }
    }
}
inline void max_shared(double& s, double v, Sync m, omp_lock_t* lk) {
    if (m == LOCK) {
        omp_set_lock(lk); if (v > s) s = v; omp_unset_lock(lk);
    } else {
        #pragma omp critical
        { if (v > s) s = v; }
    }
}

// ----------------------------------------------------------------------------
// PER THREAD: private local value, one protected update per thread
// ----------------------------------------------------------------------------
double thread_mean(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double sum = 0.0;
    #pragma omp parallel
    {
        double local = 0.0;
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) local += d[i];
        add_shared(sum, local, m, lk);
    }
    return sum / n;
}
double thread_std(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double mean = thread_mean(d, m, lk), ss = 0.0;
    #pragma omp parallel
    {
        double local = 0.0;
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) { double x = d[i] - mean; local += x * x; }
        add_shared(ss, local, m, lk);
    }
    return std::sqrt(ss / n);
}
double thread_min(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel
    {
        double local = INF;
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) if (d[i] < local) local = d[i];
        min_shared(mn, local, m, lk);
    }
    return mn;
}
double thread_max(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel
    {
        double local = -INF;
        #pragma omp for schedule(static)
        for (long i = 0; i < n; ++i) if (d[i] > local) local = d[i];
        max_shared(mx, local, m, lk);
    }
    return mx;
}

// ----------------------------------------------------------------------------
// PER ITERATION: protected update on EVERY element (very slow)
// ----------------------------------------------------------------------------
double iter_mean(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double sum = 0.0;
    #pragma omp parallel for schedule(static)
    for (long i = 0; i < n; ++i) add_shared(sum, d[i], m, lk);
    return sum / n;
}
double iter_std(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double mean = iter_mean(d, m, lk), ss = 0.0;
    #pragma omp parallel for schedule(static)
    for (long i = 0; i < n; ++i) { double x = d[i] - mean; add_shared(ss, x * x, m, lk); }
    return std::sqrt(ss / n);
}
double iter_min(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double mn = INF;
    #pragma omp parallel for schedule(static)
    for (long i = 0; i < n; ++i) min_shared(mn, d[i], m, lk);
    return mn;
}
double iter_max(const Vec& d, Sync m, omp_lock_t* lk) {
    const long n = (long)d.size();
    double mx = -INF;
    #pragma omp parallel for schedule(static)
    for (long i = 0; i < n; ++i) max_shared(mx, d[i], m, lk);
    return mx;
}

// ----------------------------------------------------------------------------
// REDUCTION
// ----------------------------------------------------------------------------
double red_mean(const Vec& d) {
    const long n = (long)d.size();
    double sum = 0.0;
    #pragma omp parallel for schedule(static) reduction(+:sum)
    for (long i = 0; i < n; ++i) sum += d[i];
    return sum / n;
}
double red_std(const Vec& d) {
    const long n = (long)d.size();
    double mean = red_mean(d), ss = 0.0;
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

// ----------------------------------------------------------------------------
// Harness
// ----------------------------------------------------------------------------
enum Version { SEQ, LOCK_THREAD, CRIT_THREAD, ATOMIC_THREAD, REDUCTION,
               LOCK_ITER, CRIT_ITER, ATOMIC_ITER };
static const char* NAMES[] = {"Sequential (two-pass)", "Lock - per thread", "Critical - per thread",
                              "Atomic - per thread", "Reduction", "Lock - per iteration",
                              "Critical - per iteration", "Atomic - per iteration"};

static Sync sync_of(Version v) {
    switch (v) {
        case LOCK_THREAD: case LOCK_ITER: return LOCK;
        case CRIT_THREAD: case CRIT_ITER: return CRITICAL;
        default: return ATOMIC;
    }
}
static bool is_iter(Version v) { return v == LOCK_ITER || v == CRIT_ITER || v == ATOMIC_ITER; }

// run_stat: s = 0 mean, 1 std, 2 min, 3 max
double run_stat(int s, Version v, const Vec& d, omp_lock_t* lk) {
    if (v == SEQ) {
        switch (s) { case 0: return seq_mean(d); case 1: return seq_std(d);
                     case 2: return seq_min(d);  default: return seq_max(d); }
    }
    if (v == REDUCTION) {
        switch (s) { case 0: return red_mean(d); case 1: return red_std(d);
                     case 2: return red_min(d);  default: return red_max(d); }
    }
    Sync m = sync_of(v);
    if (is_iter(v)) {
        switch (s) { case 0: return iter_mean(d, m, lk); case 1: return iter_std(d, m, lk);
                     case 2: return iter_min(d, m, lk);  default: return iter_max(d, m, lk); }
    }
    switch (s) { case 0: return thread_mean(d, m, lk); case 1: return thread_std(d, m, lk);
                 case 2: return thread_min(d, m, lk);  default: return thread_max(d, m, lk); }
}

Stats run_once(Version v, const Vec& d, omp_lock_t* lk, Times& t) {
    double t0 = omp_get_wtime();
    Stats s{};
    s.mean = run_stat(0, v, d, lk); double t1 = omp_get_wtime();
    s.sd   = run_stat(1, v, d, lk); double t2 = omp_get_wtime();
    s.mn   = run_stat(2, v, d, lk); double t3 = omp_get_wtime();
    s.mx   = run_stat(3, v, d, lk); double t4 = omp_get_wtime();
    t = {t1 - t0, t2 - t1, t3 - t2, t4 - t3, t4 - t0};
    return s;
}

// Mean/std: parallel summation changes the order of additions, so the last digits can
// differ (rounding, not a race) -> relative tolerance 1e-9. Min/max must match exactly.
bool correct(const Stats& s, const Stats& r) {
    auto close = [](double a, double b) { return std::fabs(a - b) <= 1e-9 * std::fabs(b); };
    return close(s.mean, r.mean) && close(s.sd, r.sd) && s.mn == r.mn && s.mx == r.mx;
}

Vec make_data(size_t N, unsigned long long seed) {      // same dataset as the other programs
    std::mt19937_64 gen(seed);
    std::uniform_real_distribution<double> dist(0.0, 1000.0);
    Vec data(N);
    for (size_t i = 0; i < N; ++i) data[i] = dist(gen);
    return data;
}

struct Row {
    size_t N; Version v; int threads; bool ok;
    Times t; double sp, eff, sp_rel, eff_rel;
};
static std::vector<Row> g_rows;

void add_avg(Times& a, const Times& t, int reps) {
    a.mean += t.mean / reps; a.sd += t.sd / reps; a.mn += t.mn / reps;
    a.mx += t.mx / reps;     a.total += t.total / reps;
}

void benchmark(const Vec& d, int reps, const std::vector<Version>& versions, FILE* csv,
               bool time_median) {
    const int threads_list[] = {1, 2, 4, 8};
    omp_lock_t lock; omp_init_lock(&lock);

    // Sequential reference values and baseline on this N (first run = warm-up)
    Times tt; Stats ref = run_once(SEQ, d, &lock, tt);
    Times seq{0, 0, 0, 0, 0};
    for (int r = 0; r < reps; ++r) { run_once(SEQ, d, &lock, tt); add_avg(seq, tt, reps); }

    std::printf("\n=== N = %zu, reps = %d ===\n", d.size(), reps);
    std::printf("Reference: mean=%.6f std=%.6f min=%.6f max=%.6f\n", ref.mean, ref.sd, ref.mn, ref.mx);
    std::printf("Sequential baseline T_seq (mean+std+min+max) = %.6f s\n", seq.total);
    std::printf("  mean %.6f | std %.6f | min %.6f | max %.6f\n", seq.mean, seq.sd, seq.mn, seq.mx);

    double tmed = 0.0, med = 0.0;
    if (time_median) {                                   // sequential median = baseline
        Vec c = d;
        for (int r = 0; r < reps; ++r) {
            c = d;                                       // copy not timed
            double a = omp_get_wtime(); med = seq_median_inplace(c);
            tmed += (omp_get_wtime() - a) / reps;
        }
        std::printf("  median %.6f s (value %.6f)  -> total incl. median %.6f s\n",
                    tmed, med, seq.total + tmed);
    }

    std::printf("\n%-26s %3s %7s %11s %9s %11s %9s %11s\n", "Version", "p", "Correct",
                "Total(s)", "Speedup", "Effic.(%)", "S_rel", "E_rel(%)");
    std::printf("%-26s %3d %7s %11.6f %9.3f %11.2f %9s %11s\n", NAMES[SEQ], 1, "Yes",
                seq.total, 1.0, 100.0, "-", "-");
    std::fprintf(csv, "%zu,%s,1,Yes,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.2f,,,", d.size(), NAMES[SEQ],
                 seq.mean, seq.sd, seq.mn, seq.mx, seq.total, 1.0, 100.0);
    if (time_median) std::fprintf(csv, "%.6f", tmed);
    std::fprintf(csv, "\n");

    for (Version v : versions) {
        double t1 = 0.0;                                 // total with 1 thread (relative baseline)
        for (int p : threads_list) {
            omp_set_num_threads(p);
            run_once(v, d, &lock, tt);                   // warm-up for this thread count
            Times avg{0, 0, 0, 0, 0}; bool ok = true;
            for (int r = 0; r < reps; ++r) {
                Stats s = run_once(v, d, &lock, tt);
                ok = ok && correct(s, ref);
                add_avg(avg, tt, reps);
            }
            if (p == 1) t1 = avg.total;
            Row row{d.size(), v, p, ok, avg, seq.total / avg.total, 0, t1 / avg.total, 0};
            row.eff = 100.0 * row.sp / p;
            row.eff_rel = 100.0 * row.sp_rel / p;
            g_rows.push_back(row);
            std::printf("%-26s %3d %7s %11.6f %9.3f %11.2f %9.3f %11.2f\n", NAMES[v], p,
                        ok ? "Yes" : "NO", avg.total, row.sp, row.eff, row.sp_rel, row.eff_rel);
            std::fprintf(csv, "%zu,%s,%d,%s,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.2f,%.6f,%.2f,\n", d.size(),
                         NAMES[v], p, ok ? "Yes" : "No", avg.mean, avg.sd, avg.mn, avg.mx, avg.total,
                         row.sp, row.eff, row.sp_rel, row.eff_rel);
            std::fflush(stdout); std::fflush(csv);
        }
    }

    if (time_median) {   // parallel median vs sequential median (exact match required)
        const char* MED = "Median - parallel (histogram)";
        double t1 = 0.0;
        std::printf("\n%-30s %3s %7s %11s %9s %11s %9s %11s\n", "Median", "p", "Correct",
                    "Time(s)", "Speedup", "Effic.(%)", "S_rel", "E_rel(%)");
        std::printf("%-30s %3d %7s %11.6f %9.3f %11.2f %9s %11s\n", "Median - sequential", 1, "Yes",
                    tmed, 1.0, 100.0, "-", "-");
        for (int p : threads_list) {
            omp_set_num_threads(p);
            par_median(d);                               // warm-up for this thread count
            double avg = 0.0; bool ok = true;
            for (int r = 0; r < reps; ++r) {
                double a = omp_get_wtime(); double m = par_median(d);
                avg += (omp_get_wtime() - a) / reps;
                ok = ok && (m == med);
            }
            if (p == 1) t1 = avg;
            double sp = tmed / avg, sp_rel = t1 / avg;
            std::printf("%-30s %3d %7s %11.6f %9.3f %11.2f %9.3f %11.2f\n", MED, p, ok ? "Yes" : "NO",
                        avg, sp, 100.0 * sp / p, sp_rel, 100.0 * sp_rel / p);
            std::fprintf(csv, "%zu,%s,%d,%s,,,,,%.6f,%.6f,%.2f,%.6f,%.2f,%.6f\n", d.size(), MED, p,
                         ok ? "Yes" : "No", avg, sp, 100.0 * sp / p, sp_rel, 100.0 * sp_rel / p, avg);
            std::fflush(stdout); std::fflush(csv);
        }
    }
    omp_destroy_lock(&lock);
}

// Table 11 layout (absolute speed-up, main N only)
void print_table11(size_t N) {
    auto find = [&](Version v, int p) -> const Row* {
        for (const Row& r : g_rows) if (r.N == N && r.v == v && r.threads == p) return &r;
        return nullptr;
    };
    std::printf("\n=== Table 11 (absolute speed-up, N = %zu) ===\n", N);
    std::printf("%-26s %3s  %-18s %-20s\n", "Version", "p", "Speed-up", "Efficiency");
    const int ps[] = {2, 4, 8};
    for (int p : ps) {
        const Row* c = find(CRIT_THREAD, p); const Row* l = find(LOCK_THREAD, p);
        if (c && l) {
            char sp[40], ef[40];
            std::snprintf(sp, sizeof sp, "%.2f / %.2f", c->sp, l->sp);
            std::snprintf(ef, sizeof ef, "%.1f%% / %.1f%%", c->eff, l->eff);
            std::printf("%-26s %3d  %-18s %-20s\n", "Critical / lock", p, sp, ef);
        }
    }
    for (Version v : {ATOMIC_THREAD, REDUCTION})
        for (int p : ps) {
            const Row* r = find(v, p);
            if (!r) continue;
            char sp[40], ef[40];
            std::snprintf(sp, sizeof sp, "%.2f", r->sp);
            std::snprintf(ef, sizeof ef, "%.1f%%", r->eff);
            std::printf("%-26s %3d  %-18s %-20s\n", NAMES[v], p, sp, ef);
        }
}

// "all" -> default sizes; otherwise one N or a comma-separated list
std::vector<size_t> parse_sizes(const std::string& arg) {
    if (arg == "all") return {1000000ULL, 10000000ULL, 100000000ULL};
    std::vector<size_t> out;
    size_t start = 0;
    while (start <= arg.size()) {
        size_t comma = arg.find(',', start);
        std::string part = arg.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        if (!part.empty()) out.push_back(std::strtoull(part.c_str(), nullptr, 10));
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return out;
}

int main(int argc, char** argv) {
    // optional --name=machine anywhere; the other arguments are positional
    std::string name;
    std::vector<std::string> pos;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a.rfind("--name=", 0) == 0) name = a.substr(7);
        else pos.push_back(a);
    }
    std::vector<size_t> sizes = parse_sizes(pos.size() > 0 ? pos[0] : "all");
    int reps      = (pos.size() > 1) ? std::atoi(pos[1].c_str()) : 5;
    unsigned long long seed = (pos.size() > 2) ? std::strtoull(pos[2].c_str(), nullptr, 10) : 42ULL;
    size_t N_iter = (pos.size() > 3) ? std::strtoull(pos[3].c_str(), nullptr, 10) : 10000000ULL;
    if (reps < 1) reps = 1;
    if (sizes.empty()) { std::printf("No valid input size given.\n"); return 1; }
    std::sort(sizes.begin(), sizes.end());
    if (N_iter > sizes.back()) N_iter = sizes.back();

    std::printf("Speed-up / efficiency benchmark (OpenMP)\n");
    std::printf("Logical processors available: %d | seed = %llu | max threads = %d\n",
                omp_get_num_procs(), seed, omp_get_max_threads());
    std::printf("Input sizes:");
    for (size_t n : sizes) std::printf(" %zu", n);
    std::printf(" | reps = %d | per-iteration size = %zu\n", reps, N_iter);
    std::printf("Note: efficiency at p > physical cores is limited by the hardware.\n");

    const std::string file = name.empty() ? "speedup_results.csv" : "speedup_results_" + name + ".csv";
    FILE* csv = std::fopen(file.c_str(), "w");
    if (!csv) { std::printf("Cannot create %s\n", file.c_str()); return 1; }
    std::fprintf(csv, "N,version,threads,correct,mean_s,std_s,min_s,max_s,total_s,"
                      "speedup,efficiency_pct,speedup_rel,efficiency_rel_pct,median_s\n");

    for (size_t N : sizes) {   // per-thread + reduction on every input size
        Vec d = make_data(N, seed);
        benchmark(d, reps, {LOCK_THREAD, CRIT_THREAD, ATOMIC_THREAD, REDUCTION}, csv, true);
        print_table11(N);
    }

    if (N_iter > 0) {   // per-iteration versions (very slow) on a smaller size, once
        Vec d = make_data(N_iter, seed);
        benchmark(d, reps, {LOCK_ITER, CRIT_ITER, ATOMIC_ITER}, csv, false);
    }

    std::fclose(csv);
    std::printf("\nSaved: %s\n", file.c_str());
    return 0;
}

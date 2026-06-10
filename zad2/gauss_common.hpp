#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdint>
#include <chrono>
#include <vector>
#include <random>
#include <algorithm>

#if defined(__linux__)
#include <unistd.h>
#include <sched.h>
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#endif

#define IDX(i, j, n) ((size_t)(j) + (size_t)(i) * (size_t)(n))

inline void gen_system(int n, double* A, double* b, double* xtrue, unsigned seed = 1) {
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> dist(-1.0, 1.0);
    for (size_t t = 0; t < (size_t)n * n; ++t) A[t] = dist(rng);
    for (int i = 0; i < n; ++i) {
        double s = 0.0;
        for (int j = 0; j < n; ++j) s += std::fabs(A[IDX(i, j, n)]);
        A[IDX(i, i, n)] = s + 1.0;
    }
    for (int i = 0; i < n; ++i) xtrue[i] = dist(rng);
    for (int i = 0; i < n; ++i) {
        double s = 0.0;
        for (int j = 0; j < n; ++j) s += A[IDX(i, j, n)] * xtrue[j];
        b[i] = s;
    }
}

inline double flops_factor_update(int n) {
    double dn = (double)n;
    return dn * (dn - 1.0) * (2.0 * dn - 1.0) / 3.0;
}

inline double flops_factor_full(int n) {
    double dn = (double)n;
    return flops_factor_update(n) + dn * (dn - 1.0) / 2.0;
}

inline double flops_solve(int n) {
    double dn = (double)n;
    return 2.0 * dn * dn;
}

inline void lu_solve(const double* LU, int n, const double* b, double* x) {
    std::vector<double> y(n);
    for (int i = 0; i < n; ++i) {
        double s = b[i];
        for (int j = 0; j < i; ++j) s -= LU[IDX(i, j, n)] * y[j];
        y[i] = s;
    }
    for (int i = n - 1; i >= 0; --i) {
        double s = y[i];
        for (int j = i + 1; j < n; ++j) s -= LU[IDX(i, j, n)] * x[j];
        x[i] = s / LU[IDX(i, i, n)];
    }
}

inline double rel_residual(const double* Aorig, int n, const double* x, const double* b) {
    double num = 0.0, den = 0.0;
    for (int i = 0; i < n; ++i) {
        double s = 0.0;
        for (int j = 0; j < n; ++j) s += Aorig[IDX(i, j, n)] * x[j];
        double r = s - b[i];
        num += r * r;
        den += b[i] * b[i];
    }
    return std::sqrt(num / (den > 0 ? den : 1.0));
}
inline double max_abs_err(const double* x, const double* xt, int n) {
    double m = 0.0;
    for (int i = 0; i < n; ++i) m = std::max(m, std::fabs(x[i] - xt[i]));
    return m;
}

struct HwCounters {
    long long cycles = 0, instr = 0;
    long long fp_scalar = 0, fp128 = 0, fp256 = 0;
};

#if defined(__linux__)
class PerfProbe {
    int fds[5];
    bool ok_ = false;
    static int pmu_type(const char* name) {
        char p[256];
        std::snprintf(p, sizeof p, "/sys/bus/event_source/devices/%s/type", name);
        FILE* f = std::fopen(p, "r");
        if (!f) return -1;
        int t = -1;
        if (std::fscanf(f, "%d", &t) != 1) t = -1;
        std::fclose(f);
        return t;
    }
    long open_one(int type, unsigned long long cfg) {
        struct perf_event_attr a;
        std::memset(&a, 0, sizeof a);
        a.type = type;
        a.size = sizeof a;
        a.config = cfg;
        a.disabled = 1;
        a.exclude_kernel = 1;
        a.exclude_hv = 1;
        return syscall(__NR_perf_event_open, &a, 0, -1, -1, 0);
    }
public:
    PerfProbe() {
        for (int i = 0; i < 5; ++i) fds[i] = -1;
        int core = pmu_type("cpu_core");
        if (core < 0) core = PERF_TYPE_RAW;

        unsigned long long cfg[5] = {
            0x3c, 0xc0,
            0xc7 | (0x01ULL << 8), 0xc7 | (0x04ULL << 8), 0xc7 | (0x10ULL << 8)
        };
        bool all = true;
        for (int i = 0; i < 5; ++i) {
            fds[i] = (int)open_one(core, cfg[i]);
            if (fds[i] < 0) all = false;
        }
        ok_ = all;
    }
    ~PerfProbe() { for (int i = 0; i < 5; ++i) if (fds[i] >= 0) close(fds[i]); }
    bool ok() const { return ok_; }
    void start() {
        if (!ok_) return;
        for (int i = 0; i < 5; ++i) { ioctl(fds[i], PERF_EVENT_IOC_RESET, 0); }
        for (int i = 0; i < 5; ++i) { ioctl(fds[i], PERF_EVENT_IOC_ENABLE, 0); }
    }
    void stop(HwCounters& c) {
        if (!ok_) return;
        for (int i = 0; i < 5; ++i) ioctl(fds[i], PERF_EVENT_IOC_DISABLE, 0);
        long long v[5] = {0,0,0,0,0};
        for (int i = 0; i < 5; ++i) { if (read(fds[i], &v[i], sizeof(long long)) != sizeof(long long)) v[i] = 0; }
        c.cycles = v[0]; c.instr = v[1];
        c.fp_scalar = v[2]; c.fp128 = v[3]; c.fp256 = v[4];
    }
};
inline void pin_to_cpu(int cpu) {
    if (getenv("GAUSS_NOPIN")) return;
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    sched_setaffinity(0, sizeof(set), &set);
}
#else
class PerfProbe { public: bool ok() const { return false; } void start() {} void stop(HwCounters&) {} };
inline void pin_to_cpu(int) {}
#endif

inline double wall_seconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

typedef void (*factorize_fn)(double*, int);

inline int gauss_run(const char* version, factorize_fn fac, int uses_fma,
                     int argc, const char* argv[]) {
    if (argc < 2) { std::fprintf(stderr, "uzycie: %s <n> [reps]\n", argv[0]); return 1; }
    int n = std::atoi(argv[1]);
    int reps = (argc >= 3) ? std::atoi(argv[2]) : 1;
    if (reps < 1) reps = 1;
    pin_to_cpu(0);

    std::vector<double> Aorig((size_t)n * n), A((size_t)n * n);
    std::vector<double> b(n), xtrue(n), x(n);
    gen_system(n, Aorig.data(), b.data(), xtrue.data());

    PerfProbe probe;
    std::vector<double> times;
    times.reserve(reps);
    double best_t = 1e300;
    HwCounters best_c;
    double t_solve = 0.0, residual = 0.0, maxerr = 0.0, checksum = 0.0;

    for (int r = 0; r < reps; ++r) {
        std::memcpy(A.data(), Aorig.data(), sizeof(double) * (size_t)n * n);
        probe.start();
        double t0 = wall_seconds();
        fac(A.data(), n);
        double t1 = wall_seconds();
        HwCounters c;
        probe.stop(c);
        double dt = t1 - t0;
        times.push_back(dt);
        if (dt < best_t) { best_t = dt; best_c = c; }

        if (r == reps - 1) {
            double s0 = wall_seconds();
            lu_solve(A.data(), n, b.data(), x.data());
            t_solve = wall_seconds() - s0;
            residual = rel_residual(Aorig.data(), n, x.data(), b.data());
            maxerr = max_abs_err(x.data(), xtrue.data(), n);
            for (int i = 0; i < n; ++i) checksum += x[i];
        }
    }

    std::vector<double> srt = times;
    std::sort(srt.begin(), srt.end());
    double t_min = srt.front(), t_max = srt.back();
    double t_med = srt[srt.size() / 2];
    double sum = 0.0; for (double t : times) sum += t;
    double t_mean = sum / times.size();
    double var = 0.0; for (double t : times) var += (t - t_mean) * (t - t_mean);
    double t_std = times.size() > 1 ? std::sqrt(var / (times.size() - 1)) : 0.0;

    double gflops_f = flops_factor_update(n) / t_min / 1e9;
    double gflops_full = flops_factor_full(n) / t_min / 1e9;
    double fmeas = 1.0 * best_c.fp_scalar + 2.0 * best_c.fp128 + 4.0 * best_c.fp256;
    double gflops_meas = fmeas > 0 ? fmeas / t_min / 1e9 : 0.0;
    double ipc = best_c.cycles ? (double)best_c.instr / best_c.cycles : 0.0;
    double freq = best_c.cycles ? (best_c.cycles / t_min / 1e9) : 0.0;

    std::printf("%s,%d,%d,%.6e,%.6e,%.6e,%.6e,%.6e,%.4f,%.4f,%.6e,%.3e,%.3e,%.6e,"
                "%lld,%lld,%.3f,%.3f,%lld,%lld,%lld,%.4f,%d\n",
                version, n, reps, t_min, t_med, t_mean, t_max, t_std,
                gflops_f, gflops_full, t_solve, residual, maxerr, checksum,
                best_c.cycles, best_c.instr, ipc, freq,
                best_c.fp_scalar, best_c.fp128, best_c.fp256, gflops_meas, uses_fma);
    std::fflush(stdout);
    return 0;
}

#define GAUSS_MAIN(VERSION, FAC, USES_FMA) \
    int main(int argc, const char* argv[]) { return gauss_run(VERSION, FAC, USES_FMA, argc, argv); }

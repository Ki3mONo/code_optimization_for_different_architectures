#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#include <immintrin.h>
#if defined(__linux__)
#include <sched.h>
#endif

#define IDXF(i, j, n) ((size_t)(j) + (size_t)(i) * (size_t)(n))
static int env_int(const char* k, int d) { const char* v = getenv(k); return v ? atoi(v) : d; }

static void update_kernel_k(int m, int nb, int kb, float* C, int ldc,
                            const float* U, const float* L) {
    int j = 0;
    for (; j + 8 <= nb; j += 8) {
        __m256 u0[64];
        for (int r = 0; r < kb; ++r) u0[r] = _mm256_loadu_ps(U + (size_t)r * nb + j);
        for (int i = 0; i < m; ++i) {
            float* c = C + (size_t)i * ldc + j;
            __m256 c0 = _mm256_loadu_ps(c);
            const float* Li = L + (size_t)i * kb;
            for (int r = 0; r < kb; ++r)
                c0 = _mm256_fnmadd_ps(u0[r], _mm256_set1_ps(Li[r]), c0);
            _mm256_storeu_ps(c, c0);
        }
    }
    for (; j < nb; ++j)
        for (int i = 0; i < m; ++i) {
            float cij = C[(size_t)i * ldc + j];
            const float* Li = L + (size_t)i * kb;
            for (int r = 0; r < kb; ++r) cij -= U[(size_t)r * nb + j] * Li[r];
            C[(size_t)i * ldc + j] = cij;
        }
}

static void factorize(float* A, int n) {
    int MC = env_int("GE_MC", 96), NC = env_int("GE_NC", 256), KC = env_int("GE_KC", 24);
    if (KC > 64) KC = 64;
    std::vector<float> Lpan((size_t)n * KC), Upan((size_t)KC * NC);
    for (int k0 = 0; k0 < n; k0 += KC) {
        int kb = (KC < n - k0) ? KC : n - k0, kend = k0 + kb;
        for (int k = k0; k < kend; ++k) {
            float inv = 1.0f / A[IDXF(k, k, n)];
            for (int i = k + 1; i < n; ++i) A[IDXF(i, k, n)] *= inv;
            for (int j = k + 1; j < kend; ++j) {
                float pj = A[IDXF(k, j, n)];
                for (int i = k + 1; i < n; ++i) A[IDXF(i, j, n)] -= A[IDXF(i, k, n)] * pj;
            }
        }
        if (kend >= n) break;
        int trows = n - kend;
        for (int i = 0; i < trows; ++i)
            for (int r = 0; r < kb; ++r)
                Lpan[(size_t)i * kb + r] = A[IDXF(kend + i, k0 + r, n)];
        for (int jj = kend; jj < n; jj += NC) {
            int nb = (NC < n - jj) ? NC : n - jj;
            for (int r = 0; r < kb; ++r)
                for (int j = 0; j < nb; ++j)
                    Upan[(size_t)r * nb + j] = A[IDXF(k0 + r, jj + j, n)];
            for (int ii = kend; ii < n; ii += MC) {
                int mb = (MC < n - ii) ? MC : n - ii;
                update_kernel_k(mb, nb, kb, &A[IDXF(ii, jj, n)], n,
                                Upan.data(), Lpan.data() + (size_t)(ii - kend) * kb);
            }
        }
    }
}

static double wall() { using namespace std::chrono; return duration<double>(steady_clock::now().time_since_epoch()).count(); }

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "uzycie: %s n [reps]\n", argv[0]); return 1; }
    int n = atoi(argv[1]), reps = argc >= 3 ? atoi(argv[2]) : 1;
#if defined(__linux__)
    if (!getenv("GAUSS_NOPIN")) { cpu_set_t s; CPU_ZERO(&s); CPU_SET(0, &s); sched_setaffinity(0, sizeof(s), &s); }
#endif
    std::mt19937_64 rng(1);
    std::uniform_real_distribution<float> d(-1.f, 1.f);
    std::vector<float> A0((size_t)n * n), A((size_t)n * n), b(n), xt(n), x(n), y(n);
    for (size_t t = 0; t < (size_t)n * n; ++t) A0[t] = d(rng);
    for (int i = 0; i < n; ++i) { float s = 0; for (int j = 0; j < n; ++j) s += std::fabs(A0[IDXF(i, j, n)]); A0[IDXF(i, i, n)] = s + 1.f; }
    for (int i = 0; i < n; ++i) xt[i] = d(rng);
    for (int i = 0; i < n; ++i) { float s = 0; for (int j = 0; j < n; ++j) s += A0[IDXF(i, j, n)] * xt[j]; b[i] = s; }

    std::vector<double> times;
    for (int r = 0; r < reps; ++r) {
        std::memcpy(A.data(), A0.data(), sizeof(float) * (size_t)n * n);
        double t0 = wall(); factorize(A.data(), n); double dt = wall() - t0;
        times.push_back(dt);
    }
    std::sort(times.begin(), times.end());
    double best = times.front(), tmax = times.back(), tmed = times[times.size()/2];
    double sm = 0; for (double t : times) sm += t; double tmean = sm / times.size();
    double vv = 0; for (double t : times) vv += (t - tmean) * (t - tmean);
    double tstd = times.size() > 1 ? std::sqrt(vv / (times.size() - 1)) : 0.0;
    for (int i = 0; i < n; ++i) { float s = b[i]; for (int j = 0; j < i; ++j) s -= A[IDXF(i, j, n)] * y[j]; y[i] = s; }
    for (int i = n - 1; i >= 0; --i) { float s = y[i]; for (int j = i + 1; j < n; ++j) s -= A[IDXF(i, j, n)] * x[j]; x[i] = s / A[IDXF(i, i, n)]; }
    double num = 0, den = 0, me = 0, cks = 0;
    for (int i = 0; i < n; ++i) { double s = 0; for (int j = 0; j < n; ++j) s += (double)A0[IDXF(i, j, n)] * x[j]; double rr = s - b[i]; num += rr * rr; den += (double)b[i] * b[i]; me = std::max(me, std::fabs((double)x[i] - xt[i])); cks += x[i]; }
    double dn = n, gf = dn * (dn - 1.0) * (2.0 * dn - 1.0) / 3.0 / best / 1e9;

    std::printf("v12_fp32,%d,%d,%.6e,%.6e,%.6e,%.6e,%.6e,%.4f,%.4f,%.6e,%.3e,%.3e,%.6e,"
                "0,0,0,0,0,0,0,0,1\n",
                n, reps, best, tmed, tmean, tmax, tstd, gf, gf, 0.0, std::sqrt(num / den), me, cks);
    return 0;
}

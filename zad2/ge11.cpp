#include "gauss_common.hpp"
#include <immintrin.h>
#include <omp.h>

static int env_int(const char* k, int d) { const char* v = getenv(k); return v ? atoi(v) : d; }

#ifndef GE_MR
#define GE_MR 4
#endif

static void update_kernel_k(int m, int nb, int kb, double* C, int ldc,
                            const double* U, int ldu, const double* L) {
    int j = 0;
    for (; j + 8 <= nb; j += 8) {
        int i = 0;
        for (; i + GE_MR <= m; i += GE_MR) {
            __m256d c0[GE_MR], c4[GE_MR];
            for (int t = 0; t < GE_MR; ++t) {
                double* c = C + (size_t)(i + t) * ldc + j;
                c0[t] = _mm256_loadu_pd(c);
                c4[t] = _mm256_loadu_pd(c + 4);
            }
            for (int r = 0; r < kb; ++r) {
                __m256d u0 = _mm256_loadu_pd(U + (size_t)r * ldu + j);
                __m256d u4 = _mm256_loadu_pd(U + (size_t)r * ldu + j + 4);
                for (int t = 0; t < GE_MR; ++t) {
                    __m256d mm = _mm256_set1_pd(L[(size_t)(i + t) * kb + r]);
                    c0[t] = _mm256_fnmadd_pd(u0, mm, c0[t]);
                    c4[t] = _mm256_fnmadd_pd(u4, mm, c4[t]);
                }
            }
            for (int t = 0; t < GE_MR; ++t) {
                double* c = C + (size_t)(i + t) * ldc + j;
                _mm256_storeu_pd(c, c0[t]);
                _mm256_storeu_pd(c + 4, c4[t]);
            }
        }
        for (; i < m; ++i) {
            double* c = C + (size_t)i * ldc + j;
            __m256d c0 = _mm256_loadu_pd(c), c4 = _mm256_loadu_pd(c + 4);
            const double* Li = L + (size_t)i * kb;
            for (int r = 0; r < kb; ++r) {
                __m256d mm = _mm256_set1_pd(Li[r]);
                c0 = _mm256_fnmadd_pd(_mm256_loadu_pd(U + (size_t)r * ldu + j), mm, c0);
                c4 = _mm256_fnmadd_pd(_mm256_loadu_pd(U + (size_t)r * ldu + j + 4), mm, c4);
            }
            _mm256_storeu_pd(c, c0);
            _mm256_storeu_pd(c + 4, c4);
        }
    }
    for (; j < nb; ++j) {
        for (int i = 0; i < m; ++i) {
            double cij = C[(size_t)i * ldc + j];
            const double* Li = L + (size_t)i * kb;
            for (int r = 0; r < kb; ++r) cij -= U[(size_t)r * ldu + j] * Li[r];
            C[(size_t)i * ldc + j] = cij;
        }
    }
}

static void factorize(double* A, int n) {
    int MC = env_int("GE_MC", 48), NC = env_int("GE_NC", 512), KC = env_int("GE_KC", 16);
    if (KC > 64) KC = 64;
    std::vector<double> Lpan((size_t)n * KC), Uall((size_t)KC * n);

    for (int k0 = 0; k0 < n; k0 += KC) {
        int kb = (KC < n - k0) ? KC : n - k0;
        int kend = k0 + kb;
        for (int k = k0; k < kend; ++k) {
            double inv = 1.0 / A[IDX(k, k, n)];
            for (int i = k + 1; i < n; ++i) A[IDX(i, k, n)] *= inv;
            const double* ak = A + (size_t)k * n;
            for (int i = k + 1; i < kend; ++i) {
                double Lik = A[IDX(i, k, n)];
                double* ai = A + (size_t)i * n;
                for (int j = k + 1; j < n; ++j) ai[j] -= Lik * ak[j];
            }
            for (int j = k + 1; j < kend; ++j) {
                double Ukj = ak[j];
                for (int i = kend; i < n; ++i) A[IDX(i, j, n)] -= A[IDX(i, k, n)] * Ukj;
            }
        }
        if (kend >= n) break;
        int trows = n - kend, tcols = n - kend;

        for (int i = 0; i < trows; ++i)
            for (int r = 0; r < kb; ++r)
                Lpan[(size_t)i * kb + r] = A[IDX(kend + i, k0 + r, n)];
        for (int r = 0; r < kb; ++r)
            for (int j = 0; j < tcols; ++j)
                Uall[(size_t)r * tcols + j] = A[IDX(k0 + r, kend + j, n)];
        int nrb = (trows + MC - 1) / MC;

        #pragma omp parallel for schedule(runtime)
        for (int bidx = 0; bidx < nrb; ++bidx) {
            int ii = kend + bidx * MC;
            int mb = (MC < n - ii) ? MC : n - ii;
            const double* Lblk = Lpan.data() + (size_t)(ii - kend) * kb;
            for (int jj = 0; jj < tcols; jj += NC) {
                int nb = (NC < tcols - jj) ? NC : tcols - jj;
                update_kernel_k(mb, nb, kb, &A[IDX(ii, kend + jj, n)], n,
                                Uall.data() + jj, tcols, Lblk);
            }
        }
    }
}

GAUSS_MAIN("v11_omp_rankk", factorize, 1)

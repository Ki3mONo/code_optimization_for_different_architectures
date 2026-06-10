#include "gauss_common.hpp"
#include <immintrin.h>

static int env_int(const char* k, int d) { const char* v = getenv(k); return v ? atoi(v) : d; }

static void update_kernel(int m, int nb, double* C, int ldc,
                          const double* prow, const double* mult) {
    int j = 0;
    for (; j + 8 <= nb; j += 8) {
        __m256d p0 = _mm256_loadu_pd(prow + j);
        __m256d p4 = _mm256_loadu_pd(prow + j + 4);
        for (int i = 0; i < m; ++i) {
            double* c = C + (size_t)i * ldc + j;
            __m256d mm = _mm256_set1_pd(mult[i]);
            __m256d c0 = _mm256_loadu_pd(c);
            __m256d c4 = _mm256_loadu_pd(c + 4);
            c0 = _mm256_fnmadd_pd(p0, mm, c0);
            c4 = _mm256_fnmadd_pd(p4, mm, c4);
            _mm256_storeu_pd(c, c0);
            _mm256_storeu_pd(c + 4, c4);
        }
    }
    for (; j < nb; ++j) {
        double pj = prow[j];
        for (int i = 0; i < m; ++i) C[(size_t)i * ldc + j] -= pj * mult[i];
    }
}

static void factorize(double* A, int n) {
    int MC = env_int("GE_MC", 128), NC = env_int("GE_NC", 256);
    std::vector<double> prow(NC), mult(n);
    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / A[IDX(k, k, n)];
        for (int i = k + 1; i < n; ++i) A[IDX(i, k, n)] *= inv;
        int rows = n - (k + 1);
        if (rows <= 0) continue;
        for (int i = 0; i < rows; ++i) mult[i] = A[IDX(k + 1 + i, k, n)];
        for (int jj = k + 1; jj < n; jj += NC) {
            int nb = (NC < n - jj) ? NC : n - jj;
            for (int t = 0; t < nb; ++t) prow[t] = A[IDX(k, jj + t, n)];
            for (int ii = k + 1; ii < n; ii += MC) {
                int mb = (MC < n - ii) ? MC : n - ii;
                update_kernel(mb, nb, &A[IDX(ii, jj, n)], n,
                              prow.data(), mult.data() + (ii - (k + 1)));
            }
        }
    }
}

GAUSS_MAIN("v8_block_pack", factorize, 1)

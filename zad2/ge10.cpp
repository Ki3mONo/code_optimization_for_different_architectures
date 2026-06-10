#include "gauss_common.hpp"
#include <immintrin.h>
#include <omp.h>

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
    int MC = env_int("GE_MC", 64);
    std::vector<double> prow(n), mult(n);
    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / A[IDX(k, k, n)];
        for (int i = k + 1; i < n; ++i) A[IDX(i, k, n)] *= inv;
        int rows = n - (k + 1);
        if (rows <= 0) continue;
        for (int t = 0; t < rows; ++t) prow[t] = A[IDX(k, k + 1 + t, n)];
        for (int t = 0; t < rows; ++t) mult[t] = A[IDX(k + 1 + t, k, n)];
        int nblocks = (rows + MC - 1) / MC;
        #pragma omp parallel for schedule(dynamic)
        for (int bidx = 0; bidx < nblocks; ++bidx) {
            int ii = (k + 1) + bidx * MC;
            int mb = (MC < n - ii) ? MC : n - ii;
            update_kernel(mb, rows, &A[IDX(ii, k + 1, n)], n,
                          prow.data(), mult.data() + (size_t)bidx * MC);
        }
    }
}

GAUSS_MAIN("v10_omp_rank1", factorize, 1)

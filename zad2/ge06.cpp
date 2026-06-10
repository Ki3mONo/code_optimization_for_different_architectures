#include "gauss_common.hpp"
#include <immintrin.h>

static void factorize(double* __restrict A, int n) {
    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / A[IDX(k, k, n)];
        const double* __restrict ak = A + (size_t)k * n;
        for (int i = k + 1; i < n; ++i) {
            double* __restrict ai = A + (size_t)i * n;
            double m = ai[k] * inv;
            __m256d mm = _mm256_set1_pd(m);
            int j = k + 1;
            for (; j + 8 <= n; j += 8) {
                __m256d c0 = _mm256_loadu_pd(ai + j);
                __m256d c4 = _mm256_loadu_pd(ai + j + 4);
                __m256d p0 = _mm256_loadu_pd(ak + j);
                __m256d p4 = _mm256_loadu_pd(ak + j + 4);
                c0 = _mm256_sub_pd(c0, _mm256_mul_pd(p0, mm));
                c4 = _mm256_sub_pd(c4, _mm256_mul_pd(p4, mm));
                _mm256_storeu_pd(ai + j, c0);
                _mm256_storeu_pd(ai + j + 4, c4);
            }
            for (; j < n; ++j) ai[j] -= ak[j] * m;
            ai[k] = m;
        }
    }
}

GAUSS_MAIN("v6_avx2_mulsub", factorize, 0)

#include "gauss_common.hpp"
#include <immintrin.h>

static void factorize(double* __restrict A, int n) {
    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / A[IDX(k, k, n)];
        const double* __restrict ak = A + (size_t)k * n;
        for (int i = k + 1; i < n; ++i) {
            double* __restrict ai = A + (size_t)i * n;
            double m = ai[k] * inv;
            __m128d mm = _mm_set1_pd(m);
            int j = k + 1;
            for (; j + 2 <= n; j += 2) {
                __m128d c = _mm_loadu_pd(ai + j);
                __m128d p = _mm_loadu_pd(ak + j);
                c = _mm_sub_pd(c, _mm_mul_pd(p, mm));
                _mm_storeu_pd(ai + j, c);
            }
            for (; j < n; ++j) ai[j] -= ak[j] * m;
            ai[k] = m;
        }
    }
}

GAUSS_MAIN("v5_sse2", factorize, 0)

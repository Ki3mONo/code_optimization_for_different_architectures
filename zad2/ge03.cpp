#include "gauss_common.hpp"

static void factorize(double* __restrict A, int n) {
    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / A[IDX(k, k, n)];
        const double* __restrict ak = A + (size_t)k * n;
        for (int i = k + 1; i < n; ++i) {
            double* __restrict ai = A + (size_t)i * n;
            double m = ai[k] * inv;
            for (int j = k + 1; j < n; ++j) {
                ai[j] -= ak[j] * m;
            }
            ai[k] = m;
        }
    }
}

GAUSS_MAIN("v3_flat_restrict", factorize, 0)

#include "gauss_common.hpp"

static void factorize(double* __restrict A, int n) {
    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / A[IDX(k, k, n)];
        const double* __restrict ak = A + (size_t)k * n;

        for (int i = k + 1; i < n; ++i) A[IDX(i, k, n)] *= inv;

        int i = k + 1;
        for (; i + 4 <= n; i += 4) {
            double* __restrict r0 = A + (size_t)(i + 0) * n;
            double* __restrict r1 = A + (size_t)(i + 1) * n;
            double* __restrict r2 = A + (size_t)(i + 2) * n;
            double* __restrict r3 = A + (size_t)(i + 3) * n;
            double m0 = r0[k], m1 = r1[k], m2 = r2[k], m3 = r3[k];
            for (int j = k + 1; j < n; ++j) {
                double p = ak[j];
                r0[j] -= p * m0;
                r1[j] -= p * m1;
                r2[j] -= p * m2;
                r3[j] -= p * m3;
            }
        }
        for (; i < n; ++i) {
            double* __restrict ri = A + (size_t)i * n;
            double m = ri[k];
            for (int j = k + 1; j < n; ++j) ri[j] -= ak[j] * m;
        }
    }
}

GAUSS_MAIN("v4_reg_block", factorize, 0)

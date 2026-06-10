#include "gauss_common.hpp"

static void factorize(double* A, int n) {
    std::vector<double*> r(n);
    for (int i = 0; i < n; ++i) r[i] = A + (size_t)i * n;

    for (int k = 0; k < n; ++k) {
        double inv = 1.0 / r[k][k];
        for (int i = k + 1; i < n; ++i) {
            double m = r[i][k] * inv;
            for (int j = k + 1; j < n; ++j) {
                r[i][j] -= r[k][j] * m;
            }
            r[i][k] = m;
        }
    }
}

GAUSS_MAIN("v2_strength_red", factorize, 0)

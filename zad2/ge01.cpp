#include "gauss_common.hpp"

static void factorize(double* A, int n) {
    std::vector<double*> r(n);
    for (int i = 0; i < n; ++i) r[i] = A + (size_t)i * n;

    for (int k = 0; k < n; ++k) {
        for (int i = k + 1; i < n; ++i) {
            for (int j = k + 1; j < n; ++j) {
                r[i][j] = r[i][j] - r[k][j] * (r[i][k] / r[k][k]);
            }
            r[i][k] = r[i][k] / r[k][k];
        }
    }
}

GAUSS_MAIN("v1_baseline", factorize, 0)

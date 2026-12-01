#include "validation.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

double computeAnalyticalError(const grid_t* grid)
{
    if (!grid || !grid->u || grid->n < 3 || !isfinite(grid->h) || grid->h <= 0.0)
        return INFINITY;

    const size_t n = grid->n;
    double maxError = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double yMode = sin(M_PI * (i * grid->h));
        for (size_t j = 0; j < n; ++j)
        {
            double exact = grid->c;
            if (i > 0 && i < n - 1 && j > 0 && j < n - 1)
                exact += sin(M_PI * (j * grid->h)) * yMode;

            double error = fabs(grid->u[i * n + j] - exact);
            if (!isfinite(error))
                return INFINITY;
            maxError = fmax(maxError, error);
        }
    }

    return maxError;
}

double compareGrids(const grid_t* a, const grid_t* b)
{
    if (!a || !b || !a->u || !b->u || a->n < 3 || a->n != b->n)
        return INFINITY;

    double maxDiff = 0.0;
    for (size_t i = 0; i < a->n * a->n; ++i)
    {
        double diff = fabs(a->u[i] - b->u[i]);
        if (!isfinite(diff))
            return INFINITY;
        maxDiff = fmax(maxDiff, diff);
    }

    return maxDiff;
}

double computeResidual(const grid_t* grid)
{
    if (!grid || !grid->u || !grid->f || grid->n < 3 || !isfinite(grid->h) || grid->h <= 0.0)
        return INFINITY;

    const double hSquared = grid->h * grid->h;
    if (hSquared == 0.0 || !isfinite(hSquared))
        return INFINITY;

    const size_t n = grid->n;
    const double* u = grid->u;
    double maxResidual = 0.0;
    for (size_t i = 1; i < n - 1; ++i)
    {
        for (size_t j = 1; j < n - 1; ++j)
        {
            const size_t index = i * n + j;
            double laplacian = (u[index - n] + u[index + n] + u[index - 1] + u[index + 1]
                                - 4.0 * u[index]) / hSquared;
            double residual = fabs(laplacian - grid->f[index]);
            if (!isfinite(residual))
                return INFINITY;
            maxResidual = fmax(maxResidual, residual);
        }
    }

    return maxResidual;
}

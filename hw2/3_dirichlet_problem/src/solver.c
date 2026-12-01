#include "solver.h"

#include <math.h>
#include <stdbool.h>

static inline double updateCell(grid_t* grid, size_t i, size_t j)
{
    size_t n = grid->n;
    double* u = grid->u;
    double* f = grid->f;
    double h = grid->h;

    double up = u[(i - 1) * n + j];
    double down = u[(i + 1) * n + j];
    double left = u[i * n + j - 1];
    double right = u[i * n + j + 1];

    double u_new = 0.25 * (up + down + left + right - h * h * f[i * n + j]);
    double diff = u_new - u[i * n + j];
    u[i * n + j] = u_new;

    return fabs(diff);
}

size_t solveSequential(grid_t* grid, double eps, size_t maxIterations)
{
    size_t n = grid->n;
    size_t iter;
    for (iter = 0; iter < maxIterations; ++iter)
    {
        double maxDiff = 0.0;

        for (size_t i = 1; i < n - 1; ++i)
        {
            for (size_t j = 1; j < n - 1; ++j)
            {
                double diff = updateCell(grid, i, j);
                maxDiff = fmax(maxDiff, diff);
            }
        }

        if (maxDiff <= eps)
            return iter + 1;
    }

    return iter;
}

size_t solveWavefront(grid_t* grid, double eps, size_t maxIterations)
{
    if (maxIterations == 0 || grid->n < 3)
        return 0;

    const size_t lastInner = grid->n - 2;
    size_t iterations = 0;
    double maxDiff = 0.0;
    bool converged = false;

#pragma omp parallel default(none) shared(grid, eps, maxIterations, lastInner, iterations, maxDiff, converged)
    {
        while (iterations < maxIterations && !converged)
        {
            for (size_t d = 2; d <= 2 * lastInner; ++d)
            {
                size_t iBegin = d > lastInner ? d - lastInner : 1;
                size_t iEnd = d - 1 < lastInner ? d - 1 : lastInner;

// The implicit barrier completes this diagonal before the next one
#pragma omp for schedule(static) reduction(max : maxDiff)
                for (size_t i = iBegin; i <= iEnd; ++i)
                {
                    double diff = updateCell(grid, i, d - i);
                    maxDiff = fmax(maxDiff, diff);
                }
            }

#pragma omp single
            {
                ++iterations;
                converged = maxDiff <= eps;
                maxDiff = 0.0;
            }
        }
    }

    return iterations;
}

static double updateBlock(grid_t* grid, size_t bi, size_t bj, size_t blockSize)
{
    const size_t innerEnd = grid->n - 1;
    const size_t iBegin = 1 + bi * blockSize;
    const size_t jBegin = 1 + bj * blockSize;
    const size_t iEnd = blockSize < innerEnd - iBegin ? iBegin + blockSize : innerEnd;
    const size_t jEnd = blockSize < innerEnd - jBegin ? jBegin + blockSize : innerEnd;
    double maxDiff = 0.0;

    for (size_t i = iBegin; i < iEnd; ++i)
    {
        for (size_t j = jBegin; j < jEnd; ++j)
        {
            double diff = updateCell(grid, i, j);
            maxDiff = fmax(maxDiff, diff);
        }
    }

    return maxDiff;
}

size_t solveBlockedWavefront(grid_t* grid, double eps, size_t maxIterations, size_t blockSize)
{
    if (blockSize == 0 || maxIterations == 0 || grid->n < 3)
        return 0;

    const size_t lastBlock = (grid->n - 3) / blockSize;
    size_t iterations = 0;
    double maxDiff = 0.0;
    bool converged = false;

#pragma omp parallel default(none) \
    shared(grid, eps, maxIterations, blockSize, lastBlock, iterations, maxDiff, converged)
    {
        while (iterations < maxIterations && !converged)
        {
            for (size_t d = 0; d <= 2 * lastBlock; ++d)
            {
                const size_t biBegin = d > lastBlock ? d - lastBlock : 0;
                const size_t biEnd = d < lastBlock ? d : lastBlock;

// The implicit barrier completes this block diagonal before the next one
#pragma omp for schedule(static) reduction(max : maxDiff)
                for (size_t bi = biBegin; bi <= biEnd; ++bi)
                {
                    double diff = updateBlock(grid, bi, d - bi, blockSize);
                    maxDiff = fmax(maxDiff, diff);
                }
            }

#pragma omp single
            {
                ++iterations;
                converged = maxDiff <= eps;
                maxDiff = 0.0;
            }
        }
    }

    return iterations;
}

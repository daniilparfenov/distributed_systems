#include "solver.h"
#include "validation.h"

#include <math.h>
#include <omp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static const double temperature = -67.0;
static const double eps = 1e-10;
static const size_t maxIterations = 10000;
static const size_t gridSizes[] = {3, 4, 7, 16, 31, 64, 100};

static void require(bool condition, const char* message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static grid_t makeGrid(size_t n)
{
    grid_t grid;
    if (initGrid(&grid, n, temperature) != 0)
    {
        freeGrid(&grid);
        fprintf(stderr, "FAIL: could not initialize a %zu x %zu grid\n", n, n);
        exit(EXIT_FAILURE);
    }
    return grid;
}

static void checkBoundary(const grid_t* grid)
{
    const size_t n = grid->n;
    for (size_t i = 0; i < n; ++i)
    {
        require(grid->u[i] == grid->c && grid->u[(n - 1) * n + i] == grid->c && grid->u[i * n] == grid->c &&
                    grid->u[i * n + n - 1] == grid->c,
                "the solver changed a boundary value");
    }
}

static double checkAccuracy(const grid_t* grid)
{
    double error = computeAnalyticalError(grid);
    double residual = computeResidual(grid);
    require(error <= grid->h * grid->h, "analytical error exceeds h^2");
    require(residual <= 1e-6, "discrete residual exceeds 1e-6");
    return error;
}

static void testSequential(void)
{
    grid_t small = makeGrid(3);
    grid_t initial = makeGrid(3);
    const double pi = acos(-1.0);
    const double expectedChange = pi * pi / 8.0;
    require(computeAnalyticalError(&small) == 1.0, "incorrect error on the initial 3 x 3 grid");
    require(fabs(computeResidual(&small) - 2.0 * pi * pi) <= 1e-12, "incorrect residual on the initial 3 x 3 grid");
    require(solveSequential(&small, 0.0, 0) == 0 && small.u[4] == small.c,
            "the sequential solver updated the grid with a zero iteration limit");
    require(solveSequential(&small, 0.0, 1) == 1, "the sequential solver skipped its only iteration");
    require(fabs(small.u[4] - (small.c + expectedChange)) <= 1e-12, "incorrect center temperature on the 3 x 3 grid");
    require(fabs(compareGrids(&initial, &small) - expectedChange) <= 1e-12,
            "incorrect maximum difference between the initial and updated grids");
    checkBoundary(&small);
    freeGrid(&initial);
    freeGrid(&small);

    grid_t coarse = makeGrid(16);
    grid_t fine = makeGrid(31);
    size_t coarseIterations = solveSequential(&coarse, eps, maxIterations);
    size_t fineIterations = solveSequential(&fine, eps, maxIterations);
    require(coarseIterations > 0 && coarseIterations < maxIterations && fineIterations > 0 &&
                fineIterations < maxIterations,
            "the sequential solver did not converge within the iteration limit");
    require(isinf(compareGrids(&coarse, &fine)), "grids of different sizes cannot be compared");
    double coarseError = checkAccuracy(&coarse);
    double fineError = checkAccuracy(&fine);
    double errorRatio = coarseError / fineError;
    require(errorRatio >= 3.8 && errorRatio <= 4.2, "halving h did not reduce the error by about four");
    checkBoundary(&coarse);
    checkBoundary(&fine);
    freeGrid(&coarse);
    freeGrid(&fine);
    printf("PASS solveSequential (error ratio %.3f)\n", errorRatio);
}

typedef size_t (*parallelSolver)(grid_t*, double, size_t, size_t);

static void checkParallelCase(const char* name, parallelSolver solve, size_t n, const size_t* blockSizes,
                              size_t blockCount, bool checkConvergence)
{
    const size_t limit = checkConvergence ? maxIterations : (n == 3 ? 1 : 8);
    const double tolerance = checkConvergence ? eps : 0.0;
    grid_t reference = makeGrid(n);
    grid_t result = makeGrid(n);
    const size_t expected = solveSequential(&reference, tolerance, limit);
    require(checkConvergence ? expected > 0 && expected < limit : expected == limit,
            "the reference solver returned an unexpected iteration count");

    const int threadCounts[] = {1, 4};
    for (size_t t = 0; t < sizeof(threadCounts) / sizeof(threadCounts[0]); ++t)
    {
        omp_set_num_threads(threadCounts[t]);
        for (size_t b = 0; b < blockCount; ++b)
        {
            resetGrid(&result);
            const size_t actual = solve(&result, tolerance, limit, blockSizes[b]);
            const double difference = compareGrids(&reference, &result);
            if (actual != expected || difference > 1e-12)
            {
                fprintf(stderr,
                        "FAIL %s (n=%zu, threads=%d, block=%zu): "
                        "expected %zu iterations, got %zu, max difference %.17g\n",
                        name, n, threadCounts[t], blockSizes[b], expected, actual, difference);
                exit(EXIT_FAILURE);
            }
            checkBoundary(&result);
            if (checkConvergence)
                checkAccuracy(&result);
        }
    }
    freeGrid(&reference);
    freeGrid(&result);
}

static size_t runWavefront(grid_t* grid, double tolerance, size_t limit, size_t blockSize)
{
    (void)blockSize;
    return solveWavefront(grid, tolerance, limit);
}

static void testWavefront(void)
{
    const size_t blockSizes[] = {1};
    for (size_t i = 0; i < sizeof(gridSizes) / sizeof(gridSizes[0]); ++i)
        checkParallelCase("solveWavefront", runWavefront, gridSizes[i], blockSizes, 1, false);
    checkParallelCase("solveWavefront", runWavefront, 31, blockSizes, 1, true);
    puts("PASS solveWavefront");
}

static void testBlockedWavefront(void)
{
    const size_t blockSizes[] = {1, 4, 8, 128};
    const size_t blockCount = sizeof(blockSizes) / sizeof(blockSizes[0]);
    for (size_t i = 0; i < sizeof(gridSizes) / sizeof(gridSizes[0]); ++i)
        checkParallelCase("solveBlockedWavefront", solveBlockedWavefront, gridSizes[i], blockSizes, blockCount, false);
    checkParallelCase("solveBlockedWavefront", solveBlockedWavefront, 31, blockSizes, blockCount, true);
    puts("PASS solveBlockedWavefront");
}

int main(void)
{
    omp_set_dynamic(0);
    testSequential();
    testWavefront();
    testBlockedWavefront();
    return EXIT_SUCCESS;
}

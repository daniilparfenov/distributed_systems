#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <omp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "grid.h"
#include "solver.h"
#include "validation.h"

typedef enum
{
    SEQUENTIAL,
    WAVEFRONT,
    BLOCKED
} solver_kind_t;

static void printUsage(FILE* stream, const char* program)
{
    fprintf(stream,
            "Usage: %s [nThreads N c blockSize [sequential|wavefront|blocked "
            "[eps [maxIterations [output|-]]]]]\n",
            program);
    fprintf(stream,
            "Defaults: OpenMP thread count, N=1000, c=-67, blockSize=128, "
            "blocked, eps=0.0001, maxIterations=1000000, output=initGrid.txt.\n"
            "Use '-' to skip saving the grid.\n");
}

static bool parseSize(const char* text, size_t* value)
{
    if (*text < '0' || *text > '9')
        return false;

    char* end;
    errno = 0;
    uintmax_t parsed = strtoumax(text, &end, 10);
    if (errno == ERANGE || *end != '\0' || parsed > SIZE_MAX)
        return false;

    *value = (size_t)parsed;
    return true;
}

static bool parseDouble(const char* text, double* value)
{
    char* end;
    errno = 0;
    double parsed = strtod(text, &end);
    if (end == text || *end != '\0' || errno == ERANGE || !isfinite(parsed))
        return false;

    *value = parsed;
    return true;
}

int main(int argc, char* argv[])
{
    if (argc == 2 && strcmp(argv[1], "--help") == 0)
    {
        printUsage(stdout, argv[0]);
        return EXIT_SUCCESS;
    }
    if (argc != 1 && (argc < 5 || argc > 9))
    {
        printUsage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    size_t nThreads = (size_t)omp_get_max_threads();
    size_t n = 1000;
    double c = -67.0;
    size_t blockSize = 128;
    solver_kind_t solver = BLOCKED;
    double eps = 1e-4;
    size_t maxIterations = 1000000;
    const char* outputPath = "initGrid.txt";

    if (argc >= 5 && (!parseSize(argv[1], &nThreads) || nThreads == 0 || nThreads > INT_MAX ||
                      !parseSize(argv[2], &n) || n < 3 || n > SIZE_MAX / sizeof(double) / n ||
                      !parseDouble(argv[3], &c) || !parseSize(argv[4], &blockSize) || blockSize == 0))
    {
        fprintf(stderr,
                "Invalid parameters: use nThreads >= 1, N >= 3 with a representable grid, "
                "finite c, and blockSize >= 1.\n");
        return EXIT_FAILURE;
    }
    if (argc >= 6)
    {
        if (strcmp(argv[5], "sequential") == 0)
            solver = SEQUENTIAL;
        else if (strcmp(argv[5], "wavefront") == 0)
            solver = WAVEFRONT;
        else if (strcmp(argv[5], "blocked") != 0)
        {
            fprintf(stderr, "Unknown solver: %s\n", argv[5]);
            return EXIT_FAILURE;
        }
    }
    if ((argc >= 7 && (!parseDouble(argv[6], &eps) || eps < 0.0)) || (argc >= 8 && !parseSize(argv[7], &maxIterations)))
    {
        fprintf(stderr, "Invalid eps or maxIterations.\n");
        return EXIT_FAILURE;
    }
    if (argc == 9)
        outputPath = argv[8];

    grid_t grid;
    if (initGrid(&grid, n, c) != 0)
    {
        freeGrid(&grid);
        return EXIT_FAILURE;
    }

    omp_set_dynamic(0);
    omp_set_num_threads((int)nThreads);
    int threadsUsed = 1;
    if (solver != SEQUENTIAL && maxIterations > 0)
    {
#pragma omp parallel default(none) shared(threadsUsed)
        {
#pragma omp single
            threadsUsed = omp_get_num_threads();
        }
    }

    const double start = omp_get_wtime();
    size_t iterations;
    switch (solver)
    {
        case SEQUENTIAL:
            iterations = solveSequential(&grid, eps, maxIterations);
            break;
        case WAVEFRONT:
            iterations = solveWavefront(&grid, eps, maxIterations);
            break;
        case BLOCKED:
            iterations = solveBlockedWavefront(&grid, eps, maxIterations, blockSize);
            break;
    }
    const double seconds = omp_get_wtime() - start;
    const double error = computeAnalyticalError(&grid);
    const double residual = computeResidual(&grid);

    if (strcmp(outputPath, "-") != 0 && saveGrid(&grid, outputPath) != 0)
    {
        freeGrid(&grid);
        return EXIT_FAILURE;
    }
    freeGrid(&grid);

    printf("seconds=%.17g iterations=%zu analytical_error=%.17g residual=%.17g threads=%d\n", seconds, iterations,
           error, residual, threadsUsed);
    return EXIT_SUCCESS;
}

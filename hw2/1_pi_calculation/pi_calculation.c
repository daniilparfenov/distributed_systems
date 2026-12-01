#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <omp.h>

#include "my_rand.h"

static inline double my_drande(unsigned* pSeed, double lower, double upper)
{
    return lower + (upper - lower) * my_drand(pSeed);
}

size_t countInCircle(size_t N, size_t threadCount)
{
    size_t inCircle = 0;

    size_t rank = (size_t)omp_get_thread_num();
    size_t n = N / threadCount + (rank < N % threadCount ? 1 : 0);

    unsigned seed = (unsigned)time(NULL) ^ (unsigned)(rank * 2654435761u + 1);
    for (size_t i = 0; i < n; i++)
    {
        double x = my_drande(&seed, -1.0, 1.0);
        double y = my_drande(&seed, -1.0, 1.0);

        if (x * x + y * y <= 1.0)
            inCircle++;
    }

    return inCircle;
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        printf("Usage: pi_calculation <threadCount> <N>\n");
        return -1;
    }

    size_t threadCount = strtoull(argv[1], NULL, 10);
    size_t N = strtoull(argv[2], NULL, 10);

    if (threadCount == 0 || N == 0)
    {
        printf("threadCount and N must be > 0\n");
        return -1;
    }

    double start = omp_get_wtime();

    size_t totalInCircle = 0;
#pragma omp parallel num_threads(threadCount) reduction(+ : totalInCircle)
    {
        totalInCircle += countInCircle(N, threadCount);
    }

    double pi = 4.0 * (double)totalInCircle / (double)N;

    double end = omp_get_wtime();

    printf("pi = %.15lf\n", pi);
    printf("time = %lf\n", end - start);
    return 0;
}

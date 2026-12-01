#include "grid.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double sourceFunction(double x, double y)
{
    return -2 * M_PI * M_PI * sin(M_PI * x) * sin(M_PI * y);
}

int initGrid(grid_t* grid, size_t n, double c)
{
    *grid = (grid_t){0};  // default values

    if (n < 3)
    {
        fprintf(stderr, "[ERROR] Failed to initialize a grid: n must be at least 3");
        return -1;
    }

    grid->n = n;
    grid->h = 1.0 / (n - 1);
    grid->c = c;

    grid->u = (double*)malloc(n * n * sizeof(double));
    grid->f = (double*)malloc(n * n * sizeof(double));
    if (!grid->u || !grid->f)
    {
        fprintf(stderr, "[ERROR] Failed to malloc grid buffers");
        return -1;
    }

    for (size_t i = 0; i < n; i++)
    {
        for (size_t j = 0; j < n; j++)
        {
            grid->u[i * n + j] = c;
        }
    }

    for (size_t y = 0; y < n; y++)
    {
        for (size_t x = 0; x < n; x++)
        {
            grid->f[y * n + x] = sourceFunction(x * grid->h, y * grid->h);
        }
    }

    return 0;
}

void freeGrid(grid_t* grid)
{
    if (grid->u)
        free(grid->u);

    if (grid->f)
        free(grid->f);
}

int saveGrid(const grid_t* grid, const char* filename)
{
    FILE* file = fopen(filename, "w");
    if (!file)
    {
        fprintf(stderr, "[ERROR] Couldn't open file %s to save the grid\n", filename);
        return -1;
    }

    size_t n = grid->n;
    fprintf(file, "%zu\n", n);
    for (size_t y = 0; y < n; y++)
    {
        for (size_t x = 0; x < n; x++)
        {
            fprintf(file, "%zu %zu %.17g\n", y, x, grid->u[y * n + x]);
        }
    }

    fclose(file);

    return 0;
}

void resetGrid(grid_t* grid)
{
    for (size_t i = 0; i < grid->n * grid->n; ++i)
    {
        grid->u[i] = grid->c;
    }
}

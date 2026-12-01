#ifndef GRID_H
#define GRID_H

#include <stddef.h>

typedef struct Grid
{
    size_t n;   // grid side size
    double h;   // the step between adjacent nodes
    double c;   // initial temperature
    double* u;  // temperature at each grid node
    double* f;  // the values of the given function f
} grid_t;

int initGrid(grid_t* grid, size_t n, double c);

void resetGrid(grid_t* grid);

void freeGrid(grid_t* grid);

int saveGrid(const grid_t* grid, const char* filename);

#endif  // GRID_H

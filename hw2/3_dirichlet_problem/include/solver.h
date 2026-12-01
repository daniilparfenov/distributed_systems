#ifndef SOLVER_H
#define SOLVER_H

#include <stddef.h>

#include "grid.h"

size_t solveSequential(grid_t* grid, double eps, size_t maxIterations);

size_t solveWavefront(grid_t* grid, double eps, size_t maxIterations);

size_t solveBlockedWavefront(grid_t* grid, double eps, size_t maxIterations, size_t blockSize);

#endif  // SOLVER_H

#ifndef VALIDATION_H
#define VALIDATION_H

#include "grid.h"

// All metrics return INFINITY for invalid inputs or non-finite differences.

// Maximum nodal error for u(x, y) = c + sin(pi * x) * sin(pi * y).
double computeAnalyticalError(const grid_t* grid);

// Maximum absolute temperature difference between grids of the same size.
double compareGrids(const grid_t* a, const grid_t* b);

// Maximum absolute discrete Poisson residual over the interior nodes.
double computeResidual(const grid_t* grid);

#endif  // VALIDATION_H

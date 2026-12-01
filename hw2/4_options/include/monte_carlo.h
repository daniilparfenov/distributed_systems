#ifndef MONTE_CARLO_H
#define MONTE_CARLO_H

#include <cstddef>

#include "option.h"

// Estimate the call price from n > 0 uniform points in (0, 1).
double monteCarloSequential(const option_params_t* params, const double* samples, std::size_t n);

// Uses the same samples and model, with the thread count set by the OpenMP runtime.
double monteCarloParallel(const option_params_t* params, const double* samples, std::size_t n);

#endif  // MONTE_CARLO_H

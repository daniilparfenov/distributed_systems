#ifndef BENCHMARK_H
#define BENCHMARK_H

#include <filesystem>

#include "option.h"

void runBenchmarks(const option_params_t& params, const std::filesystem::path& csvPath);

#endif  // BENCHMARK_H

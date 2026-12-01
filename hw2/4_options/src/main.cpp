#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <new>
#include <string_view>
#include <utility>
#include <vector>

#include "benchmark.h"
#include "monte_carlo.h"
#include "option.h"
#include "rng.h"

int main(int argc, char** argv) try
{
    option_params_t params = { .S0 = 100.0, .K = 100.0, .r = 0.05, .sigma = 0.2, .T = 1.0 };
    if (argc > 1 && std::string_view(argv[1]) == "--benchmark")
    {
        const char* csvPath = argc > 2 ? argv[2] : "results/benchmarks.csv";
        runBenchmarks(params, csvPath);
        std::printf("Benchmark CSV = %s\n", csvPath);
        return EXIT_SUCCESS;
    }

    // --demo [N] or --demo S0 K r sigma T [N]
    if (argc >= 7)
    {
        params.S0 = std::strtod(argv[2], nullptr);
        params.K = std::strtod(argv[3], nullptr);
        params.r = std::strtod(argv[4], nullptr);
        params.sigma = std::strtod(argv[5], nullptr);
        params.T = std::strtod(argv[6], nullptr);
    }

    std::size_t n = 65536;
    if (argc == 3 || argc == 8)
        n = static_cast<std::size_t>(std::strtoumax(argv[argc - 1], nullptr, 10));

    const std::uint64_t seed = 1;
    std::vector<double> samples(n);

    const double exactPrice = blackScholes(&params);
    std::printf("S0 = %g, K = %g, r = %g, sigma = %g, T = %g\n",
                params.S0, params.K, params.r, params.sigma, params.T);
    std::printf("N = %zu, MCG59 seed = %" PRIu64 "\n", n, seed);
    std::printf("Black-Scholes call price = %.12g\n", exactPrice);

    const std::pair<rng_type_t, const char*> generators[] = {{RNG_MCG59, "MCG59"}, {RNG_SOBOL, "Sobol"}};
    for (const auto& [rng, name] : generators)
    {
        generateUniformSamples(samples.data(), n, rng, seed);
        const double sequentialPrice = monteCarloSequential(&params, samples.data(), n);
        const double parallelPrice = monteCarloParallel(&params, samples.data(), n);
        std::printf("%s Monte Carlo price = %.12g, absolute error = %.6g\n",
                    name, sequentialPrice, std::fabs(sequentialPrice - exactPrice));
        std::printf("%s OpenMP Monte Carlo price = %.12g, difference from sequential = %.6g\n",
                    name, parallelPrice, std::fabs(parallelPrice - sequentialPrice));
    }
    return EXIT_SUCCESS;
}
catch (const std::bad_alloc&)
{
    std::fputs("Could not allocate the sample buffer.\n", stderr);
    return EXIT_FAILURE;
}
catch (const std::exception& error)
{
    std::fprintf(stderr, "%s\n", error.what());
    return EXIT_FAILURE;
}

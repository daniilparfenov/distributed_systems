#include "monte_carlo.h"
#include "option.h"
#include "rng.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <omp.h>

static void requireNear(double actual, double expected, double tolerance, const char* message)
{
    if (!(std::fabs(actual - expected) <= tolerance))
    {
        std::fprintf(stderr, "FAIL: %s (expected %.12g, got %.12g)\n", message, expected, actual);
        std::exit(EXIT_FAILURE);
    }
}

static void testPayoffs(void)
{
    const option_params_t params = {.S0 = 100.0, .K = 100.0, .r = 0.05, .sigma = 0.2, .T = 1.0};
    // These probabilities correspond to z = -1, 0, and 1.
    const double samples[] = {0.15865525393145707, 0.5, 0.8413447460685429};
    const double discount = std::exp(-0.05);
    const double centerPayoff = 100.0 * std::expm1(0.03);
    const double upperPayoff = 100.0 * std::expm1(0.23);

    requireNear(monteCarloSequential(&params, samples, 1), 0.0, 0.0, "out-of-the-money scenario");
    requireNear(monteCarloSequential(&params, samples + 1, 1), discount * centerPayoff, 1e-12,
                "in-the-money median scenario");
    requireNear(monteCarloSequential(&params, samples, 3), discount * (centerPayoff + upperPayoff) / 3.0,
                1e-7, "average discounted payoff");

    option_params_t deterministic = params;
    deterministic.sigma = 0.0;
    requireNear(monteCarloSequential(&deterministic, samples, 3), 100.0 * -std::expm1(-0.05), 1e-12,
                "zero volatility");
    deterministic.sigma = params.sigma;
    deterministic.T = 0.0;
    deterministic.S0 = 110.0;
    requireNear(monteCarloSequential(&deterministic, samples, 3), 10.0, 1e-12, "zero maturity");
    std::puts("PASS sequential Monte Carlo payoffs");
}

static void testEstimates(void)
{
    constexpr std::size_t sampleCount = 65536;
    double samples[sampleCount];
    const option_params_t params = {.S0 = 100.0, .K = 100.0, .r = 0.05, .sigma = 0.2, .T = 1.0};
    const double exactPrice = blackScholes(&params);
    requireNear(exactPrice, 10.4505835722, 1e-10, "Black-Scholes reference price");

    generateUniformSamples(samples, sampleCount, RNG_MCG59, 1);
    requireNear(monteCarloSequential(&params, samples, sampleCount), exactPrice, 0.25,
                "MCG59 estimate versus Black-Scholes");
    generateUniformSamples(samples, sampleCount, RNG_SOBOL, 1);
    requireNear(monteCarloSequential(&params, samples, sampleCount), exactPrice, 0.02,
                "Sobol estimate versus Black-Scholes");
    std::puts("PASS sequential Monte Carlo estimates");
}

static void requireParallelMatches(const option_params_t& params, const double* samples, std::size_t n)
{
    constexpr int threadCounts[] = {1, 2, 4, 8};
    const double sequentialPrice = monteCarloSequential(&params, samples, n);

    for (const int threads : threadCounts)
    {
        omp_set_num_threads(threads);
        const double parallelPrice = monteCarloParallel(&params, samples, n);
        const double scale = std::fmax(std::fabs(sequentialPrice), std::fabs(parallelPrice));
        if (!(std::fabs(parallelPrice - sequentialPrice) <= 1e-10 + 1e-10 * scale))
        {
            std::fprintf(stderr,
                         "FAIL: parallel estimate for N=%zu, threads=%d (sequential %.17g, parallel %.17g)\n",
                         n, threads, sequentialPrice, parallelPrice);
            std::exit(EXIT_FAILURE);
        }
    }
}

static void testParallel(void)
{
    omp_set_dynamic(0);

    const option_params_t params = {.S0 = 100.0, .K = 100.0, .r = 0.05, .sigma = 0.2, .T = 1.0};
    const option_params_t other = {.S0 = 110.0, .K = 100.0, .r = -0.01, .sigma = 0.3, .T = 0.5};
    const double smallSamples[] = {0.5, 0.1, 0.75};
    requireParallelMatches(params, smallSamples, 1);
    requireParallelMatches(other, smallSamples, 3);

    constexpr std::size_t sampleCount = 65537;
    double samples[sampleCount];
    generateUniformSamples(samples, sampleCount, RNG_MCG59, 12345);
    requireParallelMatches(params, samples, sampleCount);
    generateUniformSamples(samples, sampleCount, RNG_SOBOL, 1);
    requireParallelMatches(other, samples, sampleCount);
    std::puts("PASS parallel Monte Carlo estimates");
}

int main(void)
{
    testPayoffs();
    testEstimates();
    testParallel();
    return EXIT_SUCCESS;
}

#include "rng.h"

#include <algorithm>

using SobolEngine = boost::random::sobol_engine<std::uint32_t, 32>;

void mcg59Init(mcg59_t* rng, std::uint64_t seed)
{
    rng->seed(seed | std::uint64_t{1});
}

std::uint64_t mcg59NextRaw(mcg59_t* rng)
{
    return (*rng)();
}

double mcg59Next(mcg59_t* rng)
{
    const double u = static_cast<double>(mcg59NextRaw(rng)) * 0x1p-59;
    // Rounding can produce 1.0, so cap at the largest double below it.
    return std::min(u, 0x1.fffffffffffffp-1);
}

static double sobolUnit(std::uint32_t bits)
{
    return (static_cast<double>(bits) + 0.5) * 0x1p-32;
}

double sobolAt(std::uint32_t index)
{
    // Boost starts with the first nonzero point.
    if (index == 0)
        return sobolUnit(0);

    SobolEngine engine(1);
    engine.seed(index - 1);
    return sobolUnit(engine());
}

UniformSampler::UniformSampler(rng_type_t type)
{
    if (type == RNG_SOBOL)
        sobol.emplace(1);
}

void UniformSampler::generate(double* samples, std::size_t n, std::uint64_t seed)
{
    if (!sobol)
    {
        mcg59_t rng;
        mcg59Init(&rng, seed);
        for (std::size_t i = 0; i < n; ++i)
            samples[i] = mcg59Next(&rng);
    }
    else if (n != 0)
    {
        sobol->seed();
        samples[0] = sobolUnit(0);
        for (std::size_t i = 1; i < n; ++i)
            samples[i] = sobolUnit((*sobol)());
    }
}

void generateUniformSamples(double* samples, std::size_t n, rng_type_t type, std::uint64_t seed)
{
    UniformSampler(type).generate(samples, n, seed);
}

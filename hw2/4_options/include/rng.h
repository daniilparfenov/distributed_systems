#ifndef RNG_H
#define RNG_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>

#include <boost/random/sobol.hpp>

enum rng_type_t
{
    RNG_MCG59,
    RNG_SOBOL
};

using mcg59_t = std::linear_congruential_engine<
    std::uint64_t, 302875106592253, 0, (std::uint64_t{1} << 59)>;

// Keep the low 59 bits of the seed and set the low bit to make it odd.
void mcg59Init(mcg59_t* rng, std::uint64_t seed);

// The first result is the state after one step from the normalized seed.
std::uint64_t mcg59NextRaw(mcg59_t* rng);

// Advance the state and return a point in (0, 1).
double mcg59Next(mcg59_t* rng);

// Return the zero-based Sobol point shifted by half a 32-bit grid step.
double sobolAt(std::uint32_t index);

class UniformSampler
{
public:
    explicit UniformSampler(rng_type_t type);
    void generate(double* samples, std::size_t n, std::uint64_t seed);

private:
    std::optional<boost::random::sobol_engine<std::uint32_t, 32>> sobol;
};

// Fill a caller-provided array of n doubles with points in (0, 1).
// Sobol starts at index 0, ignores seed, and supports at most 2^32 points.
void generateUniformSamples(double* samples, std::size_t n, rng_type_t type, std::uint64_t seed);

#endif  // RNG_H

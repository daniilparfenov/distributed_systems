#include "normal.h"
#include "rng.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

static void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(EXIT_FAILURE);
    }
}

static void testMCG59(void)
{
    // Computed with Python integers using (13**13 * x) % (2**59).
    const std::uint64_t expected[] = {
        UINT64_C(302875106592253), UINT64_C(458357793578900489), UINT64_C(130117127544889829),
        UINT64_C(214028503895537745), UINT64_C(129723886062288141), UINT64_C(506561892515206873)
    };
    mcg59_t raw;
    mcg59_t uniform;
    mcg59Init(&raw, 1);
    mcg59Init(&uniform, 1);

    for (std::size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
    {
        require(mcg59NextRaw(&raw) == expected[i], "MCG59 raw sequence");
        require(mcg59Next(&uniform) == static_cast<double>(expected[i]) * 0x1p-59, "MCG59 scaling");
    }

    mcg59Init(&raw, 1);
    mcg59Init(&uniform, UINT64_C(1) << 59);
    for (std::size_t i = 0; i < 4096; ++i)
    {
        const double point = mcg59Next(&raw);
        require(point > 0.0 && point < 1.0, "MCG59 open interval");
        require(point == mcg59Next(&uniform), "MCG59 reproducibility after seed normalization");
    }

    // These seeds produce 1 and (2^59 - 1) on their first step.
    mcg59Init(&uniform, UINT64_C(96488778224254805));
    require(mcg59Next(&uniform) == 0x1p-59, "MCG59 smallest point");
    mcg59Init(&uniform, UINT64_C(479971974079168683));
    require(mcg59Next(&uniform) == std::nextafter(1.0, 0.0), "MCG59 upper rounding boundary");
    std::puts("PASS MCG59");
}

static void testSobol(void)
{
    const double expected[] = {0.0, 0.5, 0.75, 0.25, 0.375, 0.875, 0.625, 0.125};
    const double shift = 0x1p-33;

    for (std::uint32_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
        require(sobolAt(i) == expected[i] + shift, "first eight Sobol points");

    require(sobolAt(UINT32_MAX) == 3.0 * shift, "last 32-bit Sobol index");
    require(sobolAt(UINT32_C(0xaaaaaaaa)) == 1.0 - shift, "largest Sobol point");

    constexpr std::uint32_t intervalCount = 1024;
    bool seen[intervalCount] = {false};
    for (std::uint32_t i = 0; i < intervalCount; ++i)
    {
        const double point = sobolAt(i);
        require(point > 0.0 && point < 1.0, "Sobol open interval");
        const auto interval = static_cast<std::size_t>(point * intervalCount);
        require(!seen[interval], "one Sobol point per dyadic interval");
        seen[interval] = true;
    }
    std::puts("PASS Sobol");
}

static void testUniformSamples(void)
{
    constexpr std::uint32_t sampleCount = 1025;
    const std::uint64_t seed = 12345;
    double buffer[sampleCount + 2] = {};
    buffer[0] = -1.0;
    buffer[sampleCount + 1] = -1.0;
    double* samples = buffer + 1;

    generateUniformSamples(samples, sampleCount, RNG_MCG59, seed);
    mcg59_t rng;
    mcg59Init(&rng, seed);
    for (std::size_t i = 0; i < sampleCount; ++i)
    {
        require(samples[i] > 0.0 && samples[i] < 1.0, "MCG59 sample range");
        require(samples[i] == mcg59Next(&rng), "MCG59 sample order and seed");
    }
    require(buffer[0] == -1.0 && buffer[sampleCount + 1] == -1.0, "MCG59 sample buffer bounds");

    UniformSampler sobol(RNG_SOBOL);
    sobol.generate(samples, sampleCount, seed);
    for (std::uint32_t i = 0; i < sampleCount; ++i)
    {
        require(samples[i] > 0.0 && samples[i] < 1.0, "Sobol sample range");
        require(samples[i] == sobolAt(i), "Sobol sample order");
    }
    require(buffer[0] == -1.0 && buffer[sampleCount + 1] == -1.0, "Sobol sample buffer bounds");

    double singleSample = 0.0;
    sobol.generate(&singleSample, 1, 1);
    require(singleSample == samples[0], "single Sobol sample with a different seed");
    std::puts("PASS uniform samples");
}

static void testNormal(void)
{
    require(normalInvCDF(0.5) == 0.0, "standard normal median");
    require(std::fabs(normalInvCDF(0.025) + 1.959963984540054) < 1e-12, "standard normal 2.5% quantile");
    require(std::fabs(normalInvCDF(0.975) - 1.959963984540054) < 1e-12, "standard normal 97.5% quantile");
    require(std::fabs(normalInvCDF(0x1p-59) + 8.694962387643603) < 1e-12, "standard normal lower tail");
    require(std::fabs(normalInvCDF(std::nextafter(1.0, 0.0)) - 8.209536151601386) < 1e-12,
            "standard normal upper tail");

    double previous = -INFINITY;
    for (std::uint32_t i = 1; i < 4096; ++i)
    {
        const double u = i * 0x1p-12;
        const double z = normalInvCDF(u);
        require(z > previous, "standard normal quantile monotonicity");
        require(std::fabs(z + normalInvCDF(1.0 - u)) < 1e-12, "standard normal quantile symmetry");
        require(std::fabs(normalCDF(z) - u) < 1e-12, "standard normal quantile round trip");
        previous = z;
    }

    mcg59_t rng;
    mcg59Init(&rng, 1);
    for (std::uint32_t i = 0; i < 4096; ++i)
    {
        require(std::isfinite(normalInvCDF(mcg59Next(&rng))), "finite quantile from MCG59");
        require(std::isfinite(normalInvCDF(sobolAt(i))), "finite quantile from Sobol");
    }
    std::puts("PASS normal quantiles");
}

int main(void)
{
    testMCG59();
    testSobol();
    testUniformSamples();
    testNormal();
    return EXIT_SUCCESS;
}

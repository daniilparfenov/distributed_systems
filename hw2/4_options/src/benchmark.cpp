#include "benchmark.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/version.hpp>
#include <omp.h>

#include "monte_carlo.h"
#include "rng.h"

namespace
{

constexpr std::size_t scalingSize = 1u << 20;
constexpr std::array<std::size_t, 7> accuracySizes = {1u << 8, 1u << 10, 1u << 12, 1u << 14,
                                                      1u << 16, 1u << 18, 1u << 20};
constexpr std::array<std::size_t, 7> performanceSizes = {1u << 10, 1u << 12, 1u << 14, 1u << 16,
                                                         1u << 18, 1u << 20, 1u << 22};
constexpr std::uint64_t performanceSeed = 1;
constexpr int accuracySeeds = 12;
constexpr std::size_t repeats = 5;
constexpr rng_type_t generators[] = {RNG_MCG59, RNG_SOBOL};

struct Benchmark
{
    std::ostream& csv;
    const option_params_t& params;
    double exactPrice;
};

struct BenchmarkCase
{
    const char* experiment;
    rng_type_t rng;
    std::size_t n;
    std::uint64_t seed;
};

struct Mode
{
    bool parallel;
    int requestedThreads;
    int threads;
};

constexpr Mode sequential{false, 1, 1};

struct Measurement
{
    double price;
    double generation;
    double computation;
    double total;
};

std::ofstream openOutput(const std::filesystem::path& path)
{
    std::ofstream output(path);
    if (!output)
        throw std::runtime_error("Could not open " + path.string());
    output.exceptions(std::ios::badbit | std::ios::failbit);
    return output;
}

std::string cpuModel()
{
    std::ifstream cpuInfo("/proc/cpuinfo");
    for (std::string line; std::getline(cpuInfo, line);)
    {
        if (line.starts_with("model name"))
            return line.substr(line.find(':') + 2);
    }
    return "unknown";
}

void writeMetadata(const std::filesystem::path& csvPath, int maxThreads)
{
    auto path = csvPath;
    path += ".meta.txt";
    auto output = openOutput(path);
    output << "cpu=" << cpuModel() << '\n'
           << "compiler=" << __VERSION__ << '\n'
           << "cxx_standard=" << __cplusplus << '\n'
           << "boost=" << BOOST_LIB_VERSION << '\n'
           << "openmp=" << _OPENMP << '\n'
#ifdef __OPTIMIZE__
           << "optimized_build=yes\n"
#else
           << "optimized_build=no\n"
#endif
           << "available_processors=" << omp_get_num_procs() << '\n'
           << "benchmark_thread_cap=" << maxThreads << '\n'
           << "openmp_dynamic=" << omp_get_dynamic() << '\n'
           << "openmp_places=" << omp_get_num_places() << '\n'
           << "openmp_proc_bind=" << omp_get_proc_bind() << '\n';

    constexpr const char* settings[] = {"OMP_NUM_THREADS", "OMP_THREAD_LIMIT", "OMP_PLACES",
                                        "OMP_PROC_BIND", "OMP_WAIT_POLICY"};
    for (const char* setting : settings)
    {
        if (const char* value = std::getenv(setting))
            output << setting << '=' << value << '\n';
    }
    output.close();
}

void writeEstimate(const Benchmark& benchmark, const BenchmarkCase& testCase, Mode mode,
                   std::size_t repeatCount, double price)
{
    auto& csv = benchmark.csv;
    const auto& [s0, k, r, sigma, t] = benchmark.params;
    csv << testCase.experiment << ',' << (testCase.rng == RNG_MCG59 ? "MCG59" : "Sobol") << ','
        << (mode.parallel ? "openmp" : "sequential") << ',' << testCase.n << ',' << mode.threads << ','
        << mode.requestedThreads << ',';
    if (testCase.rng == RNG_MCG59)
        csv << testCase.seed;
    else
        csv << "NA";
    csv << ',' << repeatCount << ',' << s0 << ',' << k << ',' << r << ',' << sigma << ',' << t << ','
        << benchmark.exactPrice << ',' << price << ',' << std::abs(price - benchmark.exactPrice);
}

void measureAccuracy(const Benchmark& benchmark, double* samples)
{
    for (rng_type_t rng : generators)
    {
        UniformSampler sampler(rng);
        mcg59_t seedStream;
        mcg59Init(&seedStream, performanceSeed);
        std::uint64_t seed = performanceSeed;
        const int trials = rng == RNG_MCG59 ? accuracySeeds : 1;

        for (int trial = 0; trial < trials; ++trial)
        {
            if (trial > 0)
            {
                // Split one MCG59 stream into disjoint blocks of the largest accuracy sample size.
                seedStream.discard(accuracySizes.back() - 1);
                seed = mcg59NextRaw(&seedStream);
            }
            sampler.generate(samples, accuracySizes.back(), seed);
            for (std::size_t n : accuracySizes)
            {
                const double price = monteCarloSequential(&benchmark.params, samples, n);
                writeEstimate(benchmark, {"accuracy", rng, n, seed}, sequential, 1, price);
                benchmark.csv << ",,,,,,,\n";
            }
        }
    }
}

double median(std::array<double, repeats>& values)
{
    std::sort(values.begin(), values.end());
    return 0.5 * (values[(values.size() - 1) / 2] + values[values.size() / 2]);
}

Mode configureOpenMP(int requestedThreads)
{
    omp_set_num_threads(requestedThreads);
    int actualThreads = 1;
#pragma omp parallel default(none) shared(actualThreads)
    {
#pragma omp master
        actualThreads = omp_get_num_threads();
    }
    return {true, requestedThreads, actualThreads};
}

Measurement measure(const Benchmark& benchmark, const BenchmarkCase& testCase, Mode mode,
                    UniformSampler& sampler, double* samples)
{
    const auto solve = mode.parallel ? monteCarloParallel : monteCarloSequential;
    auto generate = [&] { sampler.generate(samples, testCase.n, testCase.seed); };
    generate();
    const double warmupPrice = solve(&benchmark.params, samples, testCase.n);
    double price = warmupPrice;

    std::array<double, repeats> generation;
    std::array<double, repeats> computation;
    std::array<double, repeats> total;
    for (std::size_t i = 0; i < repeats; ++i)
    {
        const double start = omp_get_wtime();
        generate();
        const double generated = omp_get_wtime();
        price = solve(&benchmark.params, samples, testCase.n);
        const double end = omp_get_wtime();

        if (!(std::abs(price - warmupPrice) <= 1e-10 + 1e-10 * std::abs(warmupPrice)))
            throw std::runtime_error("The measured price differs from the warm-up price");
        generation[i] = generated - start;
        computation[i] = end - generated;
        total[i] = end - start;
    }
    return {price, median(generation), median(computation), median(total)};
}

void writeTiming(const Benchmark& benchmark, const BenchmarkCase& testCase, Mode mode,
                 const Measurement& measurement, const Measurement& baseline)
{
    if (measurement.computation <= 0 || measurement.total <= 0)
        throw std::runtime_error("The timer could not resolve a benchmark interval");

    const double computeSpeedup = baseline.computation / measurement.computation;
    const double totalSpeedup = baseline.total / measurement.total;
    writeEstimate(benchmark, testCase, mode, repeats, measurement.price);
    benchmark.csv << ',' << measurement.generation << ',' << measurement.computation << ','
                  << measurement.total << ',' << computeSpeedup << ',' << computeSpeedup / mode.threads
                  << ',' << totalSpeedup << ',' << totalSpeedup / mode.threads << '\n';
}

void measurePerformance(const Benchmark& benchmark, const BenchmarkCase& testCase,
                        std::span<const int> threadCounts, double* samples)
{
    UniformSampler sampler(testCase.rng);
    const auto baseline = measure(benchmark, testCase, sequential, sampler, samples);
    writeTiming(benchmark, testCase, sequential, baseline, baseline);
    for (int threads : threadCounts)
    {
        const Mode mode = configureOpenMP(threads);
        const auto result = measure(benchmark, testCase, mode, sampler, samples);
        const double priceScale = std::max(std::abs(result.price), std::abs(baseline.price));
        if (std::abs(result.price - baseline.price) > 1e-10 + 1e-10 * priceScale)
            throw std::runtime_error("The OpenMP price differs from the sequential baseline");

        writeTiming(benchmark, testCase, mode, result, baseline);
    }
}

}  // namespace

void runBenchmarks(const option_params_t& params, const std::filesystem::path& csvPath)
{
    const int maxThreads = std::min({16, omp_get_max_threads(), omp_get_num_procs(), omp_get_thread_limit()});
    omp_set_dynamic(0);
    std::vector<int> threadCounts;
    for (int threads = 1; threads <= maxThreads; threads *= 2)
        threadCounts.push_back(threads);
    if (threadCounts.back() != maxThreads)
        threadCounts.push_back(maxThreads);
    const int sizeThreads[] = {std::min(4, maxThreads)};

    if (csvPath.has_parent_path())
        std::filesystem::create_directories(csvPath.parent_path());
    auto csv = openOutput(csvPath);
    writeMetadata(csvPath, maxThreads);
    csv << std::setprecision(std::numeric_limits<double>::max_digits10)
        << "experiment,rng,mode,n,threads,requested_threads,seed,repeats,s0,k,r,sigma,t,"
           "exact_price,estimated_price,abs_error,generation_time_s,computation_time_s,total_time_s,"
           "compute_speedup,compute_efficiency,total_speedup,total_efficiency\n";

    const Benchmark benchmark{csv, params, blackScholes(&params)};
    std::vector<double> samples(performanceSizes.back());
    measureAccuracy(benchmark, samples.data());
    for (rng_type_t rng : generators)
    {
        measurePerformance(benchmark, {"thread_count", rng, scalingSize, performanceSeed},
                           threadCounts, samples.data());
        for (std::size_t n : performanceSizes)
            measurePerformance(benchmark, {"sample_count", rng, n, performanceSeed}, sizeThreads, samples.data());
    }
    csv.close();
}

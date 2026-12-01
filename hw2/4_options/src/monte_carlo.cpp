#include "monte_carlo.h"

#include <cmath>

#include "normal.h"

namespace
{

struct MonteCarloModel
{
    double spot;       // Текущая цена акции S0.
    double strike;     // Цена K, по которой держатель опциона вправе купить акцию.
    double drift;      // Неслучайная часть изменения логарифма цены за срок T.
    double diffusion;  // Масштаб случайной части изменения логарифма цены, sigma * sqrt(T).
    double discount;   // Коэффициент e^(-rT) для пересчёта будущей выплаты в сегодняшние деньги.
};

MonteCarloModel prepareModel(const option_params_t& params)
{
    const double rateTime = params.r * params.T;
    const double diffusion = params.sigma * std::sqrt(params.T);
    return {
        .spot = params.S0,
        .strike = params.K,
        .drift = rateTime - 0.5 * diffusion * diffusion,
        .diffusion = diffusion,
        .discount = std::exp(-rateTime)
    };
}

double computePayoff(double u, const MonteCarloModel& model)
{
    const double z = normalInvCDF(u);
    const double stockAtExpiry = model.spot * std::exp(model.drift + model.diffusion * z);
    return std::fmax(stockAtExpiry - model.strike, 0.0);
}

}  // namespace

double monteCarloSequential(const option_params_t* params, const double* samples, std::size_t n)
{
    const auto model = prepareModel(*params);
    double sum = 0.0;
    for (std::size_t i = 0; i < n; ++i)
        sum += computePayoff(samples[i], model);

    return model.discount * (sum / static_cast<double>(n));
}

double monteCarloParallel(const option_params_t* params, const double* samples, std::size_t n)
{
    const auto model = prepareModel(*params);
    double sum = 0.0;
#pragma omp parallel for default(none) shared(samples, n, model) schedule(static) reduction(+ : sum)
    for (std::size_t i = 0; i < n; ++i)
        sum += computePayoff(samples[i], model);

    return model.discount * (sum / static_cast<double>(n));
}

#include "option.h"

#include <cmath>

#include "normal.h"

double blackScholes(const option_params_t* params)
{
    if (params->T == 0.0)
        return std::fmax(params->S0 - params->K, 0.0);

    const double rateTime = params->r * params->T;
    const double discountedStrike = params->K * std::exp(-rateTime);

    if (params->sigma == 0.0)
        return std::fmax(params->S0 - discountedStrike, 0.0);

    const double diffusion = params->sigma * std::sqrt(params->T);
    const double logForwardMoneyness = std::log(params->S0) - std::log(params->K) + rateTime;
    const double moneyness = logForwardMoneyness / diffusion;
    const double d1 = moneyness + 0.5 * diffusion;
    const double d2 = moneyness - 0.5 * diffusion;
    return params->S0 * normalCDF(d1) - discountedStrike * normalCDF(d2);
}

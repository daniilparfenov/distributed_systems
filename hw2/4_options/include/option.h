#ifndef OPTION_H
#define OPTION_H

struct option_params_t
{
    double S0;
    double K;
    double r;
    double sigma;
    double T;
};

// Requires valid params with finite values, S0 and K > 0, and sigma and T >= 0.
double blackScholes(const option_params_t* params);

#endif  // OPTION_H

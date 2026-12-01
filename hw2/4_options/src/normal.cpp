#include "normal.h"

#include <boost/math/distributions/normal.hpp>

static const boost::math::normal standardNormal;

double normalCDF(double x)
{
    return boost::math::cdf(standardNormal, x);
}

double normalInvCDF(double u)
{
    return boost::math::quantile(standardNormal, u);
}

#include "PrismDSP.h"

namespace prism
{
float colorFunction (int model, float x)
{
    return model == 0 ? std::tanh (x) : std::atan (x);
}

namespace
{
double primitive (int model, double value)
{
    if (model == 0)
    {
        const auto magnitude = std::abs (value);
        return magnitude + std::log1p (std::exp (-2.0 * magnitude)) - std::log (2.0);
    }
    return value * std::atan (value) - 0.5 * std::log1p (value * value);
}
}

float colorResidual (int model, float drive, float current, float previous)
{
    if (drive < 1.0e-5f)
        return 0.0f;
    const auto z = double (drive) * current;
    const auto old = double (drive) * previous;
    const auto middle = 0.5 * (z + old);
    // First-order antiderivative antialiasing. The linear term is removed so the
    // residual can sit beside an independent boost/cut path.
    const auto shaped = std::abs (z - old) > 0.0001
        ? (primitive (model, z) - primitive (model, old)) / (z - old)
        : double (colorFunction (model, float (middle)));
    return float ((shaped - middle) / drive);
}
// Reuse the previous sample's exact antiderivative when drive and model have not
// changed. This is algebraically identical to computing it twice every sample.
float colorResidualCached(int model,float drive,float current,float previous,ColorResidualCache& cache)
{
    if(drive<1e-5f){cache.valid=false;return 0;}
    const double z=double(drive)*current,old=double(drive)*previous,middle=.5*(z+old);
    if(std::abs(z-old)<=.0001)
    {
        cache.valid=false;
        return float((double(colorFunction(model,float(middle)))-middle)/drive);
    }
    const double now=primitive(model,z);
    const double before=cache.valid&&cache.drive==drive&&cache.model==model?cache.previousPrimitive:primitive(model,old);
    cache.previousPrimitive=now;cache.drive=drive;cache.model=model;cache.valid=true;
    return float(((now-before)/(z-old)-middle)/drive);
}

}

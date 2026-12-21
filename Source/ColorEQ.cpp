#include "PrismDSP.h"

namespace prism
{
void ColorBand::prepare (double sr)
{
    setShape (boost, sr, 0, 1000.0f, 1.0f, 0.0f);
    setShape (cut, sr, 0, 1000.0f, 1.0f, 0.0f);
    setShape (isolate, sr, 6, 1000.0f, 1.0f, 0.0f);
    boost.reset(); cut.reset(); isolate.reset();
    mix = enabled = previous = 0.0f;
    residualCache={};
    smoothing = float (1.0 - std::exp (-1.0 / (sr * 0.008)));
    coeffRate = -1.0;
    appliedDriveDb = -1000.0f;
}

void ColorBand::configure (double sr, int shape, float boostHz, float boostQ, float boostDb,
                           float cutHz, float cutQ, float cutDb, float isolateHz, float isolateQ,
                           int saturation, float driveDb, float mixAmount, float enabledAmount)
{
    model = saturation;
    target = mixAmount;
    active = enabledAmount;
    if (driveDb != appliedDriveDb)
    {
        drive = juce::Decibels::decibelsToGain (driveDb);
        appliedDriveDb = driveDb;
    }
    const bool same = coeffRate == sr && coeffShape == shape
                   && coeffBoostHz == boostHz && coeffBoostQ == boostQ && coeffBoostDb == boostDb
                   && coeffCutHz == cutHz && coeffCutQ == cutQ && coeffCutDb == cutDb
                   && coeffIsolateHz == isolateHz && coeffIsolateQ == isolateQ;
    if (same)
        return;
    setShape (boost, sr, shape, boostHz, boostQ, boostDb);
    setShape (cut, sr, shape, cutHz, cutQ, -cutDb);
    setShape (isolate, sr, 6, isolateHz, isolateQ, 0.0f);
    coeffRate = sr;
    coeffShape = shape;
    coeffBoostHz = boostHz;
    coeffBoostQ = boostQ;
    coeffBoostDb = boostDb;
    coeffCutHz = cutHz;
    coeffCutQ = cutQ;
    coeffCutDb = cutDb;
    coeffIsolateHz = isolateHz;
    coeffIsolateQ = isolateQ;
}

float ColorBand::process (float x,bool audible,int branch,float* delta)
{
    const auto boosted=boost.processSample(x);
    const auto shaped=cut.processSample(boosted);
    const auto isolated = float (isolate.processSample (shaped));
    float residual = 0.0f;
    if (audible && (mix > 0.00001f || target > 0.0f))
        residual=colorResidualCached(model,drive,isolated,previous,residualCache);
    else residualCache.valid=false;
    previous = isolated;
    mix += smoothing * (target - mix);
    enabled += smoothing * (active - enabled);
    const float total=enabled*(float(shaped-x)+mix*residual);
    if(delta)*delta=branch==0?enabled*float(boosted-x):branch==1?enabled*float(shaped-boosted):total;
    return total;
}

void AirShelf::prepare (double sr)
{
    gain.reset (sr, 0.015);
    gain.setCurrentAndTargetValue (0);
    memory = previous = 0;
    cachedRate = -1.0;
    cachedHz = -1.0;
    cachedDb = -1000.0f;
}

void AirShelf::configure (double sr, double hz, float db)
{
    if (cachedRate != sr || cachedHz != hz)
    {
        // Match the analogue high-pass magnitude at Nyquist, including ultrasonic corners.
        pole = float (std::exp (-juce::MathConstants<double>::twoPi * hz / sr));
        const double nyquist = sr * 0.5;
        feed = float (0.5 * (1.0 + pole) * nyquist / std::hypot (nyquist, hz));
        cachedRate = sr;
        cachedHz = hz;
    }
    if (cachedDb != db)
    {
        gain.setTargetValue (juce::Decibels::decibelsToGain (db) - 1.0f);
        cachedDb = db;
    }
}

float AirShelf::process (float x)
{
    memory = pole * memory + feed * (x - previous);
    previous = x;
    return x + gain.getNextValue() * memory;
}

void ColorEngine::prepare (double sampleRate)
{
    for (auto& channel : bands)
        for (auto& band : channel)
            band.prepare (sampleRate);
    for (auto& shelf : shelves)
        shelf.prepare (sampleRate);
}

float ColorEngine::process (int channel,float delayed,bool audible,int selectedBand,float* delta,int branch)
{
    float colored = delayed;
    if(delta)*delta=0;
    for(int i=0;i<colorBands;++i)
    {
        const float contribution=bands[channel][i].process(delayed,audible,branch,delta&&i==selectedBand?delta:nullptr);
        colored+=contribution;
    }
    return shelves[channel].process (colored);
}
}

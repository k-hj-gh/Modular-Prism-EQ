#include "PrismDSP.h"

namespace prism
{
void PrecisionBand::prepare (double sampleRate)
{
    sr = sampleRate;
    setShape (eq, sr, 0, hz, q, 0.0f);
    setShape (detector, sr, 6, hz, q, 0.0f);
    eq.reset();
    detector.reset();
    for (auto& section : extra)
    {
        setShape (section, sr, 0, hz, q, 0.0f);
        section.reset();
    }
    envelope = blend = 0.0f;
    appliedDynamicDb = 0.0f;
    appliedShape = appliedStages = -1;
    appliedHz = appliedQ = -1;
    attack = float (std::exp (-1.0 / (sr * 0.015)));
    release = float (std::exp (-1.0 / (sr * 0.12)));
    coefficient = float (1.0 - std::exp (-1.0 / (sr * 0.008)));
}

bool PrecisionBand::dynamicActive() const
{
    if (dynamicsMode == 0)
        return std::abs (range) > 0.01f;
    return maxChange > 0.01f && std::abs (ratio - 1.0f) > 0.001f;
}

void PrecisionBand::update()
{
    float dynamic = 0.0f;
    if (shape <= 2 && (dynamicsMode==0 ? range!=0 : maxChange!=0 && ratio!=1))
    {
        const auto level = juce::Decibels::gainToDecibels (std::sqrt (std::max (envelope, 0.0f)), -120.0f);
        dynamic = dynamicsMode == 0 ? range * juce::jlimit (0.0f, 1.0f, (level - threshold) / 18.0f)
                                    : dynamicsGain (level, threshold, ratio, knee, dynamicsMode == 2, maxChange);
    }
    appliedDynamicDb = dynamic;
    const auto cut = shape == 3 || shape == 4;
    const auto sectionQ = [this] (int section)
    {
        return 0.5f / std::cos (juce::MathConstants<float>::pi * float (2 * section + 1) / float (4 * stages));
    };
    const auto safeHz = juce::jlimit (10.0f, float (sr * 0.47), hz);
    const float targetGain=gain+dynamic;
    if(appliedShape==shape && appliedStages==stages && appliedHz==safeHz && appliedQ==q && appliedGain==targetGain)
        return;
    const bool detectorChanged=appliedHz!=safeHz || appliedQ!=q;
    appliedShape=shape; appliedStages=stages; appliedHz=safeHz; appliedQ=q; appliedGain=targetGain;
    setShape (eq, sr, shape, safeHz, cut && stages > 1 ? sectionQ (0) : q, targetGain);
    if (cut)
        for (int i = 1; i < stages; ++i)
            setShape (extra[static_cast<size_t> (i - 1)], sr, shape, safeHz, sectionQ (i), 0.0f);
    if(detectorChanged) setShape (detector, sr, 6, safeHz, q, 0.0f);
}

float PrecisionBand::process (float x)
{
    const auto measured = detector.processSample (x);
    const auto power = float (measured * measured);
    envelope = power + (envelope - power) * (power > envelope ? attack : release);
    blend += coefficient * (float (enabled) - blend);
    auto filtered = eq.processSample (x);
    if (shape == 3 || shape == 4)
        for (int i = 1; i < stages; ++i)
            filtered = extra[static_cast<size_t> (i - 1)].processSample (filtered);
    if (! std::isfinite (filtered))
    {
        eq.reset();
        detector.reset();
        for (auto& section : extra)
            section.reset();
        envelope = 0.0f;
        return x;
    }
    return x + blend * float (filtered - x);
}

void processPlacement (PrecisionBand& a, PrecisionBand& b, int mode, float& l, float& r)
{
    if (mode >= 3)
    {
        const float mid = (l + r) * 0.5f, side = (l - r) * 0.5f;
        const float nextMid = a.process (mid), nextSide = b.process (side);
        const float delta = mode == 3 ? nextMid - mid : nextSide - side;
        l += delta;
        r += mode == 3 ? delta : -delta;
        return;
    }
    const float left = a.process (l), right = b.process (r);
    if (mode != 2) l = left;
    if (mode != 1) r = right;
}

void PrecisionEngine::prepare (double sampleRate)
{
    haveKernel = false;
    for (auto& phase : linear)
        phase.prepare();
    for (auto& channel : bands)
        for (auto& band : channel)
            band.prepare (sampleRate);
}

void PrecisionEngine::applyBand (int index, float& left, float& right, const int* placements, int channels)
{
    const int mode = placements[index];
    if (channels == 2)
        processPlacement (bands[0][index], bands[1][index], mode, left, right);
    else if (mode != 2 && mode != 4)
        left = bands[0][index].process (left);
}

void PrecisionEngine::refreshCoefficients()
{
    for (auto& channel : bands)
        for (auto& band : channel)
            band.update();
}

PrecisionEngine::LinearPhaseGate PrecisionEngine::linearPhaseGate (const int* placements, bool parallel) const
{
    LinearPhaseGate gate;
    gate.parallel = parallel;
    if (parallel)
        gate.allowed = false;
    for (int i = 0; i < precisionBands; ++i)
    {
        if (! bands[0][i].enabled && ! bands[1][i].enabled)
            continue;
        if (placements[i] != 0)
        {
            gate.splitChannel = true;
            gate.allowed = false;
        }
        if (bands[0][i].dynamicActive() || bands[1][i].dynamicActive())
        {
            gate.dynamic = true;
            gate.allowed = false;
        }
    }
    return gate;
}

bool PrecisionEngine::canUseLinearPhase (const int* placements, bool parallel) const
{
    return linearPhaseGate (placements, parallel).allowed;
}

void PrecisionEngine::installKernel (const float* natural, bool crossfade)
{
    if (crossfade && haveKernel)
    {
        linear[0].beginCrossfade (natural, 128);
        linear[1].beginCrossfade (natural, 128);
    }
    else
    {
        linear[0].installImmediate (natural);
        linear[1].installImmediate (natural);
    }
    haveKernel = true;
}

void PrecisionEngine::installKernel(const PrecisionKernel& kernel,bool crossfade)
{
    const bool fading=crossfade&&haveKernel;
    installKernel(kernel.coeffs.data(),crossfade);
    for(auto& phase:linear)phase.setBandKernels(kernel.bandDeltas,fading);
}

void PrecisionEngine::processSample (float& left, float& right, float delayedLeft, float delayedRight,
                                     float directLeft, float directRight, const int* placements,
                                     int channels, float phaseBlend, bool parallel,int selectedBand,std::array<float,2>* delta)
{
    std::array<float,2> iirDelta{};
    auto run = [&] (float& l, float& r)
    {
        for(int i=0;i<precisionBands;++i)
        {
            const float beforeL=l,beforeR=r;
            applyBand(i,l,r,placements,channels);
            if(i==selectedBand)iirDelta={l-beforeL,r-beforeR};
        }
    };

    float iirL = delayedLeft, iirR = delayedRight;
    if (! parallel)
        run (iirL, iirR);
    else
    {
        float accL = 0.0f, accR = 0.0f;
        for (int i = 0; i < precisionBands; ++i)
        {
            float l = delayedLeft, r = delayedRight;
            applyBand (i, l, r, placements, channels);
            if(i==selectedBand)iirDelta={l-delayedLeft,r-delayedRight};
            accL += l - delayedLeft;
            accR += r - delayedRight;
        }
        iirL += accL;
        iirR += accR;
    }

    const float blend = haveKernel ? phaseBlend : 0.0f;
    float firDeltaL=0,firDeltaR=0;
    const float firL=linear[0].process(directLeft,blend>0,selectedBand,delta?&firDeltaL:nullptr);
    const float firR=linear[1].process(directRight,channels==2&&blend>0,selectedBand,delta?&firDeltaR:nullptr);
    if(delta)*delta={std::lerp(iirDelta[0],firDeltaL,blend),std::lerp(iirDelta[1],firDeltaR,blend)};
    left = iirL + blend * (firL - iirL);
    right = iirR + blend * (firR - iirR);
}
}

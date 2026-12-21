#include "PrismDSP.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace prism
{
namespace
{
uint64_t elapsedNs (std::chrono::steady_clock::time_point start)
{
    return uint64_t (std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now() - start).count());
}

bool spectrumDiffers (const SpectralChannel::Spectrum& left, const SpectralChannel::Spectrum& right)
{
    for (int k = 0; k < bins; ++k)
        if (left[static_cast<size_t> (k)] != right[static_cast<size_t> (k)])
            return true;
    return false;
}

bool gainAlgorithm (int algorithm)
{
    return algorithm == 0 || algorithm == 1 || algorithm == 3;
}
}

void SpectralChannel::prepare (double sampleRate)
{
    sr = float (sampleRate);
    displayValid.store (false, std::memory_order_relaxed);
    for (int i = 0; i < displayBins; ++i)
    {
        const float hz = 20.0f * std::pow (1100.0f, float (i) / float (displayBins - 1));
        displayIndices[i] = std::clamp (juce::roundToInt (hz * fftSize / sr), 1, bins - 1);
    }
    input.fill (0.0f);
    output.fill (0.0f);
    deltaOutput.fill(0);lastDelta=0;
    for (auto& state : dynamicGain)
        state.fill (0.0f);
    for (int i = 0; i < fftSize; ++i)
    {
        const auto hann = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * float (i) / float (fftSize));
        window[i] = std::sqrt (juce::jmax (0.0f, hann));
    }
    attack = 1.0f - std::exp (-float (hop) / (sr * 0.025f));
    release = 1.0f - std::exp (-float (hop) / (sr * 0.12f));
    prepareTargetSegments (curveSegment.data(), curveFraction.data(), sr);
    prepareBarkIntervals (barkLow.data(), barkHigh.data(), sr);
    maskValid.fill (0);
    cost = {};
    index = count = 0;
}

void SpectralChannel::prepareMasks (const Nodes& nodes)
{
    for (int n = 0; n < spectralNodes; ++n)
    {
        const auto& node = nodes[static_cast<size_t> (n)];
        const bool reusable = ! disableMaskCache && maskValid[static_cast<size_t> (n)] != 0
                           && cachedLow[static_cast<size_t> (n)] == node.low
                           && cachedHigh[static_cast<size_t> (n)] == node.high
                           && cachedAmount[static_cast<size_t> (n)] == node.amount;
        if (reusable)
        {
            ++cost.maskReuses;
            continue;
        }
        const auto low = juce::jmin (node.low, node.high);
        const auto high = juce::jmax (node.low, node.high);
        auto& cached = cachedWeight[static_cast<size_t> (n)];
        for (int k = 0; k < bins; ++k)
        {
            const auto hz = float (k) * sr / float (fftSize);
            const auto lower = low <= 20.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, (hz - low) / (0.15f * low));
            const auto upper = high >= 22000.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, (high - hz) / (0.15f * high));
            const auto edge = lower * upper;
            const auto windowed = edge * edge * (3.0f - 2.0f * edge);
            cached[static_cast<size_t> (k)] = windowed * node.amount;
        }
        cachedLow[static_cast<size_t> (n)] = node.low;
        cachedHigh[static_cast<size_t> (n)] = node.high;
        cachedAmount[static_cast<size_t> (n)] = node.amount;
        maskValid[static_cast<size_t> (n)] = 1;
        ++cost.maskBuilds;
    }
}

void SpectralChannel::buildAnalysis (const Spectrum& source)
{
    prefix[0] = 0.0f;
    for (int k = 0; k < bins; ++k)
    {
        level[static_cast<size_t> (k)] = juce::Decibels::gainToDecibels (std::abs (source[static_cast<size_t> (k)]) * (2.0f / fftSize), -100.0f);
        prefix[static_cast<size_t> (k + 1)] = prefix[static_cast<size_t> (k)] + level[static_cast<size_t> (k)];
    }
    ++cost.analysisBuilds;
}

void SpectralChannel::resetHistory(bool clearLearned)
{
    input.fill(0);output.fill(0);deltaOutput.fill(0);lastDelta=0;
    for(auto& state:dynamicGain)state.fill(0);
    index=0;count=hopOffset;deltaTarget=-1;displayValid.store(false,std::memory_order_relaxed);
    if(clearLearned)learned.clear();
}

void SpectralChannel::setDeltaTarget(int node)
{
    if(node==deltaTarget)return;
    deltaTarget=node;
    deltaOutput.fill(0);
    lastDelta=0;
}

bool SpectralChannel::push (float x, float& y)
{
    lastDelta=deltaOutput[index];deltaOutput[index]=0;
    y = output[static_cast<size_t> (index)];
    output[static_cast<size_t> (index)] = 0.0f;
    input[static_cast<size_t> (index)] = x;
    index = (index + 1) % fftSize;
    if (++count < hop)
        return false;
    count = 0;
    return true;
}

float SpectralChannel::process (float x, const Nodes& nodes, bool serial)
{
    float y = 0.0f;
    if (push (x, y))
    {
        prepareMasks (nodes);
        render (nodes, serial);
    }
    return y;
}

SpectralDisplay SpectralChannel::readDisplay() const
{
    displayRequested.store (true, std::memory_order_relaxed);
    SpectralDisplay display;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        const auto before = displayVersion.load (std::memory_order_acquire);
        if ((before & 1u) != 0 || ! displayValid.load (std::memory_order_relaxed))
            continue;
        for (int i = 0; i < displayBins; ++i)
        {
            display.input[i] = displayInput[i].load (std::memory_order_relaxed);
            display.output[i] = displayOutput[i].load (std::memory_order_relaxed);
            display.learnedDb[i] = displayLearnedDb[i].load (std::memory_order_relaxed);
            display.learnedConfidence[i] = displayLearnedConfidence[i].load (std::memory_order_relaxed);
        }
        for (int node = 0; node < displayNodes; ++node)
        {
            display.node[node].algorithm = displayAlgorithm[node].load (std::memory_order_relaxed);
            for (int i = 0; i < displayBins; ++i)
                display.node[node].change[i] = displayChange[node][i].load (std::memory_order_relaxed);
        }
        std::atomic_thread_fence (std::memory_order_acquire);
        if (before == displayVersion.load (std::memory_order_relaxed))
        {
            display.valid = true;
            return display;
        }
    }
    return {};
}

bool SpectralChannel::isSilentFrame() const
{
    const auto silent=[](const auto& values)
    {
        return std::all_of(values.begin(),values.end(),[](float v){return v==0.0f;});
    };
    if(!silent(input))return false;
    // Only elide an exactly silent frame with already-neutral dynamics.
    // Existing overlap-add output and learned profile remain untouched.
    return std::all_of(dynamicGain.begin(),dynamicGain.end(),silent);
}

void SpectralChannel::render (const Nodes& nodes, bool serial)
{
    ++cost.frames;
    if (learnMode == 3)
        learned.clear();
    if(isSilentFrame())
    {
        displayValid.store(false,std::memory_order_relaxed);
        return;
    }
    const bool learning = learnMode == 1;
    if (! learning && std::none_of (nodes.begin(), nodes.end(), [] (const Node& node)
    {
        return node.enabled && node.amount > 0.0f && node.limit > 0.0f;
    }))
    {
        displayValid.store (false, std::memory_order_relaxed);
        for (auto& state : dynamicGain)
            state.fill (0.0f);
        for (int i = 0; i < fftSize; ++i)
        {
            const int at = (index + i) % fftSize;
            output[static_cast<size_t> (at)] += input[static_cast<size_t> (at)] * window[static_cast<size_t> (i)] * window[static_cast<size_t> (i)] * 0.5f;
        }
        return;
    }

    prepareMasks (nodes);
    const auto forwardStart = std::chrono::steady_clock::now();
    for (int i = 0; i < fftSize; ++i)
        work[static_cast<size_t> (i)] = input[static_cast<size_t> ((index + i) % fftSize)] * window[static_cast<size_t> (i)];
    fft.performRealOnlyForwardTransform (work.data(), true);
    for (int k = 0; k < bins; ++k)
        original[static_cast<size_t> (k)] = { work[static_cast<size_t> (2 * k)], work[static_cast<size_t> (2 * k + 1)] };
    result = original;
    cost.forwardNs += elapsedNs (forwardStart);
    if (learning)
        learned.observe (original.data());

    const auto nodeStart = std::chrono::steady_clock::now();
    const bool sampleDisplay = (cost.frames & 7u) == 0 && displayRequested.exchange (false, std::memory_order_relaxed);
    if (sampleDisplay)
        displayVersion.fetch_add (1, std::memory_order_acq_rel);
    std::array<std::complex<float>, displayBins> beforeNode;
    bool haveDelta=false;
    const bool reduced = quality > 0 && (cost.frames % 2u) == 0;
    bool haveAnalysis = false;
    bool dirty = true;
    for (int position = 0; position < spectralNodes; ++position)
    {
        const auto n = serial ? order[static_cast<size_t> (position)] : position;
        const auto& node = nodes[static_cast<size_t> (n)];
        if (! node.enabled || node.amount <= 0.0f || node.limit <= 0.0f)
        {
            if (sampleDisplay)
                displayAlgorithm[n].store (-1, std::memory_order_relaxed);
            dynamicGain[static_cast<size_t> (n)].fill (0.0f);
            continue;
        }
        const bool holdGain = reduced && gainAlgorithm (node.algorithm) && haveAnalysis && ! serial;
        const bool rebuild = disableAnalysisReuse || ! haveAnalysis || (serial && dirty) || (reduced && ! holdGain && serial);
        if (rebuild)
        {
            stage = serial ? result : original;
            if (! (holdGain && ! serial))
                buildAnalysis (stage);
            haveAnalysis = true;
            dirty = false;
        }
        else
        {
            ++cost.analysisSkips;
        }

        std::copy (cachedWeight[static_cast<size_t> (n)].begin(), cachedWeight[static_cast<size_t> (n)].end(), weight.begin());
        SpectralWorkspace workspace { sr, attack, release, level.data(), prefix.data(), stage.data(), result.data(),
                                      dynamicGain[static_cast<size_t> (n)].data(), weight.data(), barkLow.data(), barkHigh.data(),
                                      curveSegment.data(), curveFraction.data(), learnMode == 0 || learnMode == 3 ? nullptr : &learned, learnIntensity };
        if(n==deltaTarget)deltaBefore=result;
        const bool measuresResidual = node.algorithm == 2 || node.algorithm == 4;
        if (sampleDisplay && measuresResidual)
            for (int i = 0; i < displayBins; ++i)
                beforeNode[i] = result[displayIndices[i]];
        if (! (holdGain && gainAlgorithm (node.algorithm)))
        {
            switch (node.algorithm)
            {
                case 1: compensateSpectrum (workspace, node); break;
                case 2: generateSelectedHarmonics (workspace, node); break;
                case 3: equalizePerceptually (workspace, node); break;
                case 4: recoverMissingPartials (workspace, node); break;
                default: suppressResonances (workspace, node); break;
            }
        }
        else
        {
            for (int k = 0; k < bins; ++k)
            {
                const auto gain = dynamicGain[static_cast<size_t> (n)][static_cast<size_t> (k)];
                result[static_cast<size_t> (k)] += stage[static_cast<size_t> (k)] * (juce::Decibels::decibelsToGain (weight[static_cast<size_t> (k)] * gain) - 1.0f);
            }
        }
        if(n==deltaTarget)
        {
            for(int k=0;k<bins;++k)deltaSpectrum[k]=result[k]-deltaBefore[k];
            haveDelta=true;
        }
        if (sampleDisplay)
        {
            displayAlgorithm[n].store (node.algorithm, std::memory_order_relaxed);
            for (int i = 0; i < displayBins; ++i)
            {
                const auto k = displayIndices[i];
                const auto change = measuresResidual ? std::abs (result[k] - beforeNode[i]) * (2.0f / fftSize)
                    : weight[k] * dynamicGain[n][k];
                displayChange[n][i].store (change, std::memory_order_relaxed);
            }
        }
        if (serial)
            dirty = spectrumDiffers (result, stage);
    }
    cost.nodeNs += elapsedNs (nodeStart);

    if (sampleDisplay)
    {
        for (int i = 0; i < displayBins; ++i)
        {
            const auto k = displayIndices[i];
            displayInput[i].store (std::abs (original[k]) * (2.0f / fftSize), std::memory_order_relaxed);
            displayOutput[i].store (std::abs (result[k]) * (2.0f / fftSize), std::memory_order_relaxed);
            displayLearnedDb[i].store (learned.deviation[k], std::memory_order_relaxed);
            displayLearnedConfidence[i].store (learned.confidence[k], std::memory_order_relaxed);
        }
        displayValid.store (true, std::memory_order_relaxed);
        displayVersion.fetch_add (1, std::memory_order_release);
    }

    const auto inverseStart = std::chrono::steady_clock::now();
    for (int k = 0; k < bins; ++k)
    {
        work[static_cast<size_t> (2 * k)] = result[static_cast<size_t> (k)].real();
        work[static_cast<size_t> (2 * k + 1)] = k > 0 && k < bins - 1 ? result[static_cast<size_t> (k)].imag() : 0.0f;
    }
    fft.performRealOnlyInverseTransform (work.data());
    for (int i = 0; i < fftSize; ++i)
        output[static_cast<size_t> ((index + i) % fftSize)] += work[static_cast<size_t> (i)] * window[static_cast<size_t> (i)] * 0.5f;
    if(haveDelta)
    {
        for(int k=0;k<bins;++k)
        {
            work[2*k]=deltaSpectrum[k].real();
            work[2*k+1]=k>0&&k<bins-1?deltaSpectrum[k].imag():0.f;
        }
        fft.performRealOnlyInverseTransform(work.data());
        for(int i=0;i<fftSize;++i)deltaOutput[(index+i)%fftSize]+=work[i]*window[i]*.5f;
    }
    cost.inverseNs += elapsedNs (inverseStart);
}

SpectralEngine::SpectralEngine()=default;
SpectralEngine::~SpectralEngine()=default;

void SpectralEngine::prepare (double sampleRate)
{
    deferRight = false;
    samplesLeft = 0;
    for (auto& channel : channels)
        channel.prepare (sampleRate);
}

void SpectralEngine::resetHistory(bool clearLearned)
{
    deferRight=false;samplesLeft=0;
    for(auto& c:channels)c.resetHistory(clearLearned);
}

void SpectralEngine::flushDeferred()
{
    if (! deferRight)
        return;
    channels[1].prepareMasks (deferredNodes);
    channels[1].renderFrame (deferredNodes, deferredSerial);
    deferRight = false;
}

void SpectralEngine::beginBlock (int samples)
{
    samplesLeft = samples;
    flushDeferred();
}

float SpectralEngine::process (int index, float sample, const SpectralChannel::Nodes& nodes, bool serial)
{
    return channels[static_cast<size_t> (index)].process (sample, nodes, serial);
}

void SpectralEngine::processChannels (float inLeft, float inRight, float& outLeft, float& outRight, int channelCount,
                                      const SpectralChannel::Nodes& nodes, bool serial)
{
    const bool last = samplesLeft <= 1;
    if (samplesLeft > 0)
        --samplesLeft;
    bool hopLeft = false, hopRight = false;
    hopLeft = channels[0].push (inLeft, outLeft);
    if (channelCount > 1)
        hopRight = channels[1].push (inRight, outRight);
    else
        outRight = 0.0f;

    if(hopLeft&&hopRight&&channels[0].isSilentFrame()&&channels[1].isSilentFrame())
    {
        channels[0].renderFrame(nodes,serial);
        channels[1].renderFrame(nodes,serial);
        return;
    }
    if (hopLeft)
        channels[0].prepareMasks (nodes);
    if (hopRight)
        channels[1].prepareMasks (nodes);

    if (hopLeft && hopRight)
    {
        const bool neutral = channels[0].learnMode != 1 && channels[1].learnMode != 1
            && std::none_of(nodes.begin(),nodes.end(),[](const Node& n)
            { return n.enabled && n.amount>0 && n.limit>0; });
        if(neutral)
        {
            channels[0].renderFrame(nodes,serial);
            channels[1].renderFrame(nodes,serial);
            return;
        }
        if (last)
        {
            channels[0].renderFrame (nodes, serial);
            deferredNodes = nodes;
            deferredSerial = serial;
            deferRight = true;
            ++deferred;
        }
        else
        {
            channels[0].renderFrame(nodes,serial);
            channels[1].renderFrame(nodes,serial);
            ++stacked;
        }
        return;
    }
    if (hopLeft)
        channels[0].renderFrame (nodes, serial);
    if (hopRight)
        channels[1].renderFrame (nodes, serial);
}
}

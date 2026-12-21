#pragma once
#include "SpectralTelemetry.h"

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <complex>
#include <cstdint>
#include <memory>

namespace prism
{
inline constexpr int precisionBands = 8, colorBands = 4, spectralNodes = 4;
inline constexpr int fftOrder = 11, fftSize = 1 << fftOrder, hop = fftSize / 4, bins = fftSize / 2 + 1;
using Filter = juce::dsp::IIR::Filter<double>;
using Coefficients = juce::dsp::IIR::ArrayCoefficients<double>;

inline void setShape (Filter& filter, double sr, int shape, float hz, float q, float db)
{
    hz = juce::jlimit (10.0f, float (sr * 0.48), hz);
    q = juce::jlimit (0.05f, 24.0f, q);
    const auto g = juce::Decibels::decibelsToGain (double (db));
    switch (shape)
    {
        case 1: *filter.coefficients = Coefficients::makeLowShelf (sr, hz, q, g); break;
        case 2: *filter.coefficients = Coefficients::makeHighShelf (sr, hz, q, g); break;
        case 3: *filter.coefficients = Coefficients::makeHighPass (sr, hz, q); break;
        case 4: *filter.coefficients = Coefficients::makeLowPass (sr, hz, q); break;
        case 5: *filter.coefficients = Coefficients::makeNotch (sr, hz, q); break;
        case 6: *filter.coefficients = Coefficients::makeBandPass (sr, hz, q); break;
        default: *filter.coefficients = Coefficients::makePeakFilter (sr, hz, q, g); break;
    }
}

// Above/below topology follows Nova GE. The soft-knee transfer is this project's design.
inline float dynamicsGain (float level, float threshold, float ratio, float knee, bool below, float limit)
{
    const float distance = below ? threshold - level : level - threshold;
    float over = std::max (0.0f, distance);
    if (knee > 0.0f && std::abs (distance) <= knee * 0.5f)
    {
        const float inside = distance + knee * 0.5f;
        over = inside * inside / (2.0f * knee);
    }
    const float slope = below ? 1.0f - ratio : 1.0f / ratio - 1.0f;
    return juce::jlimit (-limit, limit, over * slope);
}

struct PrecisionBand
{
    Filter eq, detector;
    std::array<Filter, 3> extra;
    float envelope = 0.0f;
    float appliedDynamicDb = 0.0f;
    float hz = 1000.0f, q = 1.0f, gain = 0.0f, range = 0.0f, threshold = -24.0f;
    int shape = 0, stages = 1, dynamicsMode = 0;
    float ratio = 2.0f, knee = 3.0f, maxChange = 9.0f;
    bool enabled = false;
    double sr = 48000.0;
    float attack = 0.0f, release = 0.0f, blend = 0.0f, coefficient = 0.0f;

    // Coefficients depend only on these settings and the current modulation.
    float appliedHz = -1, appliedQ = -1, appliedGain = 0;
    int appliedShape = -1, appliedStages = -1;

    void prepare (double sampleRate);
    void update();
    float process (float x);
    bool dynamicActive() const;
};

// Mid and side are represented at half scale. The sum and difference decode exactly.
void processPlacement (PrecisionBand& a, PrecisionBand& b, int mode, float& l, float& r);

// Linear-phase snapshot of a static Precision cascade.
// The impulse is padded so its group delay lands on the shared fftSize alignment.
class PrecisionPhase
{
public:
    static constexpr int length = 1025;
    static constexpr int groupDelay = (length - 1) / 2;

    void prepare();
    void design (const PrecisionBand* bands, int count);
    void copyImpulseFrom (const PrecisionPhase& other);
    // Audio-thread handoff. The natural-order impulse was built elsewhere.
    void installImmediate (const float* natural);
    void beginCrossfade (const float* natural, int fadeSamples);
    float process (float x, bool active = true, int selectedBand=-1, float* delta=nullptr);
    void setBandKernels(const std::array<std::array<float,length>,precisionBands>& bands,bool crossfade);
    const float* impulse() const { return coeffs.data(); }
    bool fadingKernel() const { return fading; }

private:
    static constexpr int historySize = fftSize + groupDelay + 1;

    juce::dsp::FFT fft { 12 };
    std::array<float, length> coeffs {};
    std::array<float, length> runtime {};
    std::array<float, length> incoming {};
    std::array<float, length> incomingRuntime {};
    std::array<std::array<float,length>,precisionBands> bandRuntime{},incomingBandRuntime{};
    std::array<float, 2 * historySize> history {};
    std::array<std::complex<float>, 4096> spectrum {};
    std::array<std::complex<float>, 4096> time {};
    int cursor = 0;
    float fade = 1.0f, fadeStep = 0.0f;
    bool fading = false;
};

// Static Precision parameters that can become a linear-phase kernel.
// Dynamic gain, channel placement and topology stay on the audio thread.
struct PrecisionKernelSpec
{
    struct Band
    {
        bool enabled = false;
        int shape = 0, stages = 1;
        float hz = 1000.0f, q = 1.0f, gain = 0.0f;
        bool operator== (const Band& other) const
        {
            return enabled == other.enabled && shape == other.shape && stages == other.stages
                && hz == other.hz && q == other.q && gain == other.gain;
        }
    };

    uint64_t version = 0;
    double sampleRate = 48000.0;
    std::array<Band, precisionBands> bands {};
    bool operator== (const PrecisionKernelSpec& other) const
    {
        return sampleRate == other.sampleRate && bands == other.bands;
    }
};

struct PrecisionKernel
{
    uint64_t version = 0;
    double sampleRate = 0.0;
    std::array<float, PrecisionPhase::length> coeffs {};
    std::array<std::array<float,PrecisionPhase::length>,precisionBands> bandDeltas{};
    bool valid = false;
};

// One pending request. The worker designs only the newest version.
// A full slot is overwritten; the previous valid kernel stays in use.
class PrecisionKernelService
{
public:
    PrecisionKernelService();
    ~PrecisionKernelService();
    PrecisionKernelService (const PrecisionKernelService&) = delete;
    PrecisionKernelService& operator= (const PrecisionKernelService&) = delete;

    // Blocking submission is reserved for offline callers. The processor retries
    // the non-blocking variant on the next block if the mailbox is busy.
    void request(const PrecisionKernelSpec& spec);
    bool tryRequest(const PrecisionKernelSpec& spec);
    bool take (PrecisionKernel& out);
    int designed() const;
    int discarded() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

class PrecisionEngine
{
public:
    struct LinearPhaseGate
    {
        bool allowed = true;
        bool parallel = false;
        bool dynamic = false;
        bool splitChannel = false;
    };

    void prepare (double sampleRate);
    PrecisionBand& band (int channel, int index) { return bands[channel][index]; }
    void refreshCoefficients();
    LinearPhaseGate linearPhaseGate (const int* placements, bool parallel) const;
    bool canUseLinearPhase (const int* placements, bool parallel) const;
    void installKernel (const float* natural, bool crossfade);
    void installKernel (const PrecisionKernel& kernel,bool crossfade);
    bool hasKernel() const { return haveKernel; }
    void processSample (float& left, float& right, float delayedLeft, float delayedRight,
                        float directLeft, float directRight, const int* placements,
                        int channels, float phaseBlend, bool parallel, int selectedBand=-1, std::array<float,2>* delta=nullptr);

private:
    void applyBand (int index, float& left, float& right, const int* placements, int channels);

    std::array<std::array<PrecisionBand, precisionBands>, 2> bands;
    std::array<PrecisionPhase, 2> linear;
    bool haveKernel = false;
};

// Odd waveshapers used by Color EQ. The reports do not name these curves.
float colorFunction (int model, float x);
float colorResidual (int model, float drive, float current, float previous);
struct ColorResidualCache
{
    double previousPrimitive=0;
    float drive=0;
    int model=-1;
    bool valid=false;
};
float colorResidualCached(int model,float drive,float current,float previous,ColorResidualCache& cache);


struct AirShelf
{
    float pole = 0, feed = 0, memory = 0, previous = 0;
    juce::SmoothedValue<float> gain;
    void prepare (double sr);
    void configure (double sr, double hz, float db);
    float process (float x);

private:
    double cachedRate = -1.0;
    double cachedHz = -1.0;
    float cachedDb = -1000.0f;
};

struct ColorBand
{
    Filter boost, cut, isolate;
    float drive = 1.0f, mix = 0.0f, target = 0.0f, enabled = 0.0f, active = 0.0f, smoothing = 0.01f;
    float previous = 0.0f;
    ColorResidualCache residualCache;
    int model = 0;

    void prepare (double sr);
    void configure (double sr, int shape, float boostHz, float boostQ, float boostDb,
                    float cutHz, float cutQ, float cutDb, float isolateHz, float isolateQ,
                    int saturation, float driveDb, float mixAmount, float enabledAmount);
    float process (float x, bool audible = true, int branch=-1,float* delta=nullptr);

private:
    double coeffRate = -1.0;
    int coeffShape = -1;
    float coeffBoostHz = 0, coeffBoostQ = 0, coeffBoostDb = 0;
    float coeffCutHz = 0, coeffCutQ = 0, coeffCutDb = 0;
    float coeffIsolateHz = 0, coeffIsolateQ = 0;
    float appliedDriveDb = -1000.0f;
};

class ColorEngine
{
public:
    void prepare (double sampleRate);
    ColorBand& band (int channel, int index) { return bands[channel][index]; }
    AirShelf& air (int channel) { return shelves[channel]; }
    float process (int channel, float delayed, bool audible = true, int selectedBand=-1,float* delta=nullptr,int branch=-1);

private:
    std::array<std::array<ColorBand, colorBands>, 2> bands;
    std::array<AirShelf, 2> shelves;
};

struct LearnedCurve
{
    std::array<float, bins> deviation {};
    std::array<float, bins> confidence {};

    void clear();
    void observe (const std::complex<float>* spectrum);
    float correctionDb (int bin, float intensity, float limitDb, float observedDb) const;
    void write (juce::MemoryBlock& dest) const;
    bool read (const void* data, size_t size);
    static LearnedCurve remapHz (const LearnedCurve& source, double fromSampleRate, double toSampleRate);
};

struct LearnedSnapshot
{
    uint32_t version = 0;
    double sampleRate = 0.0;
    LearnedCurve left, right;
    bool valid = false;
};

// Preset and audio threads exchange copies. They never share one live curve.
class LearnedExchange
{
public:
    LearnedExchange();
    ~LearnedExchange();
    LearnedExchange (const LearnedExchange&) = delete;
    LearnedExchange& operator= (const LearnedExchange&) = delete;

    bool publish (const LearnedSnapshot& snapshot);
    bool copyPublished (LearnedSnapshot& out) const;
    void postRestore (LearnedSnapshot snapshot);
    bool takeRestore (LearnedSnapshot& out);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

struct Node
{
    bool enabled = false;
    int algorithm = 0, order = 0;
    float low = 100.0f, high = 10000.0f, amount = 0.5f, limit = 6.0f, targetDb = 0.0f;
    std::array<float, 4> targetLevels {};
    float recover = 1.0f;
};

struct SpectralWorkspace
{
    float sr = 48000.0f;
    float attack = 0.0f, release = 0.0f;
    const float* level = nullptr;
    const float* prefix = nullptr;
    const std::complex<float>* stage = nullptr;
    std::complex<float>* result = nullptr;
    float* envelope = nullptr;
    const float* weight = nullptr;
    const int* barkLow = nullptr;
    const int* barkHigh = nullptr;
    const int* curveSegment = nullptr;
    const float* curveFraction = nullptr;
    LearnedCurve* learned = nullptr;
    float intensity = 0.0f;
};

inline void applySmoothedGain (SpectralWorkspace& w, int k, float adjustmentDb, float limitDb)
{
    auto& gain = w.envelope[k];
    const auto target = juce::jlimit (-limitDb, limitDb, adjustmentDb);
    const auto speed = std::abs (target) > std::abs (gain) ? w.attack : w.release;
    gain = juce::jlimit (-limitDb, limitDb, gain + speed * (target - gain));
    w.result[k] += w.stage[k] * (juce::Decibels::decibelsToGain (w.weight[k] * gain) - 1.0f);
}

void prepareBarkIntervals (int* barkLow, int* barkHigh, float sr);
void prepareTargetSegments (int* segment, float* fraction, float sr);
void suppressResonances (SpectralWorkspace& w, const Node& node);
void compensateSpectrum (SpectralWorkspace& w, const Node& node);
void generateSelectedHarmonics (SpectralWorkspace& w, const Node& node);
void recoverMissingPartials (SpectralWorkspace& w, const Node& node);
void equalizePerceptually (SpectralWorkspace& w, const Node& node);

class SpectralEngine;

class SpectralChannel
{
    friend class SpectralEngine;

public:
    using Complex = std::complex<float>;
    using Spectrum = std::array<Complex, bins>;
    using Nodes = std::array<Node, spectralNodes>;

    struct Cost
    {
        uint64_t forwardNs = 0, nodeNs = 0, inverseNs = 0;
        uint32_t frames = 0, analysisBuilds = 0, analysisSkips = 0, maskBuilds = 0, maskReuses = 0;
    };

    void prepare (double sampleRate);
    SpectralDisplay readDisplay() const;
    void prepareMasks (const Nodes& nodes);
    void renderFrame (const Nodes& nodes, bool serial) { render (nodes, serial); }
    float process (float x, const Nodes& nodes, bool serial);
    void setDeltaTarget(int node);
    void resetHistory(bool clearLearned);
    void setHopOffset(int offset){hopOffset=std::clamp(offset,0,hop-1);count=hopOffset;}
    float deltaSample() const {return lastDelta;}

    std::array<int, spectralNodes> order { 0, 1, 2, 3 };
    int learnMode = 0;
    float learnIntensity = 0.0f;
    int quality = 0;
    LearnedCurve learned;
    Cost cost;
    bool disableMaskCache = false;
    bool disableAnalysisReuse = false;

private:
    bool push (float x, float& y);
    bool isSilentFrame() const;
    void render (const Nodes& nodes, bool serial);
    void buildAnalysis (const Spectrum& source);

    juce::dsp::FFT fft { fftOrder };
    float sr = 48000.0f;
    float attack = 0.0f, release = 0.0f;
    int index = 0, count = 0, hopOffset=0;
    std::array<float, fftSize> input {}, output {}, window {},deltaOutput{};
    Spectrum deltaBefore{},deltaSpectrum{};
    int deltaTarget=-1;float lastDelta=0;
    std::array<float, 2 * fftSize> work {};
    std::array<float, bins> level {};
    std::array<float, bins + 1> prefix {};
    std::array<float, bins> curveFraction {};
    std::array<int, bins> curveSegment {};
    std::array<int, bins> barkLow {}, barkHigh {};
    std::array<float, bins> weight {};
    std::array<std::array<float, bins>, spectralNodes> cachedWeight {};
    std::array<float, spectralNodes> cachedLow {}, cachedHigh {}, cachedAmount {};
    std::array<uint8_t, spectralNodes> maskValid {};
    std::array<std::array<float, bins>, spectralNodes> dynamicGain {};
    std::atomic<unsigned> displayVersion { 0 };
    std::atomic<bool> displayValid { false };
    mutable std::atomic<bool> displayRequested { false };
    std::array<std::atomic<float>, displayBins> displayInput {}, displayOutput {};
    std::array<std::atomic<float>, displayBins> displayLearnedDb {}, displayLearnedConfidence {};
    std::array<std::atomic<int>, displayNodes> displayAlgorithm {};
    std::array<std::array<std::atomic<float>, displayBins>, displayNodes> displayChange {};
    std::array<int, displayBins> displayIndices {};
    Spectrum original {}, stage {}, result {};
};

class SpectralEngine
{
public:
    SpectralEngine();
    ~SpectralEngine();
    SpectralEngine (const SpectralEngine&) = delete;
    SpectralEngine& operator= (const SpectralEngine&) = delete;

    void prepare (double sampleRate);
    SpectralChannel& channel (int index) { return channels[index]; }
    float process (int index, float sample, const SpectralChannel::Nodes& nodes, bool serial);
    void beginBlock (int samples);
    void processChannels (float inLeft, float inRight, float& outLeft, float& outRight, int channels,
                          const SpectralChannel::Nodes& nodes, bool serial);
    void resetHistory(bool clearLearned);
    uint32_t stackedRenders() const { return stacked; }
    uint32_t deferredRenders() const { return deferred; }

private:
    void flushDeferred();

    std::array<SpectralChannel, 2> channels;
    SpectralChannel::Nodes deferredNodes {};
    int samplesLeft = 0;
    uint32_t stacked = 0, deferred = 0;
    bool deferRight = false, deferredSerial = false;
};
}

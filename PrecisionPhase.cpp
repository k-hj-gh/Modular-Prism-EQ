#include "PrismDSP.h"
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace prism
{
namespace
{
std::complex<double> responseAt (const Filter& filter, std::complex<double> z1, std::complex<double> z2)
{
    const auto* c = filter.coefficients->getRawCoefficients();
    if (filter.coefficients->getFilterOrder() < 2)
        return 1.0;
    const auto numerator = double (c[0]) + double (c[1]) * z1 + double (c[2]) * z2;
    const auto denominator = 1.0 + double (c[3]) * z1 + double (c[4]) * z2;
    return denominator == 0.0 ? 1.0 : numerator / denominator;
}

void reverseKernel (const float* natural, float* runtime)
{
    for (int i = 0; i < PrecisionPhase::length; ++i)
        runtime[i] = natural[PrecisionPhase::length - 1 - i];
}

float dot (const float* kernel, const float* samples)
{
    float sum = 0.0f;
    for (int i = 0; i < PrecisionPhase::length; ++i)
        sum += kernel[i] * samples[i];
    return sum;
}

PrecisionKernel designKernel (const PrecisionKernelSpec& spec)
{
    std::array<PrecisionBand, precisionBands> bands;
    for (int i = 0; i < precisionBands; ++i)
    {
        auto& band = bands[static_cast<size_t> (i)];
        const auto& source = spec.bands[static_cast<size_t> (i)];
        band.prepare (spec.sampleRate);
        band.enabled = source.enabled;
        band.shape = source.shape;
        band.stages = juce::jlimit (1, 4, source.stages);
        band.hz = source.hz;
        band.q = source.q;
        band.gain = source.gain;
        band.range = 0.0f;
        band.dynamicsMode = 0;
        band.update();
    }
    PrecisionPhase phase;
    phase.prepare();
    phase.design (bands.data(), precisionBands);
    PrecisionKernel kernel;
    kernel.version = spec.version;
    kernel.sampleRate = spec.sampleRate;
    std::copy (phase.impulse(), phase.impulse() + PrecisionPhase::length, kernel.coeffs.begin());
    // Telescoping prefix kernels define the exact contribution of each static
    // linear-phase band, including the finite window and truncation.
    std::array<float,PrecisionPhase::length> previous{};
    previous[PrecisionPhase::groupDelay]=1.f;
    for(int i=0;i<precisionBands;++i)
    {
        if(!bands[i].enabled)continue;
        phase.design(bands.data(),i+1);
        for(int k=0;k<PrecisionPhase::length;++k)
        {
            const float current=phase.impulse()[k];
            kernel.bandDeltas[i][k]=current-previous[k];
            previous[k]=current;
        }
    }
    kernel.valid = true;
    return kernel;
}
}

struct PrecisionKernelService::Impl
{
    Impl() : worker ([this] { run(); }) {}

    ~Impl()
    {
        {
            std::lock_guard<std::mutex> lock (requestMutex);
            stop = true;
        }
        cv.notify_one();
        if (worker.joinable())
            worker.join();
    }

    void request(const PrecisionKernelSpec& spec)
    {
        {std::lock_guard<std::mutex> lock(requestMutex);pending=spec;hasPending=true;}
        cv.notify_one();
    }
    bool tryRequest (const PrecisionKernelSpec& spec)
    {
        {
            std::unique_lock<std::mutex> lock(requestMutex,std::try_to_lock);
            if(!lock.owns_lock())return false;
            pending = spec;
            hasPending = true;
        }
        cv.notify_one();
        return true;
    }

    bool take (PrecisionKernel& out)
    {
        std::unique_lock<std::mutex> lock(publishMutex,std::try_to_lock);
        if(!lock.owns_lock())return false;
        if (! published.valid || published.version == takenVersion)
            return false;
        out = published;
        takenVersion = published.version;
        return true;
    }

    void run()
    {
        while (true)
        {
            PrecisionKernelSpec spec;
            {
                std::unique_lock<std::mutex> lock (requestMutex);
                cv.wait (lock, [this] { return stop || hasPending; });
                if (stop && ! hasPending)
                    return;
                spec = pending;
                hasPending = false;
            }
            {
                std::lock_guard<std::mutex> lock (requestMutex);
                if (hasPending)
                    continue;
            }
            const auto kernel = designKernel (spec);
            {
                std::lock_guard<std::mutex> lock (requestMutex);
                if (hasPending && pending.version != spec.version)
                {
                    ++discardedCount;
                    continue;
                }
            }
            {
                std::lock_guard<std::mutex> lock (publishMutex);
                published = kernel;
            }
            ++designedCount;
        }
    }

    std::mutex requestMutex, publishMutex;
    std::condition_variable cv;
    PrecisionKernelSpec pending;
    PrecisionKernel published;
    uint64_t takenVersion = 0;
    bool hasPending = false, stop = false;
    std::atomic<int> designedCount { 0 }, discardedCount { 0 };
    std::thread worker;
};

PrecisionKernelService::PrecisionKernelService() : impl (std::make_unique<Impl>()) {}
PrecisionKernelService::~PrecisionKernelService() = default;
void PrecisionKernelService::request(const PrecisionKernelSpec& spec){impl->request(spec);}
bool PrecisionKernelService::tryRequest(const PrecisionKernelSpec& spec){return impl->tryRequest(spec);}
bool PrecisionKernelService::take (PrecisionKernel& out) { return impl->take (out); }
int PrecisionKernelService::designed() const { return impl->designedCount.load(); }
int PrecisionKernelService::discarded() const { return impl->discardedCount.load(); }

void PrecisionPhase::prepare()
{
    coeffs.fill (0.0f);
    coeffs[groupDelay] = 1.0f;
    reverseKernel (coeffs.data(), runtime.data());
    incoming.fill (0.0f);
    incomingRuntime.fill (0.0f);
    for(auto& b:bandRuntime)b.fill(0);
    for(auto& b:incomingBandRuntime)b.fill(0);
    history.fill (0.0f);
    cursor = 0;
    fade = 1.0f;
    fadeStep = 0.0f;
    fading = false;
}

void PrecisionPhase::installImmediate (const float* natural)
{
    std::copy (natural, natural + length, coeffs.begin());
    reverseKernel (coeffs.data(), runtime.data());
    fade = 1.0f;
    fading = false;
}

void PrecisionPhase::beginCrossfade (const float* natural, int fadeSamples)
{
    std::copy (natural, natural + length, incoming.begin());
    reverseKernel (incoming.data(), incomingRuntime.data());
    fade = 0.0f;
    fadeStep = 1.0f / float (std::max (1, fadeSamples));
    fading = true;
}

void PrecisionPhase::copyImpulseFrom (const PrecisionPhase& other)
{
    installImmediate (other.coeffs.data());
}

void PrecisionPhase::design (const PrecisionBand* bands, int count)
{
    constexpr int n = 4096;
    std::array<float, length> designed {};
    if (std::none_of (bands, bands + count, [] (const PrecisionBand& band) { return band.enabled; }))
    {
        designed[groupDelay] = 1.0f;
        installImmediate (designed.data());
        return;
    }

    const auto step = std::polar (1.0, -juce::MathConstants<double>::twoPi / n);
    const auto phaseStep = std::polar (1.0, -juce::MathConstants<double>::twoPi * groupDelay / n);
    std::complex<double> z1 = 1.0, phase = 1.0;
    for (int k = 0; k <= n / 2; ++k)
    {
        const auto z2 = z1 * z1;
        double magnitude = 1.0;
        for (int i = 0; i < count; ++i)
        {
            const auto& band = bands[i];
            if (! band.enabled)
                continue;
            auto response = responseAt (band.eq, z1, z2);
            if (band.shape == 3 || band.shape == 4)
                for (int section = 1; section < band.stages; ++section)
                    response *= responseAt (band.extra[static_cast<size_t> (section - 1)], z1, z2);
            magnitude *= std::abs (response);
        }
        const auto bin = magnitude * phase;
        spectrum[static_cast<size_t> (k)] = { float (bin.real()), float (bin.imag()) };
        if (k > 0 && k < n / 2)
            spectrum[static_cast<size_t> (n - k)] = std::conj (spectrum[static_cast<size_t> (k)]);
        z1 *= step;
        phase *= phaseStep;
    }
    fft.perform (spectrum.data(), time.data(), true);

    for (int i = 0; i < length; ++i)
    {
        const float edge = i < 24 ? 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * i / 24.0f)
                         : i >= length - 24 ? 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (length - 1 - i) / 24.0f)
                                            : 1.0f;
        designed[static_cast<size_t> (i)] = time[static_cast<size_t> (i)].real() * edge;
    }
    installImmediate (designed.data());
}

void PrecisionPhase::setBandKernels(const std::array<std::array<float,length>,precisionBands>& bands,bool crossfade)
{
    auto& target=crossfade?incomingBandRuntime:bandRuntime;
    for(int i=0;i<precisionBands;++i)reverseKernel(bands[i].data(),target[i].data());
}

float PrecisionPhase::process (float x,bool active,int selectedBand,float* delta)
{
    // Mirror the history so one contiguous span covers all taps across wraparound.
    history[cursor] = history[cursor + historySize] = x;
    const auto* oldest = history.data() + (cursor + 1) % historySize;
    if (++cursor == historySize)
        cursor = 0;
    if(delta)*delta=0;
    if (! active)
        return oldest[groupDelay];
    const float current = dot (runtime.data(), oldest);
    if(delta&&selectedBand>=0&&selectedBand<precisionBands)*delta=dot(bandRuntime[selectedBand].data(),oldest);
    if (! fading)
        return current;
    const float next = dot (incomingRuntime.data(), oldest);
    fade = std::min (1.0f, fade + fadeStep);
    const float mixed = current + fade * (next - current);
    if(delta&&selectedBand>=0&&selectedBand<precisionBands)*delta=std::lerp(*delta,dot(incomingBandRuntime[selectedBand].data(),oldest),fade);
    if (fade >= 1.0f)
    {
        runtime = incomingRuntime;
        bandRuntime=incomingBandRuntime;
        coeffs = incoming;
        fading = false;
    }
    return mixed;
}
}

#include "PrismDSP.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

namespace prism
{
void prepareTargetSegments (int* segment, float* fraction, float sr)
{
    for (int k = 0; k < bins; ++k)
    {
        const auto hz = float (k) * sr / fftSize;
        const float position = juce::jlimit (0.0f, 3.0f, std::log2 (std::max (hz, 80.0f) / 80.0f) / 2.5f);
        segment[k] = juce::jmin (2, int (position));
        fraction[k] = position - float (segment[k]);
    }
}

void LearnedCurve::clear()
{
    deviation.fill (0.0f);
    confidence.fill (0.0f);
}

void LearnedCurve::observe (const std::complex<float>* spectrum)
{
    std::array<float, bins> db {};
    float sum = 0.0f;
    int excited = 0;
    for (int k = 0; k < bins; ++k)
    {
        db[static_cast<size_t> (k)] = juce::Decibels::gainToDecibels (std::abs (spectrum[k]) * (2.0f / fftSize), -100.0f);
        if (db[static_cast<size_t> (k)] > -70.0f)
        {
            sum += db[static_cast<size_t> (k)];
            ++excited;
        }
    }
    if (excited < 8)
        return;
    const float mean = sum / float (excited);
    for (int k = 0; k < bins; ++k)
    {
        if (db[static_cast<size_t> (k)] <= -70.0f)
            continue;
        const float next = db[static_cast<size_t> (k)] - mean;
        deviation[static_cast<size_t> (k)] += 0.08f * (next - deviation[static_cast<size_t> (k)]);
        confidence[static_cast<size_t> (k)] += 0.08f * (1.0f - confidence[static_cast<size_t> (k)]);
    }
}

float LearnedCurve::correctionDb (int bin, float intensity, float limitDb, float observedDb) const
{
    if (bin < 0 || bin >= bins || confidence[static_cast<size_t> (bin)] < 0.25f || std::abs (intensity) < 0.001f)
        return 0.0f;
    const float db = intensity * deviation[static_cast<size_t> (bin)];
    // A silent bin is not evidence that a learned notch should be inverted.
    if (observedDb < -80.0f && db > 0.0f)
        return 0.0f;
    return juce::jlimit (-limitDb, limitDb, db);
}

void LearnedCurve::write (juce::MemoryBlock& dest) const
{
    dest.reset();
    dest.append ("LRN1", 4);
    dest.append (deviation.data(), sizeof (deviation));
    dest.append (confidence.data(), sizeof (confidence));
}

bool LearnedCurve::read (const void* data, size_t size)
{
    const size_t need = 4 + sizeof (deviation) + sizeof (confidence);
    if (data == nullptr || size != need || std::memcmp (data, "LRN1", 4) != 0)
        return false;
    const auto* bytes = static_cast<const char*> (data) + 4;
    LearnedCurve candidate;
    std::memcpy (candidate.deviation.data(), bytes, sizeof (deviation));
    std::memcpy (candidate.confidence.data(), bytes + sizeof (deviation), sizeof (confidence));
    for (int k = 0; k < bins; ++k)
        if (! std::isfinite (candidate.deviation[k]) || std::abs (candidate.deviation[k]) > 320.0f
            || ! std::isfinite (candidate.confidence[k]) || candidate.confidence[k] < 0 || candidate.confidence[k] > 1)
            return false;
    *this = candidate;
    return true;
}

LearnedCurve LearnedCurve::remapHz (const LearnedCurve& source, double fromSampleRate, double toSampleRate)
{
    if (! (fromSampleRate > 0.0) || ! (toSampleRate > 0.0) || std::abs (fromSampleRate - toSampleRate) < 1.0)
        return source;
    LearnedCurve out;
    for (int k = 0; k < bins; ++k)
    {
        const double hz = double (k) * toSampleRate / double (fftSize);
        const double position = hz * double (fftSize) / fromSampleRate;
        const int lower = juce::jlimit (0, bins - 1, int (std::floor (position)));
        const int upper = std::min (bins - 1, lower + 1);
        const float fraction = float (juce::jlimit (0.0, 1.0, position - lower));
        const auto lerp = [fraction] (float a, float b) { return a + fraction * (b - a); };
        out.deviation[static_cast<size_t> (k)] = lerp (source.deviation[static_cast<size_t> (lower)], source.deviation[static_cast<size_t> (upper)]);
        out.confidence[static_cast<size_t> (k)] = juce::jlimit (0.0f, 1.0f, lerp (source.confidence[static_cast<size_t> (lower)], source.confidence[static_cast<size_t> (upper)]));
    }
    return out;
}

struct LearnedExchange::Impl
{
    mutable std::mutex mutex;
    LearnedSnapshot published, pending;
    bool pendingReady = false;
};

LearnedExchange::LearnedExchange() : impl (std::make_unique<Impl>()) {}
LearnedExchange::~LearnedExchange() = default;

bool LearnedExchange::publish (const LearnedSnapshot& snapshot)
{
    std::unique_lock<std::mutex> lock(impl->mutex,std::try_to_lock);
    if(!lock.owns_lock())return false;
    impl->published = snapshot;
    impl->published.valid = true;
    return true;
}

bool LearnedExchange::copyPublished (LearnedSnapshot& out) const
{
    std::lock_guard<std::mutex> lock (impl->mutex);
    if (impl->pendingReady)
    {
        out = impl->pending;
        return out.valid;
    }
    if (! impl->published.valid)
        return false;
    out = impl->published;
    return true;
}

void LearnedExchange::postRestore (LearnedSnapshot snapshot)
{
    std::lock_guard<std::mutex> lock (impl->mutex);
    snapshot.valid = true;
    impl->pending = std::move (snapshot);
    impl->pendingReady = true;
}

bool LearnedExchange::takeRestore (LearnedSnapshot& out)
{
    std::unique_lock<std::mutex> lock(impl->mutex,std::try_to_lock);
    if(!lock.owns_lock())return false;
    if (! impl->pendingReady)
        return false;
    out = impl->pending;
    impl->pendingReady = false;
    return out.valid;
}

void compensateSpectrum (SpectralWorkspace& w, const Node& node)
{
    for (int k = 1; k < bins - 1; ++k)
    {
        const int radius = juce::jmax (4, k / 4);
        const int lo = juce::jmax (1, k - radius);
        const int end = juce::jmin (bins - 1, k + radius + 1);
        float adjustment = 0.0f;
        if (w.level[k] > -85.0f)
        {
            const auto reference = (w.prefix[end] - w.prefix[lo]) / float (end - lo);
            const int segment = w.curveSegment[k];
            const float contour = std::lerp (node.targetLevels[segment], node.targetLevels[segment + 1], w.curveFraction[k]);
            adjustment = 0.45f * (reference - w.level[k]) + node.targetDb + contour;
            if (w.learned != nullptr)
                adjustment += w.learned->correctionDb (k, w.intensity, node.limit, w.level[k]);
        }
        applySmoothedGain (w, k, adjustment, node.limit);
    }
}
}

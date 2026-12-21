#include "PrismDSP.h"
#include <algorithm>
#include <cmath>

namespace prism
{
namespace
{
bool localPeak (const float* level, int k)
{
    return level[k] >= level[k - 1] && level[k] > level[k + 1];
}
}

void generateSelectedHarmonics (SpectralWorkspace& w, const Node& node)
{
    std::fill (w.envelope, w.envelope + bins, 0.0f);
    for (int k = 2; k < (bins - 1) / 2; ++k)
    {
        if (w.level[k] < -70.0f || ! localPeak (w.level, k))
            continue;

        const auto mag = std::abs (w.stage[k]);
        const auto phase = std::arg (w.stage[k]);
        for (int harmonic = 2; harmonic <= 3; ++harmonic)
        {
            const auto target = harmonic * k;
            if (target >= bins - 1)
                break;
            const auto ceiling = mag * (harmonic == 2 ? 0.18f : 0.10f) * (node.limit / 12.0f);
            const auto missing = juce::jmax (0.0f, ceiling - std::abs (w.stage[target]));
            const auto amplitude = missing * w.weight[target];
            w.result[target] += std::polar (amplitude, float (harmonic) * phase);
        }
    }
}

void recoverMissingPartials (SpectralWorkspace& w, const Node& node)
{
    std::fill (w.envelope, w.envelope + bins, 0.0f);
    int fundamental = 0;
    float best = -100.0f;
    const auto last = std::min (bins / 8, int (1800.0f * fftSize / w.sr));
    for (int k = 3; k < last; ++k)
    {
        if (w.level[k] < -65.0f || ! localPeak (w.level, k))
            continue;
        const float support = std::max (w.level[2 * k], w.level[3 * k]);
        const float score = 0.65f * w.level[k] + 0.35f * support;
        if (support > w.level[k] - 30.0f && score > best)
        {
            fundamental = k;
            best = score;
        }
    }
    if (fundamental == 0)
        return;

    const int f = fundamental;
    const float curvature = w.level[f - 1] + w.level[f + 1] - 2.0f * w.level[f];
    const float offset = curvature < -0.001f
        ? juce::jlimit (-0.5f, 0.5f, 0.5f * (w.level[f - 1] - w.level[f + 1]) / curvature) : 0.0f;
    const float spacing = float (f) + offset;
    int highest = 1;
    for (int h = 2; h <= 24; ++h)
    {
        const int k = juce::roundToInt (spacing * h);
        const int left = juce::roundToInt (spacing * (h - 1));
        const int right = juce::roundToInt (spacing * (h + 1));
        if (right + 1 >= bins)
            break;
        if (w.level[left] < -68.0f || w.level[right] < -68.0f
            || ! localPeak (w.level, left) || ! localPeak (w.level, right))
            continue;
        const float predicted = 0.5f * (w.level[left] + w.level[right]);
        if (predicted - w.level[k] < 10.0f)
        {
            if (localPeak (w.level, k) && w.level[k] > -68.0f)
                highest = h;
            continue;
        }
        const float magnitude = std::sqrt (std::abs (w.stage[left]) * std::abs (w.stage[right]));
        const float missing = std::max (0.0f, magnitude - std::abs (w.stage[k]));
        const float phase = std::arg (w.stage[left]) + std::arg (w.stage[f]);
        w.result[k] += std::polar (missing * w.weight[k] * (node.limit / 12.0f), phase);
        highest = std::max (highest, h - 1);
    }

    // Extend past the last supported partial. Interior gaps above still use both neighbors.
    for (int h = 2; h <= 24; ++h)
    {
        const int k = juce::roundToInt (spacing * h);
        if (k + 1 >= bins || ! localPeak (w.level, k) || w.level[k] <= -68.0f)
            break;
        highest = h;
    }
    if (highest < 2)
        return;
    const int lower = juce::roundToInt (spacing * (highest - 1));
    const int upper = juce::roundToInt (spacing * highest);
    if (lower <= 0 || upper + 1 >= bins)
        return;
    const float slope = juce::jlimit (-24.0f, 0.0f, w.level[upper] - w.level[lower]);
    for (int h = highest + 1; h <= highest + 6 && h <= 24; ++h)
    {
        const int k = juce::roundToInt (spacing * h);
        if (k + 1 >= bins)
            break;
        const float predicted = w.level[upper] + slope * float (h - highest);
        if (predicted < -75.0f || w.level[k] > predicted - 8.0f)
            continue;
        const float mag = std::abs (w.stage[upper]) * std::pow (10.0f, slope * float (h - highest) / 20.0f);
        const float missing = std::max (0.0f, mag - std::abs (w.stage[k]));
        const float phase = std::arg (w.stage[upper]) + float (h - highest) * std::arg (w.stage[f]);
        w.result[k] += std::polar (missing * w.weight[k] * (node.limit / 12.0f), phase);
    }
}
}

#include "PrismDSP.h"
#include <algorithm>

namespace prism
{
void prepareBarkIntervals (int* barkLow, int* barkHigh, float sr)
{
    std::array<float, bins> bark {};
    for (int k = 0; k < bins; ++k)
    {
        const auto hz = float (k) * sr / fftSize;
        bark[static_cast<size_t> (k)] = 26.81f * hz / (hz + 1960.0f) - 0.53f;
    }
    for (int k = 0; k < bins; ++k)
    {
        const float center = bark[static_cast<size_t> (k)];
        barkLow[k] = int (std::lower_bound (bark.begin(), bark.end(), center - 2.0f) - bark.begin());
        barkHigh[k] = int (std::upper_bound (bark.begin(), bark.end(), center + 1.0f) - bark.begin());
    }
}

void equalizePerceptually (SpectralWorkspace& w, const Node& node)
{
    for (int k = 1; k < bins - 1; ++k)
    {
        float adjustment = 0.0f;
        if (w.level[k] > -85.0f)
        {
            // Asymmetric Bark intervals stand in for upward spread of masking.
            // Gullfoss does not prove which control drives which curve.
            const auto lower = w.barkLow[k] < k
                ? (w.prefix[k] - w.prefix[w.barkLow[k]]) / float (k - w.barkLow[k]) : -100.0f;
            const auto upper = w.barkHigh[k] > k + 1
                ? (w.prefix[w.barkHigh[k]] - w.prefix[k + 1]) / float (w.barkHigh[k] - k - 1) : -100.0f;
            const auto masking = juce::jmax (lower - 4.0f, upper - 10.0f);
            const auto difference = masking + node.targetDb - w.level[k];
            const float tame = 0.35f;
            const float recover = 0.20f * node.recover;
            adjustment = difference < 0.0f ? tame * difference : recover * difference;
        }
        applySmoothedGain (w, k, adjustment, node.limit);
    }
}
}

#include "PrismDSP.h"

namespace prism
{
void suppressResonances (SpectralWorkspace& w, const Node& node)
{
    for (int k = 1; k < bins - 1; ++k)
    {
        const int radius = juce::jmax (4, k / 12);
        const int lo = juce::jmax (1, k - radius);
        const int end = juce::jmin (bins - 1, k + radius + 1);
        float adjustment = 0.0f;
        if (w.level[k] > -85.0f)
        {
            // Narrow neighborhood against the surrounding continuum. The +6 dB margin
            // is this project's selectivity, not a coefficient recovered from soothe2.
            const auto peakLo = juce::jmax (lo, k - 1);
            const auto peakEnd = juce::jmin (end, k + 2);
            const auto peakSum = w.prefix[peakEnd] - w.prefix[peakLo];
            const auto neighbors = end - lo - (peakEnd - peakLo);
            const auto peak = peakSum / float (peakEnd - peakLo);
            const auto reference = neighbors > 0 ? (w.prefix[end] - w.prefix[lo] - peakSum) / float (neighbors) : peak;
            adjustment = juce::jmin (0.0f, reference + 6.0f - peak);
            // DSEQ-style floor: bins under the threshold curve are left alone.
            const int segment = w.curveSegment[k];
            const float tilt = std::lerp (node.targetLevels[segment], node.targetLevels[segment + 1], w.curveFraction[k]);
            const float threshold = -90.0f + node.targetDb + tilt;
            if (w.level[k] <= threshold)
                adjustment = 0.0f;
            adjustment = juce::jmax (adjustment, -node.limit);
        }
        applySmoothedGain (w, k, adjustment, node.limit);
    }
}
}

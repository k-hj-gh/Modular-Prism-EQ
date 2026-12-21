#pragma once
#include <array>

namespace prism
{
constexpr int displayBins = 256;
constexpr int displayNodes = 4;
struct SpectralNodeDisplay
{
    int algorithm = -1;
    std::array<float, displayBins> change {};
    bool operator== (const SpectralNodeDisplay&) const = default;
};
struct SpectralDisplay
{
    bool valid = false;
    std::array<float, displayBins> input {}, output {};
    std::array<float, displayBins> learnedDb {}, learnedConfidence {};
    std::array<SpectralNodeDisplay, displayNodes> node;
    bool operator== (const SpectralDisplay&) const = default;
};

struct EditorTelemetry
{
    SpectralDisplay spectrum;
    std::array<float, 8> dynamicDb {};
    unsigned phaseStatus = 0;
    bool dynamicsValid = false;
};
}

#pragma once
#include "EngineRouting.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
namespace prism
{
inline juce::String instanceParameterId(int slot,const juce::String& id)
{
    return slot>=3?"instance2_"+id:id;
}
inline juce::String bandId (const char* group, int index, const char* field)
{
    return juce::String (group) + juce::String (index + 1) + "_" + field;
}

constexpr std::array precisionFields { "on", "shape", "hz", "q", "gain", "range", "threshold", "slope", "direction", "ratio", "knee", "limit", "attack", "release", "placement" };
constexpr std::array colorFields { "on", "shape", "boostHz", "boostQ", "boost", "cutHz", "cutQ", "cut",
                                   "colorHz", "colorQ", "model", "drive", "mix" };
constexpr std::array spectralFields { "on", "algorithm", "low", "high", "amount", "limit", "order", "target",
                                      "curveLow", "curveLowMid", "curveHighMid", "curveHigh", "recover" };

}

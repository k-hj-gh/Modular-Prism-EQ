#pragma once

#include "SpectralTelemetry.h"
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>

namespace prism
{
class PrecisionAnalysis
{
public:
    bool beginBlock (bool active, double sampleRate,unsigned generation=0);
    void push (float input, float output);
    void endBlock();
    SpectralDisplay read (double sampleRate,unsigned generation=0);

private:
    static constexpr int order = 13;
    static constexpr int size = 1 << order;
    enum class State { idle, requested, ready };
    static_assert (std::atomic<State>::is_always_lock_free);
    std::atomic<State> state { State::idle };
    std::atomic<bool> captureActive{false};
    std::array<float, size * 2> before {}, after {};
    size_t length = 0;
    double capturedRate = 0;
    unsigned capturedGeneration=0,lastGeneration=0;
    juce::dsp::FFT fft { order };
    juce::dsp::WindowingFunction<float> window { size, juce::dsp::WindowingFunction<float>::hann, false };
    SpectralDisplay last;
    double lastRate = 0;
};
}

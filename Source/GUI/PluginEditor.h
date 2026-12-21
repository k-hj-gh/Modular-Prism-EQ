#pragma once
#include "../SpectralTelemetry.h"

#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
#endif

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <functional>
#include <memory>

class PrismInstrument;

// JUCE shell. The prism itself lives in the GUI folder and is drawn by Visage.
class PrismEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    PrismEditor (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state,
                 std::function<std::array<float, 4>()> readMeters, std::function<prism::EditorTelemetry(int)> readTelemetry);
    ~PrismEditor() override;

    void paint (juce::Graphics& graphics) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void placeHost();

    juce::AudioProcessorValueTreeState& state;
    std::function<std::array<float, 4>()> readMeters;
    std::function<prism::EditorTelemetry(int)> readTelemetry;
    std::unique_ptr<PrismInstrument> instrument;
    void* hostWindow = nullptr;
    void* hostParent = nullptr;
    int placedX = -1, placedY = -1, placedW = -1, placedH = -1;
    float placedScale = 0.0f;
    bool shown = false;
    bool rendererReady = false;
};

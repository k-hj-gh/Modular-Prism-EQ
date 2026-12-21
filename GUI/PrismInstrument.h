#pragma once

#include "GuiModel.h"
#include "PrismMesh.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <visage/app.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace visage { class TextEditor; }

// Visage window hosted in the plugin editor. Drawing is a Skia frame blitted
// as one raw image. Parameter changes happen here, on the UI thread.
class PrismInstrument : public visage::ApplicationWindow
{
public:
    PrismInstrument (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state,
                     std::function<std::array<float, 4>()> readMeters, std::function<prism::EditorTelemetry(int)> readTelemetry);
    ~PrismInstrument() override;

    void attach (void* nativeWindow, int width, int height, float scale);
    void* nativeHandle() const;
    bool rendererAvailable() const;
    void tick();

    void draw (visage::Canvas& canvas) override;
    void dpiChanged() override;
    void mouseMove (const visage::MouseEvent& event) override;
    void mouseExit (const visage::MouseEvent& event) override;
    void mouseDown (const visage::MouseEvent& event) override;
    void mouseDrag (const visage::MouseEvent& event) override;
    void mouseUp (const visage::MouseEvent& event) override;
    bool mouseWheel (const visage::MouseEvent& event) override;
    bool keyPress(const visage::KeyEvent& e) override;

private:
    struct Gesture;

    void pull();
    void openNumericEntry (juce::RangedAudioParameter& parameter, float x, float y, float valueScale);
    void finishNumericEntry (bool commit);
    std::unique_ptr<visage::TextEditor> numericEntry;
    juce::RangedAudioParameter* numericParameter = nullptr;
    int hoverFrames = 0;
    float numericValueScale = 1.0f;
    void pointer (const visage::MouseEvent& event, float& x, float& y) const;
    int frontFace() const;
    void startAnimation (float targetYaw, float targetPitch, float seconds);
    void showFace (int face, float targetPitch, bool quick = false);
    void beginMechanism (int face, float targetPitch, bool quick);
    float mechanismDuration (int stage) const;
    void beginEdit (Gesture& gesture);
    void endEdit();
    void applyDrag (float screenX, float screenY, bool fine);
    void applyImmediate (const FacePick& hit, int direction);
    juce::RangedAudioParameter* parameter (const char* id) const;
    juce::RangedAudioParameter* rawParameter(const juce::String& id) const;
    void setValue(juce::RangedAudioParameter*,float);
    void addEngine(int type,int source=-1);
    void chooseEngine(int slot);
    void selectBand(int band,int branch,bool open);
    void toggleMonitor(int target,bool momentary=false);
    bool momentaryMonitor=false;
    juce::RangedAudioParameter* bandParameter (const char* group, int index, const char* field) const;

    juce::AudioProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    std::function<std::array<float, 4>()> readMeters;
    std::function<prism::EditorTelemetry(int)> readTelemetry;
    std::unique_ptr<class PrismRenderer> renderer;
    GuiSnapshot snapshot {};
    PrismMesh pose = PrismMesh::make();
    std::vector<std::uint8_t> pixels;
    std::array<float, 4> meters {};
    void* embedded = nullptr;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float yawFrom = 0.0f, yawTo = 0.0f, pitchFrom = 0.0f, pitchTo = 0.0f, animationTime = 0.0f;
    float animSeconds = 0.28f;
    int mechStage = 0;
    float mechTime = 0.0f;
    int mechTarget = 0;
    float mechPitch = 0.34f;
    bool mechQuick = false;
    int viewWidth = 1280;
    int viewHeight = 820;
    int rasterWidth = 1280, rasterHeight = 820;
    float viewScale = 1.0f;
    std::array<int,6> selectedBySlot{},drawerBySlot{},branchBySlot{};
    int selectedPrecision = 0;
    int selectedColor = 0;
    int selectedSpectral = 0;
    bool animating = false;
    bool steering = false;
    bool manualPose = false;
    float steerX = 0.0f;
    float steerY = 0.0f;
    bool orbiting = false;
    bool orbitMoved = false;
    bool edgeSwipe = false;
    int edgeDir = 0;
    bool havePose = false;
    float orbitX = 0.0f, orbitY = 0.0f;
    int orbitFace = -1;
    std::unique_ptr<Gesture> gesture;
};

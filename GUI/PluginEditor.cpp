#include "PluginEditor.h"

#include "PrismInstrument.h"

#if JUCE_WINDOWS
 #include <windows.h>
#endif

PrismEditor::PrismEditor (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& stateIn,
                          std::function<std::array<float, 4>()> meters, std::function<prism::EditorTelemetry(int)> spectrum)
    : juce::AudioProcessorEditor (processor), state (stateIn), readMeters (std::move (meters)), readTelemetry (std::move (spectrum))
{
    // A transparent editor becomes a layered window. Fender Studio then
    // composites that bitmap and never shows the Visage child.
    setOpaque (true);
    setSize (1120, 680);
    setResizable (true, true);
    setResizeLimits (960, 640, 1800, 1100);
    instrument = std::make_unique<PrismInstrument> (processor, state, readMeters, readTelemetry);
    rendererReady = instrument->rendererAvailable();
    startTimerHz (60);
}

PrismEditor::~PrismEditor()
{
    stopTimer();
    if (instrument != nullptr)
        instrument->close();
    instrument.reset();
#if JUCE_WINDOWS
    if (hostWindow != nullptr)
        DestroyWindow (static_cast<HWND> (hostWindow));
#endif
}

void PrismEditor::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (0xff252a30));
    if (! rendererReady)
    {
        graphics.setColour (juce::Colour (0xffe0e7ed));
        graphics.setFont (juce::FontOptions (16.0f));
        graphics.drawFittedText ("Modular Prism EQ could not load PrismSkia.dll. Install the complete VST3 bundle.",
                                 getLocalBounds().reduced (24), juce::Justification::centred, 3);
    }
}

void PrismEditor::resized() { placeHost(); }
void PrismEditor::parentHierarchyChanged() { placeHost(); }
void PrismEditor::visibilityChanged() { placeHost(); }

void PrismEditor::timerCallback()
{
    placeHost();
    if (rendererReady && instrument != nullptr)
        instrument->tick();
}

void PrismEditor::placeHost()
{
#if JUCE_WINDOWS
    auto* peer = getPeer();
    if (peer == nullptr || ! rendererReady || instrument == nullptr || getWidth() < 20 || getHeight() < 20)
        return;

    auto* parent = static_cast<HWND> (peer->getNativeHandle());
    const float scale = juce::jmax (1.0f, static_cast<float> (peer->getPlatformScaleFactor()));
    const auto origin = peer->getComponent().localPointToGlobal (juce::Point<int>());
    const auto local = localPointToGlobal (juce::Point<int>());
    const int x = juce::roundToInt (static_cast<float> (local.x - origin.x) * scale);
    const int y = juce::roundToInt (static_cast<float> (local.y - origin.y) * scale);
    RECT parentClient {};
    GetClientRect (parent, &parentClient);
    const int wantedW = juce::jmax (1, juce::roundToInt (static_cast<float> (getWidth()) * scale));
    const int wantedH = juce::jmax (1, juce::roundToInt (static_cast<float> (getHeight()) * scale));
    const int roomW = parentClient.right - parentClient.left - x;
    const int roomH = parentClient.bottom - parentClient.top - y;
    const int w = roomW >= 20 ? juce::jmin (wantedW, roomW) : wantedW;
    const int h = roomH >= 20 ? juce::jmin (wantedH, roomH) : wantedH;
    if (shown && hostParent == parent && x == placedX && y == placedY && w == placedW && h == placedH
        && scale == placedScale)
        return;

    if (hostWindow == nullptr || hostParent != parent)
    {
        auto* previous = static_cast<HWND> (hostWindow);
        hostWindow = CreateWindowExW (0, L"Static", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                                      x, y, w, h, parent, nullptr, GetModuleHandleW (nullptr), nullptr);
        hostParent = parent;
        if (hostWindow == nullptr)
        {
            OutputDebugStringW (L"Modular Prism EQ: could not create the Visage host window.\n");
            return;
        }
        instrument->attach (hostWindow, w, h, scale);
        if (previous != nullptr)
            DestroyWindow (previous);
        shown = true;
    }

    SetWindowPos (static_cast<HWND> (hostWindow), HWND_TOP, x, y, w, h, SWP_SHOWWINDOW);
    instrument->attach (hostWindow, w, h, scale);
    placedX = x;
    placedY = y;
    placedW = w;
    placedH = h;
    placedScale = scale;
#else
    juce::ignoreUnused (state);
#endif
}

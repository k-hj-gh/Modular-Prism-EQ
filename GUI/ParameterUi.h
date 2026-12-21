#pragma once

#include "GuiModel.h"

struct ParameterUiDescriptor
{
    const char* name;
    const char* bounds;
    const char* effect;
    const char* interaction;
};

inline ParameterUiDescriptor parameterHelp (PrismControl control, int face)
{
    using C = PrismControl;
    constexpr auto continuous = "Drag horizontally / vertically. Shift: fine. Right click: number. Double click: reset.";
    constexpr auto discrete = "Click to advance; right click to reverse.";
    switch (control)
    {
        case C::engineAdd: return {"Add engine","Six slots","Insert a new independent processor into the signal chain.","Choose a type."};
        case C::engineAddType:return {"Engine type","Two per type","Creates an independently parameterized instance.","Click a type."};
        case C::engineRemove:return {"Remove engine","Slot","Removes the selected instance from the signal chain.","Click X."};
        case C::engineDuplicate:return {"Duplicate engine","Slot","Copies parameters into an independent free slot of this type.","Click +."};
        case C::engineDrag:return {"Engine order","Chain position","Drag to change the actual serial processing order.","Drag handle."};
        case C::enginePrev:case C::engineNext:return {"Rack scroll","Instances","Scrolls the engine rack to access every instance.","Click arrow."};
        case C::engineDelta:return {"Engine Delta","Audition","Hear the actual signal changes introduced by this instance.","Click to toggle; Shift hold."};
        case C::bandDelta:return {face==2?"Node Delta":"Band Delta","Audition","Hear the actual contribution of this filter or spectral processor.","Click to toggle; Shift hold."};
        case C::bandSolo:return {"Band Solo","Audition","Isolates the frequency region targeted by the selected filter.","Click to toggle; Shift hold."};
        case C::globalDelta:return {"Global Delta","Audition","Hear the complete chain output minus latency-aligned input.","Click to toggle; Shift hold."};
        case C::drawerToggle:return {"Parameter drawer","Compact / Advanced","Opens the hardware controls for the selected band.","Click to expand."};
        case C::drawerClose:return {"Close editor","Drawer","Closes the selected band editor without disabling the filter.","Click to close."};
        case C::smartShape:return {"Smart Shape","On / Off","Suggests a filter shape from the frequency and gain of a newly created band.","Click to toggle."};
        case C::bandDelete:return {"Remove band","Enable","Disables this band while retaining its parameter identity.","Click to remove."};
        case C::selectEngine: return { "Workspace focus", "Precision / Color / Spectral", "Opens the selected workspace without changing processing.", "Click a workspace." };
        case C::enginePower: return {"Engine power","On / Off","Enables processing in this engine instance.","Click to toggle independently."};
        case C::rackAdd: return {"Add module","Up to four slots","Choose an algorithm. The first vacant stable slot is initialized and enabled.","Click to open the algorithm menu."};
        case C::rackAddAlgorithm: return {"Create module","Five algorithms","Initializes the chosen algorithm in an empty slot.","Click an algorithm."};
        case C::rackRemove: return {"Remove module","Slot","Disables processing and frees this slot for another module.","Click X."};
        case C::rackCollapse: return {"Module detail","Expanded / collapsed","Changes display height while preserving DSP and automation.","Click to expand or collapse."};
        case C::rackDrag: return {"Module order","Slots 1 to 4","Reorders the loaded modules. Serial mode follows the displayed order.","Drag the handle."};
        case C::rackScrollUp: case C::rackScrollDown: return {"Rack scroll","Rack viewport","Scrolls the stack while retaining the learning controls in place.","Click or scroll the rack."};
        case C::help: return {"Context help","On / Off","Shows the description of the hovered or focused control.","Click to toggle."};
        case C::bypass: return { "Global bypass", "On / Off", "Crossfades to the latency-aligned dry input.", "Click to toggle." };
        case C::inputGain: return { "Input gain", "-24 to +24 dB", "Raises or lowers the level entering the engine chain.", continuous };
        case C::outputGain: return { "Output gain", "-24 to +24 dB", "Raises or lowers processed output before the bypass blend.", continuous };
        case C::phase: return { "Requested phase", "Minimum / Linear", "Linear requires static stereo serial EQ and a ready kernel. Effective phase is shown below.", discrete };
        case C::topology: return { "Precision topology", "Serial / Parallel", "Serial cascades the filters; parallel adds their individual residuals. Parallel disables linear phase.", discrete };
        case C::routing: return { "Spectral routing", "Parallel / Serial", "Parallel evaluates nodes against shared input; serial feeds each result into the next node in chain order.", discrete };
        case C::learn: return { "Spectral learning", "Off / Learn / Freeze / Clear", "Learn observes spectral deviations. Freeze retains the profile. Clear repeatedly clears while selected.", "Click a mode; choose Off, Learn or Freeze to leave Clear." };
        case C::intensity: return { "Learned profile depth", "-1 to +1", "Compensation scales learned deviation: positive reinforces, negative inverts; zero removes learned correction.", continuous };
        case C::airOn: return { "Air shelf enable", "On / Off", "Adds the separate high-frequency shelf after the four Color bands.", "Click to toggle." };
        case C::airHz: return { "Air shelf corner", "2.5 / 5 / 10 / 15 / 20 / 40 kHz", "Higher corners concentrate the rise at higher frequencies. Ultrasonic corners produce a reduced shelf within Nyquist.", "Click a calibrated frequency." };
        case C::airGain: return { "Air gain", "0 to 12 dB", "Increases the high-frequency residual added by the Air filter.", continuous };
        case C::bandOn: return { face == 2 ? "Node enable" : "Band enable", "On / Off", "Changes whether the selected processing section contributes to output. Settings remain editable when off.", "Click to toggle." };
        case C::shape: return { "Filter shape", face == 1 ? "Bell / low shelf / high shelf" : "Bell / shelves / cuts / notch / band pass", "Determines the transfer function and which parameters are meaningful.", discrete };
        case C::slope: return { "Cut slope", "12 / 24 / 36 / 48 dB/oct", "More cascaded sections steepen low or high cuts. Other shapes ignore slope.", discrete };
        case C::placement: return { "Channel placement", "Stereo / L / R / M / S", "Assigns filter processing to both channels, one channel, mid or side. Split channels prevent linear phase.", discrete };
        case C::direction: return { "Dynamic mode", "Signed / Above / Below", "Signed applies a linear 18 dB detector ramp. Above and Below use ratio, knee and limit.", discrete };
        case C::hz: case C::boostHz: case C::cutHz: case C::colorHz: return { "Frequency", "20 Hz to 22 kHz", "Moves the filter or isolation region. The DSP clamps the design frequency near Nyquist.", continuous };
        case C::q: case C::boostQ: case C::cutQ: case C::colorQ: return { "Q factor", face == 0 ? "0.15 to 18" : control == C::colorQ ? "0.2 to 8" : "0.2 to 6", "Higher Q narrows the bell, notch or band-pass, or changes shelf/cut resonance. Multi-section cuts use fixed section Q.", continuous };
        case C::gain: return { "Static gain", "-24 to +24 dB", "Raises or lowers bell and shelf amplitude. Cut, notch and band-pass ignore gain.", continuous };
        case C::range: return { "Signed dynamic range", "-18 to +18 dB", "Sets the signed gain change reached 18 dB above the threshold. Zero disables Signed dynamics.", continuous };
        case C::threshold: return { "Dynamic threshold", "-72 to 0 dB", "Sets the detector level where dynamic gain begins. Below mode reacts beneath it.", continuous };
        case C::ratio: return { "Dynamic ratio", "0.5:1 to 32:1", "Above uses 1/ratio - 1, Below uses 1 - ratio. A ratio of 1:1 is unity.", continuous };
        case C::knee: return { "Soft knee", "0 to 18 dB", "Widens the quadratic transition around the threshold in Above / Below modes.", continuous };
        case C::limit: return { "Maximum change", face == 2 ? "0 to 12 dB" : "0 to 24 dB", face == 2 ? "Bounds spectral gain; harmonic algorithms scale predicted added magnitude by limit / 12." : "Caps the absolute dynamic gain adjustment in Above / Below modes.", continuous };
        case C::attack: return { "Detector attack", "0.1 to 250 ms", "Longer attack slows the rising power-envelope response.", continuous };
        case C::release: return { "Detector release", "5 to 2000 ms", "Longer release slows the falling power-envelope response.", continuous };
        case C::boost: return { "Boost amount", "0 to 18 dB", "Raises the independent boost filter response.", continuous };
        case C::cut: return { "Cut amount", "0 to 18 dB attenuation", "Increasing cut deepens the independent negative-gain response.", continuous };
        case C::drive: return { "Saturation drive", "0 to 24 dB", "Increases the nonlinear shaping of the isolated signal before residual normalization.", continuous };
        case C::mix: return { "Color mix", "0 to 100%", "Scales the isolated nonlinear residual. At zero the linear tone path remains.", continuous };
        case C::model: return { "Saturation model", "Soft / Round", "Soft uses tanh, Round uses atan. Both use antiderivative antialiasing on the changing signal.", "Click a model." };
        case C::algorithm: return { "Node algorithm", "Five DSP algorithms", "Suppression, compensation, harmonic generation, perceptual EQ or gap recovery. The inspector follows selection.", discrete };
        case C::low: case C::high: return { "Processing range endpoint", "20 Hz to 22 kHz", "Moves the tapered spectral mask edge. DSP sorts crossed values, and the extreme endpoints leave the edge open.", "Drag the handle. Right click for Hz." };
        case C::amount: return { "Node amount", "0 to 100%", "Scales the frequency mask and therefore the applied gain or harmonic contribution.", continuous };
        case C::order: return { "Chain position", "1 to 4", "Determines evaluation order in Serial mode. Parallel shares input and does not depend on chain position.", discrete };
        case C::target: return { "Target offset", "-12 to +12 dB", "Offsets the threshold floor, compensation reference or perceptual masking estimate, depending on algorithm.", continuous };
        case C::recover: return { "Perceptual recovery", "0 to 100%", "Scales the positive gain part of the asymmetric masking estimate.", continuous };
        case C::curve: return { "Target curve anchor", "-12 to +12 dB", "Adds an interpolated contour at the specified frequency for suppression threshold or compensation.", continuous };
        case C::chip: return { "Section selection", "Band / Node", "Selects which section is displayed in the inspector. Does not change enable state.", "Click to select." };
        case C::node: case C::nodeCut: return { "Frequency graph handle", "Frequency / gain", "Moves the selected filter frequency and, for applicable shapes, its gain.", "Drag; Shift fine; wheel Q; double click reset." };
        default: return { "Display", "", "Configured response and measured activity use independent scales.", "Point at a parameter for help." };
    }
}

inline bool controlAvailable (const GuiSnapshot& snapshot, int face, PrismControl control, int index)
{
    using C = PrismControl;
    if (face == 0 && index >= 0 && index < 8)
    {
        const auto& b = snapshot.precision[index];
        const bool cut = b.shape == 3 || b.shape == 4;
        if (control == C::slope) return cut;
        if (control == C::q) return !cut || b.slope == 0;
        if (control == C::gain || control == C::direction || control == C::threshold || control == C::attack || control == C::release)
            return b.shape <= 2;
        if (control == C::range) return b.shape <= 2 && b.direction == 0;
        if (control == C::ratio || control == C::knee || control == C::limit) return b.shape <= 2 && b.direction != 0;
    }
    if (face == 2 && control == C::order) return snapshot.routing != 0;
    return true;
}

inline float parameterNorm (float value, float low, float high, float center = 0)
{
    const float t = std::clamp ((value - low) / (high - low), 0.0f, 1.0f);
    if (center <= low || center >= high) return t;
    const float skew = std::log (0.5f) / std::log ((center - low) / (high - low));
    return std::pow (t, skew);
}

inline const char* unavailableReason (const GuiSnapshot& snapshot,int face,PrismControl control,int index)
{
    if(controlAvailable(snapshot,face,control,index)) return "Available";
    using C=PrismControl;
    if(face==2) return "Order affects Serial routing only.";
    if(control==C::slope) return "The selected shape has no selectable cut slope.";
    if(control==C::q) return "Multi-section cuts use fixed section Q.";
    if(control==C::range) return "Requires Bell or Shelf and Signed dynamics.";
    if(control==C::ratio || control==C::knee || control==C::limit)
        return "Requires Bell or Shelf and Above or Below dynamics.";
    return "The selected shape has no gain or dynamics adjustment.";
}

inline const char* adjustmentEffect(PrismControl c)
{
    using C=PrismControl;
    switch(c)
    {
        case C::hz:case C::boostHz:case C::cutHz:case C::colorHz:case C::low:case C::high:
            return "Higher moves toward treble; lower moves toward bass.";
        case C::q:case C::boostQ:case C::cutQ:case C::colorQ:
            return "Higher narrows bells and raises resonance; lower broadens or damps.";
        case C::gain:case C::inputGain:case C::outputGain:case C::boost:case C::airGain:
            return "Higher increases level; lower reduces level.";
        case C::cut:return "Higher removes more energy; lower reduces attenuation.";
        case C::range:return "Positive adds dynamic gain; negative attenuates; zero is neutral.";
        case C::threshold:return "Higher triggers Above later and Below sooner; lower does the reverse.";
        case C::ratio:return "Moving away from unity changes dynamics strength and sign.";
        case C::knee:return "Higher softens the transition; lower approaches a hard threshold.";
        case C::limit:return "Higher permits stronger change; lower restricts processing.";
        case C::attack:case C::release:return "Higher makes response slower; lower makes response faster.";
        case C::drive:return "Higher increases nonlinear coloration; lower reduces it.";
        case C::mix:case C::amount:case C::recover:
            return "Higher increases the contribution; lower approaches the neutral setting.";
        case C::target:case C::curve:return "Higher raises the selected reference or floor; lower lowers it.";
        case C::intensity:return "Positive reinforces learned contour; negative inverts it.";
        default:return "";
    }
}

#include "PrismInstrument.h"

#include "PrismRenderer.h"
#include "ParameterUi.h"
#include "NumericEntry.h"
#include "../EngineRouting.h"
#include "../EngineParameterRegistry.h"
#include <visage_widgets/text_editor.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

struct PrismInstrument::Gesture
{
    bool active = false;
    bool opened = false;
    bool moved = false;
    PrismControl control = PrismControl::none;
    int index = 0;
    int sub = 0;
    int face = -1;
    float startX = 0, startY = 0, startNorm = 0,nodeBaseX=0,nodeBaseY=0;
    juce::RangedAudioParameter* primary = nullptr;
    juce::RangedAudioParameter* secondary = nullptr;
};

namespace
{
constexpr float kPresentationYaw = 0.78f;
constexpr float kPresentationPitch = 0.15f;

const char* globalId (PrismControl control)
{
    switch (control)
    {
        case PrismControl::bypass: return "bypass";
        case PrismControl::inputGain: return "inputGain";
        case PrismControl::outputGain: return "outputGain";
        case PrismControl::phase: return "precisionPhase";
        case PrismControl::topology: return "precisionTopology";
        case PrismControl::routing: return "routing";
        case PrismControl::learn: return "spectralLearn";
        case PrismControl::intensity: return "spectralIntensity";
        case PrismControl::airOn: return "airOn";
        case PrismControl::airHz: return "airHz";
        case PrismControl::airGain: return "airGain";
        default: return nullptr;
    }
}

const char* fieldId (PrismControl control, int sub)
{
    switch (control)
    {
        case PrismControl::bandOn: return "on";
        case PrismControl::shape: return "shape";
        case PrismControl::slope: return "slope";
        case PrismControl::placement: return "placement";
        case PrismControl::direction: return "direction";
        case PrismControl::hz: return "hz";
        case PrismControl::q: return "q";
        case PrismControl::gain: return "gain";
        case PrismControl::range: return "range";
        case PrismControl::threshold: return "threshold";
        case PrismControl::ratio: return "ratio";
        case PrismControl::knee: return "knee";
        case PrismControl::limit: return "limit";
        case PrismControl::attack: return "attack";
        case PrismControl::release: return "release";
        case PrismControl::boostHz: return "boostHz";
        case PrismControl::cutHz: return "cutHz";
        case PrismControl::boostQ: return "boostQ";
        case PrismControl::cutQ: return "cutQ";
        case PrismControl::colorHz: return "colorHz";
        case PrismControl::colorQ: return "colorQ";
        case PrismControl::boost: return "boost";
        case PrismControl::cut: return "cut";
        case PrismControl::drive: return "drive";
        case PrismControl::mix: return "mix";
        case PrismControl::model: return "model";
        case PrismControl::algorithm: return "algorithm";
        case PrismControl::low: return "low";
        case PrismControl::high: return "high";
        case PrismControl::amount: return "amount";
        case PrismControl::order: return "order";
        case PrismControl::target: return "target";
        case PrismControl::recover: return "recover";
        case PrismControl::curve:
        {
            static const char* names[] = { "curveLow", "curveLowMid", "curveHighMid", "curveHigh" };
            return names[std::clamp (sub, 0, 3)];
        }
        default: return nullptr;
    }
}

const char* groupFor (int face)
{
    if (face == 1)
        return "color";
    if (face == 2)
        return "spectral";
    return "precision";
}

bool isImmediate (PrismControl control)
{
    switch (control)
    {
        case PrismControl::bypass:
        case PrismControl::phase:
        case PrismControl::topology:
        case PrismControl::routing:
        case PrismControl::learn:
        case PrismControl::airOn:
        case PrismControl::airHz:
        case PrismControl::bandOn:
        case PrismControl::shape:
        case PrismControl::slope:
        case PrismControl::placement:
        case PrismControl::direction:
        case PrismControl::model:
        case PrismControl::algorithm:
        case PrismControl::order:
        case PrismControl::chip:
            return true;
        default:
            return false;
    }
}

bool usesFacePosition (PrismControl control)
{
    return control == PrismControl::node || control == PrismControl::nodeCut
        || control == PrismControl::low || control == PrismControl::high
        || control == PrismControl::amount;
}

float quantize (float value)
{
    return std::floor (value * 80.0f) / 80.0f;
}
}

PrismInstrument::PrismInstrument (juce::AudioProcessor& processorIn, juce::AudioProcessorValueTreeState& stateIn,
                                  std::function<std::array<float, 4>()> meters, std::function<prism::EditorTelemetry(int)> spectrum)
    : processor (processorIn), state (stateIn), readMeters (std::move (meters)), readTelemetry (std::move (spectrum)), gesture (std::make_unique<Gesture>())
{
    renderer = std::make_unique<PrismRenderer>();
    pull();
    yaw = pose.frontYaw (std::clamp (snapshot.engine, 0, 2)) + kPresentationYaw;
    pitch = kPresentationPitch;
    havePose = true;
}

PrismInstrument::~PrismInstrument()
{
    setValue(rawParameter("monitorTarget"),0);
    if (numericEntry != nullptr)
        removeChild (numericEntry.get());
    endEdit();
    close();
}

void* PrismInstrument::nativeHandle() const
{
    if (auto* host = window())
        return host->nativeHandle();
    return nullptr;
}

bool PrismInstrument::rendererAvailable() const
{
    return renderer != nullptr && renderer->available();
}

void PrismInstrument::attach (void* nativeWindow, int width, int height, float scale)
{
    if (nativeWindow == nullptr || width < 1 || height < 1)
        return;
    if (embedded != nativeWindow)
    {
        if (embedded != nullptr)
            close();
        setWindowDimensions (visage::Dimension::nativePixels ((float) width), visage::Dimension::nativePixels ((float) height));
        show (nativeWindow);
        embedded = nativeWindow;
    }
    if (auto* host = window())
        host->setDpiScale (1.0f);
    setDpiScale (1.0f);
    setNativeWindowDimensions (width, height);
    rasterWidth = width;
    rasterHeight = height;
    viewScale = std::clamp (scale, 1.0f, 4.0f);
    viewWidth = juce::roundToInt (width / viewScale);
    viewHeight = juce::roundToInt (height / viewScale);
}

void PrismInstrument::dpiChanged()
{
    if (auto* host = window())
        if (host->dpiScale() != 1.0f)
            host->setDpiScale (1.0f);
    if (dpiScale() != 1.0f)
        setDpiScale (1.0f);
}

juce::RangedAudioParameter* PrismInstrument::rawParameter(const juce::String& id)const
{
    return dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(id));
}
juce::RangedAudioParameter* PrismInstrument::parameter(const char* id)const
{
    const juce::String key(id);
    const bool local=(key.startsWith("precision")||key.startsWith("color")||key.startsWith("spectral")||key.startsWith("air")||key=="routing")
        && key!="precisionEnabled"&&key!="colorEnabled"&&key!="spectralEnabled";
    return rawParameter(local?prism::instanceParameterId(snapshot.focusedSlot,key):key);
}
juce::RangedAudioParameter* PrismInstrument::bandParameter(const char* group,int index,const char* field)const
{
    return rawParameter(prism::instanceParameterId(snapshot.focusedSlot,prism::bandId(group,index,field)));
}
void PrismInstrument::setValue(juce::RangedAudioParameter* p,float value)
{
    if(!p)return;p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();
}
void PrismInstrument::toggleMonitor(int target,bool momentary)
{
    momentaryMonitor=momentary;
    setValue(rawParameter("monitorTarget"),!momentary&&snapshot.monitorTarget==target?0.f:float(target));pull();redraw();
}
void PrismInstrument::chooseEngine(int slot)
{
    if(slot<0||slot>=prism::engineCapacity||!snapshot.slotLoaded[slot])return;
    const int old=snapshot.focusedSlot;
    selectedBySlot[old]=snapshot.engine==0?selectedPrecision:snapshot.engine==1?selectedColor:selectedSpectral;
    drawerBySlot[old]=snapshot.view.drawer;branchBySlot[old]=snapshot.view.selectedBranch;
    setValue(rawParameter("focusedInstance"),float(slot));
    setValue(rawParameter("editorFocus"),float(prism::engineType(slot)));
    snapshot.view.engineMenu=false;pull();redraw();
}
void PrismInstrument::addEngine(int type,int source)
{
    int slot=-1;
    for(int i=type;i<prism::engineCapacity;i+=3)if(!snapshot.slotLoaded[i]){slot=i;break;}
    if(slot<0)return;
    auto copy=[&](const juce::String& id)
    {
        auto* destination=rawParameter(prism::instanceParameterId(slot,id));
        if(!destination)return;
        auto* from=source>=0?rawParameter(prism::instanceParameterId(source,id)):nullptr;
        const float v=from?from->convertFrom0to1(from->getValue()):destination->convertFrom0to1(destination->getDefaultValue());
        setValue(destination,v);
    };
    if(type==0)
    {
        for(int b=0;b<8;++b)for(auto field:prism::precisionFields)copy(prism::bandId("precision",b,field));
        copy("precisionPhase");copy("precisionTopology");
    }
    else if(type==1)
    {
        for(int b=0;b<4;++b)for(auto field:prism::colorFields)copy(prism::bandId("color",b,field));
        copy("airOn");copy("airHz");copy("airGain");
    }
    else
    {
        for(int b=0;b<4;++b){for(auto field:prism::spectralFields)copy(prism::bandId("spectral",b,field));copy(prism::rackLoadedIds[b]);}
        copy("routing");copy("spectralLearn");copy("spectralIntensity");
    }
    for(int k=0;k<snapshot.engineCount;++k)setValue(rawParameter(prism::engineOrderIds[snapshot.chainSlots[k]]),float(k));
    setValue(rawParameter(prism::engineOrderIds[slot]),float(snapshot.engineCount));
    if(auto* p=rawParameter(prism::engineGenerationIds[slot]))setValue(p,float((int(p->convertFrom0to1(p->getValue()))+1)%65536));
    setValue(rawParameter(prism::engineEnableIds[slot]),2);
    setValue(rawParameter(prism::engineLoadedIds[slot]),1);
    selectedBySlot[slot]=drawerBySlot[slot]=branchBySlot[slot]=0;
    snapshot.view.engineMenu=false;pull();chooseEngine(slot);
    snapshot.view.engineScroll=engineRackGeometry(snapshot,viewWidth).maxScroll;redraw();
}
void PrismInstrument::selectBand(int band,int branch,bool open)
{
    if(snapshot.engine==0)selectedPrecision=std::clamp(band,0,7);
    else if(snapshot.engine==1)selectedColor=std::clamp(band,0,3);
    else selectedSpectral=std::clamp(band,0,3);
    snapshot.view.selectedBranch=branch;
    if(open&&snapshot.engine<2&&snapshot.view.drawer==0)snapshot.view.drawer=1;
}
void PrismInstrument::pull()
{
    GuiSnapshot next {};
    next.view = snapshot.view;
    const auto rate = processor.getSampleRate();
    next.sampleRate = (float) rate;
    next.latency = processor.getLatencySamples();
    next.channels = processor.getTotalNumInputChannels();
    const auto rawValue=[this](const char* id)
    {
        auto* p=rawParameter(id);return p?p->convertFrom0to1(p->getValue()):0.f;
    };
    std::array<int,6> rank{},generation{};
    for(int i=0;i<6;++i)
    {
        next.slotLoaded[i]=rawValue(prism::engineLoadedIds[i])>.5f;
        rank[i]=int(rawValue(prism::engineOrderIds[i]));
        generation[i]=int(rawValue(prism::engineGenerationIds[i]));
    }
    const auto chain=prism::compileChain(next.slotLoaded,rank,generation,2048);
    next.chainSlots=chain.slots;next.engineCount=chain.count;
    next.focusedSlot=std::clamp(int(rawValue("focusedInstance")),0,5);
    if(!next.slotLoaded[next.focusedSlot]&&chain.count)next.focusedSlot=chain.slots[0];
    if(next.focusedSlot!=snapshot.focusedSlot)
    {
        const int old=snapshot.focusedSlot;
        selectedBySlot[old]=snapshot.engine==0?selectedPrecision:snapshot.engine==1?selectedColor:selectedSpectral;
        drawerBySlot[old]=snapshot.view.drawer;branchBySlot[old]=snapshot.view.selectedBranch;
        selectedPrecision=std::clamp(selectedBySlot[next.focusedSlot],0,7);
        selectedColor=selectedSpectral=std::clamp(selectedBySlot[next.focusedSlot],0,3);
        next.view.drawer=drawerBySlot[next.focusedSlot];next.view.selectedBranch=branchBySlot[next.focusedSlot];
    }
    snapshot.focusedSlot=next.focusedSlot;
    next.engine=prism::engineType(next.focusedSlot);
    next.monitorTarget=int(rawValue("monitorTarget"));next.smartShape=rawValue("smartShape")>.5;
    next.view.engineScroll=std::clamp(next.view.engineScroll,0,engineRackGeometry(next,viewWidth).maxScroll);
    const auto valueOf = [this] (const char* id)
    {
        if (auto* ranged = parameter (id))
            return ranged->convertFrom0to1 (ranged->getValue());
        return 0.0f;
    };
    const auto indexOf = [this, &valueOf] (const char* id)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (parameter(id)))
            return choice->getIndex();
        return (int) std::round (valueOf (id));
    };
    const auto flagOf = [this] (const char* id)
    {
        if (auto* ranged = parameter (id))
            return ranged->getValue() >= 0.5f ? 1 : 0;
        return 0;
    };
    const auto bandValue = [this, &valueOf] (const char* group, int index, const char* field)
    {
        char id[64];
        std::snprintf (id, sizeof id, "%s%d_%s", group, index + 1, field);
        return valueOf (id);
    };
    const auto bandIndex = [this, &indexOf] (const char* group, int index, const char* field)
    {
        char id[64];
        std::snprintf (id, sizeof id, "%s%d_%s", group, index + 1, field);
        return indexOf (id);
    };
    const auto bandFlag = [this, &flagOf] (const char* group, int index, const char* field)
    {
        char id[64];
        std::snprintf (id, sizeof id, "%s%d_%s", group, index + 1, field);
        return flagOf (id);
    };

    std::array<int,3> mode {};
    for(int i=0;i<3;++i) mode[i]=int(rawValue(prism::engineEnableIds[i]));
    const auto enabled=prism::resolveEngineActivation(indexOf("engine"),mode);
    for(int i=0;i<3;++i)next.slotEnabled[i]=enabled[i];
    for(int i=3;i<6;++i)next.slotEnabled[i]=rawValue(prism::engineEnableIds[i])>1.5;
    for(int i=0;i<3;++i)next.engineEnabled[i]=next.slotEnabled[(next.focusedSlot/3)*3+i];
    next.bypass = flagOf ("bypass");
    next.inputGain = valueOf ("inputGain");
    next.outputGain = valueOf ("outputGain");
    next.phase = indexOf ("precisionPhase");
    next.phaseEffective = indexOf ("precisionPhaseEffective");
    next.topology = indexOf ("precisionTopology");
    next.routing = indexOf ("routing");
    next.learn = indexOf ("spectralLearn");
    next.intensity = valueOf ("spectralIntensity");
    next.airOn = flagOf ("airOn");
    next.airHz = indexOf ("airHz");
    next.airGain = valueOf ("airGain");
    if (readMeters != nullptr)
    {
        const auto raw = readMeters();
        for (int i = 0; i < 4; ++i)
            meters[(size_t) i] = std::max (raw[(size_t) i], meters[(size_t) i] * 0.84f);
    }
    next.inL = quantize (meters[0]);
    next.inR = quantize (meters[1]);
    next.outL = quantize (meters[2]);
    next.outR = quantize (meters[3]);
    next.selectedPrecision = selectedPrecision;
    next.selectedColor = selectedColor;
    next.selectedSpectral = selectedSpectral;
    if (readTelemetry)
    {
        const auto t = readTelemetry (next.focusedSlot);
        next.spectrum = t.spectrum;
        next.dynamicDb = t.dynamicDb;
        next.phaseStatus = t.phaseStatus;
        next.dynamicsValid = t.dynamicsValid;
    }

    for (int i = 0; i < 8; ++i)
    {
        auto& band = next.precision[i];
        band.on = bandFlag ("precision", i, "on");
        band.shape = bandIndex ("precision", i, "shape");
        band.slope = bandIndex ("precision", i, "slope");
        band.placement = bandIndex ("precision", i, "placement");
        band.direction = bandIndex ("precision", i, "direction");
        band.hz = bandValue ("precision", i, "hz");
        band.q = bandValue ("precision", i, "q");
        band.gain = bandValue ("precision", i, "gain");
        band.range = bandValue ("precision", i, "range");
        band.threshold = bandValue ("precision", i, "threshold");
        band.ratio = bandValue ("precision", i, "ratio");
        band.knee = bandValue ("precision", i, "knee");
        band.limit = bandValue ("precision", i, "limit");
        band.attack = bandValue ("precision", i, "attack");
        band.release = bandValue ("precision", i, "release");
    }
    for (int i = 0; i < 4; ++i)
    {
        auto& band = next.color[i];
        band.on = bandFlag ("color", i, "on");
        band.shape = bandIndex ("color", i, "shape");
        band.model = bandIndex ("color", i, "model");
        band.boostHz = bandValue ("color", i, "boostHz");
        band.boostQ = bandValue ("color", i, "boostQ");
        band.boost = bandValue ("color", i, "boost");
        band.cutHz = bandValue ("color", i, "cutHz");
        band.cutQ = bandValue ("color", i, "cutQ");
        band.cut = bandValue ("color", i, "cut");
        band.colorHz = bandValue ("color", i, "colorHz");
        band.colorQ = bandValue ("color", i, "colorQ");
        band.drive = bandValue ("color", i, "drive");
        band.mix = bandValue ("color", i, "mix");

        auto& node = next.spectral[i];
        node.on = bandFlag ("spectral", i, "on");
        next.rackLoaded[i]=flagOf(prism::rackLoadedIds[i]) || node.on;
        node.algorithm = bandIndex ("spectral", i, "algorithm");
        node.order = bandIndex ("spectral", i, "order");
        node.low = bandValue ("spectral", i, "low");
        node.high = bandValue ("spectral", i, "high");
        node.amount = bandValue ("spectral", i, "amount");
        node.limit = bandValue ("spectral", i, "limit");
        node.target = bandValue ("spectral", i, "target");
        node.recover = bandValue ("spectral", i, "recover");
        static const char* curves[] = { "curveLow", "curveLowMid", "curveHighMid", "curveHigh" };
        for (int anchor = 0; anchor < 4; ++anchor)
            node.curve[anchor] = bandValue ("spectral", i, curves[anchor]);
    }
    if(!next.rackLoaded[selectedSpectral])
        for(int i=0;i<4;++i) if(next.rackLoaded[i]) { selectedSpectral=i; break; }
    next.selectedSpectral=selectedSpectral;
    next.view.rackScroll=std::clamp(next.view.rackScroll,0.f,rackGeometry(next,viewWidth,viewHeight).maxScroll);
    snapshot = next;
}

void PrismInstrument::pointer (const visage::MouseEvent& event, float& x, float& y) const
{
    x = event.position.x / viewScale;
    y = event.position.y / viewScale;
}

int PrismInstrument::frontFace() const
{
    int best = 0;
    float bestDistance = 10.0f;
    for (int face = 0; face < 3; ++face)
    {
        const float distance = std::abs (wrapPi (pose.frontYaw (face) - yaw));
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = face;
        }
    }
    return best;
}

void PrismInstrument::startAnimation (float targetYaw, float targetPitch, float seconds)
{
    yawFrom = yaw;
    pitchFrom = pitch;
    yawTo = yaw + wrapPi (targetYaw - yaw);
    pitchTo = targetPitch;
    animationTime = 0.0f;
    animSeconds = std::max (0.05f, seconds);
    animating = std::abs (yawTo - yawFrom) > 0.004f || std::abs (pitchTo - pitchFrom) > 0.004f;
    if (! animating)
    {
        yaw = yawTo;
        pitch = pitchTo;
    }
}

float PrismInstrument::mechanismDuration (int stage) const
{
    if (mechQuick && stage >= 1 && stage <= 5)
        return 0.02f;
    if (mechQuick && stage == 6)
        return 0.12f;
    if (mechQuick && stage == 7)
        return 0.04f;
    static constexpr float seconds[] = { 0.0f, 0.08f, 0.16f, 0.12f, 0.10f, 0.18f, 0.28f, 0.08f };
    return seconds[(size_t) std::clamp (stage, 0, 7)];
}

void PrismInstrument::beginMechanism (int face, float targetPitch, bool quick)
{
    mechTarget = face;
    mechPitch = targetPitch;
    mechQuick = quick;
    mechTime = 0.0f;
    if (quick)
    {
        mechStage = 6;
        startAnimation (pose.frontYaw (face) + kPresentationYaw, targetPitch, 0.12f);
        return;
    }
    mechStage = 1;
    animating = false;
}

void PrismInstrument::showFace (int face, float targetPitch, bool quick)
{
    manualPose = false;
    face = std::clamp (face, 0, 2);
    if (snapshot.engine != face)
    {
        if (auto* engine = parameter ("editorFocus"))
        {
            engine->beginChangeGesture();
            engine->setValueNotifyingHost (engine->convertTo0to1 ((float) face));
            engine->endChangeGesture();
        }
        snapshot.engine = face;
    }
    juce::ignoreUnused (targetPitch);
    mechStage = 0;
    animating = ! quick;
    animationTime = 0.0f;
    snapshot.motion = quick ? 0.0f : 1.0f;
    redraw();
}

void PrismInstrument::beginEdit (Gesture& edit)
{
    if (edit.opened)
        return;
    if (edit.primary != nullptr)
        edit.primary->beginChangeGesture();
    if (edit.secondary != nullptr)
        edit.secondary->beginChangeGesture();
    edit.opened = true;
}

void PrismInstrument::endEdit()
{
    if (gesture == nullptr) return;
    if (!gesture->opened) { gesture->active=false; return; }
    if (gesture->primary != nullptr)
        gesture->primary->endChangeGesture();
    if (gesture->secondary != nullptr)
        gesture->secondary->endChangeGesture();
    gesture->opened = false;
    gesture->active = false;
}

void PrismInstrument::applyImmediate (const FacePick& hit, int direction)
{
    if (hit.control == PrismControl::chip)
    {
        if (hit.face == 0)
            selectedPrecision = hit.index;
        else if (hit.face == 1)
            selectedColor = hit.index;
        else if (hit.face == 2)
            selectedSpectral = hit.index;
        return;
    }
    juce::RangedAudioParameter* ranged = nullptr;
    if (const char* id = globalId (hit.control))
        ranged = parameter (id);
    else if (const char* field = fieldId (hit.control, hit.sub))
        ranged = bandParameter (groupFor (hit.face), hit.index, field);
    if (ranged == nullptr)
        return;
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (ranged))
    {
        const int count = choice->choices.size();
        if (count < 1)
            return;
        const bool direct = hit.control == PrismControl::learn || hit.control == PrismControl::airHz
                         || hit.control == PrismControl::model;
        const int next = direct ? std::clamp (hit.sub, 0, count - 1)
                                : (choice->getIndex() + direction + count) % count;
        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost (ranged->convertTo0to1 ((float) next));
        ranged->endChangeGesture();
        return;
    }
    ranged->beginChangeGesture();
    ranged->setValueNotifyingHost (ranged->getValue() >= 0.5f ? 0.0f : 1.0f);
    ranged->endChangeGesture();
}

void PrismInstrument::applyDrag (float screenX, float screenY, bool fine)
{
    if (gesture == nullptr || gesture->primary == nullptr)
        return;
    beginEdit (*gesture);
    if (usesFacePosition (gesture->control))
    {
        float localX = 0, localY = 0;
        if (renderer == nullptr || ! renderer->faceLocal (yaw, pitch, viewWidth, viewHeight, gesture->face, screenX, screenY, localX, localY))
            return;
        if (gesture->control == PrismControl::amount)
        {
            const auto lane = spectralLane (snapshot, gesture->index, viewWidth, viewHeight);
            const float amount = std::clamp ((localX - amountStart(lane) - 2) / std::max (1.0f, amountWidth(lane)-4), 0.0f, 1.0f);
            gesture->primary->setValueNotifyingHost (amount);
            return;
        }
        if (gesture->control == PrismControl::low || gesture->control == PrismControl::high)
        {
            const auto lane = spectralLane (snapshot, gesture->index, viewWidth, viewHeight);
            const float hz = prismXToHz (localX, rangeStart(lane), rangeWidth(lane));
            gesture->primary->setValueNotifyingHost (gesture->primary->convertTo0to1 (hz));
            return;
        }
        const auto graph = contextualGraph(snapshot,gesture->face,viewWidth,viewHeight);
        const float factor=fine?.25f:1.f;
        const float hz=prismXToHz(gesture->nodeBaseX+(localX-gesture->startX)*factor,graph.x,graph.w);
        const float db=prismYToDb(gesture->nodeBaseY+(localY-gesture->startY)*factor,graph.y,graph.h);
        if (gesture->control == PrismControl::node && gesture->face == 0)
        {
            gesture->primary->setValueNotifyingHost (gesture->primary->convertTo0to1 (hz));
            if (gesture->secondary != nullptr)
                gesture->secondary->setValueNotifyingHost (gesture->secondary->convertTo0to1 (db));
        }
        else if (gesture->control == PrismControl::node)
        {
            gesture->primary->setValueNotifyingHost (gesture->primary->convertTo0to1 (hz));
            if (gesture->secondary != nullptr)
                gesture->secondary->setValueNotifyingHost (gesture->secondary->convertTo0to1 (std::max (0.0f, db)));
        }
        else if (gesture->control == PrismControl::nodeCut)
        {
            gesture->primary->setValueNotifyingHost (gesture->primary->convertTo0to1 (hz));
            if (gesture->secondary != nullptr)
                gesture->secondary->setValueNotifyingHost (gesture->secondary->convertTo0to1 (std::max (0.0f, -db)));
        }
        return;
    }

    const bool globalGain = gesture->control == PrismControl::inputGain || gesture->control == PrismControl::outputGain;
    const float distance = globalGain ? gesture->startY - screenY : (screenX-gesture->startX)+(gesture->startY-screenY);
    const float delta = distance * (fine ? 0.0014f : 0.0048f);
    gesture->primary->setValueNotifyingHost (std::clamp (gesture->startNorm + delta, 0.0f, 1.0f));
}

void PrismInstrument::tick()
{
    const auto before = snapshot;
    pull();
    if(snapshot.view.hover.control!=0 && hoverFrames<21)
    {
        ++hoverFrames;
        if(hoverFrames==21)snapshot.view.toolTip=true;
    }
    if (before.engine != snapshot.engine)
    {
        animating = true;
        animationTime = 0.0f;
    }
    if (animating)
    {
        animationTime += 1.0f / 60.0f;
        animating = animationTime < 0.16f;
    }
    snapshot.motion = animating ? 1.0f - animationTime / 0.16f : 0.0f;
    if (snapshot != before)
        redraw();
}

void PrismInstrument::draw (visage::Canvas& canvas)
{
    if (dpiScale() != 1.0f)
        setDpiScale (1.0f);
    const int frameW = std::clamp (rasterWidth, 2, 4096);
    const int frameH = std::clamp (rasterHeight, 2, 4096);
    snapshot.steerX = steerX;
    snapshot.steerY = steerY;
    if (renderer != nullptr)
        renderer->composite (snapshot, viewScale, pitch, frameW, frameH, pixels);
    canvas.setColor (0xff101014);
    canvas.fill (0, 0, width(), height());
    if (pixels.empty())
        return;
    visage::Image image;
    image.data = pixels.data();
    image.data_size = (int) pixels.size();
    image.width = frameW;
    image.height = frameH;
    image.raw = true;
    canvas.setColor (0xffffffff);
    const auto refreshed = canvas.imageAtlas()->addImage (image, true);
    canvas.image (image, 0, 0);
}

void PrismInstrument::openNumericEntry (juce::RangedAudioParameter& ranged, float x, float y, float valueScale)
{
    if (numericEntry == nullptr)
    {
        numericEntry = std::make_unique<visage::TextEditor> ("Parameter value");
        numericEntry->setNumberEntry();
        numericEntry->onEnterKey().add ([this] { finishNumericEntry (true); });
        numericEntry->onEscapeKey().add ([this] { finishNumericEntry (false); });
        addChild (numericEntry.get(), false);
    }
    numericParameter = &ranged;
    numericValueScale = valueScale;
    numericEntry->setBounds (viewScale * std::clamp (x - 54.0f, 0.0f, std::max (0.0f, viewWidth - 108.0f)),
                             viewScale * std::clamp (y - 14.0f, 0.0f, std::max (0.0f, viewHeight - 28.0f)),
                             108 * viewScale, 28 * viewScale);
    numericEntry->setFont (numericEntry->font().withSize (14 * viewScale));
    numericEntry->setText (juce::String (ranged.convertFrom0to1 (ranged.getValue()) * numericValueScale, 4).toStdString());
    numericEntry->setVisible (true);
    numericEntry->requestKeyboardFocus();
    numericEntry->selectAll();
}

void PrismInstrument::finishNumericEntry (bool commit)
{
    if (numericParameter == nullptr)
        return;
    if (commit)
    {
        const auto valueText = numericEntry->text().toUtf8();
        const auto& range=numericParameter->getNormalisableRange();
        const auto value=parseParameterEntry(std::string_view(valueText.data(),valueText.size()),
            numericValueScale,range.start,range.end);
        if(!value)
        {
            numericEntry->selectAll();
            return;
        }
        numericParameter->beginChangeGesture();
        numericParameter->setValueNotifyingHost (numericParameter->convertTo0to1 (range.snapToLegalValue (*value)));
        numericParameter->endChangeGesture();
    }
    numericParameter = nullptr;
    numericEntry->setVisible (false);
    pull();
    redraw();
}

void PrismInstrument::mouseMove (const visage::MouseEvent& event)
{
    float x=0,y=0; pointer(event,x,y);
    const auto hit=renderer->pick(snapshot,yaw,pitch,viewWidth,viewHeight,x,y);
    const ControlFocus next{hit.face,static_cast<int>(hit.control),hit.index,hit.sub};
    if(next==snapshot.view.hover)return;
    snapshot.view.hover=next;
    snapshot.view.toolTip=false;
    hoverFrames=0;
    redraw();
}
void PrismInstrument::mouseExit (const visage::MouseEvent&)
{
    snapshot.view.hover={};
    snapshot.view.toolTip=false;
    hoverFrames=0;
    redraw();
}
void PrismInstrument::mouseDown (const visage::MouseEvent& event)
{
    finishNumericEntry (false);
    endEdit();
    pull();
    float x = 0, y = 0;
    pointer (event, x, y);
    const FacePick hit = renderer != nullptr ? renderer->pick (snapshot, yaw, pitch, viewWidth, viewHeight, x, y) : FacePick {};
    const ControlFocus focus{hit.face,static_cast<int>(hit.control),hit.index,hit.sub};
    snapshot.view.focus=focus;
    snapshot.view.pressed=focus;
    snapshot.view.toolTip=false;
    if(hit.control==PrismControl::help)
    {
        snapshot.view.help=!snapshot.view.help;
        redraw();
        return;
    }
    const auto set = [](juce::RangedAudioParameter* p,float value)
    {
        if(p==nullptr) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value));
        p->endChangeGesture();
    };
    const int slot=std::clamp(hit.index,0,3);
    const int instance=std::clamp(hit.index,0,5);
    if(hit.control==PrismControl::selectEngine){chooseEngine(instance);return;}
    if(hit.control==PrismControl::enginePower)
    {
        if(instance<3)for(int i=0;i<3;++i)
            setValue(rawParameter(prism::engineEnableIds[i]),(snapshot.slotEnabled[i]!=(i==instance))?2.f:1.f);
        else setValue(rawParameter(prism::engineEnableIds[instance]),snapshot.slotEnabled[instance]?1.f:2.f);
        pull();redraw();return;
    }
    if(hit.control==PrismControl::engineAdd){snapshot.view.engineMenu=!snapshot.view.engineMenu;redraw();return;}
    if(hit.control==PrismControl::engineAddType){addEngine(std::clamp(hit.index,0,2));return;}
    if(hit.control==PrismControl::engineDuplicate){addEngine(prism::engineType(instance),instance);return;}
    if(hit.control==PrismControl::engineRemove)
    {
        if(prism::auditionSlot(snapshot.monitorTarget)==instance)setValue(rawParameter("monitorTarget"),0);
        setValue(rawParameter(prism::engineLoadedIds[instance]),0);pull();redraw();return;
    }
    if(hit.control==PrismControl::enginePrev||hit.control==PrismControl::engineNext)
    {snapshot.view.engineScroll+=hit.control==PrismControl::enginePrev?-1:1;pull();redraw();return;}
    if(hit.control==PrismControl::engineDrag){snapshot.view.engineDragSlot=instance;redraw();return;}
    if(hit.control==PrismControl::globalDelta){toggleMonitor(prism::globalDelta,event.isShiftDown());return;}
    if(hit.control==PrismControl::engineDelta){toggleMonitor(prism::engineDelta(instance),event.isShiftDown());return;}
    if(hit.control==PrismControl::bandDelta){toggleMonitor(hit.sub?prism::colorBranchDelta(snapshot.focusedSlot,hit.index,hit.sub-1):prism::bandDelta(snapshot.focusedSlot,hit.index),event.isShiftDown());return;}
    if(hit.control==PrismControl::bandSolo){toggleMonitor(prism::bandSolo(snapshot.focusedSlot,hit.index,snapshot.engine==1?hit.sub:0),event.isShiftDown());return;}
    if(hit.control==PrismControl::drawerToggle){snapshot.view.drawer=snapshot.view.drawer==2?1:2;redraw();return;}
    if(hit.control==PrismControl::drawerClose){snapshot.view.drawer=0;redraw();return;}
    if(hit.control==PrismControl::smartShape){setValue(rawParameter("smartShape"),snapshot.smartShape?0:1);pull();redraw();return;}
    if(hit.control==PrismControl::bandDelete)
    {
        setValue(bandParameter(groupFor(snapshot.engine),hit.index,"on"),0);
        if(prism::auditionSlot(snapshot.monitorTarget)==snapshot.focusedSlot)setValue(rawParameter("monitorTarget"),0);
        snapshot.view.drawer=0;pull();redraw();return;
    }
    if(snapshot.view.engineMenu){snapshot.view.engineMenu=false;redraw();return;}
    if(hit.control==PrismControl::chip&&snapshot.engine<2)
    {
        selectBand(hit.index,0,true);pull();redraw();return;
    }
    if(!hit.hit&&snapshot.engine<2&&snapshot.engineCount>0)
    {
        const auto graph=contextualGraph(snapshot,snapshot.engine,viewWidth,viewHeight);
        if(x>=graph.x&&x<=graph.x+graph.w&&y>=graph.y&&y<=graph.y+graph.h)
        {
            if(event.repeatClickCount()>=2)
            {
                const int count=snapshot.engine==0?8:4;
                for(int i=0;i<count;++i)
                {
                    const bool on=snapshot.engine==0?snapshot.precision[i].on:snapshot.color[i].on;
                    if(on)continue;
                    const auto hz=prismXToHz(x,graph.x,graph.w),db=prismYToDb(y,graph.y,graph.h);
                    const char* group=groupFor(snapshot.engine);
                    if(snapshot.engine==0)
                    {
                        setValue(bandParameter(group,i,"hz"),hz);setValue(bandParameter(group,i,"gain"),db);
                        if(snapshot.smartShape)setValue(bandParameter(group,i,"shape"),float(suggestedShape(hz,db,snapshot.precision[i].q)));
                    }
                    else
                    {
                        setValue(bandParameter(group,i,db<0?"cutHz":"boostHz"),hz);
                        setValue(bandParameter(group,i,db<0?"cut":"boost"),std::min(18.f,std::abs(db)));
                    }
                    setValue(bandParameter(group,i,"on"),1);selectBand(i,db<0&&snapshot.engine==1?1:0,true);break;
                }
            }
            else snapshot.view.drawer=0;
            pull();redraw();return;
        }
    }
    if(hit.control==PrismControl::rackAdd)
    {
        if(rackGeometry(snapshot,viewWidth,viewHeight).count<4)
            snapshot.view.rackMenu=!snapshot.view.rackMenu;
        redraw(); return;
    }
    if(hit.control==PrismControl::rackAddAlgorithm)
    {
        auto r=rackGeometry(snapshot,viewWidth,viewHeight);
        for(int i=0;i<4;++i)
            if(!snapshot.rackLoaded[i])
            {
                int rank=0;
                for(int k=0;k<r.count;++k) set(bandParameter("spectral",r.slots[k],"order"),float(rank++));
                for(const char* f:{"low","high","amount","limit","target","recover","curveLow","curveLowMid","curveHighMid","curveHigh"})
                    if(auto* p=bandParameter("spectral",i,f)) set(p,p->convertFrom0to1(p->getDefaultValue()));
                set(bandParameter("spectral",i,"algorithm"),float(hit.index));
                set(bandParameter("spectral",i,"order"),float(rank));
                set(parameter(prism::rackLoadedIds[i]),1);
                set(bandParameter("spectral",i,"on"),1);
                selectedSpectral=i;
                snapshot.view.expandedMask|=1<<i;
                snapshot.view.rackMenu=false;
                pull();
                snapshot.view.rackScroll=rackGeometry(snapshot,viewWidth,viewHeight).maxScroll;
                break;
            }
        redraw(); return;
    }
    if(snapshot.view.rackMenu) { snapshot.view.rackMenu=false; redraw(); return; }
    if(hit.control==PrismControl::rackRemove)
    {
        set(bandParameter("spectral",slot,"on"),0);
        set(parameter(prism::rackLoadedIds[slot]),0);
        if(snapshot.monitorTarget==prism::bandDelta(snapshot.focusedSlot,slot))setValue(rawParameter("monitorTarget"),0);
        pull(); redraw(); return;
    }
    if(hit.control==PrismControl::rackCollapse)
    {
        snapshot.view.expandedMask^=1<<slot;
        selectedSpectral=slot; pull(); redraw(); return;
    }
    if(hit.control==PrismControl::rackScrollUp || hit.control==PrismControl::rackScrollDown)
    {
        snapshot.view.rackScroll+=hit.control==PrismControl::rackScrollUp?-80.f:80.f;
        pull(); redraw(); return;
    }
    if(hit.control==PrismControl::rackDrag)
    {
        selectedSpectral=slot; snapshot.view.rackDragSlot=slot;
        pull(); redraw(); return;
    }
    if(hit.face==2 && hit.control==PrismControl::algorithm) selectedSpectral=slot;
    if(hit.face==2&&hit.control==PrismControl::order&&snapshot.routing!=0)
    {
        auto r=rackGeometry(snapshot,viewWidth,viewHeight);
        const auto current=std::find(r.slots.begin(),r.slots.begin()+r.count,slot);
        if(current!=r.slots.begin()+r.count)
        {
            const int rank=int(current-r.slots.begin());
            const int next=(rank+(event.isRightButton()?-1:1)+r.count)%r.count;
            if(moveRackSlot(r,slot,next))
                for(int k=0;k<r.count;++k)set(bandParameter("spectral",r.slots[k],"order"),float(k));
        }
        selectedSpectral=slot;pull();redraw();return;
    }
    if(!controlAvailable(snapshot,hit.face,hit.control,hit.index))
    {
        snapshot.view.toolTip=true;
        redraw();
        return;
    }
    if (hit.control == PrismControl::selectEngine)
    {
        showFace (hit.index, kPresentationPitch, event.isShiftDown());
        redraw();
        return;
    }
    if (hit.control == PrismControl::viewSurface)
    {
        showFace (snapshot.engine, hit.index == 3 ? 1.02f : -1.02f);
        redraw();
        return;
    }
    if (hit.hit && isImmediate (hit.control))
    {
        applyImmediate (hit, event.isRightButton() ? -1 : 1);
        pull();
        redraw();
        return;
    }
    if (hit.hit && hit.control != PrismControl::none)
    {
        gesture->active = true;
        gesture->opened = false;
        gesture->moved = false;
        gesture->control = hit.control;
        gesture->index = hit.index;
        gesture->sub = hit.sub;
        gesture->face = hit.face;
        gesture->startX = x;
        gesture->startY = y;
        gesture->primary = nullptr;
        gesture->secondary = nullptr;
        if (hit.control == PrismControl::node && hit.face == 0)
        {
            gesture->primary = bandParameter ("precision", hit.index, "hz");
            gesture->secondary = snapshot.precision[hit.index].shape <= 2 ? bandParameter ("precision", hit.index, "gain") : nullptr;
            selectBand(hit.index,0,false);setValue(bandParameter("precision",hit.index,"on"),1);
        }
        else if (hit.control == PrismControl::node)
        {
            gesture->primary = bandParameter ("color", hit.index, "boostHz");
            gesture->secondary = bandParameter ("color", hit.index, "boost");
            selectBand(hit.index,0,false);setValue(bandParameter("color",hit.index,"on"),1);
        }
        else if (hit.control == PrismControl::nodeCut)
        {
            gesture->primary = bandParameter ("color", hit.index, "cutHz");
            gesture->secondary = bandParameter ("color", hit.index, "cut");
            selectBand(hit.index,1,false);setValue(bandParameter("color",hit.index,"on"),1);
        }
        else if (const char* id = globalId (hit.control))
            gesture->primary = parameter (id);
        else if (const char* field = fieldId (hit.control, hit.sub))
            gesture->primary = bandParameter (groupFor (hit.face), hit.index, field);
        if(hit.control==PrismControl::node||hit.control==PrismControl::nodeCut)
        {
            const auto g=contextualGraph(snapshot,hit.face,viewWidth,viewHeight);
            const float hz=hit.face==0?snapshot.precision[hit.index].hz:hit.control==PrismControl::nodeCut?snapshot.color[hit.index].cutHz:snapshot.color[hit.index].boostHz;
            const float db=hit.face==0?(snapshot.precision[hit.index].shape<=2?snapshot.precision[hit.index].gain:0.f):hit.control==PrismControl::nodeCut?-snapshot.color[hit.index].cut:snapshot.color[hit.index].boost;
            gesture->nodeBaseX=prismHzToX(hz,g.x,g.w);gesture->nodeBaseY=prismDbToY(db,g.y,g.h);
        }
        if (gesture->primary != nullptr)
        {
            if (event.isRightButton() && gesture->secondary == nullptr)
            {
                gesture->active = false;
                const bool percent = hit.control == PrismControl::mix || hit.control == PrismControl::recover
                                  || hit.control == PrismControl::amount;
                openNumericEntry (*gesture->primary, x, y, percent ? 100.0f : 1.0f);
                return;
            }
            gesture->startNorm = gesture->primary->getValue();
            if (event.repeatClickCount() >= 2)
            {
                for (auto* value : { gesture->primary, gesture->secondary })
                    if (value != nullptr)
                    {
                        value->beginChangeGesture();
                        value->setValueNotifyingHost (value->getDefaultValue());
                        value->endChangeGesture();
                    }
                gesture->active = false;
            }
        }
        if (hit.face == 2 && (hit.control == PrismControl::low || hit.control == PrismControl::high || hit.control == PrismControl::amount))
            selectedSpectral = hit.index;
        redraw();
        return;
    }

    edgeSwipe = false;
    if (hit.hit && hit.face >= 0 && hit.face < 3 && hit.control == PrismControl::none)
    {
        const float along = hit.localX / kSideW;
        if (along < 0.075f || along > 0.925f)
        {
            edgeSwipe = true;
            edgeDir = along < 0.5f ? -1 : 1;
        }
    }
    orbiting = true;
    orbitMoved = false;
    orbitX = x;
    orbitY = y;
    orbitFace = hit.hit ? hit.face : -1;
    animating = false;
}

void PrismInstrument::mouseDrag (const visage::MouseEvent& event)
{
    float x = 0, y = 0;
    pointer (event, x, y);
    if(snapshot.view.engineDragSlot>=0)
    {
        const auto r=engineRackGeometry(snapshot,viewWidth);
        snapshot.view.engineDrop=std::clamp(r.first+int((x-r.start)/r.cell),0,std::max(0,snapshot.engineCount-1));
        redraw();return;
    }
    if(snapshot.view.rackDragSlot>=0)
    {
        auto r=rackGeometry(snapshot,viewWidth,viewHeight);
        int target=0;
        for(int k=0;k<r.count;++k)
        {
            auto lane=r.lanes[r.slots[k]];
            if(y>lane.y+lane.h*.5f) target=k;
        }
        snapshot.view.rackDropIndex=target;
        redraw(); return;
    }
    if (gesture != nullptr && gesture->active)
    {
        if (std::abs (x - gesture->startX) + std::abs (y - gesture->startY) > 3.0f)
            gesture->moved = true;
        applyDrag (x, y, event.isShiftDown());
        pull();
        redraw();
        return;
    }
    if (! orbiting)
        return;
    if (edgeSwipe)
    {
        if (std::abs (x - orbitX) + std::abs (y - orbitY) > 3.0f)
            orbitMoved = true;
        redraw();
        return;
    }
    if (std::abs (x - orbitX) + std::abs (y - orbitY) > 3.0f)
        orbitMoved = true;
}

void PrismInstrument::mouseUp (const visage::MouseEvent& event)
{
    if(momentaryMonitor){momentaryMonitor=false;setValue(rawParameter("monitorTarget"),0);pull();}
    snapshot.view.pressed={};
    redraw();
    float x = 0, y = 0;
    pointer (event, x, y);
    if(snapshot.view.engineDragSlot>=0)
    {
        auto chain=snapshot.chainSlots;auto begin=chain.begin(),last=begin+snapshot.engineCount;
        auto old=std::find(begin,last,snapshot.view.engineDragSlot);
        const int target=snapshot.view.engineDrop;
        if(old!=last&&target>=0&&target<snapshot.engineCount)
        {
            auto dest=begin+target;
            if(old<dest)std::rotate(old,old+1,dest+1);else if(old>dest)std::rotate(dest,old,old+1);
            for(int k=0;k<snapshot.engineCount;++k)setValue(rawParameter(prism::engineOrderIds[chain[k]]),float(k));
        }
        snapshot.view.engineDragSlot=snapshot.view.engineDrop=-1;pull();redraw();return;
    }
    if(snapshot.view.rackDragSlot>=0)
    {
        auto r=rackGeometry(snapshot,viewWidth,viewHeight);
        if(moveRackSlot(r,snapshot.view.rackDragSlot,snapshot.view.rackDropIndex))
        {
            for(int k=0;k<r.count;++k)
                if(auto* p=bandParameter("spectral",r.slots[k],"order"))
                {
                    p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(float(k))); p->endChangeGesture();
                }
        }
        snapshot.view.rackDragSlot=-1; snapshot.view.rackDropIndex=-1;
        pull(); redraw(); return;
    }
    if (gesture != nullptr && gesture->active)
    {
        const int face = gesture->face;
        const bool moved = gesture->moved;
        if(gesture->control==PrismControl::node||gesture->control==PrismControl::nodeCut){if(snapshot.view.drawer==0)snapshot.view.drawer=1;}
        endEdit();
        (void)face; (void)moved;
        redraw();
        return;
    }
    if (! orbiting)
        return;
    if (edgeSwipe)
    {
        const float travel = edgeDir > 0 ? x - orbitX : orbitX - x;
        const int direction = edgeDir;
        edgeSwipe = false;
        orbiting = false;
        if (travel > 72.0f)
            showFace ((snapshot.engine + direction + 3) % 3, kPresentationPitch);
        redraw();
        return;
    }
    orbiting = false;
    if (! orbitMoved && orbitFace >= 0 && orbitFace < 3)
        showFace (orbitFace, 0.0f);
    else if (! orbitMoved && orbitFace >= 3)
        showFace (snapshot.engine, orbitFace == 3 ? 1.02f : -1.02f);
    redraw();
}

bool PrismInstrument::mouseWheel (const visage::MouseEvent& event)
{
    if (std::abs (event.wheel_delta_y) < 0.01f)
        return false;
    float x = 0, y = 0;
    pointer (event, x, y);
    const FacePick hit = renderer != nullptr ? renderer->pick (snapshot, yaw, pitch, viewWidth, viewHeight, x, y) : FacePick {};
    const auto r=rackGeometry(snapshot,viewWidth,viewHeight);
    const auto v=r.viewport;
    if(snapshot.engine==2 && x>=v.x && x<=v.x+v.w && y>=v.y && y<=v.y+v.h && (!hit.hit || isImmediate(hit.control) || hit.control==PrismControl::rackDrag))
    {
        snapshot.view.rackScroll+=event.wheel_delta_y>0?-60.f:60.f;
        pull(); redraw(); return true;
    }
    if(!controlAvailable(snapshot,hit.face,hit.control,hit.index))return false;
    if(hit.face==0 && hit.control==PrismControl::node && !controlAvailable(snapshot,0,PrismControl::q,hit.index))return false;
    juce::RangedAudioParameter* value = nullptr;
    if (hit.control == PrismControl::node && hit.face == 0)
        value = bandParameter ("precision", hit.index, "q");
    else if (hit.control == PrismControl::node && hit.face == 1)
        value = bandParameter ("color", hit.index, "boostQ");
    else if (hit.control == PrismControl::nodeCut)
        value = bandParameter ("color", hit.index, "cutQ");
    else if (hit.hit && ! isImmediate (hit.control) && ! usesFacePosition (hit.control))
    {
        if (const auto* global = globalId (hit.control))
            value = parameter (global);
        else if (const auto* field = fieldId (hit.control, hit.sub))
            value = bandParameter (groupFor (hit.face), hit.index, field);
    }
    if (value == nullptr)
        return false;
    const float step = (event.wheel_delta_y > 0.0f ? 0.03f : -0.03f) * (event.isShiftDown() ? 0.25f : 1.0f);
    value->beginChangeGesture();
    value->setValueNotifyingHost (std::clamp (value->getValue() + step, 0.0f, 1.0f));
    value->endChangeGesture();
    redraw();
    return true;
}

bool PrismInstrument::keyPress(const visage::KeyEvent& e)
{
    if(e.keyCode()==visage::KeyCode::Escape){setValue(rawParameter("monitorTarget"),0);snapshot.view.drawer=0;pull();redraw();return true;}
    if(e.keyCode()==visage::KeyCode::Delete&&snapshot.engine<2&&snapshot.view.drawer>0)
    {
        setValue(bandParameter(groupFor(snapshot.engine),snapshot.engine==0?selectedPrecision:selectedColor,"on"),0);
        setValue(rawParameter("monitorTarget"),0);snapshot.view.drawer=0;pull();redraw();return true;
    }
    return false;
}

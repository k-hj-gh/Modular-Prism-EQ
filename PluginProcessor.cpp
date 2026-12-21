#include "PrismDSP.h"
#include "EngineRouting.h"
#include "EngineInstanceBank.h"
#include "EngineParameterRegistry.h"
#include "PrecisionAnalysis.h"
#include "GUI/PluginEditor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <cstring>

namespace
{
using State = juce::AudioProcessorValueTreeState;
using namespace prism;

State::ParameterLayout createLayout()
{
    State::ParameterLayout layout;
    auto control = [&] (juce::String id, juce::String label, float min, float max, float value,
                        float center = 0.0f, const char* unit = "")
    {
        juce::NormalisableRange<float> range { min, max };
        if (center > min && center < max)
            range.setSkewForCentre (center);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, label,
                         range, value, juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto choice = [&] (juce::String id, juce::String label, juce::StringArray choices, int initial = 0)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, label, choices, initial));
    };
    auto toggle = [&] (juce::String id, juce::String label)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, label, false));
    };
    choice ("engine", "EQ Engine", { "Precision EQ", "Color EQ", "Intelligent Spectral EQ" });
    toggle ("bypass", "Global Bypass");
    control ("inputGain", "Input Gain", -24, 24, 0, 0, "dB");
    control ("outputGain", "Output Gain", -24, 24, 0, 0, "dB");
    choice ("routing", "Spectral Routing", { "Parallel", "Serial" });
    choice ("precisionPhase", "Precision Phase", { "Minimum", "Linear" });
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "precisionPhaseEffective", 1 },
                    "Precision Phase Effective", juce::StringArray { "Minimum", "Linear" }, 0,
                    juce::AudioParameterChoiceAttributes().withAutomatable (false).withMeta (true)));
    choice ("precisionTopology", "Precision Topology", { "Serial", "Parallel" });
    choice ("spectralLearn", "Spectral Learn", { "Off", "Learn", "Freeze", "Clear" });
    control ("spectralIntensity", "Spectral Intensity", -1, 1, 0);
    toggle ("airOn", "Color Air Enabled");
    choice ("airHz", "Color Air Frequency", { "2.5 kHz", "5 kHz", "10 kHz", "15 kHz", "20 kHz", "40 kHz" }, 2);
    control ("airGain", "Color Air Gain", 0, 12, 0, 0, "dB");
    const std::array frequencies { 65.0f, 130.0f, 250.0f, 500.0f, 1000.0f, 2200.0f, 4500.0f, 9000.0f };

    for (int i = 0; i < precisionBands; ++i)
    {
        const auto name = "Precision " + juce::String (i + 1) + " ";
        auto id = [i] (int f) { return bandId ("precision", i, precisionFields[f]); };
        toggle (id (0), name + "Enabled");
        choice (id (1), name + "Shape", { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" });
        control (id (2), name + "Frequency", 20, 22000, frequencies[i], 1000, "Hz");
        control (id (3), name + "Q", 0.15f, 18, 0.7071f, 1);
        control (id (4), name + "Gain", -24, 24, 0, 0, "dB");
        control (id (5), name + "Dynamic Range", -18, 18, 0, 0, "dB");
        control (id (6), name + "Dynamic Threshold", -72, 0, -24, 0, "dB");
        choice (id (7), name + "Cut Slope", { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" });
        choice (id (8), name + "Dynamics Mode", { "Signed Range", "Above Threshold", "Below Threshold" });
        control (id (9), name + "Ratio", 0.5f, 32, 2, 2);
        control (id (10), name + "Knee", 0, 18, 3, 0, "dB");
        control (id (11), name + "Maximum Change", 0, 24, 9, 0, "dB");
        control (id (12), name + "Attack", 0.1f, 250, 15, 15, "ms");
        choice (id (14), name + "Channel", { "Stereo", "Left", "Right", "Mid", "Side" });
        control (id (13), name + "Release", 5, 2000, 120, 120, "ms");
    }
    for (int i = 0; i < colorBands; ++i)
    {
        const auto name = "Color " + juce::String (i + 1) + " ";
        auto id = [i] (int f) { return bandId ("color", i, colorFields[f]); };
        const auto hz = frequencies[2 * i];
        toggle (id (0), name + "Enabled");
        choice (id (1), name + "Shape", { "Bell", "Low Shelf", "High Shelf" }, i == 0 ? 1 : i == 3 ? 2 : 0);
        control (id (2), name + "Boost Frequency", 20, 22000, hz, 1000, "Hz");
        control (id (3), name + "Boost Q", 0.2f, 6, 0.7071f, 1);
        control (id (4), name + "Boost", 0, 18, 0, 0, "dB");
        control (id (5), name + "Cut Frequency", 20, 22000, juce::jmin (22000.0f, hz * 1.5f), 1000, "Hz");
        control (id (6), name + "Cut Q", 0.2f, 6, 0.85f, 1);
        control (id (7), name + "Cut", 0, 18, 0, 0, "dB");
        control (id (8), name + "Color Frequency", 20, 22000, hz, 1000, "Hz");
        control (id (9), name + "Color Q", 0.2f, 8, 1, 1);
        choice (id (10), name + "Saturation", { "Soft", "Round" });
        control (id (11), name + "Drive", 0, 24, 6, 0, "dB");
        control (id (12), name + "Color Mix", 0, 1, 0);
    }
    for (int i = 0; i < spectralNodes; ++i)
    {
        const auto name = "Spectral " + juce::String (i + 1) + " ";
        auto id = [i] (int f) { return bandId ("spectral", i, spectralFields[f]); };
        toggle (id (0), name + "Enabled");
        choice (id (1), name + "Algorithm", { "Resonance Suppression", "Spectral Compensation",
                                              "Harmonic Generation (Experimental)", "Perceptual EQ (Experimental)", "Harmonic Gap Recovery" }, i);
        control (id (2), name + "Low Edge", 20, 22000, 20, 1000, "Hz");
        control (id (3), name + "High Edge", 20, 22000, 22000, 1000, "Hz");
        control (id (4), name + "Amount", 0, 1, 0.5f);
        control (id (5), name + "Limit", 0, 12, 6, 0, "dB");
        choice (id (6), name + "Chain Position", { "1", "2", "3", "4" }, i);
        control (id (7), name + "Target Offset", -12, 12, 0, 0, "dB");
        const std::array labels { "80 Hz", "453 Hz", "2.56 kHz", "14.48 kHz" };
        for (int anchor = 0; anchor < 4; ++anchor)
            control (id (8 + anchor), name + "Target " + labels[anchor], -12, 12, 0, 0, "dB");
        control (id (12), name + "Recover", 0, 1, 1);
    }
    // Append new IDs to keep the original host parameter order stable.
    for (int i=0;i<3;++i)
        choice(engineEnableIds[i],std::array{"Precision Engine Enable","Color Engine Enable","Spectral Engine Enable"}[i],
               {"Legacy selector","Off","On"});
    for(int i=0;i<spectralNodes;++i)
        toggle(rackLoadedIds[i],"Spectral Slot "+juce::String(i+1)+" Loaded");
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"editorFocus",1},
               "Editor Focus",juce::StringArray{"Precision","Color","Spectral"},0,
               juce::AudioParameterChoiceAttributes().withAutomatable(false).withMeta(true)));
    {
        auto legacyControl=control; auto legacyChoice=choice; auto legacyToggle=toggle;
        auto control=[&](juce::String id,juce::String label,float min,float max,float value,float center=0,const char* unit="")
        {legacyControl("instance2_"+id,label+" [02]",min,max,value,center,unit);};
        auto choice=[&](juce::String id,juce::String label,juce::StringArray options,int initial=0)
        {legacyChoice("instance2_"+id,label+" [02]",options,initial);};
        auto toggle=[&](juce::String id,juce::String label)
        {legacyToggle("instance2_"+id,label+" [02]");};
    choice ("routing", "Spectral Routing", { "Parallel", "Serial" });
    choice ("precisionPhase", "Precision Phase", { "Minimum", "Linear" });
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "instance2_precisionPhaseEffective", 1 },
                    "Precision Phase Effective [02]", juce::StringArray { "Minimum", "Linear" }, 0,
                    juce::AudioParameterChoiceAttributes().withAutomatable (false).withMeta (true)));
    choice ("precisionTopology", "Precision Topology", { "Serial", "Parallel" });
    choice ("spectralLearn", "Spectral Learn", { "Off", "Learn", "Freeze", "Clear" });
    control ("spectralIntensity", "Spectral Intensity", -1, 1, 0);
    toggle ("airOn", "Color Air Enabled");
    choice ("airHz", "Color Air Frequency", { "2.5 kHz", "5 kHz", "10 kHz", "15 kHz", "20 kHz", "40 kHz" }, 2);
    control ("airGain", "Color Air Gain", 0, 12, 0, 0, "dB");
    const std::array frequencies { 65.0f, 130.0f, 250.0f, 500.0f, 1000.0f, 2200.0f, 4500.0f, 9000.0f };

    for (int i = 0; i < precisionBands; ++i)
    {
        const auto name = "Precision " + juce::String (i + 1) + " ";
        auto id = [i] (int f) { return bandId ("precision", i, precisionFields[f]); };
        toggle (id (0), name + "Enabled");
        choice (id (1), name + "Shape", { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" });
        control (id (2), name + "Frequency", 20, 22000, frequencies[i], 1000, "Hz");
        control (id (3), name + "Q", 0.15f, 18, 0.7071f, 1);
        control (id (4), name + "Gain", -24, 24, 0, 0, "dB");
        control (id (5), name + "Dynamic Range", -18, 18, 0, 0, "dB");
        control (id (6), name + "Dynamic Threshold", -72, 0, -24, 0, "dB");
        choice (id (7), name + "Cut Slope", { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" });
        choice (id (8), name + "Dynamics Mode", { "Signed Range", "Above Threshold", "Below Threshold" });
        control (id (9), name + "Ratio", 0.5f, 32, 2, 2);
        control (id (10), name + "Knee", 0, 18, 3, 0, "dB");
        control (id (11), name + "Maximum Change", 0, 24, 9, 0, "dB");
        control (id (12), name + "Attack", 0.1f, 250, 15, 15, "ms");
        choice (id (14), name + "Channel", { "Stereo", "Left", "Right", "Mid", "Side" });
        control (id (13), name + "Release", 5, 2000, 120, 120, "ms");
    }
    for (int i = 0; i < colorBands; ++i)
    {
        const auto name = "Color " + juce::String (i + 1) + " ";
        auto id = [i] (int f) { return bandId ("color", i, colorFields[f]); };
        const auto hz = frequencies[2 * i];
        toggle (id (0), name + "Enabled");
        choice (id (1), name + "Shape", { "Bell", "Low Shelf", "High Shelf" }, i == 0 ? 1 : i == 3 ? 2 : 0);
        control (id (2), name + "Boost Frequency", 20, 22000, hz, 1000, "Hz");
        control (id (3), name + "Boost Q", 0.2f, 6, 0.7071f, 1);
        control (id (4), name + "Boost", 0, 18, 0, 0, "dB");
        control (id (5), name + "Cut Frequency", 20, 22000, juce::jmin (22000.0f, hz * 1.5f), 1000, "Hz");
        control (id (6), name + "Cut Q", 0.2f, 6, 0.85f, 1);
        control (id (7), name + "Cut", 0, 18, 0, 0, "dB");
        control (id (8), name + "Color Frequency", 20, 22000, hz, 1000, "Hz");
        control (id (9), name + "Color Q", 0.2f, 8, 1, 1);
        choice (id (10), name + "Saturation", { "Soft", "Round" });
        control (id (11), name + "Drive", 0, 24, 6, 0, "dB");
        control (id (12), name + "Color Mix", 0, 1, 0);
    }
    for (int i = 0; i < spectralNodes; ++i)
    {
        const auto name = "Spectral " + juce::String (i + 1) + " ";
        auto id = [i] (int f) { return bandId ("spectral", i, spectralFields[f]); };
        toggle (id (0), name + "Enabled");
        choice (id (1), name + "Algorithm", { "Resonance Suppression", "Spectral Compensation",
                                              "Harmonic Generation (Experimental)", "Perceptual EQ (Experimental)", "Harmonic Gap Recovery" }, i);
        control (id (2), name + "Low Edge", 20, 22000, 20, 1000, "Hz");
        control (id (3), name + "High Edge", 20, 22000, 22000, 1000, "Hz");
        control (id (4), name + "Amount", 0, 1, 0.5f);
        control (id (5), name + "Limit", 0, 12, 6, 0, "dB");
        choice (id (6), name + "Chain Position", { "1", "2", "3", "4" }, i);
        control (id (7), name + "Target Offset", -12, 12, 0, 0, "dB");
        const std::array labels { "80 Hz", "453 Hz", "2.56 kHz", "14.48 kHz" };
        for (int anchor = 0; anchor < 4; ++anchor)
            control (id (8 + anchor), name + "Target " + labels[anchor], -12, 12, 0, 0, "dB");
        control (id (12), name + "Recover", 0, 1, 1);
    }

        for(int i=0;i<spectralNodes;++i)toggle(rackLoadedIds[i],"Spectral Slot "+juce::String(i+1)+" Loaded");
    }
    for(int i=0;i<engineCapacity;++i)
    {
        const auto label="Engine slot "+juce::String(i+1);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{engineLoadedIds[i],1},label+" loaded",i<3));
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{engineOrderIds[i],1},label+" order",0,5,i));
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{engineGenerationIds[i],1},label+" generation",0,65535,0));
        if(i>=3)choice(engineEnableIds[i],label+" enable",{"Legacy selector","Off","On"},2);
    }
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"focusedInstance",1},"Focused instance",0,5,0,juce::AudioParameterIntAttributes().withAutomatable(false)));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"monitorTarget",1},"Temporary audition",0,255,0,juce::AudioParameterIntAttributes().withAutomatable(false)));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"smartShape",1},"Smart Shape",true));
    return layout;
}

constexpr size_t learnedChannelBytes = 4 + 2 * sizeof (float) * bins;
constexpr size_t learnedStateBytes = 4 + 2 * learnedChannelBytes;

constexpr size_t learnedEnvelopeBytes = 4 + 4 + sizeof (double) + 4;

bool curveIsFinite (const LearnedCurve& curve)
{
    for (int k = 0; k < bins; ++k)
        if (! std::isfinite (curve.deviation[static_cast<size_t> (k)]) || std::abs (curve.deviation[static_cast<size_t> (k)]) > 320.0f
            || ! std::isfinite (curve.confidence[static_cast<size_t> (k)]) || curve.confidence[static_cast<size_t> (k)] < 0.0f
            || curve.confidence[static_cast<size_t> (k)] > 1.0f)
            return false;
    return true;
}

juce::MemoryBlock packLearned (const LearnedSnapshot& snapshot)
{
    juce::MemoryBlock first, second, packed;
    snapshot.left.write (first);
    snapshot.right.write (second);
    const uint32_t version = snapshot.version;
    const double rate = snapshot.sampleRate;
    const uint32_t count = static_cast<uint32_t> (bins);
    packed.append ("LRN3", 4);
    packed.append (&version, sizeof (version));
    packed.append (&rate, sizeof (rate));
    packed.append (&count, sizeof (count));
    packed.append (first.getData(), first.getSize());
    packed.append (second.getData(), second.getSize());
    return packed;
}

bool unpackLearned (const juce::MemoryBlock& packed, LearnedSnapshot& snapshot)
{
    snapshot = {};
    const auto* bytes = static_cast<const char*> (packed.getData());
    const auto one = learnedChannelBytes;
    if (packed.getSize() == learnedEnvelopeBytes + 2 * one && std::memcmp (bytes, "LRN3", 4) == 0)
    {
        uint32_t version = 0, count = 0;
        double rate = 0.0;
        std::memcpy (&version, bytes + 4, sizeof (version));
        std::memcpy (&rate, bytes + 8, sizeof (rate));
        std::memcpy (&count, bytes + 8 + sizeof (rate), sizeof (count));
        if (count != static_cast<uint32_t> (bins) || ! std::isfinite (rate) || rate < 0.0)
            return false;
        if (! snapshot.left.read (bytes + learnedEnvelopeBytes, one)
            || ! snapshot.right.read (bytes + learnedEnvelopeBytes + one, one))
            return false;
        if (! curveIsFinite (snapshot.left) || ! curveIsFinite (snapshot.right))
            return false;
        snapshot.version = version;
        snapshot.sampleRate = rate;
        snapshot.valid = true;
        return true;
    }
    if (packed.getSize() == learnedStateBytes && std::memcmp (bytes, "LRN2", 4) == 0
        && snapshot.left.read (bytes + 4, one) && snapshot.right.read (bytes + 4 + one, one)
        && curveIsFinite (snapshot.left) && curveIsFinite (snapshot.right))
    {
        snapshot.version = 0;
        snapshot.sampleRate = 0.0;
        snapshot.valid = true;
        return true;
    }
    return false;
}

class PrismProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    PrismProcessor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
        .withOutput("Output",juce::AudioChannelSet::stereo(),true))
    {
        for(int i=0;i<engineCapacity;++i)
        {
            loadedParams[i]=state.getRawParameterValue(engineLoadedIds[i]);
            orderParams[i]=state.getRawParameterValue(engineOrderIds[i]);
            enableParams[i]=state.getRawParameterValue(engineEnableIds[i]);
            generationParams[i]=state.getRawParameterValue(engineGenerationIds[i]);
        }
        for(int i=0;i<2;++i)banks[i]=std::make_unique<EngineInstanceBank>(state,i);
        setLatencySamples(2*fftSize);
        startTimerHz(30);
    }
    ~PrismProcessor() override {stopTimer();}
    const juce::String getName()const override{return "Modular Prism EQ";}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    juce::AudioProcessorParameter* getBypassParameter()const override{return state.getParameter("bypass");}
    double getTailLengthSeconds()const override{return getLatencySamples()/sampleRate;}
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const juce::String getProgramName(int)override{return {};}
    void changeProgramName(int,const juce::String&)override{}
    bool hasEditor()const override{return true;}
    juce::AudioProcessorEditor* createEditor()override
    {
        setMonitor(0);
        return new PrismEditor(*this,state,[this]{
            return std::array<float,4>{peaks[0].load(),peaks[1].load(),peaks[2].load(),peaks[3].load()};
        },[this](int slot){
            if(slot<0||slot>=engineCapacity)return EditorTelemetry{};
            auto t=banks[slot/3]->telemetry(engineType(slot),sampleRate);
            if(monitorParam->load()>0)
            {
                auto m=monitorAnalysis.read(sampleRate,monitorGeneration.load(std::memory_order_acquire));
                if(m.valid&&actualMonitor.load(std::memory_order_acquire)==int(monitorParam->load()))
                {t.spectrum.input=m.input;t.spectrum.output=m.output;t.spectrum.valid=true;}
                else t.spectrum.valid=false;
            }
            return t;
        });
    }
    bool isBusesLayoutSupported(const BusesLayout& l)const override
    {
        const auto out=l.getMainOutputChannelSet();
        return out==l.getMainInputChannelSet()&&(out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo());
    }
    void releaseResources()override{}
    void prepareToPlay(double rate,int)override
    {
        sampleRate=rate;graph=readGraph();desiredLatency.store(graph.latency);approvedLatency.store(graph.latency);
        setLatencySamples(graph.latency);
        const auto active=readActivation();
        for(int bank=0;bank<2;++bank)
            banks[bank]->prepare(rate,{active[bank*3],active[bank*3+1],active[bank*3+2]});
        dryDelay.clear();monitorDelay.clear();
        config(input,gain(inputParam));config(output,gain(outputParam));config(wet,bypassParam->load()<.5f?1.f:0.f);
        config(graphWet,1.f);config(monitorMix,0.f);config(latencyFade,1.f);oldLatency=graph.latency;
        currentMonitor=0;monitorWarmup=0;graphWarmup=0;actualMonitor.store(0);monitorGeneration.fetch_add(1);
    }
    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)override{render(buffer,false);}
    using AudioProcessor::processBlockBypassed;
    void processBlockBypassed(juce::AudioBuffer<float>& buffer,juce::MidiBuffer&)override{render(buffer,true);}
    void getStateInformation(juce::MemoryBlock& destination)override
    {
        auto tree=state.copyState();
        for(int bank=0;bank<2;++bank)
        {
            LearnedSnapshot snapshot;
            if(!banks[bank]->learnedExchange.copyPublished(snapshot))snapshot.sampleRate=sampleRate;
            tree.setProperty(bank==0?"learnedCurve":"learnedCurve2",packLearned(snapshot).toBase64Encoding(),nullptr);
        }
        if(auto monitor=tree.getChildWithProperty("id","monitorTarget");monitor.isValid())monitor.setProperty("value",0,nullptr);
        tree.setProperty("prismRoutingVersion",5,nullptr);
        if(auto xml=tree.createXml())copyXmlToBinary(*xml,destination);
    }
    void setStateInformation(const void* data,int size)override
    {
        if(!data||size<=0||size>2*1024*1024)return;
        auto xml=getXmlFromBinary(data,size);
        if(!xml||!xml->hasTagName(state.state.getType()))return;
        auto tree=juce::ValueTree::fromXml(*xml);
        const int version=int(tree.getProperty("prismRoutingVersion",0));
        auto ensure=[&](const juce::String& id,float value)
        {
            auto child=tree.getChildWithProperty("id",id);
            if(!child.isValid()){child=juce::ValueTree("PARAM");child.setProperty("id",id,nullptr);child.setProperty("value",value,nullptr);tree.appendChild(child,nullptr);}
        };
        if(version<2)
        {
            for(int i=0;i<3;++i)ensure(engineEnableIds[i],0);
            for(auto id:rackLoadedIds)ensure(id,1);
            ensure("editorFocus",float(tree.getChildWithProperty("id","engine").getProperty("value",0)));
        }
        if(version<5)
        {
            for(int i=0;i<engineCapacity;++i){ensure(engineLoadedIds[i],i<3?1.f:0.f);ensure(engineOrderIds[i],float(i));ensure(engineGenerationIds[i],0);}
            ensure("focusedInstance",float(tree.getChildWithProperty("id","editorFocus").getProperty("value",0)));
        }
        for(auto* raw:getParameters())
            if(auto* p=dynamic_cast<juce::RangedAudioParameter*>(raw))
            {
                const auto range=p->getNormalisableRange();
                const auto fallback=p->convertFrom0to1(p->getDefaultValue());
                ensure(p->paramID,fallback);
                auto child=tree.getChildWithProperty("id",p->paramID);
                const float value=float(child.getProperty("value",fallback));
                child.setProperty("value",p->paramID=="monitorTarget"?0.f:
                    std::isfinite(value)?range.snapToLegalValue(juce::jlimit(range.start,range.end,value)):fallback,nullptr);
            }
        for(int bank=0;bank<2;++bank)
        {
            const char* key=bank==0?"learnedCurve":"learnedCurve2";
            juce::MemoryBlock encoded;const auto text=tree.getProperty(key).toString();
            LearnedSnapshot snapshot;
            if(text.length()<100000&&encoded.fromBase64Encoding(text)&&unpackLearned(encoded,snapshot))
                banks[bank]->learnedExchange.postRestore(snapshot);
            else {snapshot.sampleRate=sampleRate;snapshot.valid=true;banks[bank]->learnedExchange.postRestore(snapshot);}
            tree.removeProperty(key,nullptr);
        }
        tree.removeProperty("phaseStatus",nullptr);
        tree.setProperty("prismRoutingVersion",5,nullptr);
        state.replaceState(tree);
        setMonitor(0);
    }
private:
    using Smoother=juce::SmoothedValue<float>;
    static constexpr int maxLatency=4*fftSize;
    void config(Smoother& s,float value){s.reset(sampleRate,.012);s.setCurrentAndTargetValue(value);}
    static float gain(const std::atomic<float>* p){const auto v=p->load();return std::isfinite(v)?juce::Decibels::decibelsToGain(v):1.f;}
    void setMonitor(int value)
    {
        if(auto* p=state.getParameter("monitorTarget"))p->setValueNotifyingHost(p->convertTo0to1(float(value)));
    }
    void timerCallback()override
    {
        const int cancel=cancelMonitor.exchange(0,std::memory_order_acq_rel);
        if(cancel&&int(monitorParam->load())==cancel)setMonitor(0);
        const int desired=desiredLatency.load(std::memory_order_acquire);
        if(desired!=getLatencySamples())setLatencySamples(desired);
        approvedLatency.store(desired,std::memory_order_release);
    }
    ProcessingChainSnapshot readGraph()const
    {
        std::array<int,engineCapacity> loaded{},rank{},generation{};
        for(int i=0;i<engineCapacity;++i)
        {
            loaded[i]=loadedParams[i]->load()>.5f;
            const float r=orderParams[i]->load(),g=generationParams[i]->load();
            rank[i]=std::isfinite(r)?std::clamp(int(r),0,5):i;
            generation[i]=std::isfinite(g)?std::clamp(int(g),0,65535):0;
        }
        return compileChain(loaded,rank,generation,fftSize);
    }
    std::array<bool,engineCapacity> readActivation()const
    {
        std::array<int,3> mode{};
        for(int i=0;i<3;++i){const auto v=enableParams[i]->load();mode[i]=std::isfinite(v)?std::clamp(int(v),0,2):0;}
        const auto old=engineParam->load();
        const auto legacy=resolveEngineActivation(std::isfinite(old)?std::clamp(int(old),0,2):0,mode);
        std::array<bool,engineCapacity> active{};
        for(int i=0;i<3;++i)active[i]=legacy[i];
        for(int i=3;i<6;++i)active[i]=enableParams[i]->load()>1.5f;
        return active;
    }
    void reconcileGraph(const ProcessingChainSnapshot& next)
    {
        if(next==graph)
        {
            desiredLatency.store(graph.latency,std::memory_order_release);
            if(graphWarmup==0)graphWet.setTargetValue(1);
            return;
        }
        graphWet.setTargetValue(0);
        if(graphWet.getCurrentValue()>0)return;
        desiredLatency.store(next.latency,std::memory_order_release);
        if(approvedLatency.load(std::memory_order_acquire)!=next.latency)return;
        for(int slot=0;slot<engineCapacity;++slot)
        {
            const bool oldLoaded=std::find(graph.slots.begin(),graph.slots.begin()+graph.count,slot)!=graph.slots.begin()+graph.count;
            const bool newLoaded=std::find(next.slots.begin(),next.slots.begin()+next.count,slot)!=next.slots.begin()+next.count;
            if(newLoaded&&(!oldLoaded||next.generation[slot]!=graph.generation[slot]))
                banks[slot/3]->resetSlot(engineType(slot),next.generation[slot]!=graph.generation[slot]||!oldLoaded);
        }
        oldLatency=graph.latency;if(oldLatency!=next.latency){latencyFade.setCurrentAndTargetValue(0);latencyFade.setTargetValue(1);}
        graph=next;graphWarmup=graph.latency;monitorMix.setCurrentAndTargetValue(0);currentMonitor=0;actualMonitor.store(0);monitorGeneration.fetch_add(1);monitorDelay.clear();
    }
    void render(juce::AudioBuffer<float>& buffer,bool hostBypass)
    {
        juce::ScopedNoDenormals noDenormals;
        reconcileGraph(readGraph());
        const bool bypass=hostBypass||bypassParam->load()>.5f;
        const int channels=std::min({getTotalNumInputChannels(),buffer.getNumChannels(),2});
        const auto active=readActivation();
        input.setTargetValue(gain(inputParam));output.setTargetValue(gain(outputParam));wet.setTargetValue(bypass?0.f:1.f);
        std::array<bool,engineCapacity> loaded{};
        for(int k=0;k<graph.count;++k)loaded[graph.slots[k]]=true;
        const float target=monitorParam->load();
        int requested=bypass||!std::isfinite(target)?0:std::clamp(int(target),0,255);
        const int slot=auditionSlot(requested);
        if(requested!=globalDelta&&(slot<0||!loaded[slot]))
        {
            if(requested)cancelMonitor.store(requested,std::memory_order_release);
            requested=0;
        }
        if(requested!=currentMonitor)
        {
            monitorMix.setTargetValue(0);
            if(monitorMix.getCurrentValue()==0){currentMonitor=requested;actualMonitor.store(currentMonitor,std::memory_order_release);monitorGeneration.fetch_add(1,std::memory_order_release);monitorDelay.clear();monitorWarmup=graph.latency;}
        }
        else if(monitorWarmup==0)monitorMix.setTargetValue(currentMonitor?1.f:0.f);
        const int targetSlot=auditionSlot(currentMonitor);
        for(int bank=0;bank<2;++bank)
        {
            const int b=bank*3;
            if(loaded[b]||loaded[b+1]||loaded[b+2])
                banks[bank]->begin(buffer.getNumSamples(),{loaded[b],loaded[b+1],loaded[b+2]},
                    {active[b],active[b+1],active[b+2]},bypass,channels,currentMonitor);
        }
        const bool capture=monitorAnalysis.beginBlock(currentMonitor!=0&&!bypass&&monitorWarmup==0,sampleRate,monitorGeneration.load(std::memory_order_relaxed));
        for(int ch=channels;ch<buffer.getNumChannels();++ch)buffer.clear(ch,0,buffer.getNumSamples());
        std::array<float,4> peak{};
        for(int n=0;n<buffer.getNumSamples();++n)
        {
            StereoSample raw{};
            for(int ch=0;ch<channels;++ch)
            {
                const auto v=buffer.getSample(ch,n);
                raw[ch]=std::isfinite(v)?std::clamp(v,-1024.f,1024.f):0.f;
                peak[ch]=std::max(peak[ch],std::abs(raw[ch]));
            }
            const auto dry=dryDelay.process(raw,graph.latency,oldLatency,latencyFade.getNextValue());
            const float in=input.getNextValue(),out=output.getNextValue();
            StereoSample signal{raw[0]*in,raw[1]*in},tap{};
            int suffix=graph.latency, tapDelay=0;
            for(int k=0;k<graph.count;++k)
            {
                const int instance=graph.slots[k],type=engineType(instance);
                if(type!=1)suffix-=fftSize;
                const int local=instance==targetSlot?auditionLocal(currentMonitor):-1;
                signal=banks[instance/3]->process(type,signal,channels,local,tap);
                if(instance==targetSlot)tapDelay=suffix;
            }
            for(int ch=0;ch<channels;++ch)signal[ch]=std::isfinite(signal[ch])?signal[ch]*out:dry[ch];
            if(currentMonitor==globalDelta)tap={signal[0]-dry[0],signal[1]-dry[1]};
            else tap=monitorDelay.process(tap,tapDelay);
            if(capture)monitorAnalysis.push(tap[0],tap[0]);
            if(monitorWarmup>0&&--monitorWarmup==0&&requested==currentMonitor)monitorMix.setTargetValue(currentMonitor?1.f:0.f);
            if(graphWarmup>0&&--graphWarmup==0)graphWet.setTargetValue(1.f);
            const float audition=monitorMix.getNextValue(),normalMix=wet.getNextValue()*graphWet.getNextValue();
            for(int ch=0;ch<channels;++ch)
            {
                const float chosen=std::lerp(signal[ch],tap[ch],audition);
                const float value=std::lerp(dry[ch],std::isfinite(chosen)?chosen:dry[ch],normalMix);
                buffer.setSample(ch,n,value);peak[ch+2]=std::max(peak[ch+2],std::abs(value));
            }
        }
        if(capture)monitorAnalysis.endBlock();
        for(int bank=0;bank<2;++bank)
            if(loaded[bank*3]||loaded[bank*3+1]||loaded[bank*3+2])banks[bank]->end(channels,bypass);
        for(int i=0;i<4;++i)peaks[i].store(peak[i],std::memory_order_relaxed);
    }
    State state{*this,nullptr,"PrismParameters",createLayout()};
    std::array<std::unique_ptr<EngineInstanceBank>,2> banks;
    std::array<std::atomic<float>*,engineCapacity> loadedParams{},orderParams{},enableParams{},generationParams{};
    std::atomic<float>* inputParam=state.getRawParameterValue("inputGain");
    std::atomic<float>* outputParam=state.getRawParameterValue("outputGain");
    std::atomic<float>* bypassParam=state.getRawParameterValue("bypass");
    std::atomic<float>* engineParam=state.getRawParameterValue("engine");
    std::atomic<float>* monitorParam=state.getRawParameterValue("monitorTarget");
    std::array<std::atomic<float>,4> peaks{};
    StereoDelay<maxLatency> dryDelay,monitorDelay;
    PrecisionAnalysis monitorAnalysis;
    ProcessingChainSnapshot graph;
    std::atomic<int> desiredLatency{2*fftSize},approvedLatency{2*fftSize};
    Smoother input,output,wet,graphWet,monitorMix,latencyFade;
    int oldLatency=2*fftSize;
    int currentMonitor=0,monitorWarmup=0,graphWarmup=0;
    std::atomic<int> actualMonitor{0},cancelMonitor{0};
    std::atomic<unsigned> monitorGeneration{0};
    double sampleRate=48000;
};
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new PrismProcessor();}

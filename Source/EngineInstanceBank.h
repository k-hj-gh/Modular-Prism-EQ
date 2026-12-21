#pragma once
#include "PrismDSP.h"
#include "AuditionBus.h"
#include "PrecisionAnalysis.h"
#include "EngineParameterRegistry.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace prism
{
using State=juce::AudioProcessorValueTreeState;
class EngineInstanceBank
{
    using Smoother=juce::SmoothedValue<float>;
    template<size_t N>using Parameters=std::array<std::atomic<float>*,N>;
public:
    EngineInstanceBank(State& state,int bank):bankIndex(bank)
    {
        auto param=[&](const char* id){return state.getRawParameterValue(instanceParameterId(bank*3,id));};
        auto bind=[&](const char* group,int index,const auto& fields,auto& out)
        {
            for(size_t i=0;i<fields.size();++i)out[i]=state.getRawParameterValue(instanceParameterId(bank*3,bandId(group,index,fields[i])));
        };
        for(int i=0;i<precisionBands;++i)bind("precision",i,precisionFields,precisionParameters[i]);
        for(int i=0;i<colorBands;++i)bind("color",i,colorFields,colorParameters[i]);
        for(int i=0;i<spectralNodes;++i)bind("spectral",i,spectralFields,spectralParameters[i]);
        airHz=param("airHz");airOn=param("airOn");airGain=param("airGain");
        routingParam=param("routing");phaseParam=param("precisionPhase");topologyParam=param("precisionTopology");
        learnParam=param("spectralLearn");intensityParam=param("spectralIntensity");
        effectivePhase=dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(instanceParameterId(bank*3,"precisionPhaseEffective")));
    }
    void prepare(double rate,const std::array<bool,3>& active)
    {
        sampleRate=rate;precision.prepare(rate);color.prepare(rate);spectral.prepare(rate);
        for(int ch=0;ch<2;++ch)spectral.channel(ch).setHopOffset(bankIndex*hop/2);
        precisionDelay.clear();spectralDelay.clear();solo.prepare(rate);
        updateCountdown=0;haveSubmitted=false;precisionDisplayValid.store(false);
        for(int i=0;i<3;++i){engineMix[i].reset(rate,.015);engineMix[i].setCurrentAndTargetValue(active[i]?1.f:0.f);}
        phaseMix.reset(rate,.015);phaseMix.setCurrentAndTargetValue(0);
        readParameters();
    }
    void begin(int samples,const std::array<bool,3>& loaded,const std::array<bool,3>& active,bool bypass,int channels,int target)
    {
        loadedTypes=loaded;activation=active;
        framesLeft=spectral.channel(0).cost.frames;framesRight=spectral.channel(1).cost.frames;
        if(loaded[2])spectral.beginBlock(samples);
        restored=applyLearnedRestore();
        readParameters();
        for(int i=0;i<3;++i)engineMix[i].setTargetValue(active[i]?1.f:0.f);
        auto gate=precision.linearPhaseGate(placements.data(),parallel);
        const bool selected=phaseParam->load()>.5f;
        if(loaded[0]&&selected&&active[0]&&gate.allowed&&!bypass)requestKernel();
        acceptKernel();
        const bool effective=selected&&active[0]&&gate.allowed&&precision.hasKernel()&&!bypass;
        phaseMix.setTargetValue(effective?1.f:0.f);
        publishPhaseState(selected,effective,gate);
        capturePrecision=precisionAnalysis.beginBlock(loaded[0]&&active[0]&&!bypass&&channels>0,sampleRate);
        captureColor=colorAnalysis.beginBlock(loaded[1]&&active[1]&&!bypass&&channels>0,sampleRate);
        const int slot=auditionSlot(target);
        const int local=slot>=0&&slot/3==bankIndex?auditionLocal(target):-1;
        const int type=slot>=0?engineType(slot):-1;
        const int spectralTarget=type==2&&local>=1&&local<=4&&active[2]?local-1:-1;
        for(int ch=0;ch<2;++ch)spectral.channel(ch).setDeltaTarget(spectralTarget);
        if(local>=10&&local<=25&&type==0)
        {
            const int band=local-10;
            if(band<precisionBands){const auto& b=precision.band(0,band);solo.configure(target,b.shape,b.hz,b.q,placements[band]);}
        }
        if(local>=10&&local<=21&&type==1)
        {
            const int branch=(local-10)/8,index=(local-10)%8;
            if(index<colorBands)
            {
                const auto& p=lastColor[index];
                solo.configure(target,p.shape,branch?p.cutHz:p.boostHz,branch?p.cutQ:p.boostQ,0);
            }
        }
        spectralAudible=active[2]||engineMix[2].isSmoothing();
    }
    StereoSample process(int type,StereoSample input,int channels,int local,StereoSample& tap)
    {
        const float amount=engineMix[type].getNextValue();
        StereoSample dry=input,processed=input,contribution{};
        const int branch=type==1&&local>=22&&local<=29?(local-22)/4:-1;
        const int band=branch>=0?(local-22)%4:local>=1&&local<=8?local-1:-1;
        if(type==0)
        {
            dry=precisionDelay.process(input,fftSize);
            if(updateCountdown==0){precision.refreshCoefficients();updateCountdown=32;}--updateCountdown;
            precision.processSample(processed[0],processed[1],dry[0],dry[1],input[0],input[1],placements.data(),channels,
                phaseMix.getNextValue(),parallel,band,band>=0?&contribution:nullptr);
            if(capturePrecision)precisionAnalysis.push(dry[0],processed[0]);
        }
        else if(type==1)
        {
            for(int ch=0;ch<channels;++ch)processed[ch]=color.process(ch,input[ch],amount>0,band,band>=0?&contribution[ch]:nullptr,branch);
            if(captureColor)colorAnalysis.push(input[0],processed[0]);
        }
        else
        {
            dry=spectralDelay.process(input,fftSize);
            const SpectralChannel::Nodes empty{};
            spectral.processChannels(input[0],input[1],processed[0],processed[1],channels,spectralAudible?nodes:empty,serial);
            if(band>=0&&band<spectralNodes)
                for(int ch=0;ch<channels;++ch)contribution[ch]=spectral.channel(ch).deltaSample();
        }
        for(int ch=0;ch<channels;++ch)
        {
            if(!std::isfinite(processed[ch]))processed[ch]=dry[ch];
            processed[ch]=dry[ch]+amount*(processed[ch]-dry[ch]);
            if(local==0)tap[ch]=processed[ch]-dry[ch];
            else if(band>=0)tap[ch]=std::isfinite(contribution[ch])?amount*contribution[ch]:0;
        }
        if(((type==0&&local>=10&&local<=17)||(type==1&&((local>=10&&local<=13)||(local>=18&&local<=21))))&&activation[type])tap=solo.process(dry,channels);
        return processed;
    }
    void end(int channels,bool bypass)
    {
        if(capturePrecision)precisionAnalysis.endBlock();
        if(captureColor)colorAnalysis.endBlock();
        const bool valid=loadedTypes[0]&&activation[0]&&!bypass&&(phaseCode.load()&2)==0;
        if(valid)for(int i=0;i<precisionBands;++i)
        {
            const auto& b=precision.band(channels==2&&(placements[i]==2||placements[i]==4)?1:0,i);
            precisionDynamicDb[i].store(b.enabled?b.appliedDynamicDb:0,std::memory_order_relaxed);
        }
        precisionDisplayValid.store(valid,std::memory_order_release);
        if(restored||learnedPublishPending||((learnMode==1||learnMode==3)&&(spectral.channel(0).cost.frames!=framesLeft||spectral.channel(1).cost.frames!=framesRight)))publishLearned();
    }
    EditorTelemetry telemetry(int type,double rate)
    {
        EditorTelemetry t;t.phaseStatus=unsigned(phaseCode.load());
        if(type==2)t.spectrum=spectral.channel(0).readDisplay();
        else if(type==1)t.spectrum=colorAnalysis.read(rate);
        else
        {
            t.spectrum=precisionAnalysis.read(rate);
            t.dynamicsValid=precisionDisplayValid.load(std::memory_order_acquire);
            for(int i=0;i<precisionBands;++i)t.dynamicDb[i]=precisionDynamicDb[i].load();
        }
        return t;
    }
    void resetSlot(int type,bool newIdentity)
    {
        if(type==0){precision.prepare(sampleRate);precisionDelay.clear();haveSubmitted=false;phaseMix.setCurrentAndTargetValue(0);updateCountdown=0;}
        else if(type==1)color.prepare(sampleRate);
        else {spectral.resetHistory(newIdentity);spectralDelay.clear();if(newIdentity)learnedPublishPending=true;}
        engineMix[type].setCurrentAndTargetValue(0);
    }
    LearnedExchange learnedExchange;
private:
    struct PrecisionSettings
    {
        bool enabled = false;
        int shape = 0, stages = 1, dynamicsMode = 0, placement = 0;
        float hz = 1000.0f, q = 0.7071f, gain = 0.0f, range = 0.0f, threshold = -24.0f;
        float ratio = 2.0f, knee = 3.0f, limit = 9.0f, attackMs = 15.0f, releaseMs = 120.0f;
        bool finite() const
        {
            return std::isfinite (hz) && std::isfinite (q) && std::isfinite (gain) && std::isfinite (range)
                && std::isfinite (threshold) && std::isfinite (ratio) && std::isfinite (knee)
                && std::isfinite (limit) && std::isfinite (attackMs) && attackMs > 0.0f
                && std::isfinite (releaseMs) && releaseMs > 0.0f;
        }
    };

    struct ColorSettings
    {
        bool enabled = false;
        int shape = 0, model = 0;
        float boostHz = 1000, boostQ = 0.7f, boostDb = 0, cutHz = 1000, cutQ = 0.7f, cutDb = 0;
        float colorHz = 1000, colorQ = 1, driveDb = 0, mix = 0;
        bool finite() const
        {
            return std::isfinite (boostHz) && std::isfinite (boostQ) && std::isfinite (boostDb)
                && std::isfinite (cutHz) && std::isfinite (cutQ) && std::isfinite (cutDb)
                && std::isfinite (colorHz) && std::isfinite (colorQ) && std::isfinite (driveDb) && std::isfinite (mix);
        }
    };

    static bool nodeFinite (const Node& node)
    {
        if (! std::isfinite (node.low) || ! std::isfinite (node.high) || ! std::isfinite (node.amount)
            || ! std::isfinite (node.limit) || ! std::isfinite (node.targetDb) || ! std::isfinite (node.recover))
            return false;
        for (auto level : node.targetLevels)
            if (! std::isfinite (level))
                return false;
        return true;
    }

    void readParameters()
    {
        std::array<PrecisionSettings, precisionBands> precisionSettings {};
        bool precisionOk = true;
        for (int i = 0; i < precisionBands; ++i)
        {
            const auto& p = precisionParameters[i];
            auto& band = precisionSettings[static_cast<size_t> (i)];
            band = { p[0]->load() > 0.5f, int (p[1]->load()), int (p[7]->load()) + 1, int (p[8]->load()), int (p[14]->load()),
                     p[2]->load(), p[3]->load(), p[4]->load(), p[5]->load(), p[6]->load(),
                     p[9]->load(), p[10]->load(), p[11]->load(), p[12]->load(), p[13]->load() };
            precisionOk = precisionOk && band.finite();
        }
        if (! precisionOk && havePrecision)
            precisionSettings = lastPrecision;
        else if (precisionOk)
        {
            lastPrecision = precisionSettings;
            havePrecision = true;
        }
        else
            for (auto& band : precisionSettings)
                band.enabled = false;

        std::array<ColorSettings, colorBands> colorSettings {};
        bool colorOk = std::isfinite (airGain->load()) && std::isfinite (airHz->load());
        for (int i = 0; i < colorBands; ++i)
        {
            const auto& p = colorParameters[i];
            auto& band = colorSettings[static_cast<size_t> (i)];
            band = { p[0]->load() > 0.5f, int (p[1]->load()), int (p[10]->load()),
                     p[2]->load(), p[3]->load(), p[4]->load(), p[5]->load(), p[6]->load(), p[7]->load(),
                     p[8]->load(), p[9]->load(), p[11]->load(), p[12]->load() };
            colorOk = colorOk && band.finite();
        }
        const bool airEnabled = airOn->load() > 0.5f;
        const auto airValue = airHz->load();
        const int airIndex = std::isfinite (airValue) ? juce::jlimit (0, 5, int (airValue)) : lastAirIndex;
        const float airDb = airEnabled && std::isfinite (airGain->load()) ? airGain->load() : 0.0f;
        if (! colorOk && haveColor)
        {
            colorSettings = lastColor;
        }
        else if (colorOk)
        {
            lastColor = colorSettings;
            lastAirIndex = airIndex;
            lastAirDb = airDb;
            haveColor = true;
        }
        else
            for (auto& band : colorSettings)
                band.enabled = false;

        SpectralChannel::Nodes nextNodes {};
        std::array<int, spectralNodes> order {};
        bool spectralOk = std::isfinite (intensityParam->load());
        for (int i = 0; i < spectralNodes; ++i)
        {
            const auto& p = spectralParameters[i];
            nextNodes[static_cast<size_t> (i)] = { p[0]->load() > 0.5f, int (p[1]->load()), int (p[6]->load()), p[2]->load(),
                                                    p[3]->load(), p[4]->load(), p[5]->load(), p[7]->load() };
            for (int anchor = 0; anchor < 4; ++anchor)
                nextNodes[static_cast<size_t> (i)].targetLevels[static_cast<size_t> (anchor)] = p[static_cast<size_t> (8 + anchor)]->load();
            nextNodes[static_cast<size_t> (i)].recover = p[12]->load();
            spectralOk = spectralOk && nodeFinite (nextNodes[static_cast<size_t> (i)]);
            order[static_cast<size_t> (i)] = i;
        }
        if (! spectralOk && haveSpectral)
        {
            nextNodes = nodes;
            order = lastOrder;
        }
        else if (! spectralOk)
            nextNodes = {};
        std::sort (order.begin(), order.end(), [&nextNodes] (int a, int b)
        {
            return nextNodes[static_cast<size_t> (a)].order == nextNodes[static_cast<size_t> (b)].order
                       ? a < b : nextNodes[static_cast<size_t> (a)].order < nextNodes[static_cast<size_t> (b)].order;
        });
        if (spectralOk)
        {
            lastOrder = order;
            haveSpectral = true;
        }

        serial = std::isfinite (routingParam->load()) ? routingParam->load() > 0.5f : serial;
        parallel = std::isfinite (topologyParam->load()) ? topologyParam->load() > 0.5f : parallel;
        learnMode = std::isfinite (learnParam->load()) ? int (learnParam->load()) : learnMode;
        const float intensity = std::isfinite (intensityParam->load()) ? intensityParam->load() : 0.0f;
        nodes = nextNodes;
        constexpr std::array airFrequencies { 2500.0, 5000.0, 10000.0, 15000.0, 20000.0, 40000.0 };
        const int usedAir = colorOk || ! haveColor ? airIndex : lastAirIndex;
        const float usedAirDb = colorOk || ! haveColor ? airDb : lastAirDb;
        for (int ch = 0; ch < 2; ++ch)
        {
            color.air (ch).configure (sampleRate, airFrequencies[static_cast<size_t> (usedAir)], usedAirDb);
            auto& spectralChannel = spectral.channel (ch);
            spectralChannel.order = order;
            spectralChannel.learnMode = learnMode;
            spectralChannel.learnIntensity = intensity;
            for (int i = 0; i < precisionBands; ++i)
            {
                const auto& setting = precisionSettings[static_cast<size_t> (i)];
                auto& band = precision.band (ch, i);
                band.enabled = setting.enabled;
                band.shape = setting.shape;
                band.hz = setting.hz;
                band.q = setting.q;
                band.gain = setting.gain;
                placements[static_cast<size_t> (i)] = setting.placement;
                band.range = setting.range;
                band.threshold = setting.threshold;
                band.stages = setting.stages;
                band.dynamicsMode = setting.dynamicsMode;
                band.ratio = setting.ratio;
                band.knee = setting.knee;
                band.maxChange = setting.limit;
                band.attack = float (std::exp (-1000.0 / (sampleRate * setting.attackMs)));
                band.release = float (std::exp (-1000.0 / (sampleRate * setting.releaseMs)));
            }
            for (int i = 0; i < colorBands; ++i)
            {
                const auto& setting = colorSettings[static_cast<size_t> (i)];
                color.band (ch, i).configure (sampleRate, setting.shape, setting.boostHz, setting.boostQ, setting.boostDb,
                                              setting.cutHz, setting.cutQ, setting.cutDb, setting.colorHz, setting.colorQ,
                                              setting.model, setting.driveDb, setting.mix, setting.enabled ? 1.0f : 0.0f);
            }
        }
    }

    void requestKernel()
    {
        PrecisionKernelSpec spec;
        spec.sampleRate = sampleRate;
        for (int i = 0; i < precisionBands; ++i)
        {
            const auto& band = precision.band (0, i);
            spec.bands[static_cast<size_t> (i)] = { band.enabled, band.shape, band.stages, band.hz, band.q, band.gain };
        }
        if (haveSubmitted && spec == submittedSpec)
            return;
        spec.version = ++kernelVersion;
        if(!kernels.tryRequest(spec))return;
        submittedSpec = spec;
        requestedVersion = spec.version;
        haveSubmitted = true;
    }

    void acceptKernel()
    {
        PrecisionKernel kernel;
        if (! kernels.take (kernel))
            return;
        if (! kernel.valid || kernel.version != requestedVersion || std::abs (kernel.sampleRate - sampleRate) > 1.0)
            return;
        precision.installKernel(kernel,phaseMix.getCurrentValue()>.2f);
    }

    static bool curveIsFinite(const LearnedCurve& curve)
    {
        for(int k=0;k<bins;++k)
            if(!std::isfinite(curve.deviation[k])||std::abs(curve.deviation[k])>320
               ||!std::isfinite(curve.confidence[k])||curve.confidence[k]<0||curve.confidence[k]>1)return false;
        return true;
    }
    bool applyLearnedRestore()
    {
        LearnedSnapshot snapshot;
        if (! learnedExchange.takeRestore (snapshot) || ! snapshot.valid
            || ! curveIsFinite (snapshot.left) || ! curveIsFinite (snapshot.right))
            return false;
        const bool remap = snapshot.sampleRate > 0.0;
        const auto left = remap ? LearnedCurve::remapHz (snapshot.left, snapshot.sampleRate, sampleRate) : snapshot.left;
        const auto right = remap ? LearnedCurve::remapHz (snapshot.right, snapshot.sampleRate, sampleRate) : snapshot.right;
        if (! curveIsFinite (left) || ! curveIsFinite (right))
            return false;
        spectral.channel (0).learned = left;
        spectral.channel (1).learned = right;
        return true;
    }

    void publishLearned()
    {
        LearnedSnapshot snapshot;
        snapshot.version = ++learnedVersion;
        snapshot.sampleRate = sampleRate;
        snapshot.left = spectral.channel (0).learned;
        snapshot.right = spectral.channel (1).learned;
        snapshot.valid = true;
        learnedPublishPending=!learnedExchange.publish(snapshot);
    }

    void publishPhaseState (bool selected, bool effective, const PrecisionEngine::LinearPhaseGate& gate)
    {
        int code = (selected ? 1 : 0) | (effective ? 2 : 0) | (gate.parallel ? 4 : 0)
                 | (gate.dynamic ? 8 : 0) | (gate.splitChannel ? 16 : 0);
        phaseCode.store (code);
        if (effectivePhase != nullptr && effectivePhase->getIndex() != (effective ? 1 : 0))
            effectivePhase->setValueNotifyingHost (effective ? 1.0f : 0.0f);
    }


    int bankIndex=0;
    std::array<int,precisionBands> placements{};
    std::atomic<float>* airHz=nullptr,*airOn=nullptr,*airGain=nullptr,*routingParam=nullptr,*phaseParam=nullptr,*topologyParam=nullptr,*learnParam=nullptr,*intensityParam=nullptr;
    std::array<Parameters<precisionFields.size()>,precisionBands> precisionParameters{};
    std::array<Parameters<colorFields.size()>,colorBands> colorParameters{};
    std::array<Parameters<spectralFields.size()>,spectralNodes> spectralParameters{};
    PrecisionEngine precision;ColorEngine color;SpectralEngine spectral;
    PrecisionAnalysis precisionAnalysis,colorAnalysis;
    PrecisionKernelService kernels;
    SpectralChannel::Nodes nodes{};
    std::array<int,spectralNodes> lastOrder{};
    std::array<PrecisionSettings,precisionBands> lastPrecision{};
    std::array<ColorSettings,colorBands> lastColor{};
    PrecisionKernelSpec submittedSpec;
    Smoother phaseMix;
    std::array<Smoother,3> engineMix;
    StereoDelay<fftSize> precisionDelay,spectralDelay;
    SoloFilter solo;
    juce::AudioParameterChoice* effectivePhase=nullptr;
    std::atomic<int> phaseCode{0};
    std::array<std::atomic<float>,precisionBands> precisionDynamicDb{};
    std::atomic<bool> precisionDisplayValid{false};
    double sampleRate=48000;
    uint64_t kernelVersion=0,requestedVersion=0;
    uint32_t learnedVersion=0,framesLeft=0,framesRight=0;
    int updateCountdown=0,learnMode=0,lastAirIndex=2;
    float lastAirDb=0;
    bool serial=false,parallel=false,haveSubmitted=false,havePrecision=false,haveColor=false,haveSpectral=false;
    bool capturePrecision=false,captureColor=false,restored=false,spectralAudible=false,learnedPublishPending=false;
    std::array<bool,3> activation{},loadedTypes{};
};
}

#pragma once
#include <array>
#include <algorithm>

namespace prism
{
inline constexpr const char* engineEnableIds[]{"precisionEnabled","colorEnabled","spectralEnabled",
    "instance2_precisionEnabled","instance2_colorEnabled","instance2_spectralEnabled"};
inline constexpr const char* rackLoadedIds[]{"spectral1_loaded","spectral2_loaded","spectral3_loaded","spectral4_loaded"};
inline constexpr const char* engineLoadedIds[]{"engineSlot1_loaded","engineSlot2_loaded","engineSlot3_loaded",
    "engineSlot4_loaded","engineSlot5_loaded","engineSlot6_loaded"};
inline constexpr const char* engineOrderIds[]{"engineSlot1_order","engineSlot2_order","engineSlot3_order",
    "engineSlot4_order","engineSlot5_order","engineSlot6_order"};
inline constexpr const char* engineGenerationIds[]{"engineSlot1_generation","engineSlot2_generation","engineSlot3_generation",
    "engineSlot4_generation","engineSlot5_generation","engineSlot6_generation"};
inline constexpr int engineCapacity=6;
inline constexpr int engineType(int slot){return slot%3;}
inline constexpr int instanceNumber(int slot){return slot/3+1;}
inline constexpr int globalDelta=255;
inline constexpr int engineDelta(int slot){return 1+slot*32;}
inline constexpr int bandDelta(int slot,int band){return engineDelta(slot)+1+band;}
inline constexpr int colorBranchDelta(int slot,int band,int branch){return engineDelta(slot)+22+band+4*branch;}
inline constexpr int bandSolo(int slot,int band,int branch=0){return engineDelta(slot)+10+band+branch*8;}
inline constexpr int auditionSlot(int target){return target>0&&target<193?(target-1)/32:-1;}
inline constexpr int auditionLocal(int target){return target>0&&target<193?(target-1)%32:-1;}

inline std::array<bool,3> resolveEngineActivation(int legacyEngine,const std::array<int,3>& mode)
{
    const int legacy=std::clamp(legacyEngine,0,2);
    std::array<bool,3> result{};
    for(int i=0;i<3;++i)result[i]=mode[i]==0?legacy==i:mode[i]==2;
    return result;
}

struct ProcessingChainSnapshot
{
    std::array<int,engineCapacity> slots{-1,-1,-1,-1,-1,-1};
    std::array<int,engineCapacity> generation{};
    int count=0, latency=0;
    bool operator==(const ProcessingChainSnapshot&) const=default;
};

inline ProcessingChainSnapshot compileChain(const std::array<int,engineCapacity>& loaded,
    const std::array<int,engineCapacity>& rank,const std::array<int,engineCapacity>& generation,int fftLatency)
{
    ProcessingChainSnapshot chain;
    chain.generation=generation;
    for(int i=0;i<engineCapacity;++i)
        if(loaded[i])
        {
            chain.slots[chain.count++]=i;
            if(engineType(i)!=1)chain.latency+=fftLatency;
        }
    std::sort(chain.slots.begin(),chain.slots.begin()+chain.count,[&](int a,int b){return rank[a]==rank[b]?a<b:rank[a]<rank[b];});
    return chain;
}
}

#pragma once
#include "PrismDSP.h"
namespace prism
{
using StereoSample=std::array<float,2>;

template<int Capacity>
struct StereoDelay
{
    std::array<StereoSample,Capacity+1> data{};
    int index=0;
    void clear(){data.fill({});index=0;}
    StereoSample process(StereoSample x,int delay,int previousDelay=-1,float blend=1.f)
    {
        data[index]=x;
        auto result=data[(index+Capacity+1-std::clamp(delay,0,Capacity))%(Capacity+1)];
        if(previousDelay>=0&&blend<1.f)
        {
            const auto old=data[(index+Capacity+1-std::clamp(previousDelay,0,Capacity))%(Capacity+1)];
            for(int ch=0;ch<2;++ch)result[ch]=std::lerp(old[ch],result[ch],blend);
        }
        index=(index+1)%(Capacity+1);
        return result;
    }
};

class SoloFilter
{
public:
    void prepare(double rate)
    {
        sr=rate;for(auto& f:filters){setShape(f,sr,6,1000,1,0);f.reset();}
        target=-1;
    }
    void configure(int key,int shape,float frequency,float q,int placement)
    {
        if(key!=target){for(auto& f:filters)f.reset();target=key;}
        const int type=shape==1||shape==3?4:shape==2||shape==4?3:6;
        for(auto& f:filters)setShape(f,sr,type,frequency,q,0);
        mode=placement;
    }
    StereoSample process(StereoSample x,int channels)
    {
        if(channels==1)return {mode==2||mode==4?0.f:float(filters[0].processSample(x[0])),0};
        if(mode==3||mode==4)
        {
            const float v=mode==3?(x[0]+x[1])*.5f:(x[0]-x[1])*.5f;
            const float y=float(filters[0].processSample(v));return {y,mode==3?y:-y};
        }
        return {mode==2?0.f:float(filters[0].processSample(x[0])),mode==1?0.f:float(filters[1].processSample(x[1]))};
    }
private:
    std::array<Filter,2> filters;
    double sr=48000;
    int mode=0,target=-1;
};

}

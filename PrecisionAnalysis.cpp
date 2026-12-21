#include "PrecisionAnalysis.h"

namespace prism
{
bool PrecisionAnalysis::beginBlock (bool active,double sampleRate,unsigned generation)
{
    captureActive.store(active,std::memory_order_release);
    if (state.load (std::memory_order_acquire) != State::requested)
        return false;
    if (! active || capturedRate != sampleRate || capturedGeneration!=generation)
        length = 0;
    capturedRate = sampleRate;capturedGeneration=generation;
    return active;
}

void PrecisionAnalysis::push (float input, float output)
{
    if (length == size)
        return;
    before[length] = input;
    after[length] = output;
    ++length;
}

void PrecisionAnalysis::endBlock()
{
    if (length == size)
        state.store (State::ready, std::memory_order_release);
}

SpectralDisplay PrecisionAnalysis::read (double sampleRate,unsigned generation)
{
    const auto current = state.load (std::memory_order_acquire);
    if (current == State::ready)
    {
        if (capturedRate == sampleRate && sampleRate > 0 && capturedGeneration==generation)
        {
            window.multiplyWithWindowingTable (before.data(), size);
            window.multiplyWithWindowingTable (after.data(), size);
            fft.performFrequencyOnlyForwardTransform (before.data());
            fft.performFrequencyOnlyForwardTransform (after.data());
            for (int i = 0; i < displayBins; ++i)
            {
                const auto hz = 20.0f * std::pow (1100.0f, float (i) / float (displayBins - 1));
                const float factor=std::pow(1100.f,.5f/float(displayBins-1));
                const int lo=std::clamp(int(std::ceil(hz/factor*size/sampleRate)),1,size/2);
                const int hi=std::clamp(int(std::floor(hz*factor*size/sampleRate)),lo,size/2);
                float a=0,b=0;
                for(int bin=lo;bin<=hi;++bin){a=std::max(a,before[bin]);b=std::max(b,after[bin]);}
                last.input[i]=a*(4.f/size);last.output[i]=b*(4.f/size);
            }
            last.valid = true;
            lastRate = sampleRate;lastGeneration=generation;
        }
        length = 0;
        state.store (State::requested, std::memory_order_release);
    }
    else if (current == State::idle)
        state.store (State::requested, std::memory_order_release);
    return captureActive.load(std::memory_order_acquire)&&lastRate==sampleRate&&lastGeneration==generation?last:SpectralDisplay{};
}
}

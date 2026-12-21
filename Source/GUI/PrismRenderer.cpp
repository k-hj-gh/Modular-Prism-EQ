#include "PrismRenderer.h"

#include "../PrismDSP.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <cmath>
#include <complex>
#include <string>
#include <vector>

namespace
{
struct Scratch
{
    std::array<prism::PrecisionBand, 8> precision {};
    std::array<prism::ColorBand, 4> color {};
    prism::AirShelf air;
    bool prepared = false;
    double rate = 0;
};

Scratch& scratch()
{
    static thread_local Scratch state;
    return state;
}

std::complex<double> responseOf (const prism::Filter& filter, double hz, double sampleRate)
{
    const double magnitude = filter.coefficients->getMagnitudeForFrequency (hz, sampleRate);
    const double phase = filter.coefficients->getPhaseForFrequency (hz, sampleRate);
    return std::polar (magnitude, phase);
}

float sectionQ (int section, int stages)
{
    return 0.5f / std::cos (3.14159265f * float (2 * section + 1) / float (4 * stages));
}

void prepareScratch (double sampleRate)
{
    auto& state = scratch();
    if (state.prepared && std::abs (state.rate - sampleRate) < 0.5)
        return;
    for (auto& band : state.precision)
        band.prepare (sampleRate);
    for (auto& band : state.color)
        band.prepare (sampleRate);
    state.air.prepare (sampleRate);
    state.prepared = true;
    state.rate = sampleRate;
}

std::vector<float> precisionCurve (const GuiSnapshot& snapshot)
{
    const double sampleRate = snapshot.sampleRate > 1000.0f ? snapshot.sampleRate : 48000.0;
    prepareScratch (sampleRate);
    auto& state = scratch();
    for (int i = 0; i < 8; ++i)
    {
        const auto& source = snapshot.precision[i];
        auto& band = state.precision[(size_t) i];
        band.stages = std::clamp (source.slope + 1, 1, 4);
        const bool cut = source.shape == 3 || source.shape == 4;
        const float q = cut && band.stages > 1 ? sectionQ (0, band.stages) : source.q;
        prism::setShape (band.eq, sampleRate, source.shape, source.hz, q, source.gain);
        if (cut)
            for (int section = 1; section < band.stages; ++section)
                prism::setShape (band.extra[(size_t) (section - 1)], sampleRate, source.shape, source.hz, sectionQ (section, band.stages), 0.0f);
    }

    const int viewed = std::clamp (snapshot.selectedPrecision, 0, 7);
    const int placement = snapshot.precision[viewed].placement;
    const double l = placement == 2 ? 0.0 : placement >= 3 ? std::sqrt (0.5) : 1.0;
    const double r = placement == 2 ? 1.0 : placement >= 3 ? (placement == 4 ? -l : l) : 0.0;
    std::vector<float> curve (960, 0.0f);
    for (int point = 0; point < 96; ++point)
    {
        const double hz = 20.0 * std::pow (1100.0, double (point) / 95.0);
        std::complex<double> left = l, right = r, selected = 1.0;
        const bool parallel = snapshot.topology != 0;
        for (int i = 0; i < 8; ++i)
        {
            const auto& setting = snapshot.precision[i];
            if (setting.on == 0)
                continue;
            const auto& band = state.precision[i];
            auto response = responseOf (band.eq, hz, sampleRate);
            if (setting.shape == 3 || setting.shape == 4)
                for (int section = 1; section < band.stages; ++section)
                    response *= responseOf (band.extra[section - 1], hz, sampleRate);
            curve[192+i*96+point]=float(20*std::log10(std::max(1e-4,std::abs(response))));
            if (i == viewed) selected = response;
            const auto x = parallel ? std::complex<double> (l) : left;
            const auto y = parallel ? std::complex<double> (r) : right;
            const auto delta = response - 1.0;
            switch (setting.placement)
            {
                case 1: left += delta * x; break;
                case 2: right += delta * y; break;
                case 3: left += delta * (x+y) * 0.5; right += delta * (x+y) * 0.5; break;
                case 4: left += delta * (x-y) * 0.5; right -= delta * (x-y) * 0.5; break;
                default: left += delta * x; right += delta * y; break;
            }
        }
        curve[point] = float (20 * std::log10 (std::max (1e-4, std::abs (l*left + r*right))));
        curve[point+96] = float (20 * std::log10 (std::max (1e-4, std::abs (selected))));
    }
    return curve;
}

std::vector<float> colorCurve (const GuiSnapshot& snapshot)
{
    const double sampleRate = snapshot.sampleRate > 1000.0f ? snapshot.sampleRate : 48000.0;
    prepareScratch (sampleRate);
    auto& state = scratch();
    static const float airFrequencies[] = { 2500.0f, 5000.0f, 10000.0f, 15000.0f, 20000.0f, 40000.0f };
    for (int i = 0; i < 4; ++i)
    {
        const auto& source = snapshot.color[i];
        state.color[(size_t) i].configure (sampleRate, source.shape, source.boostHz, source.boostQ, source.boost,
                                            source.cutHz, source.cutQ, source.cut, source.colorHz, source.colorQ,
                                            source.model, source.drive, source.mix, source.on ? 1.0f : 0.0f);
    }
    if (snapshot.airOn != 0)
        state.air.configure (sampleRate, airFrequencies[std::clamp (snapshot.airHz, 0, 5)], snapshot.airGain);

    std::vector<float> curve (1152, 0.0f);
    const auto& selected = state.color[std::clamp (snapshot.selectedColor, 0, 3)];
    for (int point = 0; point < 96; ++point)
    {
        const double hz = 20.0 * std::pow (1100.0, (double) point / 95.0);
        std::complex<double> acc = 1.0;
        for (int i = 0; i < 4; ++i)
        {
            if (snapshot.color[i].on == 0)
                continue;
            const auto& band = state.color[(size_t) i];
            const auto boost=responseOf(band.boost,hz,sampleRate),cut=responseOf(band.cut,hz,sampleRate);
            curve[384+i*192+point]=float(20*std::log10(std::max(1e-4,std::abs(boost))));
            curve[480+i*192+point]=float(20*std::log10(std::max(1e-4,std::abs(cut))));
            const auto response=boost*cut;
            acc += response - 1.0;
        }
        if (snapshot.airOn != 0)
        {
            const double omega = juce::MathConstants<double>::twoPi * std::min (hz, sampleRate * 0.5) / sampleRate;
            const auto delay = std::polar (1.0, -omega);
            const auto skirt = double (state.air.feed) * (1.0 - delay) / (1.0 - double (state.air.pole) * delay);
            const auto air = 1.0 + double (state.air.gain.getTargetValue()) * skirt;
            curve[point + 288] = float (20.0 * std::log10 (std::max (1e-4, std::abs (air))));
            acc *= air;
        }
        curve[point+96] = float (20 * std::log10 (std::max (1e-4, std::abs (responseOf (selected.boost, hz, sampleRate)))));
        curve[point+192] = float (20 * std::log10 (std::max (1e-4, std::abs (responseOf (selected.cut, hz, sampleRate)))));
        const double magnitude = std::abs (acc);
        curve[(size_t) point] = magnitude > 1.0e-8 ? (float) (20.0 * std::log10 (magnitude)) : -80.0f;
    }
    return curve;
}

using PaintFrame = void (*) (const GuiSnapshot*, const float*, int, const float*, int, float, float, int, int, unsigned char*);
using PickFace = void (*) (const GuiSnapshot*, float, float, int, int, float, float, FacePick*);
using LocalFace = int (*) (float, float, int, int, int, float, float, float*, float*);

struct SkiaApi
{
    HMODULE module = nullptr;
    PaintFrame paint = nullptr;
    PickFace pick = nullptr;
    LocalFace local = nullptr;
};

SkiaApi& skia()
{
    static SkiaApi api;
    if (api.module != nullptr)
        return api;
    HMODULE self = nullptr;
    GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        reinterpret_cast<LPCWSTR> (&skia), &self);
    wchar_t path[MAX_PATH] {};
    const DWORD length = GetModuleFileNameW (self, path, MAX_PATH);
    std::wstring file (path, path + length);
    const auto slash = file.find_last_of (L"\\/");
    if (slash != std::wstring::npos)
        file.resize (slash + 1);
    file += L"PrismSkia.dll";
    api.module = LoadLibraryW (file.c_str());
    if (api.module == nullptr)
    {
        const std::wstring diagnostic = L"Modular Prism EQ: failed loading " + file
                                     + L" (Win32 error " + std::to_wstring (GetLastError()) + L")\n";
        OutputDebugStringW (diagnostic.c_str());
        return api;
    }
    api.paint = reinterpret_cast<PaintFrame> (GetProcAddress (api.module, "prismPaintFrame"));
    api.pick = reinterpret_cast<PickFace> (GetProcAddress (api.module, "prismPick"));
    api.local = reinterpret_cast<LocalFace> (GetProcAddress (api.module, "prismFaceLocal"));
    if (api.paint == nullptr || api.pick == nullptr || api.local == nullptr)
        OutputDebugStringW (L"Modular Prism EQ: PrismSkia.dll is missing a required export.\n");
    return api;
}
}

PrismRenderer::PrismRenderer() = default;
PrismRenderer::~PrismRenderer() = default;

bool PrismRenderer::available() const
{
    const auto& api = skia();
    return api.paint != nullptr && api.pick != nullptr && api.local != nullptr;
}

void PrismRenderer::composite (const GuiSnapshot& snapshot, float dpiScale, float pitch, int width, int height, std::vector<std::uint8_t>& rgba)
{
    width = std::clamp (width, 1, 4096);
    height = std::clamp (height, 1, 4096);
    rgba.resize ((size_t) width * (size_t) height * 4);
    const bool rateChanged = cached.sampleRate != snapshot.sampleRate;
    if (precision.empty() || rateChanged || cached.topology != snapshot.topology || cached.selectedPrecision != snapshot.selectedPrecision
        || ! std::equal (std::begin (cached.precision), std::end (cached.precision), std::begin (snapshot.precision)))
        precision = precisionCurve (snapshot);
    if (color.empty() || rateChanged || cached.airOn != snapshot.airOn || cached.selectedColor != snapshot.selectedColor
        || cached.airHz != snapshot.airHz || cached.airGain != snapshot.airGain
        || ! std::equal (std::begin (cached.color), std::end (cached.color), std::begin (snapshot.color)))
        color = colorCurve (snapshot);
    cached = snapshot;
    if (auto* paint = skia().paint)
        paint (&snapshot, precision.data(), (int) precision.size(), color.data(), (int) color.size(), dpiScale, pitch, width, height, rgba.data());
}

FacePick PrismRenderer::pick (const GuiSnapshot& snapshot, float yaw, float pitch, int width, int height, float screenX, float screenY) const
{
    FacePick result;
    if (auto* pickFace = skia().pick)
        pickFace (&snapshot, yaw, pitch, width, height, screenX, screenY, &result);
    return result;
}

bool PrismRenderer::faceLocal (float yaw, float pitch, int width, int height, int face, float screenX, float screenY, float& localX, float& localY) const
{
    if (auto* local = skia().local)
        return local (yaw, pitch, width, height, face, screenX, screenY, &localX, &localY) != 0;
    return false;
}

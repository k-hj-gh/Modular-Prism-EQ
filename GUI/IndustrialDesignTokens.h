#pragma once
#include "include/core/SkColor.h"

namespace photonic
{
struct IndustrialDesignTokens
{
    static constexpr SkColor chassis=0xff202730;
    static constexpr SkColor faceplate=0xff303b47;
    static constexpr SkColor secondaryFaceplate=0xff384551;
    static constexpr SkColor pocket=0xff111922;
    static constexpr SkColor glass=0xff0c1423;
    static constexpr SkColor cap=0xff39454e;
    static constexpr SkColor grip=0xff252d34;
    static constexpr SkColor edge=0xff8795a4;
    static constexpr SkColor text=0xffe5edf8;
    static constexpr SkColor muted=0xff91a1b5;
    static constexpr SkColor precision=0xff74e4dd;
    static constexpr SkColor color=0xfff0ad91;
    static constexpr SkColor spectral=0xffa89afb;
};

struct PanelGeometry
{
    static constexpr float chassisBevel=3.f;
    static constexpr float faceplateBevel=3.f;
    static constexpr float displayBevel=4.f;
    static constexpr float keyBevel=2.f;
};

enum class EncoderSize { primary, standard, trim };
struct EncoderGeometry
{
    float radius;
    int textureSize;
    int grooves;
    int ticks;
    static constexpr float projection=.90f;
    static constexpr float topY=-.105f;
    static constexpr float baseY=.095f;
    static constexpr float gripRadius=.80f;
    static constexpr float capRadius=.735f;
};
inline constexpr EncoderGeometry encoderGeometry(EncoderSize size)
{
    switch(size)
    {
        case EncoderSize::primary:return {24,224,48,20};
        case EncoderSize::standard:return {18,168,36,16};
        default:return {13,112,24,12};
    }
}
}

#pragma once

#include "include/core/SkColor.h"
#include "include/core/SkRect.h"
#include "IndustrialDesignTokens.h"

class SkCanvas;

namespace photonic
{
enum class Material { titanium, gunmetal, silver, glass, cavity, ceramic };
enum class Encoder { frequency, bipolar, dynamics, drive, trim };

void chassis(SkCanvas*, int width, int height);
void panel(SkCanvas*, SkRect, Material, SkColor accent = 0);
void key(SkCanvas*, SkRect, bool selected, bool pressed, SkColor accent);
void led(SkCanvas*, float x, float y, SkColor, bool lit, float radius = 3.f);
void encoder(SkCanvas*, float x, float y, float radius, Encoder, float normalized, SkColor accent, bool bipolar, bool pressed);
EncoderSize sizeForRadius(float radius);
void opticalWindow(SkCanvas*, SkRect, float low, float high, SkColor, bool enabled);
void algorithmGlyph(SkCanvas*, SkRect, int algorithm, SkColor);
}

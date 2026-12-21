#include <string_view>
// Skia is built /MT. This file is the only thing that links it, and it lives
// in PrismSkia.dll so the /MD plugin never frees a Skia allocation.
// The plugin passes plain bytes: a snapshot, curve samples, and the RGBA buffer.

#include "GuiModel.h"
#include "PhotonicMaterials.h"
#include "ParameterUi.h"
#include "PrismBrand.h"
#include "PrismMesh.h"

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkData.h"
#include "include/core/SkFont.h"
#include "include/core/SkFontArguments.h"
#include "include/core/SkTypeface.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkFontMetrics.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkSamplingOptions.h"
#include "include/core/SkSurface.h"
#include "include/core/SkVertices.h"
#include "include/effects/SkGradientShader.h"
#include "include/ports/SkFontMgr_data.h"
#include "include/ports/SkTypeface_win.h"
#include <windows.h>
#undef small

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace
{
constexpr SkColor kPaper = SkColorSetARGB (255, 214, 216, 214);
constexpr SkColor kInk = photonic::IndustrialDesignTokens::text;
constexpr SkColor rice = 0xff252a30, linen = 0xff343d46, surface = 0xff2e363e;
constexpr SkColor cutInk = 0xff7ea9df, overload = 0xffff6b62;
constexpr SkColor edge = 0xff697681;
constexpr SkColor mint = photonic::IndustrialDesignTokens::precision, peach = photonic::IndustrialDesignTokens::color, lilac = photonic::IndustrialDesignTokens::spectral;
constexpr SkColor kNotebook = SkColorSetARGB (255, 247, 244, 232);
constexpr SkColor kRule = 0xff485764;
constexpr SkColor kMarginRed = SkColorSetARGB (255, 214, 64, 64);
constexpr SkColor kMuted = photonic::IndustrialDesignTokens::muted;
constexpr SkColor instrumentInk = photonic::IndustrialDesignTokens::glass, instrumentPaper = photonic::IndustrialDesignTokens::text, sun = 0xffe6b967;
constexpr SkColor kIce = photonic::IndustrialDesignTokens::precision;
constexpr SkColor kAmber = photonic::IndustrialDesignTokens::color;
constexpr SkColor kViolet = photonic::IndustrialDesignTokens::spectral;
constexpr SkColor kLime = SkColorSetARGB (255, 168, 190, 86);
constexpr SkColor kLine = 0xff191f26;
constexpr SkColor kFill = SkColorSetARGB (255, 16, 17, 19);
constexpr SkColor kMetal = SkColorSetARGB (255, 34, 36, 38);
constexpr SkColor kMetalHi = SkColorSetARGB (255, 92, 96, 98);

void drawBrandMark (SkCanvas* canvas, float x, float y, float size)
{
    static const auto image = SkImages::DeferredFromEncodedData (
        SkData::MakeWithoutCopy (prismMarkPng, sizeof prismMarkPng));
    if (image != nullptr)
        canvas->drawImageRect (image.get(), SkRect::MakeXYWH (x, y, size, size),
                               SkSamplingOptions (SkFilterMode::kLinear));
}

SkColor accentFor (int face)
{
    if (face == 1)
        return kAmber;
    if (face == 2)
        return kViolet;
    if (face == 0)
        return kIce;
    return kPaper;
}

struct Item
{
    PrismControl control;
    int index = 0;
    int sub = 0;
    float x = 0, y = 0, w = 0, h = 0;
    bool quick=false;
};

void text (SkCanvas* canvas, const SkFont& font, SkColor color, const char* value, float x, float y, float width, bool center)
{
    if (value == nullptr || value[0] == 0)
        return;
    SkFont fitted (font);
    float measured = fitted.measureText (value, std::strlen(value), SkTextEncoding::kUTF8);
    if (width > 0 && measured > width)
    {
        fitted.setSize (std::max (9.0f, fitted.getSize() * width / measured));
        measured = fitted.measureText (value, std::strlen(value), SkTextEncoding::kUTF8);
    }
    SkFontMetrics metrics {};
    fitted.getMetrics (&metrics);
    const float drawX = std::round (center ? x + (width - measured) * 0.5f : x);
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setColor (color);
    canvas->save();
    if (width > 0) canvas->clipRect(SkRect::MakeXYWH(x,y,width,fitted.getSize()*1.6f));
    canvas->drawString (value, drawX, std::round (y - metrics.fAscent), fitted, paint);
    canvas->restore();
}

void fillRect (SkCanvas* canvas, float x, float y, float w, float h, SkColor color, float radius)
{
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setColor (color);
    canvas->drawRoundRect (SkRect::MakeXYWH (x, y, w, h), radius, radius, paint);
}

void strokeRect (SkCanvas* canvas, float x, float y, float w, float h, SkColor color, float radius)
{
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setStyle (SkPaint::kStroke_Style);
    paint.setStrokeWidth (1.25f);
    paint.setColor (color);
    canvas->drawRoundRect (SkRect::MakeXYWH (x, y, w, h), radius, radius, paint);
}

void line (SkCanvas* canvas, float x0, float y0, float x1, float y1, SkColor color, float width)
{
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setColor (color);
    paint.setStrokeWidth (width);
    canvas->drawLine (x0, y0, x1, y1, paint);
}

void metalPanel (SkCanvas* canvas, FaceGraph r, bool recess = false, SkColor accent = 0)
{
    photonic::panel(canvas,SkRect::MakeXYWH(r.x,r.y,r.w,r.h),
        recess?photonic::Material::glass:photonic::Material::titanium,accent);
}

void hardwareChassis (SkCanvas* c,int width,int height)
{
    photonic::chassis(c,width,height);
}

void drawNotebook (SkCanvas* canvas, int width, int height)
{
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setColor (kNotebook);
    canvas->drawRect (SkRect::MakeWH ((float) width, (float) height), paint);
    paint.setColor (kRule);
    paint.setStrokeWidth (1.15f);
    for (float y = 28.0f; y < (float) height; y += 32.0f)
        canvas->drawLine (0.0f, y, (float) width, y, paint);
    paint.setColor (kMarginRed);
    paint.setStrokeWidth (1.6f);
    canvas->drawLine (46.0f, 0.0f, 46.0f, (float) height, paint);
    paint.setStyle (SkPaint::kFill_Style);
    for (float y = 78.0f; y < (float) height - 20.0f; y += 150.0f)
    {
        paint.setColor (SkColorSetARGB (50, 0, 0, 0));
        canvas->drawCircle (22.0f, y + 2.0f, 9.0f, paint);
        paint.setColor (SkColorSetARGB (255, 232, 228, 214));
        canvas->drawCircle (22.0f, y, 8.0f, paint);
        paint.setStyle (SkPaint::kStroke_Style);
        paint.setStrokeWidth (1.2f);
        paint.setColor (SkColorSetARGB (255, 70, 68, 62));
        canvas->drawCircle (22.0f, y, 8.0f, paint);
        paint.setStyle (SkPaint::kFill_Style);
    }
}

void drawStanding (SkCanvas* canvas, float x, float y, float w, float h, bool lit, SkColor front)
{
    fillRect (canvas, x, y, w, h, lit ? front : linen, 7);
    strokeRect (canvas, x, y, w, h, lit ? 0xffa5b7ad : edge, 7);
}

SkMatrix paperMatrix (int, int) { return SkMatrix::I(); }

void fillQuad (SkCanvas* canvas, SkPoint a, SkPoint b, SkPoint c, SkPoint d, SkColor color)
{
    SkPath path;
    path.moveTo (a);
    path.lineTo (b);
    path.lineTo (c);
    path.lineTo (d);
    path.close();
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setColor (color);
    canvas->drawPath (path, paint);
}

template <typename Draw>
void drawSolid (SkCanvas* canvas, const SkMatrix& paper, int height, float x, float y, float w, float h, Draw&& draw)
{
    (void) canvas; (void) paper; (void) height; (void) x; (void) y;
    if (w >= 2.0f && h >= 2.0f) draw();
}

bool faceContains (const SkMatrix&, int, float x, float y, float w, float h, float sx, float sy)
{
    return sx >= x && sy >= y && sx < x + w && sy < y + h;
}

bool faceToDesign (const SkMatrix&, int, float, float, float, float, float sx, float sy, float& dx, float& dy)
{
    dx = sx;
    dy = sy;
    return true;
}

void formatHz (char* out, size_t size, float hz)
{
    if (hz >= 1000.0f)
        std::snprintf (out, size, "%.2f kHz", hz / 1000.0f);
    else
        std::snprintf (out, size, "%.0f Hz", hz);
}

void formatDb (char* out, size_t size, float db)
{
    std::snprintf (out, size, "%+.1f dB", db);
}

const char* shapeName (int shape, bool color)
{
    if (color)
    {
        static const char* names[] = { "BELL", "LO SHELF", "HI SHELF" };
        return names[std::clamp (shape, 0, 2)];
    }
    static const char* names[] = { "BELL", "LO SHELF", "HI SHELF", "LO CUT", "HI CUT", "NOTCH", "BAND" };
    return names[std::clamp (shape, 0, 6)];
}

const char* algorithmName (int algorithm)
{
    static const char* names[] = { "RESONANCE", "COMPENSATE", "HARMONIC", "PERCEPTUAL", "GAP" };
    return names[std::clamp (algorithm, 0, 4)];
}

bool dynamicBand (const PrecisionControls& band)
{
    if (band.on == 0)
        return false;
    if (band.direction == 0)
        return std::abs (band.range) > 0.01f;
    return band.limit > 0.01f && std::abs (band.ratio - 1.0f) > 0.001f;
}

const char* phaseCaption (const GuiSnapshot& snapshot)
{
    if (!snapshot.engineEnabled[0]) return "PRECISION OFF";
    if (snapshot.phase == 0)
        return "MINIMUM PHASE";
    if (snapshot.phaseEffective != 0)
        return "LINEAR PHASE";
    if (snapshot.topology != 0)
        return "PARALLEL";
    for (const auto& band : snapshot.precision)
        if (band.on != 0 && band.placement != 0)
            return "SPLIT CHANNEL";
    for (const auto& band : snapshot.precision)
        if (dynamicBand (band))
            return "DYNAMICS";
    if (snapshot.bypass != 0)
        return "BYPASS";
    return "BUILDING KERNEL";
}

float knobNorm (PrismControl control, float value)
{
    switch (control)
    {
        case PrismControl::hz:
        case PrismControl::low:
        case PrismControl::high:
            return parameterNorm(value,20,22000,1000);
        case PrismControl::q:
            return parameterNorm(value,.15f,18,1);
        case PrismControl::gain:
        case PrismControl::inputGain:
        case PrismControl::outputGain:
        case PrismControl::target:
        case PrismControl::curve:
            return std::clamp ((value + 24.0f) / 48.0f, 0.0f, 1.0f);
        case PrismControl::range:
            return std::clamp ((value + 18.0f) / 36.0f, 0.0f, 1.0f);
        case PrismControl::threshold:
            return std::clamp ((value + 72.0f) / 72.0f, 0.0f, 1.0f);
        case PrismControl::ratio:
            return parameterNorm(value,.5f,32,2);
        case PrismControl::boost:
        case PrismControl::cut:
            return std::clamp (value / 18.0f, 0.0f, 1.0f);
        case PrismControl::drive:
            return std::clamp (value / 24.0f, 0.0f, 1.0f);
        case PrismControl::knee:
            return std::clamp (value / 18.0f, 0.0f, 1.0f);
        case PrismControl::limit:
            return std::clamp (value / 24.0f, 0.0f, 1.0f);
        case PrismControl::attack:
            return parameterNorm(value,.1f,250,15);
        case PrismControl::release:
            return parameterNorm(value,5,2000,120);
        case PrismControl::mix:
        case PrismControl::amount:
        case PrismControl::recover:
            return std::clamp (value, 0.0f, 1.0f);
        case PrismControl::intensity:
            return std::clamp ((value + 1.0f) * 0.5f, 0.0f, 1.0f);
        case PrismControl::airGain:
            return std::clamp (value / 12.0f, 0.0f, 1.0f);
        default:
            return 0.0f;
    }
}

void addItem (std::vector<Item>& items, PrismControl control, int index, int sub, float x, float y, float w, float h)
{
    items.push_back ({ control, index, sub, x, y, w, h });
}

void collect (const GuiSnapshot& snapshot, int face, std::vector<Item>& items)
{
    items.clear();
    const auto graph = graphRect (face);
    if (face < 3)
    {
        addItem (items, PrismControl::viewSurface, 3, 0, 972, 17, 99, 26);
        addItem (items, PrismControl::viewSurface, 4, 0, 1079, 17, 97, 26);
    }
    if (face == 0)
    {
        const int band = std::clamp (snapshot.selectedPrecision, 0, 7);
        const float deck = 768.0f;
        for (int i = 0; i < 8; ++i)
            addItem (items, PrismControl::chip, i, 0, 775.0f + (i % 4) * 100.0f, 62.0f + (i / 4) * 32.0f, 92, 27);
        addItem (items, PrismControl::bandOn, band, 0, 775, 143, 92, 29);
        addItem (items, PrismControl::shape, band, 0, 875, 143, 92, 29);
        addItem (items, PrismControl::slope, band, 0, 975, 143, 92, 29);
        addItem (items, PrismControl::placement, band, 0, 1075, 143, 92, 29);
        addItem (items, PrismControl::direction, band, 0, 775, 182, 392, 31);
        const PrismControl rowA[] = { PrismControl::hz, PrismControl::q, PrismControl::gain, PrismControl::range, PrismControl::threshold };
        const PrismControl rowB[] = { PrismControl::ratio, PrismControl::knee, PrismControl::limit, PrismControl::attack, PrismControl::release };
        for (int i = 0; i < 5; ++i)
        {
            addItem (items, rowA[i], band, 0, 774.0f + i * 80.0f, 240, 74, 105);
            addItem (items, rowB[i], band, 0, 774.0f + i * 80.0f, 352, 74, 105);
        }
        addItem (items, PrismControl::phase, 0, 0, 775, 492, 188, 38);
        addItem (items, PrismControl::topology, 0, 0, 975, 492, 192, 38);
        for (int i = 0; i < 8; ++i)
        {
            const float x = prismHzToX (snapshot.precision[i].hz, graph.x, graph.w) - 13.0f;
            const float y = prismDbToY (snapshot.precision[i].gain, graph.y, graph.h) - 13.0f;
            addItem (items, PrismControl::node, i, 0, x, y, 26, 26);
        }
    }
    else if (face == 1)
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = 24.0f + float (i) * 289.0f;
            addItem (items, PrismControl::chip, i, 0, x, 244, 270, 28);
            addItem (items, PrismControl::bandOn, i, 0, x, 279, 130, 28);
            addItem (items, PrismControl::shape, i, 0, x + 138, 279, 132, 28);
            addItem (items, PrismControl::boost, i, 0, x, 325, 130, 84);
            addItem (items, PrismControl::cut, i, 0, x + 138, 325, 132, 84);
            addItem (items, PrismControl::drive, i, 0, x, 413, 130, 84);
            addItem (items, PrismControl::mix, i, 0, x + 138, 413, 132, 84);
            addItem (items, PrismControl::model, i, 0, x, 503, 270, 28);
            const float boostY = prismDbToY (snapshot.color[i].boost, graph.y, graph.h);
            const float cutY = prismDbToY (-snapshot.color[i].cut, graph.y, graph.h);
            addItem (items, PrismControl::node, i, 0, prismHzToX (snapshot.color[i].boostHz, graph.x, graph.w) - 13.0f, boostY - 13.0f, 26, 26);
            addItem (items, PrismControl::nodeCut, i, 0, prismHzToX (snapshot.color[i].cutHz, graph.x, graph.w) - 13.0f, cutY - 13.0f, 26, 26);
        }
        addItem (items, PrismControl::airOn, 0, 0, 24, 550, 78, 32);
        addItem (items, PrismControl::airHz, 0, 0, 110, 550, 98, 32);
        addItem (items, PrismControl::airGain, 0, 0, 216, 545, 105, 42);
        const PrismControl detail[] = { PrismControl::boostQ, PrismControl::cutQ,
                                        PrismControl::colorHz, PrismControl::colorQ };
        for (int i = 0; i < 4; ++i)
            addItem (items, detail[i], snapshot.selectedColor, 0, 354.0f + i * 205.0f, 545, 190, 42);
    }
    else if (face == 2)
    {
        addItem (items, PrismControl::routing, 0, 0, 24, 56, 160, 28);
        addItem (items, PrismControl::learn, 0, 0, 194, 56, 140, 28);
        addItem (items, PrismControl::intensity, 0, 0, 1020, 46, 150, 40);
        for (int i = 0; i < 4; ++i)
        {
            const float y = spectralRow (i);
            const float x = spectralColumn (i);
            addItem (items, PrismControl::chip, i, 0, x, y, 86, 26);
            addItem (items, PrismControl::bandOn, i, 0, x + 92, y, 80, 26);
            addItem (items, PrismControl::order, i, 0, x + 178, y, 80, 26);
            addItem (items, PrismControl::algorithm, i, 0, x, y + 32, 258, 26);
            addItem (items, PrismControl::amount, i, 0, x, y + 64, spectralAmountWidth, 18);
            addItem (items, PrismControl::limit, i, 0, x + 70, y + 92, 120, 96);
            addItem (items, PrismControl::low, i, 0, prismHzToX (snapshot.spectral[i].low, x, spectralRangeWidth) - 10.0f, y + 200, 22, 22);
            addItem (items, PrismControl::high, i, 0, prismHzToX (snapshot.spectral[i].high, x, spectralRangeWidth) - 10.0f, y + 200, 22, 22);
            if (i == snapshot.selectedSpectral)
            {
                addItem (items, PrismControl::target, i, 0, x, y + 240, 126, 64);
                addItem (items, PrismControl::recover, i, 0, x + 132, y + 240, 126, 64);
                for (int anchor = 0; anchor < 4; ++anchor)
                    addItem (items, PrismControl::curve, i, anchor, x + float (anchor % 2) * 132.0f, y + 312.0f + float (anchor / 2) * 68.0f, 126, 62);
            }
        }
    }
    else if (face == 3)
    {
        addItem (items, PrismControl::bypass, 0, 0, 270, 448, 180, 40);
        for (int engine = 0; engine < 3; ++engine)
            addItem (items, PrismControl::selectEngine, engine, 0, 224.0f + engine * 92.0f, 502, 88, 43);
        addItem (items, PrismControl::selectEngine, 0, 0, 312, 228, 36, 78);
        addItem (items, PrismControl::selectEngine, 1, 0, 324, 286, 72, 36);
        addItem (items, PrismControl::selectEngine, 2, 0, 372, 228, 36, 78);
    }
    else if (face == 4)
    {
        addItem (items, PrismControl::inputGain, 0, 0, 214, 202, 110, 96);
        addItem (items, PrismControl::outputGain, 0, 0, 396, 202, 110, 96);
    }
}

bool describes (const GuiSnapshot& snapshot, int face, const Item& item, char* title, char* value, float& norm)
{
    title[0] = value[0] = 0;
    norm = 0.0f;
    const int index = item.index;
    switch (item.control)
    {
        case PrismControl::viewSurface:
            std::snprintf (value, 24, "%s", index == 3 ? "COMMAND" : "SIGNAL");
            return true;
        case PrismControl::bypass:
            std::snprintf (title, 24, "BYPASS");
            std::snprintf (value, 24, "%s", snapshot.bypass != 0 ? "ON" : "OFF");
            return true;
        case PrismControl::inputGain:
            std::snprintf (title, 24, "IN");
            formatDb (value, 24, snapshot.inputGain);
            norm = knobNorm (item.control, snapshot.inputGain);
            return true;
        case PrismControl::outputGain:
            std::snprintf (title, 24, "OUT");
            formatDb (value, 24, snapshot.outputGain);
            norm = knobNorm (item.control, snapshot.outputGain);
            return true;
        case PrismControl::phase:
            std::snprintf (title, 24, "PHASE");
            std::snprintf (value, 24, "%s", snapshot.phase != 0 ? "LINEAR" : "MINIMUM");
            return true;
        case PrismControl::topology:
            std::snprintf (title, 24, "TOPOLOGY");
            std::snprintf (value, 24, "%s", snapshot.topology != 0 ? "PARALLEL" : "SERIAL");
            return true;
        case PrismControl::routing:
            std::snprintf (title, 24, "ROUTE");
            std::snprintf (value, 24, "%s", snapshot.routing != 0 ? "SERIAL" : "PARALLEL");
            return true;
        case PrismControl::learn:
            std::snprintf (title, 24, "LEARN");
            {
                static const char* names[] = { "OFF", "LEARN", "FREEZE", "CLEAR" };
                std::snprintf (value, 24, "%s", names[std::clamp (item.sub, 0, 3)]);
            }
            return true;
        case PrismControl::intensity:
            std::snprintf (title, 24, "DEPTH");
            std::snprintf (value, 24, "%+.2f", snapshot.intensity);
            norm = knobNorm (item.control, snapshot.intensity);
            return true;
        case PrismControl::airOn:
            std::snprintf (title, 24, "AIR");
            std::snprintf (value, 24, "%s", snapshot.airOn != 0 ? "ON" : "OFF");
            return true;
        case PrismControl::airHz:
        {
            static const char* names[] = { "2.5k", "5k", "10k", "15k", "20k", "40k" };
            std::snprintf (title, 24, "AIR HZ");
            std::snprintf (value, 24, "%s", names[std::clamp (item.sub, 0, 5)]);
            return true;
        }
        case PrismControl::airGain:
            std::snprintf (title, 24, "AIR");
            formatDb (value, 24, snapshot.airGain);
            norm = knobNorm (item.control, snapshot.airGain);
            return true;
        case PrismControl::chip:
            std::snprintf (title, 24, "%d", index + 1);
            return true;
        default:
            break;
    }

    if (face == 0 && index >= 0 && index < 8)
    {
        const auto& band = snapshot.precision[index];
        switch (item.control)
        {
            case PrismControl::bandOn: std::snprintf (title, 24, "ON"); std::snprintf (value, 24, "%s", band.on ? "ON" : "OFF"); return true;
            case PrismControl::shape: std::snprintf (title, 24, "SHAPE"); std::snprintf (value, 24, "%s", shapeName (band.shape, false)); return true;
            case PrismControl::slope: std::snprintf (title, 24, "SLOPE"); std::snprintf (value, 24, "%d dB/oct", (band.slope + 1) * 12); return true;
            case PrismControl::placement:
            {
                static const char* names[] = { "STEREO", "LEFT", "RIGHT", "MID", "SIDE" };
                std::snprintf (title, 24, "PLACE");
                std::snprintf (value, 24, "%s", names[std::clamp (band.placement, 0, 4)]);
                return true;
            }
            case PrismControl::direction:
            {
                static const char* names[] = { "SIGNED", "ABOVE", "BELOW" };
                std::snprintf (title, 24, "DYNAMICS");
                std::snprintf (value, 24, "%s", names[std::clamp (band.direction, 0, 2)]);
                return true;
            }
            case PrismControl::hz: std::snprintf (title, 24, "FREQ"); formatHz (value, 24, band.hz); norm = knobNorm (item.control, band.hz); return true;
            case PrismControl::q: std::snprintf (title, 24, "Q"); std::snprintf (value, 24, "%.2f", band.q); norm = knobNorm (item.control, band.q); return true;
            case PrismControl::gain: std::snprintf (title, 24, "GAIN"); formatDb (value, 24, band.gain); norm = knobNorm (item.control, band.gain); return true;
            case PrismControl::range: std::snprintf (title, 24, "RANGE"); formatDb (value, 24, band.range); norm = knobNorm (item.control, band.range); return true;
            case PrismControl::threshold: std::snprintf (title, 24, "THRESH"); formatDb (value, 24, band.threshold); norm = knobNorm (item.control, band.threshold); return true;
            case PrismControl::ratio: std::snprintf (title, 24, "RATIO"); std::snprintf (value, 24, "%.1f:1", band.ratio); norm = knobNorm (item.control, band.ratio); return true;
            case PrismControl::knee: std::snprintf (title, 24, "KNEE"); formatDb (value, 24, band.knee); norm = knobNorm (item.control, band.knee); return true;
            case PrismControl::limit: std::snprintf (title, 24, "LIMIT"); formatDb (value, 24, band.limit); norm = knobNorm (item.control, band.limit); return true;
            case PrismControl::attack: std::snprintf (title, 24, "ATTACK"); std::snprintf (value, 24, "%.1f ms", band.attack); norm = knobNorm (item.control, band.attack); return true;
            case PrismControl::release: std::snprintf (title, 24, "RELEASE"); std::snprintf (value, 24, "%.0f ms", band.release); norm = knobNorm (item.control, band.release); return true;
            case PrismControl::node: std::snprintf (title, 8, "%d", index + 1); return true;
            default: break;
        }
    }
    else if (face == 1 && index >= 0 && index < 4)
    {
        const auto& band = snapshot.color[index];
        switch (item.control)
        {
            case PrismControl::bandOn: std::snprintf (title, 24, "ON"); std::snprintf (value, 24, "%s", band.on ? "ON" : "OFF"); return true;
            case PrismControl::shape: std::snprintf (title, 24, "SHAPE"); std::snprintf (value, 24, "%s", shapeName (band.shape, true)); return true;
            case PrismControl::model: std::snprintf (title, 24, "MODEL"); std::snprintf (value, 24, "%s", item.sub != 0 ? "Round" : "Soft"); return true;
            case PrismControl::boost: std::snprintf (title, 24, "BOOST"); formatDb (value, 24, band.boost); norm = knobNorm (item.control, band.boost); return true;
            case PrismControl::cut: std::snprintf (title, 24, "CUT"); formatDb (value, 24, -band.cut); norm = knobNorm (item.control, band.cut); return true;
            case PrismControl::drive: std::snprintf (title, 24, "DRIVE"); formatDb (value, 24, band.drive); norm = knobNorm (item.control, band.drive); return true;
            case PrismControl::mix: std::snprintf (title, 24, "MIX"); std::snprintf (value, 24, "%.0f%%", band.mix * 100.0f); norm = knobNorm (item.control, band.mix); return true;
            case PrismControl::boostHz:
            case PrismControl::cutHz:
            {
                const bool boost = item.control == PrismControl::boostHz;
                const float frequency = boost ? band.boostHz : band.cutHz;
                std::snprintf (title, 24, "Frequency");
                formatHz (value, 24, frequency);
                norm = parameterNorm(frequency,20,22000,1000);
                return true;
            }
            case PrismControl::boostQ:
                std::snprintf (title, 24, "BOOST Q");
                std::snprintf (value, 24, "%.2f", band.boostQ);
                norm = parameterNorm(band.boostQ,.2f,6,1);
                return true;
            case PrismControl::cutQ:
                std::snprintf (title, 24, "CUT Q");
                std::snprintf (value, 24, "%.2f", band.cutQ);
                norm = parameterNorm(band.cutQ,.2f,6,1);
                return true;
            case PrismControl::colorHz:
                std::snprintf (title, 24, "COLOR FREQUENCY");
                formatHz (value, 24, band.colorHz);
                norm = parameterNorm(band.colorHz,20,22000,1000);
                return true;
            case PrismControl::colorQ:
                std::snprintf (title, 24, "COLOR Q");
                std::snprintf (value, 24, "%.2f", band.colorQ);
                norm = parameterNorm(band.colorQ,.2f,8,1);
                return true;
            case PrismControl::node:
            case PrismControl::nodeCut:
                std::snprintf (title, 8, "%d", index + 1);
                return true;
            default: break;
        }
    }
    else if (face == 2 && index >= 0 && index < 4)
    {
        const auto& node = snapshot.spectral[index];
        switch (item.control)
        {
            case PrismControl::bandOn: std::snprintf (title, 24, "ON"); std::snprintf (value, 24, "%s", node.on ? "ON" : "OFF"); return true;
            case PrismControl::algorithm: std::snprintf (title, 24, "MODE"); std::snprintf (value, 24, "%s", algorithmName (node.algorithm)); return true;
            case PrismControl::order: std::snprintf (title, 24, "ORDER"); std::snprintf (value, 24, "%d", node.order + 1); return true;
            case PrismControl::amount: std::snprintf (title, 24, "AMOUNT"); std::snprintf (value, 24, "%.0f%%", node.amount * 100.0f); norm = knobNorm (item.control, node.amount); return true;
            case PrismControl::limit: std::snprintf (title, 24, "LIMIT"); formatDb (value, 24, node.limit); norm = parameterNorm(node.limit,0,12); return true;
            case PrismControl::low: formatHz (title, 24, node.low); return true;
            case PrismControl::high: formatHz (title, 24, node.high); return true;
            case PrismControl::target: std::snprintf (title, 24, "%s",node.algorithm==0?"FLOOR OFFSET":node.algorithm==3?"MASK OFFSET":"TARGET"); formatDb (value, 24, node.target); norm = parameterNorm(node.target,-12,12); return true;
            case PrismControl::recover: std::snprintf (title, 24, "RECOVER"); std::snprintf (value, 24, "%.0f%%", node.recover * 100.0f); norm = knobNorm (item.control, node.recover); return true;
            case PrismControl::curve:
                std::snprintf (title, 24, "%s", std::array { "80 Hz", "453 Hz", "2.56 kHz", "14.48 kHz" }[std::clamp (item.sub, 0, 3)]);
                formatDb (value, 24, node.curve[std::clamp (item.sub, 0, 3)]);
                norm = std::clamp ((node.curve[std::clamp (item.sub, 0, 3)] + 12.0f) / 24.0f, 0.0f, 1.0f);
                return true;
            default: break;
        }
    }
    return false;
}

bool enabledOf (const GuiSnapshot& snapshot, int face, int index)
{
    if (face == 0 && index >= 0 && index < 8)
        return snapshot.precision[index].on != 0;
    if (face == 1 && index >= 0 && index < 4)
        return snapshot.color[index].on != 0;
    if (face == 2 && index >= 0 && index < 4)
        return snapshot.spectral[index].on != 0;
    return false;
}

int selectedOf (const GuiSnapshot& snapshot, int face)
{
    if (face == 0)
        return snapshot.selectedPrecision;
    if (face == 1)
        return snapshot.selectedColor;
    if (face == 2)
        return snapshot.selectedSpectral;
    return -1;
}

void plate (SkCanvas* c,float x,float y,float w,float h,bool lit,SkColor accent)
{
    photonic::key(c,SkRect::MakeXYWH(x,y,w,h),lit,false,accent);
}

void drawTicks (SkCanvas* canvas, float cx, float cy, float inner, float outer, int count, SkColor color)
{
    for (int i = 0; i <= count; ++i)
    {
        const float angle = (-135.0f + (270.0f * (float) i / (float) count)) * 0.0174533f;
        const float s = std::sin (angle);
        const float c = std::cos (angle);
        const bool major = i % 5 == 0;
        line (canvas, cx + s * inner, cy - c * inner, cx + s * (major ? outer + 1.5f : outer), cy - c * (major ? outer + 1.5f : outer),
              major ? kPaper : color, major ? 1.15f : 0.8f);
    }
}

void disc (SkCanvas* canvas, float cx, float cy, float radius, SkColor a, SkColor b)
{
    SkPaint paint;
    paint.setAntiAlias (true);
    const SkPoint axis[] = { { cx - radius, cy - radius }, { cx + radius * 0.6f, cy + radius } };
    const SkColor colors[] = { a, b };
    paint.setShader (SkGradientShader::MakeLinear (axis, colors, nullptr, 2, SkTileMode::kClamp));
    canvas->drawCircle (cx, cy, radius, paint);
}

photonic::Encoder encoderFamily(PrismControl c)
{
    using E=photonic::Encoder;
    switch(c)
    {
        case PrismControl::hz: case PrismControl::boostHz: case PrismControl::cutHz: case PrismControl::colorHz: return E::frequency;
        case PrismControl::gain: case PrismControl::boost: case PrismControl::cut: case PrismControl::range: return E::bipolar;
        case PrismControl::drive: return E::drive;
        case PrismControl::threshold: case PrismControl::ratio: case PrismControl::attack: case PrismControl::release: case PrismControl::knee: return E::dynamics;
        default: return E::trim;
    }
}

SkFont readingFont(const SkFont& fallback)
{
    static thread_local auto mgr=SkFontMgr_New_DirectWrite();
    static thread_local auto mono=mgr?mgr->matchFamilyStyle("Consolas",SkFontStyle()):nullptr;
    SkFont result(fallback);
    if(mono)result.setTypeface(mono);
    return result;
}

struct EncoderControlCell
{
    float centerX,centerY,radius,readY;
};

EncoderControlCell encoderControlCell(const Item& item,int face)
{
    const bool primary=(face==0&&(item.control==PrismControl::hz||item.control==PrismControl::gain||item.control==PrismControl::q))
        ||(face==1&&(item.control==PrismControl::boostHz||item.control==PrismControl::cutHz||item.control==PrismControl::boost||item.control==PrismControl::cut));
    const auto size=primary&&item.h>=94?photonic::EncoderSize::primary:
        item.h>=76?photonic::EncoderSize::standard:photonic::EncoderSize::trim;
    const auto g=photonic::encoderGeometry(size);
    return {item.x+item.w*.5f,item.y+item.h*.49f,std::min(g.radius,item.w*.34f),item.y+item.h-20};
}
void drawKnob (SkCanvas* canvas,const SkFont& small,const Item& item,float norm,const char* title,const char* value,int face,SkColor accent,bool pressed=false)
{
    const auto cell=encoderControlCell(item,face);
    const bool bipolar=item.control==PrismControl::gain||item.control==PrismControl::range
        ||item.control==PrismControl::intensity||item.control==PrismControl::target||item.control==PrismControl::curve;
    text(canvas,small,kInk,title,item.x,item.y+2,item.w,true);
    photonic::encoder(canvas,cell.centerX,cell.centerY,cell.radius,encoderFamily(item.control),norm,accent,bipolar,pressed);
    const auto number=readingFont(small);
    text(canvas,number,accent,value,item.x,cell.readY+2,item.w,true);
    line(canvas,item.x+item.w*.3f,cell.readY+18,item.x+item.w*.7f,cell.readY+18,0xff54616a,.65f);
}
void drawItem (SkCanvas* canvas, const SkFont& body, const SkFont& small, const GuiSnapshot& snapshot, int face, const Item& item)
{
    char title[24] {}, value[24] {};
    float norm = 0.0f;
    if (! describes (snapshot, face, item, title, value, norm))
        return;
    const bool available = controlAvailable (snapshot, face, item.control, item.index);
    const bool cutControl=item.control==PrismControl::cut||item.control==PrismControl::cutHz||item.control==PrismControl::cutQ||item.control==PrismControl::nodeCut;
    const SkColor accent = available ? (cutControl?cutInk:accentFor(face)) : 0xff65717a;
    const auto& press=snapshot.view.pressed;
    const bool pressed=press.face==face&&press.control==int(item.control)&&press.index==item.index&&press.sub==item.sub;
    const bool on = enabledOf (snapshot, face, item.index);
    const bool selected=item.index==selectedOf(snapshot,face)&&(face==2||snapshot.view.drawer>0);

    if (item.control == PrismControl::node || item.control == PrismControl::nodeCut || item.control == PrismControl::low || item.control == PrismControl::high)
    {
        const float cx = item.x + item.w * 0.5f;
        const float cy = item.y + item.h * 0.5f;
        const bool edgeHandle=item.control==PrismControl::low||item.control==PrismControl::high;
        const auto ink=face<2&&snapshot.view.drawer&&!selected?SkColorSetA(accent,100):on||selected?accent:0xff82919c;
        SkPaint pen;pen.setAntiAlias(true);pen.setStyle(SkPaint::kStroke_Style);pen.setStrokeWidth(selected?1.5f:.9f);pen.setColor(ink);
        SkPaint fill;fill.setAntiAlias(true);fill.setColor(photonic::IndustrialDesignTokens::glass);
        if(edgeHandle)
        {
            const float side=item.control==PrismControl::low?1.f:-1.f;
            SkPath cursor;cursor.moveTo(cx,cy-8);cursor.lineTo(cx+side*5,cy-4);cursor.lineTo(cx+side*5,cy+4);cursor.lineTo(cx,cy+8);cursor.close();
            canvas->drawPath(cursor,fill);canvas->drawPath(cursor,pen);
            line(canvas,cx,cy-9,cx,cy+9,ink,1.2f);
            return;
        }
        SkPath reticle;reticle.moveTo(cx,cy-9);reticle.lineTo(cx+9,cy);reticle.lineTo(cx,cy+9);reticle.lineTo(cx-9,cy);reticle.close();
        if(selected)
        {
            fill.setColor(SkColorSetA(accent,35));canvas->drawCircle(cx,cy,13,fill);
            fill.setColor(photonic::IndustrialDesignTokens::glass);canvas->drawCircle(cx,cy,8,fill);
            canvas->drawCircle(cx,cy,8,pen);
        }
        else{canvas->drawPath(reticle,fill);canvas->drawPath(reticle,pen);}
        if(selected)
        {
            line(canvas,cx-14,cy,cx-10,cy,ink,1.1f);line(canvas,cx+10,cy,cx+14,cy,ink,1.1f);
            line(canvas,cx,cy-14,cx,cy-10,ink,1.1f);line(canvas,cx,cy+10,cx,cy+14,ink,1.1f);
        }
        fill.setColor(ink);canvas->drawCircle(cx,cy,2,fill);
        char id[8];std::snprintf(id,sizeof id,"%d",item.index+1);
        const float hz=face==0?snapshot.precision[item.index].hz:
            item.control==PrismControl::nodeCut?snapshot.color[item.index].cutHz:snapshot.color[item.index].boostHz;
        if(on||selected)text(canvas,small,ink,id,hz>15000?cx-23:cx+10,cy-11,17,true);
        return;
    }
    if (item.control == PrismControl::chip)
    {
        photonic::key(canvas,SkRect::MakeXYWH(item.x,item.y,item.w,item.h),selected,pressed,accent);
        photonic::led(canvas,item.x+8,item.y+9,accent,on,2.2f);
        if(face<2&&item.h<50)
        {
            char label[28],freq[24];
            const float hz=face==0?snapshot.precision[item.index].hz:snapshot.color[item.index].boostHz;
            formatHz(freq,sizeof freq,hz);
            std::snprintf(label,sizeof label,"Band %02d",item.index+1);
            text(canvas,small,on?kInk:kMuted,label,item.x+6,item.y+5,item.w-8,true);
            text(canvas,small,on?accent:kMuted,freq,item.x,item.y+23,item.w,true);
            return;
        }
        char name[32], f[32], second[32];
        if (face == 0)
        {
            const auto& band = snapshot.precision[item.index];
            const char* shapes[] {"Bell","L shelf","H shelf","L cut","H cut","Notch","BP"};
            const char* channels[] {"ST","L","R","M","S"};
            std::snprintf(name,sizeof name,"%02d %s",item.index+1,shapes[std::clamp(band.shape,0,6)]);
            formatHz(f,sizeof f,band.hz);
            if(band.shape<=2) std::snprintf(second,sizeof second,"%+.1f dB",band.gain);
            else if(band.shape==3||band.shape==4) std::snprintf(second,sizeof second,"%d dB/oct",12*(band.slope+1));
            else std::snprintf(second,sizeof second,"Q %.2f",band.q);
            SkFont tiny(small); tiny.setSize(item.w<70 ? 9 : 11);
            text(canvas,tiny,kInk,name,item.x,item.y+8,item.w,true);
            text(canvas,tiny,kInk,f,item.x,item.y+23,item.w,true);
            text(canvas,tiny,accent,second,item.x,item.y+36,item.w,true);
            char status[20];
            std::snprintf(status,sizeof status,"%s  %s",channels[std::clamp(band.placement,0,4)],
                on && band.shape<=2 && dynamicBand(band) ? "DYN" : on ? "ON" : "OFF");
            text(canvas,tiny,kMuted,status,item.x,item.y+52,item.w,true);
        }
        else if (face == 1)
        {
            const auto& band = snapshot.color[item.index];
            std::snprintf(name,sizeof name,"%02d %s",item.index+1,shapeName(band.shape,true));
            formatHz(f,sizeof f,band.boostHz); formatHz(second,sizeof second,band.cutHz);
            text(canvas,small,kInk,name,item.x,item.y+7,item.w,true);
            char pair[80]; std::snprintf(pair,sizeof pair,"+ %s",f);
            text(canvas,small,peach,pair,item.x,item.y+24,item.w,true);
            std::snprintf(pair,sizeof pair,"- %s",second);
            text(canvas,small,cutInk,pair,item.x,item.y+40,item.w,true);
        }
        else text(canvas,small,kInk,title,item.x,item.y+5,item.w,true);
        return;
    }
    if(item.control==PrismControl::amount)
    {
        const float x=item.x+4,y=item.y+item.h-10,w=item.w-8;
        photonic::panel(canvas,SkRect::MakeXYWH(x,y,w,10),photonic::Material::glass);
        const int count=10;
        const float pitch=(w-6)/count;
        for(int k=0;k<count;++k)
        {
            const bool enabled=k<float(count)*norm;
            fillRect(canvas,x+3+k*pitch,y+3,pitch-1.5f,4,enabled&&on?accent:0xff3e4b55,.8f);
        }
        char pct[24];std::snprintf(pct,sizeof pct,"Amount %.0f%%",norm*100);
        text(canvas,small,kInk,pct,item.x,item.y-4,item.w,true);
        return;
    }
    if(face==2 && item.control==PrismControl::limit)
    {
        photonic::encoder(canvas,item.x+13,item.y+14,12,photonic::Encoder::trim,norm,accent,false,pressed);
        text(canvas,small,kInk,"Limit",item.x+28,item.y+1,item.w-28,false);
        char reading[24];std::snprintf(reading,sizeof reading,"%.1f dB",snapshot.spectral[item.index].limit);
        text(canvas,small,accent,reading,item.x+28,item.y+15,item.w-28,false);
        return;
    }

    const bool knob = item.control == PrismControl::inputGain || item.control == PrismControl::outputGain
                   || item.control == PrismControl::intensity || item.control == PrismControl::airGain
                   || item.control == PrismControl::hz || item.control == PrismControl::q
                   || item.control == PrismControl::gain || item.control == PrismControl::range
                   || item.control == PrismControl::threshold || item.control == PrismControl::ratio
                   || item.control == PrismControl::knee || item.control == PrismControl::limit
                   || item.control == PrismControl::attack || item.control == PrismControl::release
                   || item.control == PrismControl::boost || item.control == PrismControl::cut
                   || item.control == PrismControl::drive || item.control == PrismControl::mix
                   || item.control == PrismControl::target || item.control == PrismControl::recover
                   || item.control == PrismControl::curve
                   || item.control == PrismControl::boostQ || item.control == PrismControl::cutQ
                   || item.control == PrismControl::boostHz || item.control == PrismControl::cutHz
                   || item.control == PrismControl::colorHz || item.control == PrismControl::colorQ;
    if (knob)
    {
        if (face != 2 && item.h >= 65.0f)
        {
            drawKnob (canvas, small, item, norm, title, value, face, accent,pressed);
            return;
        }
        const bool colorDesk = face == 1 && (item.control == PrismControl::drive || item.control == PrismControl::mix
                            || item.control == PrismControl::colorHz || item.control == PrismControl::colorQ);
        const SkColor ink = available ? instrumentPaper : kMuted;
        if(item.quick)
        {
            SkFont tiny(small);tiny.setSize(10.f);
            text(canvas,tiny,kMuted,title,item.x,item.y,item.w,true);
            text(canvas,readingFont(small),accent,value,item.x,item.y+12,item.w,true);
            const float y=item.y+29;
            fillRect(canvas,item.x+5,y,item.w-10,3,0xff233441,1);
            const float mark=item.x+5+(item.w-10)*std::clamp(norm,0.f,1.f);
            photonic::led(canvas,mark,y+1,accent,available,1.5f);
            return;
        }
        const bool compact = item.h < 38.0f;
        text (canvas, small, ink, title, item.x + 4.0f, item.y + 2.0f, item.w - 8.0f, false);
        const float valueX = compact ? item.x + item.w - 55.0f : item.x + 4.0f;
        text (canvas, body, ink, value, valueX, item.y + (compact ? 1.0f : 16.0f), 53.0f, false);
        const float left = item.x + 5.0f, right = item.x + item.w - 5.0f;
        const float rail = item.y + item.h - 6.0f;
        const float mark = std::lerp (left, right, std::clamp (norm, 0.0f, 1.0f));
        const float start = item.control == PrismControl::gain || item.control == PrismControl::range
                         || item.control == PrismControl::intensity || item.control == PrismControl::curve
                         ? (left + right) * 0.5f : left;
        fillRect(canvas,left,rail-3,right-left,6,0xff111a22,2);
        line(canvas,left,rail+3,right,rail+3,0xff576572,.65f);
        line(canvas,std::min(start,mark),rail,std::max(start,mark),rail,colorDesk?peach:accent,1.6f);
        photonic::led(canvas,mark,rail,accent,available,2.2f);
        return;
    }

    const bool segment = item.control == PrismControl::learn || item.control == PrismControl::airHz || item.control == PrismControl::model;
    if (segment)
    {
        const bool selectedSegment = item.sub == (item.control == PrismControl::learn ? snapshot.learn
            : item.control == PrismControl::airHz ? snapshot.airHz : snapshot.color[item.index].model);
        const auto tint = item.control == PrismControl::airHz ? sun : item.control == PrismControl::model ? peach : lilac;
        photonic::key(canvas,SkRect::MakeXYWH(item.x,item.y,item.w,item.h),selectedSegment,pressed,tint);
        text (canvas, small, selectedSegment ? tint : kInk, value, item.x, item.y + 5, item.w, true);
        return;
    }
    const bool lime = false;
    const bool lamp = (item.control == PrismControl::bandOn && on) || (item.control == PrismControl::airOn && snapshot.airOn != 0) || lime;
    photonic::key(canvas,SkRect::MakeXYWH(item.x,item.y,item.w,item.h),lamp,pressed,accent);
    if (item.control == PrismControl::bandOn || item.control == PrismControl::airOn || item.control == PrismControl::bypass)
    {
        photonic::led(canvas,item.x+9,item.y+item.h*.5f,accent,lamp,2.2f);
    }
    if(face==2 && item.control==PrismControl::algorithm)
    {
        photonic::algorithmGlyph(canvas,SkRect::MakeXYWH(item.x+6,item.y+6,24,item.h-11),snapshot.spectral[item.index].algorithm,accent);
        text(canvas,small,kInk,value,item.x+32,item.y+5,item.w-35,true);
        return;
    }
    if (item.control == PrismControl::order) { char order[24]; std::snprintf(order,sizeof order,"Order %d",snapshot.spectral[item.index].order+1); text(canvas,small,available?kInk:kMuted,order,item.x,item.y+2,item.w,true); }
    else text (canvas, small, available ? kInk : kMuted, value[0] != 0 ? value : title, item.x, item.y + 6.0f, item.w, true);
}

void drawGraph (SkCanvas* canvas, const SkFont& small, SkColor curveColor, const std::vector<float>& db, const char* caption, FaceGraph graph)
{
    drawStanding (canvas, graph.x, graph.y, graph.w, graph.h, true, SkColorSetARGB (255, 252, 250, 242));
    const float marks[] = { 100.0f, 1000.0f, 10000.0f };
    const char* labels[] = { "100", "1k", "10k" };
    for (int i = 0; i < 3; ++i)
    {
        const float x = prismHzToX (marks[i], graph.x, graph.w);
        line (canvas, x, graph.y + 8, x, graph.y + graph.h - 18, kRule, 1.15f);
        text (canvas, small, kInk, labels[i], x - 18, graph.y + graph.h - 16, 36, true);
    }
    for (float mark : { -12.0f, 0.0f, 12.0f })
    {
        const float y = prismDbToY (mark, graph.y, graph.h);
        line (canvas, graph.x + 8, y, graph.x + graph.w - 8, y, mark == 0.0f ? kInk : kRule, mark == 0.0f ? 1.4f : 1.05f);
    }
    if (db.size() > 1)
    {
        SkPath path;
        for (size_t i = 0; i < db.size(); ++i)
        {
            const float t = (float) i / (float) (db.size() - 1);
            const float hz = 20.0f * std::pow (1100.0f, t);
            const float x = prismHzToX (hz, graph.x, graph.w);
            const float y = std::clamp (prismDbToY (db[i], graph.y, graph.h), graph.y, graph.y + graph.h);
            if (i == 0)
                path.moveTo (x, y);
            else
                path.lineTo (x, y);
        }
        SkPaint paint;
        paint.setAntiAlias (true);
        paint.setStyle (SkPaint::kStroke_Style);
        paint.setStrokeWidth (2.6f);
        paint.setStrokeCap (SkPaint::kRound_Cap);
        paint.setStrokeJoin (SkPaint::kRound_Join);
        paint.setColor (kInk);
        (void) curveColor;
        canvas->save();
        canvas->clipRect (SkRect::MakeXYWH (graph.x + 1, graph.y + 1, graph.w - 2, graph.h - 2));
        canvas->drawPath (path, paint);
        canvas->restore();
    }
    text (canvas, small, kInk, caption, graph.x + 10, graph.y + 8, 220, false);
}

void etchPad (SkCanvas* canvas, float x, float y, SkColor color)
{
    fillRect (canvas, x - 2.6f, y - 2.6f, 5.2f, 5.2f, color, 0);
    fillRect (canvas, x - 1.1f, y - 1.1f, 2.2f, 2.2f, kPaper, 0);
}

void etchRun (SkCanvas* canvas, float x0, float y0, float x1, float y1, SkColor color)
{
    line (canvas, x0, y0, x1, y1, color, 1.25f);
    etchPad (canvas, x0, y0, color);
    etchPad (canvas, x1, y1, color);
}

void drawChassis (SkCanvas* canvas, int face, float width, float height)
{
    const SkColor copper = SkColorSetARGB (190, 150, 112, 72);
    if (face < 3)
    {
        SkPaint cut;
        cut.setAntiAlias (true);
        cut.setColor (SkColorSetARGB (255, 7, 8, 9));
        auto corner = [&] (float x, float y, float sx, float sy)
        {
            SkPath path;
            path.moveTo (x, y);
            path.lineTo (x + sx * 26.0f, y);
            path.lineTo (x, y + sy * 26.0f);
            path.close();
            canvas->drawPath (path, cut);
            line (canvas, x + sx * 26.0f, y, x, y + sy * 26.0f, SkColorSetARGB (255, 150, 154, 150), 1.15f);
        };
        corner (0, 0, 1, 1);
        corner (width, 0, -1, 1);
        corner (0, height, 1, -1);
        corner (width, height, -1, -1);
        if (face == 0)
        {
            etchRun (canvas, 40, 56, 748, 56, copper);
            etchRun (canvas, 748, 56, 748, 540, copper);
            etchRun (canvas, 40, 540, 1160, 540, copper);
        }
        else if (face == 1)
        {
            etchRun (canvas, 40, 56, 1160, 56, copper);
            for (int bay = 0; bay < 4; ++bay)
                etchRun (canvas, 48.0f + (float) bay * 289.0f, 56, 48.0f + (float) bay * 289.0f, 228, copper);
        }
        else
        {
            etchRun (canvas, 40, 56, 1160, 56, copper);
            for (int column = 0; column < 4; ++column)
            {
                const float x = spectralColumn (column) + 128.0f;
                etchRun (canvas, x, 56, x, spectralRow (column) - 14.0f, copper);
            }
        }
        return;
    }

    canvas->save();
    SkPath clip;
    clip.moveTo (360, 78);
    clip.lineTo (642, 642);
    clip.lineTo (78, 642);
    clip.close();
    canvas->clipPath (clip, true);
    SkPaint inset;
    inset.setAntiAlias (true);
    inset.setStyle (SkPaint::kStroke_Style);
    inset.setStrokeWidth (1.25f);
    inset.setColor (SkColorSetARGB (170, 132, 136, 132));
    SkPath inner;
    inner.moveTo (360, 148);
    inner.lineTo (548, 588);
    inner.lineTo (172, 588);
    inner.close();
    canvas->drawPath (inner, inset);
    etchRun (canvas, 360, 188, 360, 430, copper);
    etchRun (canvas, 360, 430, 214, 568, copper);
    etchRun (canvas, 360, 430, 506, 568, copper);
    canvas->restore();
}

void drawFaceBackground (SkCanvas* canvas, int face, float width, float height)
{
    SkColor base = SkColorSetARGB (255, 27, 29, 31);
    if (face == 1)
        base = SkColorSetARGB (255, 32, 28, 25);
    else if (face == 2)
        base = SkColorSetARGB (255, 24, 23, 28);
    SkPaint paint;
    paint.setAntiAlias (true);
    paint.setColor (base);
    canvas->drawRect (SkRect::MakeWH (width, height), paint);
    const SkPoint sheen[] = { { 0, 0 }, { 0, height } };
    const SkColor sheenColor[] = { SkColorSetARGB (28, 255, 255, 255), SkColorSetARGB (0, 0, 0, 0), SkColorSetARGB (55, 0, 0, 0) };
    const float sheenPos[] = { 0.0f, 0.42f, 1.0f };
    paint.setShader (SkGradientShader::MakeLinear (sheen, sheenColor, sheenPos, 3, SkTileMode::kClamp));
    canvas->drawRect (SkRect::MakeWH (width, height), paint);
    paint.setShader (nullptr);
    if (face < 3)
    {
        // Machined rim, recessed gasket, and anodized seam on the shared chassis.
        const SkColor accent = accentFor (face);
        strokeRect (canvas, 3, 3, width - 6, height - 6, SkColorSetARGB (255, 86, 90, 95), 6);
        strokeRect (canvas, 9, 9, width - 18, height - 18, SkColorSetARGB (255, 12, 13, 15), 4);
        strokeRect (canvas, 14, 14, width - 28, height - 28, SkColorSetARGB (150, 79, 82, 85), 3);
        fillRect (canvas, 18, 17, width - 36, 3, SkColorSetA (accent, 192), 1);
        line (canvas, 20, height - 11, width - 20, height - 11, kLine, 1);
        for (const float x : { 10.0f, width - 10.0f })
            for (const float y : { 28.0f, height - 29.0f })
            {
                paint.setColor (SkColorSetARGB (255, 10, 11, 12));
                canvas->drawCircle (x, y, 4.0f, paint);
                paint.setColor (SkColorSetARGB (255, 118, 122, 128));
                canvas->drawCircle (x, y, 2.7f, paint);
                line (canvas, x - 1.7f, y + 0.8f, x + 1.7f, y - 0.8f, kFill, 0.9f);
            }
    }
    drawChassis (canvas, face, width, height);
}

int capOrientation (float yaw)
{
    const auto mesh = PrismMesh::make();
    int closest = 0;
    float similarity = -2.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float aligned = std::cos (yaw - mesh.frontYaw (i));
        if (aligned > similarity)
        {
            closest = i;
            similarity = aligned;
        }
    }
    return closest;
}

void facePixel (int corners, float u, float v, float& x, float& y, int face, int front)
{
    if (corners == 4)
    {
        x = u * kSideW;
        y = v * kSideH;
        return;
    }
    const float weight[] { 1.0f - u - v, u, v };
    // Command's vertex order is {0,1,2}; Foundation's is {0,2,1}.
    const auto index = [face] (int vertex) { return face == 3 ? vertex : (3 - vertex) % 3; };
    const auto left = weight[index (front)];
    const auto right = weight[index ((front + 1) % 3)];
    const auto tip = weight[index ((front + 2) % 3)];
    x = 78.0f * left + (kCap - 78.0f) * right + (kCap * 0.5f) * tip;
    const float edge = face == 3 ? kCap - 78.0f : 78.0f;
    y = edge * (left + right) + (kCap - edge) * tip;
}

GuiSnapshot withoutMeters (GuiSnapshot snapshot)
{
    snapshot.inL = snapshot.inR = snapshot.outL = snapshot.outR = 0.0f;
    snapshot.steerX = snapshot.steerY = 0.0f;
    return snapshot;
}

}

struct PrismRenderState
{
    sk_sp<SkFontMgr> fonts;
    sk_sp<SkTypeface> typeface;
    SkFont title, body, small;
    sk_sp<SkSurface> faces[5];
    sk_sp<SkImage> images[5];
    sk_sp<SkSurface> frame;
    sk_sp<SkImage> chassis;
    float chassisScale=0;
    GuiSnapshot cachedContent {};
    GuiSnapshot cachedFull {};
    bool haveCache = false;
};

struct SuppliedCurves
{
    const float* precision = nullptr;
    int precisionCount = 0;
    const float* color = nullptr;
    int colorCount = 0;
};

thread_local SuppliedCurves supplied;

std::vector<float> suppliedCurve (const float* data, int count)
{
    if (data == nullptr || count <= 1)
        return {};
    return std::vector<float> (data, data + count);
}

namespace
{
void ensureFont (PrismRenderState& state)
{
    if (state.typeface != nullptr)
        return;
    state.fonts = SkFontMgr_New_DirectWrite();
    HMODULE module = nullptr;
    GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        reinterpret_cast<LPCWSTR> (&ensureFont), &module);
    if (state.fonts != nullptr && module != nullptr)
    {
        const auto resource = FindResourceW (module, MAKEINTRESOURCEW (101), MAKEINTRESOURCEW (10));
        if (resource != nullptr)
            if (const auto* bytes = LockResource (LoadResource (module, resource)))
                state.typeface = state.fonts->makeFromData (SkData::MakeWithoutCopy (bytes, SizeofResource (module, resource)));
    }
    if (state.typeface == nullptr && state.fonts != nullptr)
        state.typeface = state.fonts->matchFamilyStyle ("Segoe UI", SkFontStyle());
    const SkFontArguments::VariationPosition::Coordinate weight { SkSetFourByteTag ('w','g','h','t'), 600.0f };
    const auto semibold = state.typeface != nullptr
        ? state.typeface->makeClone (SkFontArguments().setVariationDesignPosition ({ &weight, 1 }))
        : nullptr;
    state.title = SkFont (semibold != nullptr ? semibold : state.typeface, 19.0f);
    state.body = SkFont (state.typeface, 13.5f);
    state.small = SkFont (state.typeface, 12.0f);
    for (auto* font : { &state.title, &state.body, &state.small })
    {
        font->setEdging (SkFont::Edging::kAntiAlias);
        font->setHinting (SkFontHinting::kNormal);
        font->setBaselineSnap (true);
    }
}

void drawEmblem (SkCanvas* canvas, float cx, float cy, int selected, float depress)
{
    const SkPoint rim[] { { cx, cy - 35 }, { cx - 39, cy + 25 }, { cx + 39, cy + 25 } };
    const SkPoint hub { cx, cy + 5 };
    for (int side = 0; side < 3; ++side)
    {
        auto pull = [&] (SkPoint point)
        {
            if (side != selected || depress <= 0.0f)
                return point;
            return SkPoint { point.x() + (hub.x() - point.x()) * depress, point.y() + (hub.y() - point.y()) * depress };
        };
        const SkPoint a = pull (rim[side]);
        const SkPoint b = pull (rim[(side + 1) % 3]);
        const SkPoint insetA { a.x() * 0.84f + hub.x() * 0.16f, a.y() * 0.84f + hub.y() * 0.16f };
        const SkPoint insetB { b.x() * 0.84f + hub.x() * 0.16f, b.y() * 0.84f + hub.y() * 0.16f };
        SkPath segment;
        segment.moveTo (a);
        segment.lineTo (b);
        segment.lineTo (insetB.x() * 0.64f + hub.x() * 0.36f, insetB.y() * 0.64f + hub.y() * 0.36f);
        segment.lineTo (insetA.x() * 0.64f + hub.x() * 0.36f, insetA.y() * 0.64f + hub.y() * 0.36f);
        segment.close();
        SkPaint metal;
        metal.setAntiAlias (true);
        const int sink = side == selected ? (int) (depress * 40.0f) : 0;
        const SkColor ends[] { SkColorSetARGB (255, 205 - side * 26 - sink, 213 - side * 24 - sink, 215 - side * 20 - sink),
                               SkColorSetARGB (255, 43, 50, 55) };
        const SkPoint axis[] { { (a.x() + b.x()) * 0.5f, (a.y() + b.y()) * 0.5f }, hub };
        metal.setShader (SkGradientShader::MakeLinear (axis, ends, nullptr, 2, SkTileMode::kClamp));
        canvas->drawPath (segment, metal);
    }
    SkPaint lamp;
    lamp.setAntiAlias (true);
    const SkColor lamps[] = { kIce, kAmber, kViolet };
    const float lx[] = { cx - 14, cx, cx + 14 };
    const float ly[] = { cy + 8, cy - 8, cy + 8 };
    for (int i = 0; i < 3; ++i)
    {
        lamp.setColor (i == selected ? lamps[i] : kLine);
        canvas->drawCircle (lx[i], ly[i], 2.2f, lamp);
    }
}

void drawBearing (SkCanvas* canvas, float cx, float cy, float turn, float alpha)
{
    SkPaint ring;
    ring.setAntiAlias (true);
    ring.setStyle (SkPaint::kStroke_Style);
    ring.setStrokeWidth (1.7f);
    ring.setColor (SkColorSetARGB ((int) (40 + 160 * alpha), 176, 180, 176));
    canvas->save();
    canvas->rotate (turn, cx, cy);
    canvas->drawCircle (cx, cy, 46, ring);
    for (int i = 0; i < 12; ++i)
    {
        const float a = (float) i / 12.0f * 6.2831853f;
        line (canvas, cx + std::sin (a) * 42.0f, cy - std::cos (a) * 42.0f,
              cx + std::sin (a) * 49.0f, cy - std::cos (a) * 49.0f,
              SkColorSetARGB ((int) (80 + 140 * alpha), 196, 198, 194), 1.3f);
    }
    canvas->restore();
    ring.setStrokeWidth (1.3f);
    ring.setColor (SkColorSetARGB ((int) (30 + 140 * alpha), 118, 188, 198));
    canvas->save();
    canvas->rotate (-turn * 1.35f, cx, cy);
    canvas->drawCircle (cx, cy, 36, ring);
    canvas->restore();
}

void drawCommandMachine (SkCanvas* canvas, const GuiSnapshot& snapshot)
{
    const int stage = std::clamp (snapshot.mechanismStage, 0, 7);
    const float phase = std::clamp (snapshot.mechanismPhase, 0.0f, 1.0f);
    const int selected = std::clamp (stage == 0 ? snapshot.engine : snapshot.mechanismTarget, 0, 2);
    const float cx = 360.0f, cy = 268.0f;
    float depress = 0.0f;
    if (stage == 1)
        depress = 0.22f * phase;
    else if (stage >= 2 && stage <= 6)
        depress = 0.16f;
    else if (stage == 7)
        depress = 0.16f * (1.0f - phase);

    const float spin = stage == 3 ? phase * 360.0f : 0.0f;
    const float cut = stage == 4 ? phase * 26.0f : 0.0f;
    const bool bearing = stage == 5 || stage == 6 || stage == 7;
    float turn = 0.0f;
    float bearingAlpha = 0.0f;
    if (stage == 5)
    {
        turn = phase * 210.0f;
        bearingAlpha = phase;
    }
    else if (stage == 6)
    {
        turn = 210.0f + phase * 24.0f;
        bearingAlpha = 1.0f;
    }
    else if (stage == 7)
    {
        turn = 234.0f * (1.0f - phase);
        bearingAlpha = 1.0f - phase;
    }

    if (bearing)
        drawBearing (canvas, cx, cy + cut, turn, bearingAlpha);

    if (stage == 4)
    {
        fillRect (canvas, cx - 48, cy + 16, 96, 7, SkColorSetARGB (255, 6, 7, 8), 1);
        line (canvas, cx - 48, cy + 19, cx + 48, cy + 19, SkColorSetARGB (255, 230, 236, 234), 1.2f);
    }

    canvas->save();
    canvas->translate (0, cut);
    canvas->rotate (spin, cx, cy);
    drawEmblem (canvas, cx, cy, selected, depress);
    canvas->restore();

    if (stage == 7)
    {
        const float width = 18.0f + 54.0f * phase;
        fillRect (canvas, cx - width * 0.5f, cy + 30, width, 3, SkColorSetARGB (255, 214, 216, 214), 0);
    }

    const float travel = stage < 2 ? 0.0f : (stage == 2 ? phase : 1.0f);
    const float plateX = 224.0f + (float) selected * 92.0f + 44.0f;
    const SkColor tint = accentFor (selected);
    const SkPoint route[] = { { cx, cy + 36.0f }, { plateX, 470.0f }, { plateX, 500.0f } };
    line (canvas, route[0].x(), route[0].y(), route[1].x(), route[1].y(), SkColorSetA (tint, 70), 1.2f);
    line (canvas, route[1].x(), route[1].y(), route[2].x(), route[2].y(), SkColorSetA (tint, 70), 1.2f);
    if (travel > 0.0f)
    {
        const float span = 170.0f + 30.0f;
        const float along = travel * span;
        float headX = plateX;
        float headY = 500.0f;
        if (along < 170.0f)
        {
            const float t = along / 170.0f;
            headX = cx + (plateX - cx) * t;
            headY = (cy + 36.0f) + (470.0f - (cy + 36.0f)) * t;
            line (canvas, cx, cy + 36.0f, headX, headY, tint, 2.0f);
        }
        else
        {
            line (canvas, cx, cy + 36.0f, plateX, 470.0f, tint, 2.0f);
            headY = 470.0f + (along - 170.0f);
            line (canvas, plateX, 470.0f, plateX, headY, tint, 2.0f);
        }
        SkPaint headPaint;
        headPaint.setAntiAlias (true);
        headPaint.setColor (SK_ColorWHITE);
        canvas->drawCircle (headX, headY, 2.6f, headPaint);
    }
}

void paintFace (PrismRenderState& state, int face, const GuiSnapshot& snapshot)
{
    const float width = face < 3 ? kSideW : kCap;
    const float height = face < 3 ? kSideH : kCap;
    const auto info = SkImageInfo::Make ((int) width, (int) height, kRGBA_8888_SkColorType, kPremul_SkAlphaType);
    if (state.faces[face] == nullptr || state.faces[face]->width() != (int) width)
        state.faces[face] = SkSurfaces::Raster (info);
    SkCanvas* canvas = state.faces[face]->getCanvas();
    canvas->clear (SkColorSetARGB (255, 16, 18, 21));
    drawFaceBackground (canvas, face, width, height);
    const SkColor accent = accentFor (face);
    if (face == 0)
    {
        text (canvas, state.title, kPaper, "PRECISION", 28, 18, 300, false);
        text (canvas, state.small, kMuted, "MEASUREMENT", 250, 28, 180, false);
        fillRect (canvas, 430, 32, 18, 3, accent, 0);
        bool dynamic = false;
        for (const auto& band : snapshot.precision)
            dynamic = dynamic || dynamicBand (band);
        drawGraph (canvas, state.small, accent, suppliedCurve (supplied.precision, supplied.precisionCount), dynamic ? "RESTING CURVE" : "STATIC GAIN", graphRect (face));
    }
    else if (face == 1)
    {
        text (canvas, state.title, kPaper, "COLOR", 28, 18, 300, false);
        text (canvas, state.small, kMuted, "BOOST    CUT", 180, 28, 220, false);
        fillRect (canvas, 400, 32, 18, 3, accent, 0);
        for (int bay = 1; bay < 4; ++bay)
            line (canvas, 14.0f + float (bay) * 289.0f, 240, 14.0f + float (bay) * 289.0f, 535, SkColorSetARGB (255, 48, 42, 36), 1.0f);
        drawGraph (canvas, state.small, accent, suppliedCurve (supplied.color, supplied.colorCount), "LINEAR CONTOUR", graphRect (face));
    }
    else if (face == 2)
    {
        text (canvas, state.title, kPaper, "SPECTRAL", 28, 18, 300, false);
        text (canvas, state.small, kMuted, "COMPUTATION", 250, 28, 180, false);
        fillRect (canvas, 450, 32, 18, 3, accent, 0);
        for (int i = 0; i < 4; ++i)
        {
            const float y = spectralRow (i);
            const float x = spectralColumn (i) - 8.0f;
            fillRect (canvas, x, y - 10, 286, 470, SkColorSetARGB (255, 12, 12, 14), 2);
            strokeRect (canvas, x, y - 10, 286, 470, i == snapshot.selectedSpectral ? SkColorSetARGB (180, 90, 78, 110) : kLine, 2);
            line (canvas, x + 8, y + 210, x + 262, y + 210, kLine, 1);
        }
    }
    else if (face == 3)
    {
        static const char* names[] = { "PRECISION", "COLOR", "SPECTRAL" };
        drawCommandMachine (canvas, snapshot);
        text (canvas, state.small, kMuted, "COMMAND", 250, 300, 220, true);
        text (canvas, state.title, kPaper, names[std::clamp (snapshot.engine, 0, 2)], 230, 336, 260, true);
        constexpr const char* labels[] = { "PRECISION", "COLOR", "SPECTRAL" };
        for (int i = 0; i < 3; ++i)
        {
            const float x = 224.0f + i * 92.0f;
            const float cx = x + 44.0f;
            const auto lit = i == snapshot.engine;
            const auto tint = lit ? accentFor (i) : kMuted;
            line (canvas, cx, 550, cx, 562, tint, 1.5f);
            line (canvas, cx, 562, 360, 585, tint, 1.5f);
            plate (canvas, x, 502, 88, 43, lit, tint);
            text (canvas, state.small, lit ? kPaper : kMuted, labels[i], x, 514, 88, true);
        }

    }
    else
    {
        text (canvas, state.small, kMuted, "SIGNAL", 250, 119, 220, true);
        const float peaks[4] = { snapshot.inL, snapshot.inR, snapshot.outL, snapshot.outR };
        const char* meterTitle[] = { "IN L", "IN R", "OUT L", "OUT R" };
        for (int i = 0; i < 4; ++i)
        {
            const float x = 251.0f + (float) i * 65.0f;
            fillRect (canvas, x, 322, 10, 64, kFill, 1);
            float amount = 0.0f;
            if (peaks[i] > 1.0e-5f)
                amount = std::clamp ((20.0f * std::log10 (peaks[i]) + 48.0f) / 48.0f, 0.0f, 1.0f);
            if (amount > 0.0f)
                fillRect (canvas, x, 322 + 64.0f * (1.0f - amount), 10, 64.0f * amount, i < 2 ? SkColorSetARGB (180, 118, 188, 198) : SkColorSetARGB (180, 186, 132, 74), 1);
            text (canvas, state.small, kMuted, meterTitle[i], x - 18, 382, 52, true);
        }
        char lineText[96];
        const double rate = snapshot.sampleRate;
        const double ms = rate > 0.0 ? snapshot.latency * 1000.0 / rate : 0.0;
        std::snprintf (lineText, sizeof lineText, "%s  %d SMP  %.1f MS  %.1f KHZ",
                       snapshot.channels <= 1 ? "MONO" : "STEREO", snapshot.latency, ms, rate / 1000.0);
        text (canvas, state.small, kPaper, lineText, 175, 424, 370, true);
        text (canvas, state.small, snapshot.phaseEffective != 0 ? kIce : kMuted, phaseCaption (snapshot), 200, 444, 320, true);
    }

    std::vector<Item> items;
    collect (snapshot, face, items);
    for (const auto& item : items)
        if (item.control != PrismControl::selectEngine)
            drawItem (canvas, state.body, state.small, snapshot, face, item);
    state.images[face] = state.faces[face]->makeImageSnapshot();
}

void blitFace (SkCanvas* canvas, const sk_sp<SkImage>& image, const ProjectedFace& face, int front)
{
    if (image == nullptr)
        return;
    SkPath outline;
    outline.moveTo (face.screenX[0], face.screenY[0]);
    for (int corner = 1; corner < face.corners; ++corner)
        outline.lineTo (face.screenX[corner], face.screenY[corner]);
    outline.close();

    canvas->save();
    canvas->clipPath (outline, true);
    if (face.corners == 4)
    {
        const SkPoint source[] = { { 0, 0 }, { (SkScalar) image->width(), 0 },
                                    { (SkScalar) image->width(), (SkScalar) image->height() }, { 0, (SkScalar) image->height() } };
        SkPoint destination[4];
        for (int corner = 0; corner < 4; ++corner)
            destination[corner] = { face.screenX[corner], face.screenY[corner] };
        SkMatrix matrix;
        if (matrix.setPolyToPoly (source, destination, 4))
        {
            canvas->save();
            canvas->concat (matrix);
            canvas->drawImage (image.get(), 0, 0, SkSamplingOptions (SkFilterMode::kLinear));
            canvas->restore();
        }
    }
    else
    {
        SkPoint position[3], tex[3];
        const float baryU[3] = { 0, 1, 0 };
        const float baryV[3] = { 0, 0, 1 };
        for (int corner = 0; corner < 3; ++corner)
        {
            position[corner] = { face.screenX[corner], face.screenY[corner] };
            float x = 0, y = 0;
            facePixel (3, baryU[corner], baryV[corner], x, y, (int) face.id, front);
            tex[corner] = { x, y };
        }
        const auto vertices = SkVertices::MakeCopy (SkVertices::kTriangles_VertexMode, 3, position, tex, nullptr);
        SkPaint paint;
        paint.setAntiAlias (true);
        paint.setShader (image->makeShader (SkSamplingOptions (SkFilterMode::kLinear), SkMatrix::I()));
        canvas->drawVertices (vertices, SkBlendMode::kSrcOver, paint);
    }
    const int shade = (int) std::clamp ((1.0f - face.light) * 78.0f, 0.0f, 78.0f);
    SkPaint shadePaint;
    shadePaint.setAntiAlias (true);
    shadePaint.setColor (SkColorSetARGB (shade, 0, 0, 0));
    canvas->drawPath (outline, shadePaint);
    canvas->restore();

    SkPaint edge;
    edge.setAntiAlias (true);
    edge.setStyle (SkPaint::kStroke_Style);
    edge.setStrokeWidth (1.35f);
    edge.setColor (SkColorSetARGB ((int) (90 + 120 * face.light), 176, 180, 176));
    canvas->drawPath (outline, edge);
}
}

PrismRenderState& persistentState()
{
    static thread_local PrismRenderState state;
    return state;
}

void layoutFlat (const GuiSnapshot& snapshot, int face, int width, int height, std::vector<Item>& items)
{
    items.clear();
    if(snapshot.engineCount==0)return;
    const auto l=contextualLayout(snapshot,face,width,height);
    const auto graph=contextualGraph(snapshot,face,width,height);
    const auto& d=l.inspector;const auto& b=l.body;const auto& rack=l.rack;const auto& lower=l.lower;
    const float bottom=b.y+b.h;
    const auto add=[&](PrismControl control,int index,float x,float y,float w,float h,int sub=0)
    {addItem(items,control,index,sub,x,y,w,h);};
    if(face<2)
    {
        using C=PrismControl;
        const int count=face==0?8:4;
        const int selected=face==0?std::clamp(snapshot.selectedPrecision,0,7):std::clamp(snapshot.selectedColor,0,3);
        const float cell=(rack.w-4*(count-1))/count;
        for(int i=0;i<count;++i)
        {
            const float x=rack.x+i*(cell+4);
            add(C::chip,i,x,rack.y,cell-31,rack.h);
            add(C::bandDelta,i,x+cell-30,rack.y+5,30,rack.h-10);
            if(face==0)
            {
                const auto& p=snapshot.precision[i];
                if(p.on||snapshot.view.drawer&&i==selected)add(C::node,i,prismHzToX(p.hz,graph.x,graph.w)-13,prismDbToY(p.shape<=2?p.gain:0,graph.y,graph.h)-13,26,26);
            }
            else
            {
                const auto& p=snapshot.color[i];
                if(!p.on&&!(snapshot.view.drawer&&i==selected))continue;
                const float bx=prismHzToX(p.boostHz,graph.x,graph.w),cx=prismHzToX(p.cutHz,graph.x,graph.w);
                const float by=prismDbToY(p.boost,graph.y,graph.h),cy=prismDbToY(-p.cut,graph.y,graph.h);
                const bool overlapping=std::abs(bx-cx)<12&&std::abs(by-cy)<12;
                add(C::node,i,bx-10,by-10-(overlapping?6:0),20,20);
                add(C::nodeCut,i,cx-10,cy-10+(overlapping?6:0),20,20);
            }
        }
        if(face==0)
        {
            add(C::smartShape,0,b.x+b.w-296,78,100,22);
            add(C::topology,0,b.x+b.w-192,78,82,22);
            add(C::phase,0,b.x+b.w-106,78,106,22);
        }
        else add(C::drawerToggle,selected,b.x+b.w-115,78,115,22);
        if(snapshot.view.drawer==0)return;
        const float x=lower.x+10,y=lower.y+9,w=lower.w-20;
        const float side=146;
        add(C::bandOn,selected,x,y,64,23);add(C::shape,selected,x+68,y,76,23);
        add(C::bandSolo,selected,x,y+26,64,23,snapshot.view.selectedBranch);
        add(C::bandDelta,selected,x+68,y+26,76,23);
        add(C::drawerToggle,selected,x,y+53,90,23);add(C::drawerClose,selected,x+94,y+53,50,23);
        add(C::bandDelete,selected,x,y+80,144,22);
        if(face==0)
        {
            const C knobs[]{C::hz,C::gain,C::q};
            const float kw=(w-side-220)/3;
            for(int i=0;i<3;++i)add(knobs[i],selected,x+side+i*kw,y,kw,100);
            add(C::placement,selected,x+w-210,y+3,100,23);add(C::slope,selected,x+w-105,y+3,105,23);
            add(C::direction,selected,x+w-210,y+32,210,24);
            if(snapshot.view.drawer==2)
            {
                const C dyn[]{C::threshold,C::ratio,C::knee,C::range,C::limit,C::attack,C::release};
                const float dw=(w-228)/7;
                for(int i=0;i<7;++i)add(dyn[i],selected,x+i*dw,y+110,dw,98);
            }
        }
        else
        {
            const C contour[]{C::boostHz,C::boost,C::boostQ,C::cutHz,C::cut,C::cutQ};
            const bool expanded=snapshot.view.drawer==2;
            const int start=expanded?0:snapshot.view.selectedBranch?3:0;
            const int n=expanded?6:3;
            const float kw=(w-side-(expanded?0:205))/n;
            for(int i=0;i<n;++i)add(contour[start+i],selected,x+side+i*kw,y,kw,100);
            if(!expanded)
            {
                add(C::airOn,0,x+w-205,y+2,100,24);
                add(C::drawerToggle,selected,x+w-205,y+32,205,25);
            }
            if(expanded)
            {
                const float space=(w-305-184)/4;
                const C color[]{C::drive,C::mix,C::colorHz,C::colorQ};
                for(int i=0;i<4;++i)add(color[i],selected,x+i*space,y+110,space,96);
                const float ax=x+w-300;
                add(C::model,selected,ax,y+110,65,23,0);add(C::model,selected,ax+68,y+110,65,23,1);
                add(C::airOn,0,ax+140,y+110,65,23);
                for(int i=0;i<6;++i)add(C::airHz,0,ax+(i%3)*49,y+138+(i/3)*25,47,23,i);
                add(C::airGain,0,ax+155,y+136,140,67);
            }
        }
        const auto qr=quickEditorRect(snapshot,face,width,height);
        const auto first=items.size();
        add(C::bandOn,selected,qr.x+4,qr.y+4,38,24);
        add(C::shape,selected,qr.x+44,qr.y+4,62,24);
        add(C::bandSolo,selected,qr.x+108,qr.y+4,38,24,snapshot.view.selectedBranch);
        add(C::bandDelta,selected,qr.x+148,qr.y+4,38,24,face==1?snapshot.view.selectedBranch+1:0);
        add(C::drawerToggle,selected,qr.x+188,qr.y+4,34,24);
        add(C::drawerClose,selected,qr.x+224,qr.y+4,18,24);
        const C quick[]={face==0?C::hz:snapshot.view.selectedBranch?C::cutHz:C::boostHz,
            face==0?C::gain:snapshot.view.selectedBranch?C::cut:C::boost,
            face==0?C::q:snapshot.view.selectedBranch?C::cutQ:C::boostQ};
        for(int i=0;i<3;++i)add(quick[i],selected,qr.x+4+i*79,qr.y+30,78,32);
        for(size_t i=first;i<items.size();++i)items[i].quick=true;
    }
    else
    {
        const int active = std::clamp (snapshot.selectedSpectral, 0, 3);
        add (PrismControl::routing, 0, d.x, 80, d.w, 25);
        const float learnY = bottom - 74;
        const float learnW = (d.w - 24) / 4;
        for (int i = 0; i < 4; ++i)
            add (PrismControl::learn, 0, d.x + 12 + i * learnW, learnY, learnW - 4, 24, i);
        add (PrismControl::intensity, 0, d.x + 12, learnY + 28, d.w - 24, 34);
        const auto r = rackGeometry(snapshot,width,height);
        add(PrismControl::rackAdd,0,d.x,d.y,d.w-76,26);
        add(PrismControl::rackScrollUp,0,d.x+d.w-72,d.y,34,26);
        add(PrismControl::rackScrollDown,0,d.x+d.w-34,d.y,34,26);
        for(int k=0;k<r.count;++k)
        {
            const int i=r.slots[k]; const auto lane=r.lanes[i];
            const auto row=spectralStack(lane);
            auto part=[&](PrismControl c,float x,float y,float w,float h)
            {
                if(y>=r.viewport.y && y+h<=r.viewport.y+r.viewport.h) add(c,i,x,y,w,h);
            };
            part(PrismControl::rackDrag,lane.x+4,row.chipY,20,23);
            part(PrismControl::chip,lane.x+26,row.chipY,28,23);
            part(PrismControl::algorithm,lane.x+56,row.algoY,lane.w-150,23);
            part(PrismControl::bandOn,lane.x+lane.w-92,row.chipY,40,23);
            part(PrismControl::rackCollapse,lane.x+lane.w-50,row.chipY,22,23);
            part(PrismControl::rackRemove,lane.x+lane.w-26,row.chipY,22,23);
            if(!(snapshot.view.expandedMask&(1<<i)))
            {
                part(PrismControl::bandDelta,lane.x+lane.w-61,lane.y+27,55,17);
                continue;
            }
            const float span=lane.w-24;
            const float lx=prismHzToX(snapshot.spectral[i].low,rangeStart(lane),rangeWidth(lane));
            const float hx=prismHzToX(snapshot.spectral[i].high,rangeStart(lane),rangeWidth(lane));
            part(PrismControl::low,lx-9,row.freqY,18,18);
            part(PrismControl::high,hx-9,row.freqY,18,18);
            part(PrismControl::amount,amountStart(lane),row.amountY,amountWidth(lane),18);
            part(PrismControl::limit,lane.x+16+span*.45f,row.amountY-3,span*.29f,29);
            part(PrismControl::bandDelta,lane.x+12+span*.76f,row.amountY,span*.24f,22);
        }
        if(snapshot.view.rackMenu)
        {
            for(int i=0;i<5;++i) add(PrismControl::rackAddAlgorithm,i,d.x+4,d.y+32+i*28,d.w-8,27);
        }
        if(!snapshot.rackLoaded[active]) return;
        const auto algo = snapshot.spectral[active].algorithm;
        const float y = lower.y + 48;
        if (algo == 0 || algo == 1 || algo == 3)
            add (PrismControl::target, active, lower.x + 16, y, 95, 44);
        if (algo == 3)
            add (PrismControl::recover, active, lower.x + 126, y, 98, 44);
        if (algo == 1 || algo == 0)
        {
            const float anchorW = (lower.w - 135) / 4;
            for (int i = 0; i < 4; ++i)
                add (PrismControl::curve, active, lower.x + 120 + i * anchorW, y, anchorW - 5, 44, i);
        }
    }
}

bool isMarker (PrismControl control)
{
    return control == PrismControl::node || control == PrismControl::nodeCut
        || control == PrismControl::low || control == PrismControl::high;
}

void drawInstrumentGrid (SkCanvas* c, const SkFont& font, FaceGraph g, const char* caption, bool response,
                         bool magnitude = false)
{
    photonic::panel(c,SkRect::MakeXYWH(g.x-40,g.y-42,g.w+78,g.h+66),photonic::Material::glass);
    line(c,g.x,g.y-7,g.x+g.w,g.y-7,0xff32526a,.7f);
    text(c,font,instrumentPaper,caption,g.x-21,g.y-32,g.w+40,false);
    for(float hz:{30.f,40.f,60.f,70.f,80.f,90.f,300.f,400.f,600.f,700.f,800.f,900.f,3000.f,4000.f,6000.f,7000.f,8000.f,9000.f,15000.f,20000.f})
    {const float x=prismHzToX(hz,g.x,g.w);line(c,x,g.y,x,g.y+g.h,0xff172a3d,.5f);}
    constexpr float ticks[]{20,50,100,200,500,1000,2000,5000,10000,22000};
    for(float hz:ticks)
    {
        const auto x=prismHzToX(hz,g.x,g.w);
        line(c,x,g.y,x,g.y+g.h,0xff24394e,.65f);
        char label[12];
        if(hz<1000) std::snprintf(label,sizeof label,"%.0f",hz);
        else std::snprintf(label,sizeof label,"%.0fk",hz/1000);
        text(c,font,kMuted,label,x-17,g.y+5+g.h,34,true);
    }
    for(int i=0;i<=4;++i)
    {
        const float y=g.y+g.h*i/4;
        const bool unity=response&&i==2;
        line(c,g.x,y,g.x+g.w,y,unity?0xff82939e:0xff223447,unity?1.3f:.65f);
        char axis[16];
        std::snprintf(axis,sizeof axis,"%+d",response?24-12*i:-20*i);
        text(c,font,kMuted,axis,g.x-38,y-7,34,true);
        if(response&&magnitude)
        {
            std::snprintf(axis,sizeof axis,"%d",-20*i);
            text(c,font,0xff9caacb,axis,g.x+g.w+2,y-7,34,true);
        }
    }
    text(c,font,kMuted,response?"dB":"dBFS",g.x-39,g.y-14,37,true);
    if(response&&magnitude) text(c,font,0xff9caacb,"dBFS",g.x+g.w+2,g.y-14,34,true);
}

void drawMagnitudeTraces (SkCanvas* c, FaceGraph g, const prism::SpectralDisplay& display,
                          float sampleRate, SkColor inputInk, SkColor outputInk)
{
    const auto trace = [&] (const auto& bins, SkColor ink)
    {
        SkPath path;float endX=g.x;
        for (int i = 0; i < prism::displayBins; ++i)
        {
            const float t = i / float (prism::displayBins - 1);
            if (20.0f * std::pow (1100.0f, t) > sampleRate * 0.5f) break;
            const float db = 20.0f * std::log10 (std::max (bins[i], 0.0001f));
            const float px = g.x + g.w * t;endX=px;
            const float py = g.y + g.h * (1.0f - std::clamp ((db + 80.0f) / 80.0f, 0.0f, 1.0f));
            if (i == 0) path.moveTo (px, py); else path.lineTo (px, py);
        }
        SkPath fill=path;
        fill.lineTo(endX,g.y+g.h);fill.lineTo(g.x,g.y+g.h);fill.close();
        SkPaint energy;energy.setAntiAlias(true);
        const SkPoint axis[]{{g.x,g.y},{g.x,g.y+g.h}};
        const SkColor colors[]{SkColorSetA(ink,64),SkColorSetA(ink,0)};
        energy.setShader(SkGradientShader::MakeLinear(axis,colors,nullptr,2,SkTileMode::kClamp));
        c->drawPath(fill,energy);
        SkPaint pen;
        pen.setAntiAlias (true);
        pen.setStyle (SkPaint::kStroke_Style);
        pen.setStrokeWidth(3.5f);pen.setColor(SkColorSetA(ink,24));c->drawPath(path,pen);
        pen.setStrokeWidth (1.45f);pen.setColor (ink);c->drawPath (path,pen);
    };
    trace (display.input, inputInk);
    trace (display.output, outputInk);
}

void drawRestingCurves (SkCanvas* c, const SkFont& font, FaceGraph g, const float* data, int count,
                        float rate, const char* caption, bool coloration,
                        const prism::SpectralDisplay* spectrum = nullptr,const GuiSnapshot* view=nullptr)
{
    const int used = std::min (count, 96);
    if (data == nullptr || used < 2)
    {
        drawInstrumentGrid (c, font, g, caption, true, spectrum!=nullptr);
        return;
    }
    drawInstrumentGrid (c, font, g, caption, true, spectrum!=nullptr);
    c->save();
    c->clipRect (SkRect::MakeXYWH (g.x + 1, g.y + 1, g.w - 2, g.h - 2));
    if (spectrum != nullptr && spectrum->valid)
    {
        drawMagnitudeTraces (c, g, *spectrum, rate, 0xff8296af, 0xffd1aadf);
        
    }
    const float limit = std::min (22000.0f, rate * 0.5f);
    if (limit < 22000.0f)
    {
        const float x = prismHzToX (limit, g.x, g.w);
        fillRect (c, x, g.y, g.x + g.w - x, g.h, 0xff1c2732, 0);
    }
    const auto trace = [&] (int offset, SkColor ink, float thickness)
    {
        if (count < offset + used) return;
        SkPath path;
        for (int i = 0; i < used; ++i)
        {
            const float t = float (i) / float (used - 1);
            if (20.0f * std::pow (1100.0f, t) > limit) break;
            const float y = prismDbToY (std::clamp (data[offset+i], -24.0f, 24.0f), g.y, g.h);
            if (i == 0) path.moveTo (g.x+t*g.w, y); else path.lineTo (g.x+t*g.w, y);
        }
        SkPaint pen;
        pen.setAntiAlias (true);
        pen.setColor (ink);
        pen.setStyle (SkPaint::kStroke_Style);
        pen.setStrokeWidth(thickness+2.f);pen.setColor(SkColorSetA(ink,18));c->drawPath(path,pen);
        pen.setStrokeWidth (thickness);pen.setColor(ink);c->drawPath (path, pen);
    };
    if(view)
    {
        const int bands=coloration?4:8;
        for(int i=0;i<bands;++i)
        {
            const bool on=coloration?view->color[i].on:view->precision[i].on;
            if(!on)continue;
            const bool focus=view->view.drawer&&i==(coloration?view->selectedColor:view->selectedPrecision);
            if(coloration)
            {
                trace(384+i*192,SkColorSetA(kAmber,focus?255:view->view.drawer?60:155),focus?1.8f:1.f);
                trace(480+i*192,SkColorSetA(cutInk,focus?255:view->view.drawer?60:155),focus?1.8f:1.f);
            }
            else trace(192+i*96,SkColorSetA(mint,focus?255:view->view.drawer?60:135),focus?2.f:1.f);
        }
        if(view->view.drawer)
        {
            const int offset=coloration?(view->view.selectedBranch?192:96):96;
            if(count>=offset+96)
            {
                SkPath area;area.moveTo(g.x,prismDbToY(0,g.y,g.h));
                for(int i=0;i<96;++i)area.lineTo(g.x+g.w*i/95.f,prismDbToY(std::clamp(data[offset+i],-24.f,24.f),g.y,g.h));
                area.lineTo(g.x+g.w,prismDbToY(0,g.y,g.h));area.close();
                SkPaint p;p.setAntiAlias(true);p.setColor(SkColorSetA(coloration?(view->view.selectedBranch?cutInk:kAmber):mint,42));c->drawPath(area,p);
            }
        }
        if(coloration)trace(288,sun,1.f);
    }
    else
    {
        trace(96,coloration?kAmber:lilac,1.5f);
        if(coloration){trace(192,cutInk,1.5f);trace(288,sun,1.5f);}
    }
    trace (0, coloration ? instrumentPaper : mint, 2.0f);
    c->restore();
}

void drawTransfer (SkCanvas* c, const SkFont& small, FaceGraph a, SkColor color,
                   const PrecisionControls* dynamics, const ColorControls* saturation)
{
    metalPanel(c,a,true);
    text (c, small, dynamics ? kInk : instrumentPaper, dynamics ? "DYNAMIC TRANSFER  /  configured"
                                  : "SATURATION  /  stationary isolated signal", a.x + 13, a.y + 9, a.w - 26, false);
    const float x = a.x + 42, y = a.y + 34, w = a.w - 66, h = a.h - 58;
    if (h < 10) return;
    for(int i=0;i<=4;++i)
    {
        const float t=i/4.0f;
        line(c,x+w*t,y,x+w*t,y+h,0xff233446,.65f);
        line(c,x,y+h*t,x+w,y+h*t,0xff233446,.65f);
        char label[16];
        if(dynamics) std::snprintf(label,sizeof label,"%d",-72+18*i);
        else std::snprintf(label,sizeof label,"%.1f",-1+2*t);
        if(a.h>=115||i%2==0)text(c,small,kMuted,label,x+w*t-17,y+h+3,34,true);
        if(dynamics) std::snprintf(label,sizeof label,"%d",-72+18*(4-i));
        else std::snprintf(label,sizeof label,"%.1f",1-2*t);
        if(a.h>=115||i%2==0)text(c,small,kMuted,label,x-40,y+h*t-6,36,true);
    }
    line(c,x,y+h,x+w,y,edge,1);
    if(dynamics && dynamics->shape<=2)
    {
        const float tx=x+w*(dynamics->threshold+72)/72;
        if(dynamics->direction!=0 && dynamics->knee>0)
        {
            const float kw=w*dynamics->knee/72;
            fillRect(c,std::max(x,tx-kw*.5f),y,std::min(x+w,tx+kw*.5f)-std::max(x,tx-kw*.5f),h,0x2458aba0,0);
        }
        line(c,tx,y,tx,y+h,sun,1);
    }
    text(c,small,kMuted,dynamics?"Input dB / output dB":"Input / output amplitude",x,y-14,w,false);
    SkPath path;
    for (int i = 0; i <= 100; ++i)
    {
        const float t = float (i) / 100;
        float out = t;
        if (dynamics != nullptr)
        {
            const auto& d = *dynamics;
            const float level = -72 + 72 * t;
            float change = 0.0f;
            if (d.on && d.shape <= 2)
            {
                if (d.direction == 0)
                    change = d.range * std::clamp ((level - d.threshold) / 18, 0.0f, 1.0f);
                else
                {
                    const bool below = d.direction == 2;
                    const float distance = below ? d.threshold - level : level - d.threshold;
                    float over = std::max (0.0f, distance);
                    if (d.knee > 0 && std::abs (distance) <= d.knee * 0.5f)
                        over = std::pow (distance + d.knee * 0.5f, 2.0f) / (2 * d.knee);
                    change = std::clamp (over * (below ? 1 - d.ratio : 1 / d.ratio - 1), -d.limit, d.limit);
                }
            }
            out = std::clamp (t + change / 72, 0.0f, 1.0f);
        }
        else
        {
            const float input = 2 * t - 1;
            const float drive = std::pow (10.0f, saturation->drive / 20.0f);
            const float v = drive * input;
            const float shaped = (saturation->model == 0 ? std::tanh (v) : std::atan (v)) / drive;
            out = 0.5f + 0.5f * std::lerp (input, shaped, saturation->on ? saturation->mix : 0.0f);
        }
        const SkPoint pt { x + t * w, y + (1 - out) * h };
        if (i == 0) path.moveTo (pt); else path.lineTo (pt);
    }
    SkPaint pen;
    pen.setAntiAlias (true);
    pen.setStyle (SkPaint::kStroke_Style);
    pen.setStrokeWidth (2.5f);
    pen.setColor (color);
    c->drawPath (path, pen);
}

void drawSpectralFrame (SkCanvas* c, PrismRenderState& state, const GuiSnapshot& snapshot, FaceGraph g)
{
    drawInstrumentGrid(c,state.small,g,snapshot.monitorTarget?"AUDITION  /  Actual monitored Delta spectrum  /  Left":"SPECTRAL ANALYSER   |   Input (cyan)  /  Processed (violet)   |   Left",false);
    const auto& n=snapshot.spectral[std::clamp(snapshot.selectedSpectral,0,3)];
    const float lo=prismHzToX(std::min(n.low,n.high),g.x,g.w);
    const float hi=prismHzToX(std::max(n.low,n.high),g.x,g.w);
    if(snapshot.rackLoaded[std::clamp(snapshot.selectedSpectral,0,3)])
    {
        fillRect(c,lo,g.y,std::max(1.0f,hi-lo),g.h,0x20a598ff,0);
        line(c,lo,g.y,lo,g.y+g.h,0x80a598ff,.8f);
        line(c,hi,g.y,hi,g.y+g.h,0x80a598ff,.8f);
        line(c,lo,g.y-5,hi,g.y-5,n.on?kViolet:kMuted,2);
    }
    if(snapshot.spectrum.valid && !snapshot.bypass && snapshot.engineEnabled[2])
        drawMagnitudeTraces(c,g,snapshot.spectrum,snapshot.sampleRate,mint,lilac);
    else text(c,state.small,sun,snapshot.bypass?"Bypass active":!snapshot.engineEnabled[2]?"Spectral stage disabled":"Waiting for an active spectral frame",g.x+12,g.y+14,g.w-24,false);
}

void drawAirResponse (SkCanvas* canvas, const GuiSnapshot& snapshot, FaceGraph area)
{
    if (supplied.color == nullptr || supplied.colorCount < 384)
        return;
    line (canvas, area.x, area.y + area.h, area.x + area.w, area.y + area.h, 0xffccb879, 1);
    SkPath path;
    for (int i = 0; i < 96; ++i)
    {
        const float t = i / 95.0f;
        if (20.0f * std::pow (1100.0f, t) > snapshot.sampleRate * 0.5f) break;
        const float response = std::clamp (supplied.color[i + 288], 0.0f, 12.0f);
        const float x = area.x + area.w * t;
        const float y = area.y + area.h * (1.0f - response / 12.0f);
        if (i == 0) path.moveTo (x, y); else path.lineTo (x, y);
    }
    SkPaint pen;
    pen.setAntiAlias (true);
    pen.setStyle (SkPaint::kStroke_Style);
    pen.setStrokeWidth (1.8f);
    pen.setColor (0xff775924);
    canvas->drawPath (path, pen);
}

void drawNodeActivity(SkCanvas* c, const SkFont& font, const GuiSnapshot& snapshot, int active, FaceGraph r)
{
    const auto& n=snapshot.spectral[active];
    const auto& live=snapshot.spectrum.node[active];
    const bool partials=n.algorithm==2||n.algorithm==4;
    metalPanel(c,r,true);
    text(c,font,kInk,partials?"Measured added-bin magnitude (dBFS)":"Applied node gain (dB)",r.x+9,r.y+6,r.w-18,false);
    const float x=r.x+32,y=r.y+27,w=r.w-45,h=r.h-45;
    if(h<15)return;
    const float base=partials?y+h:y+h*.5f;
    for(int i=0;i<=2;++i)
    {
        const float yy=y+h*i*.5f;
        line(c,x,yy,x+w,yy,0xff233446,.65f);
        char value[20]; std::snprintf(value,sizeof value,"%d",partials?-40*i:12-12*i);
        text(c,font,kMuted,value,r.x+1,yy-6,28,true);
    }
    if(snapshot.spectrum.valid && n.on && !snapshot.bypass && snapshot.engineEnabled[2] && live.algorithm==n.algorithm)
    {
        for(int i=0;i<prism::displayBins;++i)
        {
            const float t=i/float(prism::displayBins-1);
            if(20*std::pow(1100.0f,t)>snapshot.sampleRate*.5f)break;
            const float v=live.change[i];
            const float amount=partials?std::clamp((20*std::log10(std::max(v,.0001f))+80)/80,0.0f,1.0f):std::clamp(v/12,-1.0f,1.0f);
            line(c,x+t*w,base,x+t*w,base-amount*(partials?h:h*.5f),partials?peach:lilac,2);
        }
    }
    else text(c,font,sun,n.on?"Waiting for live node data":"Node switched off",x+5,y+8,w-10,false);
    text(c,font,kMuted,"20 Hz",x,y+h+3,40,false);
    text(c,font,kMuted,"22 kHz",x+w-42,y+h+3,42,false);
}

void drawLearnedProfile(SkCanvas* c,const SkFont& f,const GuiSnapshot& snap,FaceGraph r)
{
    metalPanel(c,r,true);
    text(c,f,kInk,"LEARNED PROFILE  /  relative dB",r.x+8,r.y+6,r.w-16,false);
    const float x=r.x+24,y=r.y+29,w=r.w-36,h=r.h-44;
    if(h<10)return;
    line(c,x,y+h*.5f,x+w,y+h*.5f,edge,1);
    float confidence=0; int count=0;
    for(int i=0;i<prism::displayBins;++i)
    {
        if(!snap.spectrum.valid||snap.spectrum.learnedConfidence[i]<.25f)continue;
        const float t=i/float(prism::displayBins-1);
        if(20*std::pow(1100.0f,t)>snap.sampleRate*.5f)break;
        const float conf=snap.spectrum.learnedConfidence[i];
        confidence+=conf;++count;
        const float dy=h*.5f*std::clamp(snap.spectrum.learnedDb[i]/24,-1.0f,1.0f);
        line(c,x+w*t,y+h*.5f,x+w*t,y+h*.5f-dy,sun,2);
    }
    text(c,f,kMuted,"+24",r.x+1,y-5,23,true);
    text(c,f,kMuted,"-24",r.x+1,y+h-8,23,true);
    char status[60];
    if(count && snap.learn!=3)std::snprintf(status,sizeof status,"Display points %d  |  confidence %.0f%%",count,100*confidence/count);
    else std::snprintf(status,sizeof status,"No valid profile in current frame");
    text(c,f,count?sun:kMuted,status,r.x+8,r.y+r.h-15,r.w-16,false);
}

void paintPage (SkCanvas* canvas, PrismRenderState& state, const GuiSnapshot& snapshot, int width, int height)
{
    const int face=std::clamp(snapshot.engine,0,2);
    if(snapshot.engineCount==0)
    {
        auto b=pageBody(width,height);
        photonic::panel(canvas,SkRect::MakeXYWH(b.x,b.y,b.w,b.h),photonic::Material::glass);
        text(canvas,state.title,kInk,"No engines in chain",b.x,b.y+b.h*.42f,b.w,true);
        text(canvas,state.body,kMuted,"Add an engine to start processing.",b.x,b.y+b.h*.42f+30,b.w,true);
        return;
    }
    const auto l=contextualLayout(snapshot,face,width,height);
    const auto graph=contextualGraph(snapshot,face,width,height);
    const auto& d=l.inspector;
    const auto& lower=l.lower;const auto& b=l.body;const float bottom=b.y+b.h;
    const SkColor accent=accentFor(face);
    constexpr const char* titles[]{"Precision","Color","Spectral"};
    char name[64];std::snprintf(name,sizeof name,"%s %02d",titles[face],prism::instanceNumber(snapshot.focusedSlot));
    text(canvas,state.title,kInk,name,b.x+5,76,250,false);
    std::vector<Item> items;layoutFlat(snapshot,face,width,height,items);
    if(face<2)
    {
        const int band=face==0?std::clamp(snapshot.selectedPrecision,0,7):std::clamp(snapshot.selectedColor,0,3);
        const bool monitoring=snapshot.monitorTarget!=0;
        const char* caption=monitoring?"AUDITION  /  actual monitored spectrum":
            face==0?"RESPONSE dB  /  Combined and individual responses  /  FFT dBFS":
                    "LINEAR TONE  /  Boost, Cut and Air  /  FFT dBFS";
        drawRestingCurves(canvas,state.small,graph,face==0?supplied.precision:supplied.color,
            face==0?supplied.precisionCount:supplied.colorCount,snapshot.sampleRate,caption,face==1,
            snapshot.bypass?nullptr:&snapshot.spectrum,&snapshot);
        if(snapshot.view.drawer>0)
        {
            photonic::panel(canvas,SkRect::MakeXYWH(lower.x,lower.y,lower.w,lower.h),photonic::Material::titanium,accent);
            if(face==0)
            {
                const auto& p=snapshot.precision[band];
                char status[96];std::snprintf(status,sizeof status,"Band %02d   /   %s   %+.2f dB",band+1,shapeName(p.shape,false),
                    snapshot.dynamicsValid?snapshot.dynamicDb[band]:0);
                text(canvas,state.small,kInk,status,lower.x+lower.w-222,lower.y+78,214,false);
                if(snapshot.view.drawer==2)
                    drawTransfer(canvas,state.small,{lower.x+lower.w-225,lower.y+119,217,98},mint,&p,nullptr);
            }
            else if(snapshot.view.drawer==2)
            {
                line(canvas,lower.x+8,lower.y+112,lower.x+lower.w-8,lower.y+112,0xff172531,1);
                drawTransfer(canvas,state.small,{lower.x+lower.w-494,lower.y+119,179,98},peach,nullptr,&snapshot.color[band]);
            }
        }
    }
    else
    {
        drawSpectralFrame(canvas,state,snapshot,graph);
        int active=std::clamp(snapshot.selectedSpectral,0,3);
        const auto r=rackGeometry(snapshot,width,height);
        photonic::panel(canvas,SkRect::MakeXYWH(r.viewport.x,r.viewport.y,r.viewport.w,r.viewport.h),photonic::Material::cavity);
        line(canvas,r.viewport.x+2,r.viewport.y+4,r.viewport.x+2,r.viewport.y+r.viewport.h-4,0xff8d9ca7,1.4f);
        line(canvas,r.viewport.x+r.viewport.w-2,r.viewport.y+4,r.viewport.x+r.viewport.w-2,r.viewport.y+r.viewport.h-4,0xff8d9ca7,1.4f);
        canvas->save();
        canvas->clipRect(SkRect::MakeXYWH(r.viewport.x,r.viewport.y,r.viewport.w,r.viewport.h));
        if(r.count==0)
            text(canvas,state.body,kMuted,"No spectral modules. Add an algorithm.",r.viewport.x+8,r.viewport.y+24,r.viewport.w-16,true);
        for(int k=0;k<r.count;++k)
        {
            const int i=r.slots[k]; const auto lane=r.lanes[i];
            const auto stack=spectralStack(lane);
            const auto& n=snapshot.spectral[i];
            photonic::panel(canvas,SkRect::MakeXYWH(lane.x+4,lane.y,lane.w-8,lane.h),photonic::Material::titanium,i==active?accent:0);
            const auto& live=snapshot.spectrum.node[i];
            const bool activity=snapshot.spectrum.valid&&snapshot.engineEnabled[2]&&n.on&&!snapshot.bypass&&live.algorithm==n.algorithm
                &&std::any_of(live.change.begin(),live.change.end(),[&n](float v){return std::abs(v)>(n.algorithm==2||n.algorithm==4?.0001f:.05f);});
            photonic::led(canvas,lane.x+10,lane.y+lane.h-8,accent,activity,2);
            if(snapshot.view.rackDropIndex==k)
                line(canvas,lane.x,lane.y+1,lane.x+lane.w,lane.y+1,accent,3);
            if(!(snapshot.view.expandedMask&(1<<i)))
            {
                char hz[20],hz2[20],reading[90];
                formatHz(hz,sizeof hz,n.low);formatHz(hz2,sizeof hz2,n.high);
                std::snprintf(reading,sizeof reading,"%s - %s  /  %.0f%%",hz,hz2,n.amount*100);
                text(canvas,state.small,kMuted,reading,lane.x+32,lane.y+29,lane.w-100,false);
                continue;
            }
            const float lo=prismHzToX(std::min(n.low,n.high),rangeStart(lane),rangeWidth(lane));
            const float hi=prismHzToX(std::max(n.low,n.high),rangeStart(lane),rangeWidth(lane));
            const float yy=stack.freqY+9;
            photonic::opticalWindow(canvas,SkRect::MakeXYWH(rangeStart(lane)-4,yy-9,rangeWidth(lane)+8,18),
                (lo-rangeStart(lane))/rangeWidth(lane),(hi-rangeStart(lane))/rangeWidth(lane),lilac,n.on&&snapshot.engineEnabled[2]);
            char low[20],high[20],span[64];
            formatHz(low,sizeof low,n.low);formatHz(high,sizeof high,n.high);
            std::snprintf(span,sizeof span,"%s  /  %s",low,high);
            text(canvas,state.small,kInk,span,lane.x+25,stack.freqY+17,lane.w-50,true);
        }
        canvas->restore();
        const auto& n=snapshot.spectral[active];
        photonic::panel(canvas,SkRect::MakeXYWH(lower.x,lower.y,lower.w,lower.h),photonic::Material::titanium,accent);
        constexpr const char* algos[]{"Resonance Suppression","Spectral Compensation","Harmonic Generation","Perceptual EQ","Harmonic Gap Recovery"};
        text(canvas,state.title,kInk,snapshot.rackLoaded[active]?algos[std::clamp(n.algorithm,0,4)]:"NO MODULE SELECTED",lower.x+13,lower.y+9,lower.w-26,false);
        char status[105];
        const char* function=n.algorithm==0?"Threshold floor contour":n.algorithm==1?"Compensation target contour":n.algorithm==3?"Perceptual masking estimate":"Measured added partials";
        std::snprintf(status,sizeof status,"MODULE %02d  /  %s",active+1,function);
        if(snapshot.rackLoaded[active]) text(canvas,state.small,kMuted,status,lower.x+14,lower.y+34,lower.w-28,false);
        const float analysisY=lower.y+100;
        const float remaining=bottom-analysisY-8;
        const float gap=8;
        const float w=(lower.w-24-gap)*.5f;
        if(remaining>=62 && snapshot.rackLoaded[active])
        {
            drawNodeActivity(canvas,state.small,snapshot,active,{lower.x+10,analysisY,w,remaining});
            drawLearnedProfile(canvas,state.small,snapshot,{lower.x+10+w+gap,analysisY,w,remaining});
        }
        photonic::panel(canvas,SkRect::MakeXYWH(d.x,bottom-112,d.w,112),photonic::Material::titanium);
        text(canvas,state.body,kInk,"Spectral learning",d.x+12,bottom-105,d.w-24,false);
        text(canvas,state.small,kMuted,"Signed depth  |  negative: invert profile",d.x+12,bottom-89,d.w-24,false);
    }
    bool quickDrawn=false;
    for(const auto& item:items)
    {
        if(item.quick&&!quickDrawn)
        {
            const auto qr=quickEditorRect(snapshot,face,width,height);
            photonic::panel(canvas,SkRect::MakeXYWH(qr.x,qr.y,qr.w,qr.h),photonic::Material::glass,accent);
            quickDrawn=true;
        }
        if(item.control==PrismControl::rackAddAlgorithm) continue;
        const char* label=nullptr;bool lit=false;
        switch(item.control)
        {
            case PrismControl::bandDelta:label="Delta";lit=snapshot.monitorTarget==(item.sub?prism::colorBranchDelta(snapshot.focusedSlot,item.index,item.sub-1):prism::bandDelta(snapshot.focusedSlot,item.index));break;
            case PrismControl::bandSolo:label="Solo";lit=snapshot.monitorTarget==prism::bandSolo(snapshot.focusedSlot,item.index,item.sub);break;
            case PrismControl::drawerToggle:label=item.quick?"Adv":snapshot.view.drawer==2?"Compact":"Advanced";break;
            case PrismControl::drawerClose:label=item.quick?"X":"Close";break;
            case PrismControl::smartShape:label=snapshot.smartShape?"Smart shape ON":"Smart shape OFF";lit=snapshot.smartShape;break;
            case PrismControl::bandDelete:label="Remove band";break;
            case PrismControl::rackAdd: label=rackGeometry(snapshot,width,height).count==4?"RACK FULL":"+ ADD MODULE"; break;
            case PrismControl::rackScrollUp: label="UP"; break;
            case PrismControl::rackScrollDown: label="DN"; break;
            case PrismControl::rackDrag: label="="; break;
            case PrismControl::rackRemove: label="X"; break;
            case PrismControl::rackCollapse: label=(snapshot.view.expandedMask&(1<<item.index))?"-":"+"; break;
            default: break;
        }
        if(label)
        {
            photonic::key(canvas,SkRect::MakeXYWH(item.x,item.y,item.w,item.h),lit,false,accent);
            text(canvas,state.small,lit?accent:kInk,label,item.x,item.y+std::max(1.f,(item.h-13)*.5f),item.w,true);
        }
        else drawItem(canvas,state.body,state.small,snapshot,face,item);
        const auto& h=snapshot.view.hover;
        if(h.face==face && h.control==int(item.control) && h.index==item.index && h.sub==item.sub)
            line(canvas,item.x+3,item.y+item.h-1,item.x+item.w-3,item.y+item.h-1,accent,1.3f);
        const auto& f=snapshot.view.focus;
        if(f.face==face && f.control==int(item.control) && f.index==item.index && f.sub==item.sub)
            line(canvas,item.x+3,item.y+1,item.x+item.w-3,item.y+1,0xff77899a,1);
    }
    if(snapshot.view.pressed.face==face &&
       (snapshot.view.pressed.control==int(PrismControl::node)||snapshot.view.pressed.control==int(PrismControl::nodeCut)))
    {
        const int i=snapshot.view.pressed.index;
        float hz=0,gain=0,q=0;
        if(face==0&&i>=0&&i<8){const auto& p=snapshot.precision[i];hz=p.hz;gain=p.gain;q=p.q;}
        else if(face==1&&i>=0&&i<4){const auto& p=snapshot.color[i];bool cut=snapshot.view.pressed.control==int(PrismControl::nodeCut);hz=cut?p.cutHz:p.boostHz;gain=cut?-p.cut:p.boost;q=cut?p.cutQ:p.boostQ;}
        char freq[25],readout[80];formatHz(freq,sizeof freq,hz);
        std::snprintf(readout,sizeof readout,"%s  /  %+.1f dB  /  Q %.2f",freq,gain,q);
        const float x=std::clamp(prismHzToX(hz,graph.x,graph.w)-100,graph.x,graph.x+graph.w-205);
        const float y=std::clamp(prismDbToY(gain,graph.y,graph.h)-43,graph.y,graph.y+graph.h-35);
        photonic::panel(canvas,SkRect::MakeXYWH(x,y,205,27),photonic::Material::glass,accent);
        text(canvas,state.small,accent,readout,x+6,y+6,193,true);
    }
    if(face==2 && snapshot.view.rackMenu)
    {
        constexpr const char* names[]{"Resonance Suppression","Spectral Compensation","Harmonic Generation","Perceptual EQ","Harmonic Gap Recovery"};
        for(const auto& item:items)
            if(item.control==PrismControl::rackAddAlgorithm)
            {
                metalPanel(canvas,{item.x,item.y,item.w,item.h},true,accent);
                text(canvas,state.small,kInk,names[item.index],item.x,item.y+6,item.w,true);
            }
    }
}

struct DeckItem { PrismControl control; int index; float x, y, w, h; };
std::vector<DeckItem> commandDeck(const GuiSnapshot& snapshot,int width,int height)
{
    using C=PrismControl;
    std::vector<DeckItem> deck;
    const auto r=engineRackGeometry(snapshot,width);
    for(int k=0;k<r.count;++k)
    {
        int i=r.visible[k];const float x=r.start+k*r.cell;
        deck.push_back({C::selectEngine,i,x+2,16,83,23});
        deck.push_back({C::enginePower,i,x+86,16,24,23});
        deck.push_back({C::engineDrag,i,x+2,42,20,21});
        deck.push_back({C::engineDelta,i,x+23,42,40,21});
        deck.push_back({C::engineDuplicate,i,x+64,42,22,21});
        deck.push_back({C::engineRemove,i,x+87,42,23,21});
    }
    deck.push_back({C::engineAdd,0,float(width-245),16,95,23});
    deck.push_back({C::enginePrev,0,float(width-245),42,46,21});
    deck.push_back({C::engineNext,0,float(width-197),42,47,21});
    deck.push_back({C::bypass,0,float(width-145),16,86,23});
    deck.push_back({C::globalDelta,0,float(width-145),42,86,21});
    deck.push_back({C::help,0,float(width-55),16,39,47});
    deck.push_back({C::inputGain,0,28,float(height-43),92,34});
    deck.push_back({C::outputGain,0,242,float(height-43),92,34});
    if(snapshot.view.engineMenu)
        for(int i=0;i<3;++i)deck.push_back({C::engineAddType,i,float(width-309),75+i*31.f,293,30});
    return deck;
}

void drawSignalMeter (SkCanvas* c, float x, float y, float l, float r, int channels)
{
    for (int i = 0; i < channels; ++i)
    {
        const float peak = i == 0 ? l : r;
        const float db = 20.0f * std::log10 (std::max (0.00001f, peak));
        const int count = std::clamp (int ((db + 60) * 0.2f), 0, 12);
        for (int seg = 0; seg < 12; ++seg)
            fillRect (c, x + seg * 8, y + i * 10, 6, 5, seg >= count ? edge : peak >= 1 && seg == 11 ? overload : kIce, 1);
    }
}

void drawCommandDeck (SkCanvas* c, PrismRenderState& state, const GuiSnapshot& snapshot, int width, int height)
{
    using C=PrismControl;
    constexpr const char* names[]{"Precision","Color","Spectral"};
    constexpr SkColor fills[]{mint,peach,lilac};
    drawBrandMark(c,15,19,29);
    SkFont brand(state.title);brand.setSize(22);
    text(c,brand,kInk,"PRISM",52,15,93,false);
    text(c,state.small,kMuted,"Celestial Lab",52,42,95,false);
    const auto rack=engineRackGeometry(snapshot,width);
    for(int k=0;k<rack.count;++k)
    {
        const int i=rack.visible[k];float x=rack.start+k*rack.cell;
        photonic::panel(c,SkRect::MakeXYWH(x,12,110,54),photonic::Material::titanium,snapshot.focusedSlot==i?fills[prism::engineType(i)]:0);
        if(snapshot.view.engineDrop==rack.first+k)line(c,x,11,x,67,mint,2);
    }
    const float y=height-51.f;
    fillRect(c,0,y,float(width),51,instrumentInk,0);
    text(c,state.small,kMuted,"-60  -30  -12  0",132,y+6,96,false);
    text(c,state.small,kMuted,"-60  -30  -12  0",346,y+6,96,false);
    drawSignalMeter(c,132,y+24,snapshot.inL,snapshot.inR,snapshot.channels);
    drawSignalMeter(c,346,y+24,snapshot.outL,snapshot.outR,snapshot.channels);
    char buffer[180];
    std::snprintf(buffer,sizeof buffer,"%s  %.1f kHz  %d samples / %.2f ms",snapshot.channels==1?"Mono":"Stereo",snapshot.sampleRate/1000,snapshot.latency,snapshot.sampleRate>0?snapshot.latency*1000/snapshot.sampleRate:0);
    text(c,state.body,kInk,buffer,470,y+7,width-485,false);
    std::snprintf(buffer,sizeof buffer,"%d engines loaded  /  %s",snapshot.engineCount,phaseCaption(snapshot));
    text(c,state.small,kMuted,buffer,470,y+28,width-485,false);
    for(const auto& item:commandDeck(snapshot,width,height))
    {
        if(item.control==C::engineAddType)continue;
        bool active=false;const char* label="";SkColor tint=accentFor(snapshot.engine);
        const int slot=std::clamp(item.index,0,5);
        switch(item.control)
        {
            case C::selectEngine:std::snprintf(buffer,sizeof buffer,"%s %02d",names[prism::engineType(slot)],prism::instanceNumber(slot));label=buffer;active=slot==snapshot.focusedSlot;tint=fills[prism::engineType(slot)];break;
            case C::enginePower:active=snapshot.slotEnabled[slot]!=0;label=active?"ON":"OFF";tint=fills[prism::engineType(slot)];break;
            case C::engineDelta:active=snapshot.monitorTarget==prism::engineDelta(slot);label="Delta";tint=fills[prism::engineType(slot)];break;
            case C::engineDrag:label="=";break;case C::engineDuplicate:label="+";break;case C::engineRemove:label="X";break;
            case C::engineAdd:label="+ ENGINE";active=snapshot.view.engineMenu;break;
            case C::enginePrev:label="<";break;case C::engineNext:label=">";break;
            case C::globalDelta:label="All Delta";active=snapshot.monitorTarget==prism::globalDelta;break;
            case C::bypass:label=snapshot.bypass?"Bypassed":"Bypass";active=snapshot.bypass;break;
            case C::help:label="?";active=snapshot.view.help;break;
            case C::inputGain:case C::outputGain:
                std::snprintf(buffer,sizeof buffer,"%s %+.1f dB",item.control==C::inputGain?"In":"Out",item.control==C::inputGain?snapshot.inputGain:snapshot.outputGain);label=buffer;break;
            default:break;
        }
        const auto& pressed=snapshot.view.pressed;
        photonic::key(c,SkRect::MakeXYWH(item.x,item.y,item.w,item.h),active,pressed.control==int(item.control)&&pressed.index==item.index,tint);
        SkFont f(state.small);if(item.control==C::enginePower)f.setSize(9);
        text(c,f,active?tint:kInk,label,item.x,item.y+(item.h-f.getSize())*.5f-1,item.w,true);
    }
    const auto focus=snapshot.view.pressed.control?snapshot.view.pressed:snapshot.view.hover.control?snapshot.view.hover:snapshot.view.focus;
    const auto control=static_cast<C>(focus.control);
    const auto info=parameterHelp(control,focus.face);
    fillRect(c,0,y-22,float(width),22,0xff111922,0);
    if(snapshot.bypass)text(c,state.body,sun,"Global bypass  /  audition suspended",16,y-20,width-32,false);
    else if(snapshot.monitorTarget)
    {
        const int slot=prism::auditionSlot(snapshot.monitorTarget),local=prism::auditionLocal(snapshot.monitorTarget);
        if(snapshot.monitorTarget==prism::globalDelta)std::snprintf(buffer,sizeof buffer,"Listening: entire chain Delta  /  Esc to exit");
        else if(slot>=0)
        {
            const char* kind=local==0?"Engine Delta":local>=26?"Cut Delta":local>=22?"Boost Delta":local>=10?"Band Solo":prism::engineType(slot)==2?"Node Delta":"Band Delta";
            const int band=local>=22?(local-22)%4+1:local>=10?(local-10)%8+1:local;
            if(local==0)std::snprintf(buffer,sizeof buffer,"Listening: %s %02d / %s  /  Esc",names[prism::engineType(slot)],prism::instanceNumber(slot),kind);
            else std::snprintf(buffer,sizeof buffer,"Listening: %s %02d / %s %02d  /  Esc",names[prism::engineType(slot)],prism::instanceNumber(slot),kind,band);
        }
        else buffer[0]=0;
        text(c,state.body,accentFor(snapshot.engine),buffer,16,y-20,width-32,false);
    }
    else text(c,state.small,kMuted,focus.control?info.effect:snapshot.engine==2?"Select a processor to edit  /  Delta monitors its signal changes":"Double-click graph to create a band  /  Select a node to edit  /  Delta monitors signal changes",16,y-18,width-32,false);
    const bool complex=control==C::phase||control==C::direction||control==C::routing||control==C::topology||control==C::algorithm
        ||control==C::learn||control==C::intensity||control==C::bandDelta||control==C::bandSolo||control==C::engineDelta
        ||control==C::globalDelta||control==C::smartShape||control==C::ratio||control==C::knee||control==C::drive||control==C::mix;
    if((snapshot.view.toolTip&&complex)||snapshot.view.help)
    {
        float x=16,top=y-104;
        std::vector<Item> items;layoutFlat(snapshot,snapshot.engine,width,height,items);
        for(const auto& item:items)if(int(item.control)==focus.control&&item.index==focus.index&&item.sub==focus.sub)
        {x=std::clamp(item.x,12.f,float(width)-274);top=item.y>=106?item.y-78:item.y+item.h+4;break;}
        top=std::clamp(top,78.f,y-102);
        photonic::panel(c,SkRect::MakeXYWH(x,top,260,76),photonic::Material::glass,accentFor(snapshot.engine));
        text(c,state.body,kInk,info.name,x+8,top+6,244,false);
        std::string remaining=info.effect;float ty=top+25;
        while(!remaining.empty()&&ty<top+68)
        {
            size_t end=std::min<size_t>(remaining.size(),40);
            if(end<remaining.size()){auto split=remaining.rfind(' ',end);if(split!=std::string::npos&&split>0)end=split;}
            auto lineText=remaining.substr(0,end);text(c,state.small,kMuted,lineText.c_str(),x+8,ty,244,false);
            remaining.erase(0,end);if(!remaining.empty()&&remaining.front()==' ')remaining.erase(0,1);ty+=14;
        }
    }
    if(snapshot.view.engineMenu)
    {
        for(const auto& item:commandDeck(snapshot,width,height))if(item.control==C::engineAddType)
        {
            photonic::panel(c,SkRect::MakeXYWH(item.x,item.y,item.w,item.h),photonic::Material::glass,accentFor(item.index));
            const bool available=!snapshot.slotLoaded[item.index]||!snapshot.slotLoaded[item.index+3];
            std::snprintf(buffer,sizeof buffer,"%s  %s",names[item.index],available?"+ Add instance":"Capacity reached");
            text(c,state.body,available?kInk:kMuted,buffer,item.x+10,item.y+6,item.w-20,false);
        }
    }

}

extern "C" __declspec (dllexport) void prismPaintFrame (const GuiSnapshot* snapshotIn, const float* precisionDb, int precisionCount,
                                                        const float* colorDb, int colorCount, float dpiScale, float pitch,
                                                        int width, int height, unsigned char* rgba)
{
    if (snapshotIn == nullptr || rgba == nullptr || width < 2 || height < 2)
        return;
    const GuiSnapshot& snapshot = *snapshotIn;
    supplied.precision = precisionDb;
    supplied.precisionCount = precisionCount;
    supplied.color = colorDb;
    supplied.colorCount = colorCount;
    auto& state = persistentState();
    width = std::clamp (width, 1, 4096);
    height = std::clamp (height, 1, 4096);
    ensureFont (state);

    const auto info = SkImageInfo::Make (width, height, kRGBA_8888_SkColorType, kPremul_SkAlphaType);
    if (state.frame == nullptr || state.frame->width() != width || state.frame->height() != height)
        state.frame = SkSurfaces::Raster (info);
    SkCanvas* canvas = state.frame->getCanvas();
    (void) pitch;
    const float scale = std::isfinite (dpiScale) ? std::clamp (dpiScale, 1.0f, 4.0f) : 1.0f;
    const int logicalW = static_cast<int> (std::lround (width / scale));
    const int logicalH = static_cast<int> (std::lround (height / scale));
    if(!state.chassis || state.chassis->width()!=width || state.chassis->height()!=height || state.chassisScale!=scale)
    {
        auto base=SkSurfaces::Raster(info);
        base->getCanvas()->scale(scale,scale);
        hardwareChassis(base->getCanvas(),logicalW,logicalH);
        state.chassis=base->makeImageSnapshot();
        state.chassisScale=scale;
    }
    canvas->drawImage(state.chassis,0,0);
    canvas->save();
    canvas->scale (scale, scale);
    if (std::getenv ("PRISM_RENDER_DIAGNOSTIC") != nullptr)
    {
        fillRect (canvas, 20, 20, 320, 190, photonic::IndustrialDesignTokens::glass, 12);
        drawBrandMark (canvas, 40, 40, 50);
        text (canvas, state.title, SK_ColorWHITE, "Prism raster diagnostic", 40, 102, 270, false);
        SkPath path;
        path.moveTo (40, 180);
        path.cubicTo (110, 122, 215, 200, 292, 150);
        SkPaint pen;
        pen.setAntiAlias (true);
        pen.setColor (mint);
        pen.setStyle (SkPaint::kStroke_Style);
        pen.setStrokeWidth (3);
        canvas->drawPath (path, pen);
    }
    else
    {
        paintPage (canvas, state, snapshot, logicalW, logicalH);
        drawCommandDeck (canvas, state, snapshot, logicalW, logicalH);
    }
    canvas->restore();

    const auto read = SkImageInfo::Make (width, height, kRGBA_8888_SkColorType, kUnpremul_SkAlphaType);
    state.frame->readPixels (read, rgba, (size_t) width * 4, 0, 0);
}

extern "C" __declspec (dllexport) void prismPick (const GuiSnapshot* snapshotIn, float yaw, float pitch, int width, int height,
                                                   float screenX, float screenY, FacePick* out)
{
    if (out == nullptr)
        return;
    *out = {};
    if (snapshotIn == nullptr || width < 1 || height < 1)
        return;
    (void) yaw;
    (void) pitch;
    const GuiSnapshot& snapshot = *snapshotIn;
    const SkMatrix paper = paperMatrix (width, height);
    const auto header = [&] (PrismControl control, int index, float x, float y, float w, float h)
    {
        if (! faceContains (paper, height, x, y, w, h, screenX, screenY))
            return false;
        out->hit = true;
        out->control = control;
        out->index = index;
        return true;
    };
    for (const auto& item : commandDeck (snapshot,width,height))
        if (header (item.control, item.index, item.x, item.y, item.w, item.h))
            return;

    if(snapshot.view.engineMenu)return;
    const int face = std::clamp (snapshot.engine, 0, 2);
    std::vector<Item> items;
    layoutFlat (snapshot, face, width, height, items);
    for (int itemIndex = (int) items.size() - 1; itemIndex >= 0; --itemIndex)
    {
        const auto& item = items[(size_t) itemIndex];
        if (isMarker (item.control) || (snapshot.view.rackMenu && face==2 && item.control!=PrismControl::rackAddAlgorithm && item.control!=PrismControl::rackAdd))
            continue;
        
        if (! faceContains (paper, height, item.x, item.y, item.w, item.h, screenX, screenY))
            continue;
        out->hit = true;
        out->face = face;
        out->localX = screenX;
        out->localY = screenY;
        out->control = item.control;
        out->index = item.index;
        out->sub = item.sub;
        return;
    }

    if(face==2 && snapshot.view.rackMenu) return;
    auto hitMarkers = [&] (float x, float y, float w, float h, int lane)
    {
        float designX = 0.0f, designY = 0.0f;
        if (! faceContains (paper, height, x, y, w, h, screenX, screenY))
            return false;
        if (! faceToDesign (paper, height, x, y, w, h, screenX, screenY, designX, designY))
            return false;
        const Item* best=nullptr;
        float score=1.0e9f;
        for(const auto& item:items)
        {
            if(!isMarker(item.control)||(lane>=0&&item.index!=lane))continue;
            if(designX<item.x||designY<item.y||designX>item.x+item.w||designY>item.y+item.h)continue;
            const float dx=designX-item.x-item.w*.5f,dy=designY-item.y-item.h*.5f;
            const bool matchingSide=(item.control==PrismControl::low&&dx<0)||(item.control==PrismControl::high&&dx>=0);
            const float distance=dx*dx+dy*dy-(item.index==selectedOf(snapshot,face)?8.f:0.f)-(matchingSide?3.f:0.f);
            if(distance<score){score=distance;best=&item;}
        }
        if(best)
        {
            out->hit=true;out->face=face;out->control=best->control;out->index=best->index;
            out->sub=best->sub;out->localX=designX;out->localY=designY;return true;
        }
        return false;
    };
    if (face < 2)
    {
        const FaceGraph graph = contextualGraph(snapshot,face,width,height);
        hitMarkers (graph.x, graph.y, graph.w, graph.h, -1);
    }
    else
    {
        for (int i = 3; i >= 0; --i)
        {
            const SpectralLane lane = spectralLane (snapshot,i, width, height);
            if (snapshot.rackLoaded[i] && hitMarkers (lane.x, lane.y, lane.w, lane.h, i))
                return;
        }
    }
}

extern "C" __declspec (dllexport) int prismFaceLocal (float yaw, float pitch, int width, int height, int face,
                                                      float screenX, float screenY, float* localX, float* localY)
{
    if (localX == nullptr || localY == nullptr || width < 1 || height < 1)
        return 0;
    (void) yaw;
    (void) pitch;
    (void)face;
    *localX=screenX;*localY=screenY;
    return 1;
}

extern "C" __declspec(dllexport) int prismHelpCoverage(const GuiSnapshot* snapshot,int width,int height)
{
    if(snapshot==nullptr) return -1;
    int misses=0;
    auto check=[&](PrismControl control,int face)
    {
        const auto help=parameterHelp(control,face);
        if(!help.name[0] || std::string_view(help.name)=="Display" || !help.effect[0]
           || !help.bounds[0] || !help.interaction[0]) ++misses;
    };
    for(auto item:commandDeck(*snapshot,width,height)) check(item.control,-1);
    for(int face=0;face<3;++face)
    {
        std::vector<Item> items;
        layoutFlat(*snapshot,face,width,height,items);
        for(auto item:items) check(item.control,face);
    }
    return misses;
}

extern "C" __declspec(dllexport) void prismPaintComponents(int width,int height,float dpi,unsigned char* rgba)
{
    if(!rgba||width<1||height<1)return;
    auto& state=persistentState();ensureFont(state);
    auto surface=SkSurfaces::Raster(SkImageInfo::Make(width,height,kRGBA_8888_SkColorType,kPremul_SkAlphaType));
    if(!surface)return;
    auto* c=surface->getCanvas();
    const float scale=std::max(1.f,dpi);c->scale(scale,scale);
    const float w=width/scale,h=height/scale;
    photonic::chassis(c,int(w),int(h));
    text(c,state.title,kInk,"PRISM  /  Encoder & material system",20,14,w-40,false);
    using C=PrismControl;
    const float cell=(w-142)/6;
    const std::array<photonic::EncoderSize,3> sizes{photonic::EncoderSize::primary,photonic::EncoderSize::standard,photonic::EncoderSize::trim};
    const char* names[]{"Primary 48", "Standard 36", "Trim 26"};
    const char* settings[]{"Minimum","Center","Maximum","Disabled","Hover","Dragging"};
    const float values[]{0,.5f,1,.37f,.63f,.72f};
    for(int r=0;r<3;++r)
    {
        const float y=55+r*112.f;
        photonic::panel(c,SkRect::MakeXYWH(20,y,w-40,106),photonic::Material::titanium);
        text(c,state.small,kMuted,names[r],27,y+26,95,false);
        for(int i=0;i<6;++i)
        {
            const float x=112+(i+.5f)*cell;
            text(c,state.small,kInk,settings[i],x-cell*.5f,y+6,cell,true);
            photonic::encoder(c,x,y+54,photonic::encoderGeometry(sizes[r]).radius,photonic::Encoder::frequency,values[i],i==3?kMuted:mint,i==1,i==5);
            if(i==4)line(c,x-cell*.25f,y+81,x+cell*.25f,y+81,mint,1.3f);
            char num[22];std::snprintf(num,sizeof num,"%.0f %%",values[i]*100);
            text(c,readingFont(state.small),i==3?kMuted:mint,num,x-cell*.5f,y+88,cell,true);
        }
    }
    const float y=405, pw=(w-53)/3;
    for(int i=0;i<3;++i)
    {
        const float x=20+i*(pw+6);
        photonic::panel(c,SkRect::MakeXYWH(x,y,pw,95),i==0?photonic::Material::titanium:i==1?photonic::Material::gunmetal:photonic::Material::glass);
        text(c,state.small,kInk,i==0?"Primary faceplate":i==1?"Secondary faceplate":"Anti-reflective glass",x+8,y+10,pw-16,true);
        photonic::key(c,SkRect::MakeXYWH(x+14,y+42,pw-28,28),i==1,i==2,mint);
        photonic::led(c,x+26,y+56,mint,i==1,2.5f);
        text(c,state.small,kInk,i==0?"Off":i==1?"Selected":"Pressed",x+35,y+47,pw-50,true);
    }
    surface->readPixels(SkImageInfo::Make(width,height,kRGBA_8888_SkColorType,kUnpremul_SkAlphaType),rgba,size_t(width)*4,0,0);
}

struct ControlTestRect
{
    int face,control,index,sub;
    float x,y,w,h;
};
extern "C" __declspec(dllexport) int prismControlMap(const GuiSnapshot* snapshot,int width,int height,ControlTestRect* rectangles,int capacity)
{
    if(!snapshot)return 0;
    int count=0;
    auto record=[&](int face,int control,int index,int sub,float x,float y,float w,float h)
    {
        if(rectangles&&count<capacity)rectangles[count]={face,control,index,sub,x,y,w,h};
        ++count;
    };
    for(const auto& item:commandDeck(*snapshot,width,height))record(-1,int(item.control),item.index,0,item.x,item.y,item.w,item.h);
    const int face=std::clamp(snapshot->engine,0,2);
    std::vector<Item> items;layoutFlat(*snapshot,face,width,height,items);
    for(const auto& item:items)
    {
        if(face==2&&snapshot->view.rackMenu&&item.control!=PrismControl::rackAdd&&item.control!=PrismControl::rackAddAlgorithm)continue;
        record(face,int(item.control),item.index,item.sub,item.x,item.y,item.w,item.h);
    }
    return count;
}

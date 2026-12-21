#pragma once
#include "../SpectralTelemetry.h"
#include "../EngineRouting.h"

#include <algorithm>
#include <cmath>

// Plain snapshot of the parameters the prism draws and hits.
// Filled on the UI thread. The audio thread never sees this type.
enum class PrismControl
{
    none = 0,
    bypass,
    inputGain,
    outputGain,
    phase,
    topology,
    routing,
    learn,
    intensity,
    airOn,
    airHz,
    airGain,
    bandOn,
    shape,
    slope,
    placement,
    direction,
    hz,
    q,
    gain,
    range,
    threshold,
    ratio,
    knee,
    limit,
    attack,
    release,
    boost,
    cut,
    drive,
    mix,
    model,
    algorithm,
    low,
    high,
    amount,
    order,
    target,
    recover,
    curve,
    chip,
    node,
    nodeCut,
    boostQ,
    cutQ,
    colorHz,
    colorQ,
    selectEngine,
    viewSurface,
    boostHz,
    cutHz,
    help,
    enginePower, rackAdd, rackAddAlgorithm, rackRemove, rackCollapse, rackDrag, rackScrollUp, rackScrollDown,
    engineAdd,engineAddType,engineRemove,engineDuplicate,engineDrag,enginePrev,engineNext,engineDelta,bandDelta,bandSolo,globalDelta,drawerToggle,drawerClose,smartShape,bandDelete
};

struct PrecisionControls
{
    bool operator== (const PrecisionControls&) const = default;
    int on = 0, shape = 0, slope = 0, placement = 0, direction = 0;
    float hz = 1000.0f, q = 0.7071f, gain = 0.0f, range = 0.0f, threshold = -24.0f;
    float ratio = 2.0f, knee = 3.0f, limit = 9.0f, attack = 15.0f, release = 120.0f;
};

struct ColorControls
{
    bool operator== (const ColorControls&) const = default;
    int on = 0, shape = 0, model = 0;
    float boostHz = 1000.0f, boostQ = 0.7071f, boost = 0.0f;
    float cutHz = 1500.0f, cutQ = 0.85f, cut = 0.0f;
    float colorHz = 1000.0f, colorQ = 1.0f, drive = 6.0f, mix = 0.0f;
};

struct SpectralControls
{
    bool operator== (const SpectralControls&) const = default;
    int on = 0, algorithm = 0, order = 0;
    float low = 20.0f, high = 22000.0f, amount = 0.5f, limit = 6.0f;
    float target = 0.0f, recover = 1.0f, curve[4] { 0, 0, 0, 0 };
};

struct ControlFocus
{
    int face = -1, control = 0, index = -1, sub = 0;
    bool operator== (const ControlFocus&) const = default;
};
struct UiViewState
{
    ControlFocus hover, focus, pressed;
    bool toolTip = false, help = false;
    int expandedMask = 1;
    float rackScroll = 0;
    bool rackMenu = false;
    int rackDragSlot = -1, rackDropIndex = -1;
    int drawer=0,selectedBranch=0,engineScroll=0,engineDragSlot=-1,engineDrop=-1;
    bool engineMenu=false;
    bool operator== (const UiViewState&) const = default;
};

struct GuiSnapshot
{
    bool operator== (const GuiSnapshot&) const = default;
    float sampleRate = 48000.0f;
    int latency = 4096;
    int channels = 2;
    int engine = 0;
    int bypass = 0;
    float inputGain = 0.0f, outputGain = 0.0f;
    float inL = 0.0f, inR = 0.0f, outL = 0.0f, outR = 0.0f;
    int phase = 0, phaseEffective = 0, topology = 0;
    int routing = 0, learn = 0, airOn = 0, airHz = 2;
    float intensity = 0.0f, airGain = 0.0f;
    int selectedPrecision = 0, selectedColor = 0, selectedSpectral = 0;
    float motion = 0.0f;
    // 0 idle, 1 depress, 2 circuit, 3 spin, 4 cut, 5 bearing, 6 prism turn, 7 lock.
    int mechanismStage = 0;
    float mechanismPhase = 0.0f;
    int mechanismTarget = 0;
    int surroundKey = 0;
    float steerX = 0.0f;
    float steerY = 0.0f;
    PrecisionControls precision[8] {};
    ColorControls color[4] {};
    SpectralControls spectral[4] {};
    prism::SpectralDisplay spectrum;
    std::array<float, 8> dynamicDb {};
    unsigned phaseStatus = 0;
    bool dynamicsValid = false;
    UiViewState view;
    std::array<int,3> engineEnabled {1,0,0};
    std::array<int,4> rackLoaded {};
    int focusedSlot=0,engineCount=3,monitorTarget=0,smartShape=1;
    std::array<int,6> chainSlots{0,1,2,-1,-1,-1};
    std::array<int,6> slotEnabled{1,0,0,0,0,0};
    std::array<int,6> slotLoaded{1,1,1,0,0,0};
};

struct FacePick
{
    bool hit = false;
    int face = -1;
    PrismControl control = PrismControl::none;
    int index = 0;
    int sub = 0;
    float localX = 0.0f;
    float localY = 0.0f;
};

// Landscape EQ faces. The long side follows the prism's horizontal chord.
// φ splits the precision workspace into the graph and the control deck.
inline constexpr float kPhi = 1.618034f;
inline constexpr float kSideW = 1200.0f;
inline constexpr float kSideH = 600.0f;
inline constexpr float kCap = 720.0f;

struct FaceGraph
{
    float x = 0, y = 0, w = 0, h = 0;
};

inline FaceGraph graphRect (int face)
{
    if (face == 1)
        return { 24.0f, 46.0f, 1152.0f, 188.0f };
    return { 22.0f, 48.0f, 730.0f, 516.0f };
}

inline float prismHzToX (float hz, float origin, float width)
{
    const float clamped = std::clamp (hz, 20.0f, 22000.0f);
    const float t = std::log (clamped / 20.0f) / std::log (1100.0f);
    return origin + t * width;
}

inline float prismXToHz (float pixel, float origin, float width)
{
    const float t = width > 1.0f ? std::clamp ((pixel - origin) / width, 0.0f, 1.0f) : 0.0f;
    return 20.0f * std::pow (1100.0f, t);
}

inline float prismDbToY (float db, float origin, float height)
{
    return origin + (24.0f - db) / 48.0f * height;
}

inline float prismYToDb (float pixel, float origin, float height)
{
    const float t = height > 1.0f ? std::clamp ((pixel - origin) / height, 0.0f, 1.0f) : 0.0f;
    return 24.0f - 48.0f * t;
}

struct PageBody
{
    float x = 0.0f, y = 0.0f, w = 1.0f, h = 1.0f;
};

inline constexpr float uiMargin = 16.0f;
inline constexpr float uiGap = 8.0f;
inline PageBody pageBody (int width, int height)
{
    return { uiMargin, 102.0f, std::max (1.0f, float (width) - uiMargin * 2),
             std::max (1.0f, float (height) - 176.0f) };
}

inline float inspectorWidth (int face, int width)
{
    const float available = float (width) - 48;
    if (face == 0) return std::clamp (available * 0.38f, 340.0f, 560.0f);
    if (face == 1) return std::clamp (available * 0.34f, 300.0f, 490.0f);
    return std::clamp (available * 0.34f, 304.0f, 500.0f);
}

struct WorkspaceLayout
{
    PageBody body;
    FaceGraph screen, inspector, rack, lower, air;
};

inline WorkspaceLayout workspaceLayout (int face, int width, int height)
{
    WorkspaceLayout l;
    l.body = pageBody (width, height);
    const auto& b = l.body;
    const float dw = inspectorWidth (face, width);
    const float left = b.w - dw - uiGap;
    const float screenH = std::round (b.h * (face == 0 ? 0.54f : face == 1 ? 0.46f : 0.57f));
    const float rackH = face == 0 ? 70.0f : face == 1 ? 60.0f : 0.0f;
    l.screen = { b.x, b.y, left, screenH };
    l.inspector = { b.x + left + uiGap, b.y, dw, b.h };
    l.rack = { b.x, b.y + screenH + uiGap, left, rackH };
    const float y = face == 2 ? l.rack.y : l.rack.y + rackH + uiGap;
    l.lower = { b.x, y, left, b.y + b.h - y };
    l.air = { l.inspector.x, b.y + b.h - 110, dw, 110 };
    return l;
}

inline FaceGraph flatGraph (int face, int width, int height)
{
    const auto r = workspaceLayout (face, width, height).screen;
    return { r.x + 40, r.y + 42, r.w - 78, r.h - 66 };
}

inline WorkspaceLayout contextualLayout(const GuiSnapshot& snapshot,int face,int width,int height)
{
    if(face==2)return workspaceLayout(face,width,height);
    WorkspaceLayout l;
    l.body=pageBody(width,height);
    const auto b=l.body;
    const float drawerHeight=snapshot.view.drawer==0?0.f:snapshot.view.drawer==1?126.f:224.f;
    const float rackHeight=43.f;
    const float graphHeight=b.h-rackHeight-uiGap-(drawerHeight>0?drawerHeight+uiGap:0);
    l.screen={b.x,b.y,b.w,graphHeight};
    l.rack={b.x,b.y+graphHeight+uiGap,b.w,rackHeight};
    l.lower={b.x,l.rack.y+rackHeight+uiGap,b.w,drawerHeight};
    return l;
}
inline FaceGraph contextualGraph(const GuiSnapshot& snapshot,int face,int width,int height)
{
    const auto r=contextualLayout(snapshot,face,width,height).screen;
    return {r.x+40,r.y+42,r.w-78,r.h-66};
}
struct EngineRackGeometry
{
    std::array<int,6> visible{-1,-1,-1,-1,-1,-1};
    int count=0,first=0,maxScroll=0;
    float start=150,cell=112;
};
inline EngineRackGeometry engineRackGeometry(const GuiSnapshot& s,int width)
{
    EngineRackGeometry r;
    const int capacity=std::max(1,int((width-400)/r.cell));
    r.maxScroll=std::max(0,s.engineCount-capacity);
    r.first=std::clamp(s.view.engineScroll,0,r.maxScroll);
    r.count=std::min(capacity,s.engineCount-r.first);
    for(int i=0;i<r.count;++i)r.visible[i]=s.chainSlots[i+r.first];
    return r;
}
inline int suggestedShape(float hz,float db,float q)
{
    if(db<-12&&q>8)return 5;
    if(hz<40&&db<-7)return 3;
    if(hz<120)return 1;
    if(hz>12000&&db<-7)return 4;
    if(hz>6000&&std::abs(db)>1)return 2;
    return 0;
}
inline FaceGraph quickEditorRect(const GuiSnapshot& s,int face,int width,int height)
{
    if(face>=2||s.view.drawer==0)return {};
    const auto g=contextualGraph(s,face,width,height);
    const auto& p=s.precision[std::clamp(s.selectedPrecision,0,7)];
    const auto& c=s.color[std::clamp(s.selectedColor,0,3)];
    const float hz=face==0?p.hz:s.view.selectedBranch?c.cutHz:c.boostHz;
    const float db=face==0?(p.shape<=2?p.gain:0.f):s.view.selectedBranch?-c.cut:c.boost;
    const float nx=prismHzToX(hz,g.x,g.w),ny=prismDbToY(db,g.y,g.h);
    constexpr float w=246,h=64;
    const float x=nx+w+18<g.x+g.w?nx+18:nx-w-18;
    const float y=std::clamp(ny-h*.5f,g.y,g.y+std::max(0.f,g.h-h));
    return {std::clamp(x,g.x,g.x+g.w-w),y,w,h};
}

struct SpectralLane { float x = 0, y = 0, w = 1, h = 1; };

inline SpectralLane spectralLane (int index, int width, int height)
{
    const auto r = workspaceLayout (2, width, height).inspector;
    const float h = (r.h - 124.0f - 3 * 6.0f) / 4.0f;
    return { r.x, r.y + index * (h + 6), r.w, h };
}

struct SpectralStack
{
    float chipY = 0, algoY = 0, amountY = 0, freqY = 0, knobY = 0;
};

inline SpectralStack spectralStack (const SpectralLane& lane)
{
    return { lane.y + 4, lane.y + 4, lane.y + lane.h - 31, lane.y + 34, lane.y + 26 };
}

inline float rangeStart (const SpectralLane& lane) { return lane.x + 14; }
inline float rangeWidth (const SpectralLane& lane) { return lane.w - 28; }
inline float amountStart (const SpectralLane& lane) { return lane.x + 12; }
inline float amountWidth (const SpectralLane& lane) { return (lane.w - 24) * 0.44f; }
inline float spectralColumn (int index) { return 16.0f + float (index) * 296.0f; }
inline float spectralRow (int) { return 108.0f; }
inline constexpr float spectralAmountWidth = 270.0f;
inline constexpr float spectralRangeWidth = 270.0f;

struct RackGeometry
{
    FaceGraph viewport;
    std::array<int,4> slots {-1,-1,-1,-1};
    std::array<SpectralLane,4> lanes {};
    int count = 0;
    float maxScroll = 0;
};

inline RackGeometry rackGeometry (const GuiSnapshot& snapshot, int width, int height)
{
    RackGeometry result;
    const auto d = workspaceLayout (2,width,height).inspector;
    result.viewport = {d.x,d.y+32,d.w,d.h-150};
    for(int i=0;i<4;++i)
        if(snapshot.rackLoaded[i]) result.slots[result.count++]=i;
    std::stable_sort(result.slots.begin(),result.slots.begin()+result.count,
        [&snapshot](int a,int b){return snapshot.spectral[a].order<snapshot.spectral[b].order;});
    float total=0;
    for(int k=0;k<result.count;++k)
        total += ((snapshot.view.expandedMask & (1<<result.slots[k])) ? 116.f : 46.f)+5.f;
    result.maxScroll=std::max(0.f,total-result.viewport.h);
    float y=result.viewport.y-std::clamp(snapshot.view.rackScroll,0.f,result.maxScroll);
    for(int k=0;k<result.count;++k)
    {
        const int i=result.slots[k];
        const float h=(snapshot.view.expandedMask & (1<<i)) ? 116.f : 46.f;
        result.lanes[i]={d.x,y,d.w,h};
        y+=h+5;
    }
    return result;
}
inline SpectralLane spectralLane (const GuiSnapshot& snapshot,int index,int width,int height)
{
    return rackGeometry(snapshot,width,height).lanes[std::clamp(index,0,3)];
}

inline bool moveRackSlot(RackGeometry& rack,int slot,int destination)
{
    auto first=rack.slots.begin(),last=first+rack.count;
    auto old=std::find(first,last,slot);
    if(old==last||destination<0||destination>=rack.count)return false;
    auto dest=first+destination;
    if(old<dest)std::rotate(old,old+1,dest+1);
    else if(old>dest)std::rotate(dest,old,old+1);
    return true;
}

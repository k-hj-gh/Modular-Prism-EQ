#include "PhotonicMaterials.h"

#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkSamplingOptions.h"
#include "include/core/SkSurface.h"
#include <vector>
#include "include/effects/SkGradientShader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace photonic
{
namespace
{
constexpr float pi = std::numbers::pi_v<float>;

float noise(int x, int y)
{
    uint32_t n = uint32_t(x) * 747796405u + uint32_t(y) * 2891336453u + 277803737u;
    n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u;
    return float((n >> 22u) ^ n) / float(UINT32_MAX);
}

SkColor shade(SkColor color, float delta)
{
    const auto channel=[delta](unsigned v){return std::clamp(int(float(v)+delta),0,255);};
    return SkColorSetRGB(channel(SkColorGetR(color)),channel(SkColorGetG(color)),channel(SkColorGetB(color)));
}

SkPath chamfer(SkRect r,float cut)
{
    cut=std::max(0.f,std::min({cut,r.width()*.25f,r.height()*.25f}));
    SkPath p;
    p.moveTo(r.left()+cut,r.top());p.lineTo(r.right()-cut,r.top());
    p.lineTo(r.right(),r.top()+cut);p.lineTo(r.right(),r.bottom()-cut);
    p.lineTo(r.right()-cut,r.bottom());p.lineTo(r.left()+cut,r.bottom());
    p.lineTo(r.left(),r.bottom()-cut);p.lineTo(r.left(),r.top()+cut);p.close();
    return p;
}
void fill(SkCanvas* c,const SkPath& path,SkColor color)
{
    SkPaint p;p.setAntiAlias(true);p.setColor(color);c->drawPath(path,p);
}
void line(SkCanvas* c,float x,float y,float xx,float yy,SkColor color,float width=1)
{
    SkPaint p;p.setAntiAlias(true);p.setColor(color);p.setStrokeWidth(width);c->drawLine(x,y,xx,yy,p);
}
void circle(SkCanvas* c,float x,float y,float r,SkColor color)
{
    SkPaint p;p.setAntiAlias(true);p.setColor(color);c->drawCircle(x,y,r,p);
}
void gradient(SkCanvas* c,const SkPath& path,SkRect r,SkColor a,SkColor b,SkColor d)
{
    const SkPoint pts[]{{r.left(),r.top()},{r.right()*.25f+r.left()*.75f,r.bottom()}};
    const SkColor colors[]{a,b,d}; const float stops[]{0,.30f,1};
    SkPaint p;p.setAntiAlias(true);
    p.setShader(SkGradientShader::MakeLinear(pts,colors,stops,3,SkTileMode::kClamp));c->drawPath(path,p);
}

sk_sp<SkImage> materialTexture(Material material)
{
    constexpr int width=192,height=128;
    SkBitmap bitmap;bitmap.allocN32Pixels(width,height);
    using T=IndustrialDesignTokens;
    constexpr SkColor base[]{T::faceplate,T::secondaryFaceplate,0xff56626c,T::glass,T::pocket,T::cap};
    for(int y=0;y<height;++y)
        for(int x=0;x<width;++x)
        {
            const float grain=noise(x,y)-.5f;
            const float brushed=(noise(0,y)-.5f)*7.f+(noise(x/24,y)-.5f)*3.f;
            float delta=grain*4;
            switch(material)
            {
                case Material::titanium: delta=grain*3+brushed*.2f; break;
                case Material::gunmetal: delta=grain*3+brushed*.3f;break;
                case Material::silver: delta=grain*3+brushed*.6f;break;
                case Material::glass: delta=grain*.8f;break;
                case Material::cavity: delta=grain*2;break;
                case Material::ceramic: delta=grain*1.5f;break;
            }
            *bitmap.getAddr32(x,y)=shade(base[int(material)],delta);
        }
    bitmap.setImmutable();
    return SkImages::RasterFromBitmap(bitmap);
}

const SkImage* texture(Material m)
{
    static thread_local std::array<sk_sp<SkImage>,6> cache;
    auto& slot=cache[int(m)];
    if(!slot) slot=materialTexture(m);
    return slot.get();
}

void surface(SkCanvas* c,SkRect r,Material m,float cut)
{
    const auto path=chamfer(r,cut);
    c->save(); c->clipPath(path,true);
    if(auto* img=texture(m))
    {
        SkPaint p;
        p.setShader(img->makeShader(SkTileMode::kRepeat,SkTileMode::kRepeat,SkSamplingOptions(SkFilterMode::kLinear)));
        c->drawRect(r,p);
    }
    // A single overhead strip light, with a low-amplitude reflected floor.
    if(m==Material::glass)
    {
        gradient(c,path,r,0x284d779f,0x040d2139,0x19000108);
        const SkRect top=SkRect::MakeXYWH(r.left(),r.top(),r.width(),r.height()*.36f);
        SkPath reflection;
        reflection.moveTo(top.left(),top.top());reflection.lineTo(top.right(),top.top());
        reflection.lineTo(top.right(),top.bottom()*.65f+top.top()*.35f);
        reflection.lineTo(top.left(),top.bottom());reflection.close();
        gradient(c,reflection,top,0x145b9bc0,0x063b5d88,0x00000000);
    }
    else gradient(c,path,r,0x0f6e8296,0x03000000,0x1600040b);
    c->restore();
}

void fastener(SkCanvas* c,float x,float y)
{
    circle(c,x,y+.5f,3.8f,0xff090c10);circle(c,x,y,2.9f,0xff414c55);
    line(c,x-1.5f,y+1.5f,x+1.5f,y-1.5f,0xff111820,1.25f);
    line(c,x-1.6f,y-1.65f,x+.1f,y-2.3f,0xff84919a,.7f);
}

sk_sp<SkImage> encoderTexture(EncoderSize family,int phase)
{
    using T=IndustrialDesignTokens;
    const auto geometry=encoderGeometry(family);
    const int size=geometry.textureSize;
    SkBitmap image;image.allocN32Pixels(size,size);
    constexpr float projection=EncoderGeometry::projection;
    constexpr float topY=EncoderGeometry::topY,baseY=EncoderGeometry::baseY;
    constexpr float outer=EncoderGeometry::gripRadius,cap=EncoderGeometry::capRadius;
    const float rotation=phase*(2*pi/12.f);
    const bool trim=family==EncoderSize::trim;
    for(int iy=0;iy<size;++iy)
        for(int ix=0;ix<size;++ix)
        {
            const float x=(ix+.5f-size*.5f)/(size*.44f),y=(iy+.5f-size*.5f)/(size*.44f);
            const float contact=std::hypot(x,(y-.105f)/.92f);
            SkColor pixel=SK_ColorTRANSPARENT;
            if(contact<1.02f)
                pixel=SkColorSetARGB(std::clamp(int((1.02f-contact)*1200),0,140),0,0,0);
            const float ring=std::hypot(x,(y-.095f)/.91f);
            if(ring<.94f)
            {
                const float angle=std::atan2((y-.095f)/.91f,x);
                const float light=16*std::cos(angle+2.2f);
                pixel=shade(0xff46515a,light);
                if(ring<.89f)pixel=shade(0xff11191f,light*.25f);
            }
            if(std::abs(x)<outer)
            {
                const float side=std::sqrt(std::max(0.f,outer*outer-x*x))*projection;
                if(y>=topY+side&&y<=baseY+side)
                {
                    const float theta=std::asin(x/outer);
                    const float key=std::max(0.f,-.48f*std::sin(theta)+.88f*std::cos(theta));
                    // Phase changes only the groove pattern. The light vector is fixed.
                    const float groove=std::cos(theta*geometry.grooves-rotation);
                    const float reflected=std::pow(key,16.f)*18.f;
                    pixel=shade(T::grip,groove*(trim?4.f:7.f)+reflected+key*12.f-12.f);
                    if(y>baseY+side-.025f)pixel=shade(pixel,-10);
                }
            }
            const float ty=(y-topY)/projection;
            const float theta=std::atan2(ty,x);
            const float radius=std::hypot(x,ty);
            if(radius<=outer)
            {
                const float directional=std::cos(theta+2.2f);
                if(radius>cap)
                {
                    pixel=shade(T::edge,directional*27.f-22.f);
                    if(radius>outer-.024f)pixel=shade(pixel,directional*12.f);
                }
                else
                {
                    const float nx=x*.39f/cap,ny=ty*.39f/cap;
                    const float nz=std::sqrt(std::max(0.f,1-nx*nx-ny*ny));
                    const float diffuse=std::max(0.f,-.47f*nx-.53f*ny+.71f*nz);
                    const float roughness=(noise(ix,iy)-.5f)*(trim?1.2f:2.4f);
                    pixel=shade(T::cap,diffuse*31.f-18.f+roughness);
                    if(radius>cap-.018f)pixel=shade(pixel,directional*13.f);
                }
            }
            *image.getAddr32(ix,iy)=SkPreMultiplyColor(pixel);
        }
    image.setImmutable();
    return SkImages::RasterFromBitmap(image);
}

const SkImage* encoderImage(EncoderSize size,int phase)
{
    static thread_local std::array<std::array<sk_sp<SkImage>,12>,3> cache;
    auto& slot=cache[int(size)][std::clamp(phase,0,11)];
    if(!slot)slot=encoderTexture(size,phase);
    return slot.get();
}

}

void chassis(SkCanvas* c,int width,int height)
{
    using T=IndustrialDesignTokens;
    c->clear(0xff10151a);
    const auto frame=SkRect::MakeXYWH(2,2,float(width-4),float(height-4));
    gradient(c,chamfer(frame,PanelGeometry::chassisBevel),frame,0xff5a656e,0xff343e46,0xff171e24);
    const auto inner=frame.makeInset(2,2);
    fill(c,chamfer(inner,2),T::chassis);
    line(c,6,73,width-6.f,73,0xff10171d,1.2f);
    line(c,6,74,width-6.f,74,0xff4c5760,.65f);
}
static void paintPanel(SkCanvas* c,SkRect r,Material m)
{
    if(r.width()<8||r.height()<8)return;
    const bool sunk=m==Material::glass||m==Material::cavity;
    const float cut=sunk?PanelGeometry::displayBevel:PanelGeometry::faceplateBevel;
    fill(c,chamfer(r.makeOffset(0,1),cut),0xff11171d);
    gradient(c,chamfer(r,cut),r,sunk?0xff414c55:0xff56616a,sunk?0xff272f37:0xff414b53,0xff182129);
    const auto lip=r.makeInset(sunk?2.f:1.f,sunk?2.f:1.f);
    fill(c,chamfer(lip,cut-1),sunk?0xff03070b:0xff111820);
    const auto inner=lip.makeInset(sunk?1.f:.5f,sunk?1.f:.5f);
    surface(c,inner,m,std::max(1.f,cut-2));
    if(sunk)line(c,inner.left()+5,inner.top()+.5f,inner.right()-5,inner.top()+.5f,0x554c7493,.8f);
}

void panel(SkCanvas* c,SkRect r,Material m,SkColor accent)
{
    if(r.width()<8||r.height()<8)return;
    // The per-renderer cache is bounded and keyed by physical size and material.
    struct Entry { int w,h,scale; Material material; sk_sp<SkImage> image; uint64_t used; };
    static thread_local std::vector<Entry> cache;
    static thread_local uint64_t age=0;
    static thread_local size_t bytes=0;
    const int scale=c->getTotalMatrix().getScaleX()>1.25f?2:1;
    const int w=int(std::ceil(r.width())),h=int(std::ceil(r.height()))+3;
    const size_t cost=size_t(w)*h*scale*scale*4;
    constexpr size_t budget=64u*1024*1024;
    auto found=std::find_if(cache.begin(),cache.end(),[=](const Entry& e){return e.w==w&&e.h==h&&e.scale==scale&&e.material==m;});
    if(found==cache.end())
    {
        while(!cache.empty()&&(bytes+cost>budget||cache.size()>=100))
        {
            const auto oldest=std::min_element(cache.begin(),cache.end(),[](const Entry& a,const Entry& b){return a.used<b.used;});
            bytes-=size_t(oldest->w)*oldest->h*oldest->scale*oldest->scale*4;
            cache.erase(oldest);
        }
        auto surface=SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w*scale,h*scale));
        if(!surface||cost>budget){paintPanel(c,r,m);return;}
        auto* painter=surface->getCanvas();painter->clear(SK_ColorTRANSPARENT);painter->scale(float(scale),float(scale));
        paintPanel(painter,SkRect::MakeWH(float(w),float(h-3)),m);
        cache.push_back({w,h,scale,m,surface->makeImageSnapshot(),++age});
        found=std::prev(cache.end());bytes+=cost;
    }
    found->used=++age;
    c->drawImageRect(found->image.get(),SkRect::MakeXYWH(r.left(),r.top(),r.width(),r.height()+3),SkSamplingOptions(SkFilterMode::kLinear));
    if(accent)line(c,r.left()+6,r.top()+1.5f,r.left()+std::min(59.f,r.width()*.35f),r.top()+1.5f,accent,1.2f);
}
void key(SkCanvas* c,SkRect r,bool selected,bool pressed,SkColor accent)
{
    if(r.width()<4||r.height()<4)return;
    fill(c,chamfer(r,PanelGeometry::keyBevel),0xff141b21);
    const auto inner=r.makeInset(1.3f,1.3f).makeOffset(0,pressed?1.f:0.f);
    gradient(c,chamfer(inner,2),inner,selected?0xff37464e:0xff414b53,selected?0xff2a353d:0xff303a42,0xff252d35);
    line(c,r.left()+4,r.bottom()-2,r.right()-4,r.bottom()-2,selected?accent:0xff12181e,selected?1.3f:.7f);
}

void led(SkCanvas* c,float x,float y,SkColor color,bool lit,float radius)
{
    circle(c,x,y,radius+1.7f,0xff070d14);
    circle(c,x,y,radius+.8f,0xff4a5660);
    if(lit) circle(c,x,y,radius+2.f,SkColorSetA(color,35));
    circle(c,x,y,radius,lit?color:0xff24323b);
    if(lit)circle(c,x-.6f,y-.8f,radius*.32f,0xffe8f8ff);
}

EncoderSize sizeForRadius(float radius)
{
    return radius>=21.f?EncoderSize::primary:radius>=15.5f?EncoderSize::standard:EncoderSize::trim;
}

void encoder(SkCanvas* c,float x,float y,float radius,Encoder family,float normalized,SkColor accent,bool bipolar,bool pressed)
{
    const auto size=sizeForRadius(radius);
    const auto g=encoderGeometry(size);
    const float rn=std::clamp(normalized,0.f,1.f);
    const float angle=135+rn*270;
    const float radians=angle*pi/180;
    const float grooveTurns=radians*g.grooves/(2*pi);
    const int phase=int(std::floor((grooveTurns-std::floor(grooveTurns))*12));
    const auto* img=encoderImage(size,phase);
    const float outer=radius*1.10f;
    const int ticks=g.ticks;
    for(int i=0;i<=ticks;++i)
    {
        const float a=(135.f+i*270.f/ticks)*pi/180;
        const float co=std::cos(a),si=std::sin(a);
        const bool major=i%4==0;
        line(c,x+co*(radius+1),y+si*(radius+1),x+co*(radius+(major?3.5f:2.5f)),y+si*(radius+(major?3.5f:2.5f)),major?0xff98a6af:0xff687781,major?.9f:.65f);
    }
    if(img)c->drawImageRect(img,SkRect::MakeXYWH(x-outer,y-outer+(pressed?.5f:0.f),2*outer,2*outer),SkSamplingOptions(SkFilterMode::kLinear));
    const float cy=y+radius*EncoderGeometry::topY;
    const float dx=std::cos(radians),dy=std::sin(radians)*EncoderGeometry::projection;
    line(c,x+dx*radius*.30f,cy+dy*radius*.30f,x+dx*radius*.66f,cy+dy*radius*.66f,0xff182229,2.7f);
    line(c,x+dx*radius*.32f,cy+dy*radius*.32f,x+dx*radius*.65f,cy+dy*radius*.65f,accent,1.45f);
    if(bipolar)line(c,x,y-radius-2.5f,x,y-radius-5.0f,0xffa7b2ba,1);
    const float px=x+std::cos(radians)*(radius+2.1f),py=y+std::sin(radians)*(radius+2.1f);
    circle(c,px,py,pressed?2.1f:1.65f,accent);
    (void)family;
}
void opticalWindow(SkCanvas* c,SkRect r,float low,float high,SkColor accent,bool enabled)
{
    panel(c,r,Material::glass);
    const auto in=r.makeInset(4,4);
    for(int i=0;i<=12;++i)
    {
        const float x=in.left()+in.width()*i/12.f;
        line(c,x,in.top()+1,x,in.bottom()-1,0xff23384c,.6f);
    }
    const float lo=std::lerp(in.left(),in.right(),std::clamp(low,0.f,1.f));
    const float hi=std::lerp(in.left(),in.right(),std::clamp(high,0.f,1.f));
    SkPaint p;p.setColor(SkColorSetA(accent,enabled?45:14));
    c->drawRect(SkRect::MakeLTRB(lo,in.top(),hi,in.bottom()),p);
    line(c,lo,in.centerY(),hi,in.centerY(),enabled?accent:0xff526372,1.6f);
}

void algorithmGlyph(SkCanvas* c,SkRect r,int algorithm,SkColor color)
{
    SkPath p;
    const auto xy=[&](float x,float y){return SkPoint{r.left()+x*r.width(),r.top()+y*r.height()};};
    auto move=[&](float x,float y){p.moveTo(xy(x,y));};
    auto to=[&](float x,float y){p.lineTo(xy(x,y));};
    move(.04f,.45f);
    switch(algorithm)
    {
        case 0:to(.27f,.45f);to(.46f,.83f);to(.63f,.45f);to(.96f,.45f);break;
        case 1:to(.26f,.64f);to(.54f,.16f);to(.78f,.52f);to(.96f,.34f);break;
        case 2:for(int i=0;i<4;++i){float x=.13f+i*.23f;move(x,.92f);to(x,.12f+i*.16f);}break;
        case 3:to(.24f,.72f);to(.48f,.35f);to(.70f,.17f);to(.96f,.53f);break;
        default: for(int i=0;i<4;++i){float x=.13f+i*.23f;move(x,.92f);to(x,i==2?.46f:.12f+i*.12f);}break;
    }
    SkPaint pen;pen.setAntiAlias(true);pen.setColor(color);pen.setStyle(SkPaint::kStroke_Style);pen.setStrokeWidth(1.4f);c->drawPath(p,pen);
}
}

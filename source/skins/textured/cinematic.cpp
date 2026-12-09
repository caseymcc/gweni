/*
 *  Gweni
 *  See license in gweni.h
 */

#include "gweni/skins/textured/cinematic.h"

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace skin
{
namespace textured
{
namespace cinematic
{

namespace
{

//! A Tokyo Night lightness and the cinematic colour it maps to.
struct Knot
{
    float lightness;
    Color color;
};

//! The neutral ramp: the Tokyo Night base colours' HSL lightness (BgDark, Bg,
//! Surf, SurfHi, SurfHover, Muted, FgDark, Fg) on the tokens, black and white
//! at the ends.
const Knot neutralRamp[]={
    {0.0f, Color(0, 0, 0)},
    {0.102f, PanelBgDark},
    {0.125f, PanelBg},
    {0.225f, ControlBg},
    {0.306f, ControlBgHi},
    {0.349f, ControlHover},
    {0.437f, Muted},
    {0.751f, TextSecondary},
    {0.857f, TextPrimary},
    {1.0f, Color(255, 255, 255)},
};

//! Tokyo Night's accent blue's lightness: an accent this light maps to Accent.
const float accentLightness=0.725f;

unsigned char channel(float value)
{
    return static_cast<unsigned char>(std::clamp(std::lround(value), 0L, 255L));
}

Color mix(const Color &a, const Color &b, float t, unsigned char alpha)
{
    return Color(channel(a.r+(b.r-a.r)*t), channel(a.g+(b.g-a.g)*t), channel(a.b+(b.b-a.b)*t), alpha);
}

//! The surface's colours remapped, its two fills averaged (cinematic fills are
//! flat), its radius at the token when it is the window or control radius.
tokyonight::Surface flat(const tokyonight::Surface &surface)
{
    tokyonight::Surface out=surface;
    const Color top=remap(surface.top);
    const Color bottom=remap(surface.bottom);
    const Color fill=mix(top, bottom, 0.5f, channel(0.5f*(top.a+bottom.a)));

    out.top=fill;
    out.bottom=fill;
    out.border=remap(surface.border);
    if(out.radius >= Radius)
        out.radius=Radius;
    return out;
}

tokyonight::Surface solid(const Color &fill, const Color &border, float radius)
{
    return tokyonight::Surface{fill, fill, border, radius, 1.0f};
}

}//namespace

controls::Base::OpacityStates panelOpacity()
{
    controls::Base::OpacityStates states;

    states.idle=PanelOpacity;
    states.focused=FocusedOpacity;
    states.inactive=InactiveOpacity;
    states.text=1.0f;
    states.inactiveText=InactiveText;
    return states;
}

Color remap(const Color &tokyo)
{
    const int high=std::max({tokyo.r, tokyo.g, tokyo.b});
    const int low=std::min({tokyo.r, tokyo.g, tokyo.b});
    const float lightness=(high+low)/510.0f;
    const float chroma=(high-low)/255.0f;
    float hue=0.0f;

    if(high != low)
    {
        const float span=float(high-low);

        if(high == tokyo.r)
            hue=60.0f*std::fmod((tokyo.g-tokyo.b)/span+6.0f, 6.0f);
        else if(high == tokyo.g)
            hue=60.0f*((tokyo.b-tokyo.r)/span+2.0f);
        else
            hue=60.0f*((tokyo.r-tokyo.g)/span+4.0f);
    }

    // a colour of state (red, green, yellow, orange) keeps its meaning
    if((chroma >= 0.25f) && ((hue < 180.0f) || (hue > 300.0f)))
        return tokyo;
    // Tokyo Night's blues and violets: the warm accent
    if(chroma >= 0.25f)
    {
        if(lightness <= accentLightness)
            return mix(PanelBg, Accent, lightness/accentLightness, tokyo.a);
        return mix(Accent, Color(255, 255, 255), (lightness-accentLightness)/(1.0f-accentLightness), tokyo.a);
    }
    for(size_t i=1; i < sizeof(neutralRamp)/sizeof(neutralRamp[0]); ++i)
    {
        const Knot &lo=neutralRamp[i-1];
        const Knot &hi=neutralRamp[i];

        if(lightness <= hi.lightness)
            return mix(lo.color, hi.color, (lightness-lo.lightness)/(hi.lightness-lo.lightness), tokyo.a);
    }
    return Color(255, 255, 255, tokyo.a);
}

TexturedSkin::ThemeValues theme(const TexturedSkin::ThemeValues &tokyo)
{
    TexturedSkin::ThemeValues out=tokyo;
    const Color line=mix(PanelBg, ControlBg, 0.75f, 255);

    for(auto &entry:out.surfaces)
        entry.second=flat(entry.second);
    for(auto &entry:out.textColors)
        entry.second=remap(entry.second);

    auto set=[&](const char *name, const tokyonight::Surface &surface)
    {
        auto iter=out.surfaces.find(name);

        if(iter != out.surfaces.end())
            iter->second=surface;
    };

    set("Window", solid(PanelBg, line, Radius));
    set("WindowInact", solid(PanelBg, line, Radius));
    set("Panel", solid(PanelBg, line, Radius));
    set("Menu", solid(PanelBg, line, Radius));
    set("MenuStrip", solid(PanelBg, PanelBg, 0.0f));
    set("Tooltip", solid(ControlBg, Muted, Radius));
    set("ButtonNormal", solid(ControlBg, line, Radius));
    set("ButtonHover", solid(ControlHover, Accent, Radius));
    set("ButtonDown", solid(ControlBgHi, Accent, Radius));
    set("ButtonFocus", solid(ControlBg, Accent, Radius));
    // the proposal's workspace switch (p4): the chosen segment a tan fill with dark text
    set("SegmentOn", solid(Accent, Accent, Radius));
    set("SegmentOnHover", solid(mix(Accent, TextPrimary, 0.25f, 255), Accent, Radius));
    if(auto text=out.textColors.find("SegmentSelected"); text != out.textColors.end())
        text->second=PanelBg;
    out.metrics["ControlHeight"]=ControlHeight;
    out.metrics["HeaderHeight"]=HeaderHeight;
    return out;
}

}//namespace cinematic
}//namespace textured
}//namespace skin
}//namespace gweni

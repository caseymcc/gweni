/*
 *  Gweni
 *  See license in gweni.h
 *
 *  The cinematic token set (skins/textured/cinematic.h): cinematic::theme()
 *  made from the compiled Tokyo Night theme (a real, un-init()'d TexturedSkin's
 *  captureTheme()) puts the window, panel and button surfaces on the tokens,
 *  makes every surface flat with its radius at most the token's, maps the
 *  neutral text colours onto the text tokens and every blue or violet onto the
 *  warm accent, keeps the colours of state (red, green), sets the
 *  ControlHeight and HeaderHeight metrics, and applies through applyTheme()
 *  as it was made. The surfaces are process globals: each case puts the
 *  compiled theme back.
 */
#include "headlessFixture.h"

#include <gweni/skins/textured/cinematic.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <algorithm>

using namespace gweni;
namespace cinematic=gweni::skin::textured::cinematic;
namespace tokyonight=gweni::skin::textured::tokyonight;

namespace
{

bool same(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

//! A theme the skin applies for one case, the compiled theme put back after.
struct Themed
{
    test::StubRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    skin::textured::TexturedSkin::ThemeValues compiled;

    Themed()
    {
        compiled=skin.captureTheme();
    }

    ~Themed()
    {
        skin.applyTheme(compiled);
    }
};

}//namespace

TEST_CASE("Cinematic theme: the window, panel and button surfaces are the tokens")
{
    Themed themed;
    const auto theme=cinematic::theme(themed.compiled);

    for(const char *name:{"Window", "WindowInact", "Panel", "Menu"})
    {
        CAPTURE(name);
        CHECK(same(theme.surfaces.at(name).top, cinematic::PanelBg));
        CHECK(same(theme.surfaces.at(name).bottom, cinematic::PanelBg));
        CHECK(theme.surfaces.at(name).radius == cinematic::Radius);
    }
    CHECK(same(theme.surfaces.at("ButtonNormal").top, cinematic::ControlBg));
    CHECK(same(theme.surfaces.at("ButtonHover").border, cinematic::Accent));
    CHECK(theme.metrics.at("ControlHeight") == 28);
    CHECK(theme.metrics.at("HeaderHeight") == 32);
}

TEST_CASE("Cinematic theme: a selected segment is filled with the accent and its text is the panel colour")
{
    // the proposal's workspace switch (p4): the chosen segment a tan fill with dark text
    Themed themed;
    const auto theme=cinematic::theme(themed.compiled);

    CHECK(same(theme.surfaces.at("SegmentOn").top, cinematic::Accent));
    CHECK(same(theme.surfaces.at("SegmentOn").bottom, cinematic::Accent));
    CHECK(same(theme.textColors.at("SegmentSelected"), cinematic::PanelBg));
    // hovered it stays on the accent (lighter), never back to the control colour
    const Color hover=theme.surfaces.at("SegmentOnHover").top;
    CHECK(hover.r >= cinematic::Accent.r);
    CHECK(hover.r > cinematic::ControlBg.r+0x40);
}

TEST_CASE("Cinematic theme: every surface flat, no radius over the token, no Tokyo blue left")
{
    Themed themed;
    const auto theme=cinematic::theme(themed.compiled);

    CHECK(theme.surfaces.size() == themed.compiled.surfaces.size());
    for(const auto &entry:theme.surfaces)
    {
        const tokyonight::Surface &surface=entry.second;

        CAPTURE(entry.first);
        CHECK(same(surface.top, surface.bottom));
        CHECK(surface.radius <= cinematic::Radius);
        for(const Color &color:{surface.top, surface.border})
        {
            const bool blue=(color.b > color.r+40) && (color.b > color.g+20);

            CHECK(!blue);
        }
    }
}

TEST_CASE("Cinematic theme: remap puts text on the text tokens, blue on the accent, keeps red and green")
{
    CHECK(same(cinematic::remap(tokyonight::Fg), cinematic::TextPrimary));
    CHECK(same(cinematic::remap(tokyonight::Bg), cinematic::PanelBg));
    CHECK(same(cinematic::remap(tokyonight::Surf), cinematic::ControlBg));

    const Color fgDark=cinematic::remap(tokyonight::FgDark);
    const Color blue=cinematic::remap(tokyonight::Blue);

    CHECK(std::abs(fgDark.r-cinematic::TextSecondary.r) <= 2);
    CHECK(std::abs(fgDark.b-cinematic::TextSecondary.b) <= 2);
    CHECK(std::abs(blue.r-cinematic::Accent.r) <= 2);
    CHECK(std::abs(blue.g-cinematic::Accent.g) <= 2);
    CHECK(std::abs(blue.b-cinematic::Accent.b) <= 2);
    CHECK(same(cinematic::remap(tokyonight::Red), tokyonight::Red));
    CHECK(same(cinematic::remap(tokyonight::Green), tokyonight::Green));
    CHECK(cinematic::remap(Color(0x2c, 0x30, 0x47, 0x80)).a == 0x80);
}

TEST_CASE("Cinematic theme: applyTheme() sets it as made, and the text colours are remapped")
{
    Themed themed;
    const auto theme=cinematic::theme(themed.compiled);

    themed.skin.applyTheme(theme);
    CHECK(themed.skin.captureTheme() == theme);
    CHECK(same(tokyonight::Window.top, cinematic::PanelBg));
    for(const auto &entry:theme.textColors)
    {
        CAPTURE(entry.first);
        // the selected segment's text is set from the tokens (the test above), not remapped
        if(entry.first == "SegmentSelected")
            continue;
        CHECK(same(entry.second, cinematic::remap(themed.compiled.textColors.at(entry.first))));
    }
}

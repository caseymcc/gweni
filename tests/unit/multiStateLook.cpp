/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The textured MultiStateButton renderer on a real Canvas with the
 *  StubRenderer (its Text drawn by the textured Text renderer, every other
 *  type a StubControl):
 *  - a state naming no surface draws the Button's looks (ButtonNormal,
 *    ButtonHover, ButtonDown, ButtonFocus, ButtonDisabled), and so does one
 *    naming a surface the registry does not have;
 *  - a state naming a registered surface (MultiStateAccent, ...) draws it,
 *    its hover and press moving the fill toward its border (0.35 and 0.6),
 *    focused its border ButtonFocus's (through a hover too), disabled
 *    ButtonDisabled's colours in its own radius;
 *  - the surface is read from the registry as it draws, so a theme edit of
 *    it shows once the button is marked;
 *  - a cycle, a click from one state to the next, writes the button's one
 *    primitive slot and its Text's glyphs alone and lays nothing out.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/controls/multiStateButton.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedControls.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <doctest/doctest.h>

#include <map>

using namespace gweni;
using controls::MultiStateButton;
namespace tokyonight=gweni::skin::textured::tokyonight;

namespace
{

//! Records the fill, border colour and radius of every rounded rect drawn.
class FillRecorder: public test::StubRenderer
{
public:
    void drawRoundedRect(size_t primitiveId, Rect rect, float radius, float border, Color top,
        Color bottom, Color borderColor, int zIndex) override
    {
        fill[primitiveId]=top;
        borderOf[primitiveId]=borderColor;
        radiusOf[primitiveId]=radius;
        StubRenderer::drawRoundedRect(primitiveId, rect, radius, border, top, bottom, borderColor, zIndex);
    }

    std::map<size_t, Color> fill;
    std::map<size_t, Color> borderOf;
    std::map<size_t, float> radiusOf;
};

//! The textured MultiStateButton renderer; a StubControl for every other type.
class LookSkin: public test::StubSkin
{
public:
    explicit LookSkin(test::StubRenderer *renderer): StubSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        if(typeName == "MultiStateButton")
            return std::make_unique<skin::textured::MultiStateButton>();
        if(typeName == "Text")
            return std::make_unique<skin::textured::Text>();
        return StubSkin::getControlRenderer(typeName);
    }
};

struct Scene
{
    FillRecorder renderer;
    LookSkin skin{&renderer};
    controls::Canvas *canvas;
    double clock=10.0;

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        canvas->inputMouseButton(0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    MultiStateButton *button()
    {
        MultiStateButton *control=canvas->newChild<MultiStateButton>();

        control->addState({"Plain", "", "", ""});
        control->addState({"Accent", "", "MultiStateAccent", ""});
        control->addState({"Unknown", "", "NoSuchSurface", ""});
        control->addState({"Warning", "", "MultiStateWarning", ""});
        control->setPos(20, 20);
        return control;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void settle()
    {
        for(int i=0; i < 3; ++i)
            frame();
    }

    void hover(controls::Base *control)
    {
        const Point at=control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));

        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        frame();
    }

    void away()
    {
        canvas->inputMouseMoved(390, 290, 0, 0);
        frame();
    }

    size_t slotOf(const controls::Base *control) const
    {
        std::vector<size_t> primitives, texts;

        control->getSkinControl()->appendIds(primitives, texts);
        REQUIRE(primitives.size() == 1);
        return primitives[0];
    }

    Color fillOf(const controls::Base *control) { return renderer.fill[slotOf(control)]; }
    Color borderOf(const controls::Base *control) { return renderer.borderOf[slotOf(control)]; }
};

bool same(const Color &a, const Color &b)
{
    return (a.r == b.r) && (a.g == b.g) && (a.b == b.b) && (a.a == b.a);
}

Color towards(const Color &a, const Color &b, float t)
{
    const auto mix=[t](unsigned char from, unsigned char to)
        {
            return static_cast<unsigned char>(float(from)+(float(to)-float(from))*t+0.5f);
        };

    return Color(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a));
}

} //namespace

TEST_CASE("MultiStateButton look: a state with no surface, or an unknown one, draws the Button's looks")
{
    Scene scene;
    MultiStateButton *control=scene.button();

    scene.settle();
    CHECK(same(scene.fillOf(control), tokyonight::ButtonNormal.top));
    scene.hover(control);
    CHECK(same(scene.fillOf(control), tokyonight::ButtonHover.top));
    scene.away();
    control->focus();
    scene.frame();
    CHECK(same(scene.borderOf(control), tokyonight::ButtonFocus.border));
    control->unfocus();

    control->setState(2);
    scene.frame();
    CHECK(same(scene.fillOf(control), tokyonight::ButtonNormal.top));
    control->setDisabled(true);
    scene.frame();
    CHECK(same(scene.fillOf(control), tokyonight::ButtonDisabled.top));
}

TEST_CASE("MultiStateButton look: a state's surface, with its hover, press, focus and disabled looks derived")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    const tokyonight::Surface &accent=tokyonight::MultiStateAccent;

    control->setState(1);
    scene.settle();
    CHECK(same(scene.fillOf(control), accent.top));
    CHECK(same(scene.borderOf(control), accent.border));

    scene.hover(control);
    CHECK(same(scene.fillOf(control), towards(accent.top, accent.border, 0.35f)));
    scene.canvas->inputMouseButton(0, true);
    scene.frame();
    CHECK(same(scene.fillOf(control), towards(accent.top, accent.border, 0.6f)));
    // the press's release cycles; to the warning state, whose border is not
    // the focus ring's
    scene.canvas->inputMouseButton(0, false);
    control->setState(3);
    scene.frame();
    // focused by the click, hovered: the derived fill and the focus border
    const tokyonight::Surface &warning=tokyonight::MultiStateWarning;

    REQUIRE_FALSE(same(warning.border, tokyonight::ButtonFocus.border));
    CHECK(control->isFocussed());
    CHECK(same(scene.fillOf(control), towards(warning.top, warning.border, 0.35f)));
    CHECK(same(scene.borderOf(control), tokyonight::ButtonFocus.border));
    control->setState(1);

    scene.away();
    control->unfocus();
    control->setDisabled(true);
    scene.frame();
    CHECK(same(scene.fillOf(control), tokyonight::ButtonDisabled.top));
    CHECK(same(scene.borderOf(control), tokyonight::ButtonDisabled.border));
    CHECK(scene.renderer.radiusOf[scene.slotOf(control)] == doctest::Approx(accent.radius));
}

TEST_CASE("MultiStateButton look: a theme edit of a state's surface shows once the button is marked")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    const tokyonight::Surface saved=tokyonight::MultiStateAccent;

    control->setState(1);
    scene.settle();
    tokyonight::surfaceRegistry().at("MultiStateAccent")->top=Color(1, 2, 3);
    control->redraw();
    scene.frame();
    CHECK(same(scene.fillOf(control), Color(1, 2, 3)));
    tokyonight::MultiStateAccent=saved;
}

TEST_CASE("MultiStateButton look: a cycle writes the button's slot and glyphs alone and lays nothing out")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    controls::Base *sibling=scene.canvas->newChild<MultiStateButton>();

    static_cast<MultiStateButton *>(sibling)->addState({"Other", "", "MultiStateDanger", ""});
    sibling->setPos(20, 80);
    scene.settle();
    // the mouse resting on the button, so a click's frames change no hover
    scene.hover(control);
    scene.frame();

    for(int i=0; i < 4; ++i)
    {
        CAPTURE(i);
        const size_t before=control->getState();

        scene.clock+=1.0;
        scene.canvas->inputMouseButton(0, true);
        scene.canvas->inputMouseButton(0, false);
        scene.frame();
        CHECK(control->getState() != before);
        CHECK(scene.canvas->getLayoutStats().passes == 0);
        CHECK(scene.renderer.writtenPrimitiveIds() == std::vector<size_t>{scene.slotOf(control)});
        CHECK(scene.renderer.writtenTextIds().size() == 1);
        // settled: nothing
        scene.frame();
        CHECK(scene.renderer.writtenPrimitiveIds().empty());
        CHECK(scene.renderer.writtenTextIds().empty());
    }
}

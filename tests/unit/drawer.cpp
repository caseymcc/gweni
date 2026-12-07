/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Drawer in Push mode at each edge: docked at its strip's size, an open
 *  and a close giving it its open size and laying the content beside it out
 *  in one pass, closing giving the first bounds back. setOpen() fires
 *  nothing; a strip click and Space on the focused strip fire
 *  onOpenChanged once, a strip button takes its own click. In Overlay mode
 *  the sheet is a canvas child in the floating band (above the app, below a
 *  Popup), placed beside the strip at each edge and at two canvas sizes,
 *  leaving the content beside the drawer as it is; its slide runs one
 *  animation while it moves, each frame a pure move of the content alone
 *  (no slot written outside the sheet's subtree, the content's children not
 *  laid out), the part not reached passing input through with no hit-test
 *  visit, and settles writing nothing, open and closed. Hiding the host
 *  hides the sheet, a mode switch takes it back, and deleting the drawer
 *  deletes it with its ids. A drawer floating its sheet before it has a skin
 *  (built in its page's constructor) gives the sheet the skin it is given.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/drawer.h>
#include <gweni/controls/popup.h>
#include <gweni/inputHandler.h>
#include <gweni/anim.h>
#include <gweni/platforms/platform.h>
#include <gweni/primitiveIds.h>

#include <doctest/doctest.h>

#include <algorithm>

using namespace gweni;
using controls::Drawer;
using controls::DrawerMode;
using controls::OverlayEdge;

namespace
{
class DrawControl: public test::StubControl
{
public:
    using test::StubControl::StubControl;
    void update(renderer::Base *renderer, controls::Base *control) override
    {
        for(size_t id : m_primitives)
            renderer->drawFilledRect(id, control->getRenderBounds(), control->getZIndex());
    }
};

class DrawSkin: public test::StubSkin
{
public:
    using test::StubSkin::StubSkin;
    std::unique_ptr<skin::Control> getControlRenderer(std::string type) override
    {
        const bool text=type == test::StubText::getTypeNameStatic();
        return std::make_unique<DrawControl>(this, text, std::move(type));
    }
};

struct Scene
{
    test::StubRenderer renderer;
    DrawSkin skin{&renderer};
    controls::Canvas canvas{&skin};
    double clock=0.0;
    controls::Base *host=nullptr;
    Drawer *drawer=nullptr;
    controls::Base *body=nullptr;
    controls::Base *inside=nullptr;

    Scene()
    {
        platform::setTimeSource([this]() { return clock; });
        canvas.setSize(400, 300);
    }
    ~Scene()
    {
        HoveredControl=nullptr;
        MouseFocus=nullptr;
        KeyboardFocus=nullptr;
        platform::setTimeSource(nullptr);
    }
    // A host filling the canvas: the drawer docked to its edge, the body
    // beside it, a child of fixed size in the drawer's content.
    void build(OverlayEdge edge, DrawerMode mode)
    {
        host=canvas.newChild<controls::Base>();
        host->setDock(DockPosition::Center);
        drawer=host->newChild<Drawer>();
        drawer->setEdge(edge);
        drawer->setOpenSize(120);
        drawer->setCollapsedSize(24);
        drawer->setMode(mode);
        inside=drawer->getContent()->newChild<controls::Button>();
        inside->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        inside->setBounds(4, 4, 40, 20);
        body=host->newChild<controls::Base>();
        body->setDock(DockPosition::Center);
    }
    void frame()
    {
        canvas.updateCanvas();
        canvas.renderCanvas();
        CHECK(canvas.getLayoutStats().passes <= 1);
        CHECK_FALSE(canvas.getLayoutStats().renderLayout);
        CHECK(canvas.getLayoutStats().requests == 0);
    }
    void step(double seconds)
    {
        clock+=seconds;
        frame();
    }
    void settled()
    {
        frame();
        CHECK(canvas.getUpdateStats().animsRun == 0);
        CHECK(canvas.getLayoutStats().passes == 0);
        CHECK(renderer.frameStats().primitiveSlotsWritten == 0);
        CHECK(renderer.frameStats().textSlotsWritten == 0);
    }
};

Rect expectedStrip(OverlayEdge edge, int thickness)
{
    switch(edge)
    {
    case OverlayEdge::Left: return Rect(0, 0, thickness, 300);
    case OverlayEdge::Right: return Rect(400-thickness, 0, thickness, 300);
    case OverlayEdge::Top: return Rect(0, 0, 400, thickness);
    case OverlayEdge::Bottom: return Rect(0, 300-thickness, 400, thickness);
    }
    return Rect();
}

Rect bodyBeside(OverlayEdge edge, int thickness)
{
    switch(edge)
    {
    case OverlayEdge::Left: return Rect(thickness, 0, 400-thickness, 300);
    case OverlayEdge::Right: return Rect(0, 0, 400-thickness, 300);
    case OverlayEdge::Top: return Rect(0, thickness, 400, 300-thickness);
    case OverlayEdge::Bottom: return Rect(0, 0, 400, 300-thickness);
    }
    return Rect();
}

void same(const Rect &a, const Rect &b)
{
    CHECK(a.x == b.x);
    CHECK(a.y == b.y);
    CHECK(a.w == b.w);
    CHECK(a.h == b.h);
}

void subtreeIds(controls::Base *control, std::vector<size_t> &primitives)
{
    if(const skin::Control *skin=control->getSkinControl())
    {
        std::vector<size_t> texts;
        skin->appendIds(primitives, texts);
    }
    for(auto *child : control->getActualChildren())
        subtreeIds(child, primitives);
}

class Count: public event::Handler
{
public:
    void hit(event::Info) { ++calls; }
    int calls=0;
};

// Built as an app's page builds its drawers: in its constructor, before
// newChild() gives the page its skin.
class DrawerPage: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(DrawerPage, controls::Base)
    {
        drawer=newChild<Drawer>();
        drawer->setMode(DrawerMode::Overlay);
        inside=drawer->getContent()->newChild<controls::Button>();
    }
    Drawer *drawer=nullptr;
    controls::Button *inside=nullptr;
};

const OverlayEdge Edges[]={OverlayEdge::Left, OverlayEdge::Right, OverlayEdge::Top, OverlayEdge::Bottom};
}

TEST_CASE("Drawer: push mode docks at each edge and lays the content beside it out in one pass")
{
    for(OverlayEdge edge : Edges)
    {
        CAPTURE(int(edge));
        Scene scene;
        scene.build(edge, DrawerMode::Push);
        scene.frame();
        scene.settled();
        same(scene.drawer->getBounds(), expectedStrip(edge, 24));
        same(scene.body->getBounds(), bodyBeside(edge, 24));
        CHECK(scene.drawer->getSheet()->getParent() == scene.drawer);
        CHECK(scene.drawer->getSheet()->hidden());

        scene.drawer->setOpen(true);
        scene.frame();
        CHECK(scene.canvas.getLayoutStats().passes == 1);
        same(scene.drawer->getBounds(), expectedStrip(edge, 120));
        same(scene.body->getBounds(), bodyBeside(edge, 120));
        CHECK_FALSE(scene.drawer->getSheet()->hidden());
        CHECK(scene.drawer->getContent()->getWidth() == scene.drawer->getSheet()->getWidth());
        CHECK(scene.drawer->getContent()->getHeight() == scene.drawer->getSheet()->getHeight());
        CHECK(scene.canvas.getUpdateStats().animsRun == 0);
        scene.settled();

        scene.drawer->setOpen(false);
        scene.frame();
        CHECK(scene.canvas.getLayoutStats().passes == 1);
        same(scene.drawer->getBounds(), expectedStrip(edge, 24));
        same(scene.body->getBounds(), bodyBeside(edge, 24));
        CHECK(scene.drawer->getSheet()->hidden());
        scene.settled();
    }
}

TEST_CASE("Drawer: setOpen fires nothing and the user's toggles fire onOpenChanged once")
{
    Scene scene;
    scene.build(OverlayEdge::Left, DrawerMode::Push);
    controls::Button *button=scene.drawer->addStripButton("Assets");
    Count toggles, presses;
    scene.drawer->onOpenChanged.add(&toggles, &Count::hit);
    button->onPressCaller.add(&presses, &Count::hit);
    scene.frame();

    scene.drawer->setOpen(true);
    scene.drawer->setOpen(true);
    scene.frame();
    CHECK(toggles.calls == 0);

    auto click=[&](const Rect &rect)
    {
        scene.canvas.inputMouseMoved(rect.x+rect.w/2, rect.y+rect.h/2, 0, 0);
        scene.canvas.inputMouseButton(0, true);
        scene.canvas.inputMouseButton(0, false);
        scene.frame();
    };
    const Rect chevron=scene.drawer->getStrip()->getChevronRect();
    click(Rect(chevron.x, chevron.y, chevron.w, chevron.h));
    CHECK(toggles.calls == 1);
    CHECK_FALSE(scene.drawer->isOpen());
    CHECK(scene.drawer->getStrip()->getChevronDirection() == 3);

    click(button->getCanvasBounds());
    CHECK(presses.calls == 1);
    CHECK(toggles.calls == 1);
    CHECK_FALSE(scene.drawer->isOpen());

    scene.drawer->getStrip()->focus();
    input::onKeyEvent(&scene.canvas, keys::Space, true);
    input::onKeyEvent(&scene.canvas, keys::Space, false);
    scene.frame();
    CHECK(toggles.calls == 2);
    CHECK(scene.drawer->isOpen());
    CHECK(scene.drawer->getStrip()->getChevronDirection() == 2);

    scene.drawer->setDisabled(true);
    click(Rect(chevron.x, chevron.y, chevron.w, chevron.h));
    CHECK(toggles.calls == 2);
    CHECK(scene.drawer->isOpen());
}

TEST_CASE("Drawer: overlay sheet sits beside its strip at each edge and two canvas sizes")
{
    for(OverlayEdge edge : Edges)
    {
        CAPTURE(int(edge));
        Scene scene;
        scene.build(edge, DrawerMode::Overlay);
        scene.drawer->setAnimated(false);
        scene.drawer->setOpen(true);
        scene.frame();
        auto *sheet=scene.drawer->getSheet();
        REQUIRE(sheet->getParent() == static_cast<controls::Base *>(&scene.canvas));
        CHECK(sheet->isFloating());
        for(const Point size : {Point(400, 300), Point(520, 360)})
        {
            scene.canvas.setSize(size.x, size.y);
            scene.frame();
            const Rect strip=scene.drawer->getBounds();
            Rect want;
            switch(edge)
            {
            case OverlayEdge::Left:
                CHECK(strip.w == 24);
                want=Rect(24, 0, 96, size.y);
                break;
            case OverlayEdge::Right:
                CHECK(strip.w == 24);
                want=Rect(size.x-24-96, 0, 96, size.y);
                break;
            case OverlayEdge::Top:
                CHECK(strip.h == 24);
                want=Rect(0, 24, size.x, 96);
                break;
            case OverlayEdge::Bottom:
                CHECK(strip.h == 24);
                want=Rect(0, size.y-24-96, size.x, 96);
                break;
            }
            same(sheet->getBounds(), want);
            same(scene.drawer->getContent()->getBounds(), Rect(0, 0, want.w, want.h));
            // the body keeps the room beside the strip: the sheet is over it
            CHECK(scene.body->getBounds().w+(edge == OverlayEdge::Left || edge == OverlayEdge::Right ? 24 : 0)
                == size.x);
            scene.settled();
        }
    }
}

TEST_CASE("Drawer: an overlay slide is a pure move of the content in the floating band")
{
    Scene scene;
    scene.build(OverlayEdge::Left, DrawerMode::Overlay);
    auto *popupAnchor=scene.body->newChild<controls::Base>();
    popupAnchor->setBounds(200, 100, 30, 20);
    scene.frame();
    scene.frame();
    auto *sheet=scene.drawer->getSheet();
    auto *content=scene.drawer->getContent();
    CHECK(sheet->hidden());
    const Rect body=scene.body->getBounds();
    const Rect inside=scene.inside->getBounds();
    scene.settled();

    scene.drawer->setOpen(true);
    REQUIRE(scene.drawer->isSliding());
    CHECK(anim::activeCount(scene.drawer) == 1);
    scene.frame();
    CHECK_FALSE(sheet->hidden());
    same(sheet->getBounds(), Rect(24, 0, 96, 300));
    CHECK(content->getX() < 0);
    CHECK(scene.body->getZIndex() < sheet->getZIndex());
    CHECK(scene.drawer->getZIndex() < sheet->getZIndex());

    std::vector<size_t> sheetIds;
    subtreeIds(sheet, sheetIds);
    int lastX=content->getX();
    int moves=0;
    for(int frame=1; frame <= 13; ++frame)
    {
        CAPTURE(frame);
        scene.step(Drawer::SlideSeconds/12);
        same(scene.body->getBounds(), body);
        same(scene.inside->getBounds(), inside);
        same(sheet->getBounds(), Rect(24, 0, 96, 300));
        // moved, never resized
        CHECK(content->getWidth() == 96);
        CHECK(content->getHeight() == 300);
        CHECK(content->getX() >= lastX);
        if(content->getX() != lastX)
        {
            ++moves;
            CHECK(scene.renderer.frameStats().primitiveSlotsWritten > 0);
            // the content's children are not laid out: a pure move enters
            // the canvas, the sheet and the content alone, each four times
            CHECK(scene.canvas.getLayoutStats().visited <= 12);
        }
        for(size_t id : scene.renderer.writtenPrimitiveIds())
            CHECK(std::find(sheetIds.begin(), sheetIds.end(), id) != sheetIds.end());
        if(frame == 6)
        {
            // the part the content has not reached passes input through
            const size_t visits=input::hitTestVisits();
            CHECK(sheet->getControlAt(90, 150) == nullptr);
            CHECK(input::hitTestVisits() == visits);
            CHECK(scene.canvas.getControlAt(24+90, 150) == scene.body);
        }
        lastX=content->getX();
    }
    CHECK(moves >= 3);
    CHECK(content->getX() == 0);
    CHECK_FALSE(scene.drawer->isSliding());
    scene.frame();
    CHECK(scene.canvas.getUpdateStats().animsRun == 0);
    scene.settled();
    CHECK(scene.canvas.getControlAt(24+50, 150) != scene.body);

    // under a Popup, over the app
    auto *popup=scene.canvas.newChild<controls::Popup>();
    popup->setSize(100, 50);
    popup->open(popupAnchor);
    scene.frame();
    CHECK(sheet->getZIndex() < popup->getZIndex());
    scene.body->bringToFront();
    scene.frame();
    CHECK(scene.body->getZIndex() < sheet->getZIndex());
    popup->close();
    scene.frame();

    // the strip's chevron turns round as the close starts
    subtreeIds(scene.drawer->getStrip(), sheetIds);
    scene.drawer->setOpen(false);
    for(int frame=1; frame <= 13; ++frame)
    {
        scene.step(Drawer::SlideSeconds/12);
        for(size_t id : scene.renderer.writtenPrimitiveIds())
            CHECK(std::find(sheetIds.begin(), sheetIds.end(), id) != sheetIds.end());
        same(scene.body->getBounds(), body);
    }
    scene.frame();
    CHECK(sheet->hidden());
    CHECK(anim::activeCount(scene.drawer) == 0);
    scene.settled();
}

TEST_CASE("Drawer: the sheet follows the drawer's visibility, mode and deletion")
{
    Scene scene;
    scene.frame();
    const size_t live=controls::liveControlCount();
    const size_t baseIds=gweni::primitiveIdCount()-gweni::releasedPrimitiveIdCount();
    scene.build(OverlayEdge::Right, DrawerMode::Overlay);
    scene.drawer->setAnimated(false);
    scene.drawer->setOpen(true);
    scene.frame();
    auto *sheet=scene.drawer->getSheet();
    CHECK_FALSE(sheet->hidden());

    scene.host->hide();
    scene.frame();
    CHECK(sheet->hidden());
    scene.host->show();
    scene.frame();
    CHECK_FALSE(sheet->hidden());

    scene.drawer->setMode(DrawerMode::Push);
    scene.frame();
    CHECK(sheet->getParent() == scene.drawer);
    CHECK(scene.inside->getParent() == scene.drawer->getContent());
    same(scene.drawer->getBounds(), Rect(400-120, 0, 120, 300));
    scene.drawer->setMode(DrawerMode::Overlay);
    scene.frame();
    CHECK(sheet->getParent() == static_cast<controls::Base *>(&scene.canvas));
    same(scene.drawer->getBounds(), Rect(400-24, 0, 24, 300));

    const size_t sheetId=sheet->getControlId();
    scene.host->delayedDelete();
    scene.frame();
    scene.frame();
    CHECK(controls::Base::getControlById(sheetId) == nullptr);
    CHECK(controls::liveControlCount() == live);
    CHECK(gweni::primitiveIdCount()-gweni::releasedPrimitiveIdCount() == baseIds);
    scene.settled();
}

TEST_CASE("Drawer: a floating sheet takes the skin its drawer is given")
{
    Scene scene;
    auto *page=scene.canvas.newChild<DrawerPage>();
    auto *sheet=page->drawer->getSheet();
    REQUIRE(sheet->isFloating());
    CHECK(page->drawer->getSkin() == &scene.skin);
    CHECK(sheet->getSkin() == &scene.skin);
    CHECK(page->inside->getSkin() == &scene.skin);
    page->drawer->setAnimated(false);
    page->drawer->setOpen(true);
    scene.frame();
    CHECK(page->drawer->getContent()->getSkinControl() != nullptr);
    CHECK(page->inside->getSkinControl() != nullptr);
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten > 0);
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  OverlayPanel's owner placement at four corners and four edge centres at
 *  two canvas sizes, offsets and an oversized panel. A control anchor uses
 *  Popup's placement and follows a pure ancestor move and a ZoomPanel pan in
 *  one pass, with layout verification off and on; a deleted anchor is safe.
 *  The canvas band survives app additions and reordering below popups,
 *  floating menus, modals, toasts, addOverlay and the tooltip; modal input
 *  cannot reach it. Detaching and moving between canvases unregisters it.
 *  Pass-through background/gaps add no hit-test visit; an interactive child
 *  gets its click, a decorative one passes through. Opacity uses Base's
 *  inherited levels and marks only its subtree with no layout or animation.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/overlayPanel.h>
#include <gweni/controls/toast.h>
#include <gweni/controls/toolTip.h>
#include <gweni/controls/zoomPanel.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

using namespace gweni;
using controls::OverlayPanel;
using controls::OverlayEdge;
using controls::PopupPlacement;

namespace
{
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas canvas{&skin};

    Scene() { canvas.setSize(400, 300); }
    ~Scene()
    {
        HoveredControl=nullptr;
        MouseFocus=nullptr;
        KeyboardFocus=nullptr;
        controls::setLayoutVerify(false);
    }
    void frame()
    {
        canvas.updateCanvas();
        canvas.renderCanvas();
        CHECK(canvas.getLayoutStats().passes <= 1);
        CHECK_FALSE(canvas.getLayoutStats().renderLayout);
        CHECK(canvas.getLayoutStats().requests == 0);
    }
    OverlayPanel *panel()
    {
        auto *panel=canvas.newChild<OverlayPanel>();
        panel->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        panel->setSize(80, 40);
        return panel;
    }
};

void at(controls::Base *control, int x, int y)
{
    CHECK(control->getX() == x);
    CHECK(control->getY() == y);
}

class Clicks: public event::Handler
{
public:
    void click(event::Info) { ++calls; }
    int calls=0;
};
}

TEST_CASE("OverlayPanel: corners and edge centres follow canvas sizes with offsets")
{
    Scene scene;
    OverlayPanel *panel=scene.panel();
    CHECK(panel->getPlacement() == controls::Placement::Owner);
    for(const Point size : {Point(400, 300), Point(640, 480)})
    {
        scene.canvas.setSize(size.x, size.y);
        const struct { Corner corner; Point pos; } corners[]={
            {Corner::TopLeft, Point(3, 5)}, {Corner::TopRight, Point(size.x-83, 5)},
            {Corner::BottomLeft, Point(3, size.y-45)},
            {Corner::BottomRight, Point(size.x-83, size.y-45)}};
        for(const auto &entry : corners)
        {
            panel->setAnchor(entry.corner, Point(entry.pos.x == 3 ? 3 : -3,
                entry.pos.y == 5 ? 5 : -5));
            scene.frame();
            at(panel, entry.pos.x, entry.pos.y);
        }
        const struct { OverlayEdge edge; Point pos; } edges[]={
            {OverlayEdge::Left, Point(3, (size.y-40)/2+5)},
            {OverlayEdge::Right, Point(size.x-83, (size.y-40)/2+5)},
            {OverlayEdge::Top, Point((size.x-80)/2+3, 5)},
            {OverlayEdge::Bottom, Point((size.x-80)/2+3, size.y-45)}};
        for(const auto &entry : edges)
        {
            panel->setAnchor(entry.edge, Point(entry.edge == OverlayEdge::Right ? -3 : 3,
                entry.edge == OverlayEdge::Bottom ? -5 : 5));
            scene.frame();
            at(panel, entry.pos.x, entry.pos.y);
        }
    }
    panel->setOffset(Point(1000, 1000));
    scene.frame();
    at(panel, 560, 440);
    panel->setSize(700, 500);
    scene.frame();
    at(panel, 0, 0);
    scene.frame();
    CHECK(scene.canvas.getLayoutStats().passes == 0);
    CHECK(scene.canvas.getUpdateStats().animsRun == 0);
}

TEST_CASE("OverlayPanel: control anchoring follows layout moves and zoom without a second pass")
{
    for(bool verify : {false, true})
    {
        controls::setLayoutVerify(verify);
        const size_t failures=controls::layoutVerifyFailures();
        Scene scene;
        auto *top=scene.canvas.newChild<controls::Base>();
        top->setDock(DockPosition::Top);
        top->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
        top->setHeight(30);
        auto *holder=scene.canvas.newChild<controls::Base>();
        holder->setDock(DockPosition::Center);
        auto *anchor=holder->newChild<controls::Base>();
        anchor->setBounds(20, 10, 40, 20);
        auto *panel=scene.panel();
        panel->setAnchor(anchor, PopupPlacement::Below, Point(3, 4));
        scene.frame();
        at(panel, 23, 30+10+20+controls::Popup::Gap+4);
        top->setHeight(70);
        scene.frame();
        at(panel, 23, 70+10+20+controls::Popup::Gap+4);

        auto *zoom=holder->newChild<controls::ZoomPanel>();
        zoom->setBounds(0, 0, 300, 200);
        anchor->setParent(zoom);
        panel->setAnchor(anchor, PopupPlacement::Right, Point(1, 2));
        scene.frame();
        auto checkPosition=[&]()
        {
            const Point pos=controls::Popup::placement(anchor->getCanvasBounds(),
                Point(80, 40), Rect(0, 0, 400, 300), PopupPlacement::Right);
            at(panel, pos.x+1, pos.y+2);
        };
        checkPosition();
        zoom->setPan(PointF(12.0f, 14.0f));
        scene.frame();
        checkPosition();
        zoom->setZoom(1.5f);
        scene.frame();
        checkPosition();
        scene.frame();
        CHECK(scene.canvas.getLayoutStats().passes == 0);
        CHECK(controls::layoutVerifyFailures() == failures);
        delete anchor;
        scene.frame();
        CHECK(panel->getAnchor() == nullptr);
        at(panel, 320, 2); // the default corner plus offset, kept inside
        auto *point=scene.canvas.newChild<controls::Base>();
        point->setBounds(0, 0, 0, 0);
        panel->setAnchor(point, PopupPlacement::Below, Point(1, 2));
        scene.frame();
        at(panel, 1, controls::Popup::Gap+2);
        delete point;
        scene.frame();
        at(panel, 320, 2);
    }
}

TEST_CASE("OverlayPanel: canvas band stays above app and below transient UI and modals")
{
    Scene scene;
    auto *panel=scene.panel();
    panel->setAnchor(Corner::TopLeft);
    auto *anchor=scene.canvas.newChild<controls::Base>();
    anchor->setBounds(200, 100, 30, 20);
    auto *popup=scene.canvas.newChild<controls::Popup>();
    popup->setSize(100, 50);
    popup->open(anchor);
    auto *menu=scene.canvas.newChild<controls::Menu>();
    menu->addItem("Menu item");
    menu->openAt(Point(100, 100));
    auto *tool=scene.canvas.newChild<controls::Base>();
    scene.canvas.addOverlay(tool);
    auto *app=scene.canvas.newChild<controls::Base>();
    app->setBounds(0, 0, 100, 60);
    auto *other=scene.panel();
    scene.frame();
    CHECK(app->getZIndex() < panel->getZIndex());
    CHECK(panel->getZIndex() < popup->getZIndex());
    CHECK(other->getZIndex() < menu->getZIndex());
    CHECK(other->getZIndex() < tool->getZIndex());

    app->bringToFront();
    panel->bringToFront();
    scene.frame();
    CHECK(app->getZIndex() < panel->getZIndex());
    CHECK(panel->getZIndex() < popup->getZIndex());
    CHECK(panel->getZIndex() < menu->getZIndex());
    CHECK(test::zOrderViolation(&scene.canvas, scene.renderer.maxZIndex()).empty());

    auto *modal=scene.canvas.newChild<controls::Base>();
    modal->setBounds(120, 120, 100, 60);
    scene.canvas.setModalScrim(true);
    scene.canvas.pushModal(modal);
    scene.frame();
    CHECK(panel->getZIndex() < modal->getZIndex());
    CHECK_FALSE(scene.canvas.modalAllows(panel));
    CHECK(scene.canvas.getControlAt(10, 10) != panel);
    popup->open(modal);
    auto *late=scene.panel();
    app->bringToFront();
    scene.frame();
    CHECK(app->getZIndex() < late->getZIndex());
    CHECK(late->getZIndex() < modal->getZIndex());
    CHECK(late->getZIndex() < popup->getZIndex());
    auto *toast=scene.canvas.notify(controls::ToastKind::Info, "Saved");
    modal->setToolTipText("Above the floating panels");
    scene.canvas.setToolTipDelay(0);
    scene.canvas.inputMouseMoved(150, 150, 0, 0);
    scene.frame();
    scene.frame(); // first update records the tooltip owner, the next shows it
    REQUIRE(toast);
    CHECK(late->getZIndex() < toast->getZIndex());
    REQUIRE(scene.canvas.toolTipControl());
    CHECK(scene.canvas.toolTipShown());
    CHECK(late->getZIndex() < scene.canvas.toolTipControl()->getZIndex());
    scene.canvas.removeFloatingPanel(late);
    scene.frame();
    CHECK(late->getZIndex() < panel->getZIndex());
    scene.canvas.addFloatingPanel(late);
    scene.frame();
    CHECK(app->getZIndex() < late->getZIndex());
    CHECK(late->getZIndex() < modal->getZIndex());
    scene.frame();
    CHECK(scene.canvas.getLayoutStats().passes == 0);
    CHECK(scene.canvas.getUpdateStats().zVisited == 0);

    // No stale canvas registration after detaching, deletion or reparenting.
    panel->setParent(nullptr);
    delete panel;
    controls::Canvas second(&scene.skin);
    second.setSize(200, 100);
    other->setParent(&second);
    second.updateCanvas();
    second.renderCanvas();
    scene.frame();
    auto *secondApp=second.newChild<controls::Base>();
    secondApp->setSize(20, 20);
    second.updateCanvas();
    CHECK(secondApp->getZIndex() < other->getZIndex());
}

TEST_CASE("OverlayPanel: pass-through gaps take no visits and interactive children take their clicks")
{
    Scene scene;
    auto *app=scene.canvas.newChild<controls::Button>();
    app->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    app->setBounds(0, 0, 80, 40);
    auto *panel=scene.panel();
    panel->setAnchor(Corner::TopLeft);
    panel->setPassThrough(true);
    auto *button=panel->newChild<controls::Button>();
    button->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    button->setBounds(10, 5, 30, 20);
    auto *decoration=panel->newChild<controls::Base>();
    decoration->setBounds(50, 0, 10, 10);
    decoration->setMouseInputEnabled(false);
    Clicks appClicks, childClicks;
    app->onPressCaller.add(&appClicks, &Clicks::click);
    button->onPressCaller.add(&childClicks, &Clicks::click);
    scene.frame();
    const size_t visits=input::hitTestVisits();
    CHECK(panel->getControlAt(2, 2) == nullptr);
    CHECK(input::hitTestVisits() == visits);
    CHECK(scene.canvas.getControlAt(55, 5) == app);
    CHECK(scene.canvas.getControlAt(15, 10) == button);
    auto click=[&](int x, int y)
    {
        scene.canvas.inputMouseMoved(x, y, 0, 0);
        scene.canvas.inputMouseButton(0, true);
        scene.canvas.inputMouseButton(0, false);
    };
    click(2, 2);
    CHECK(appClicks.calls == 1);
    CHECK(childClicks.calls == 0);
    click(15, 10);
    CHECK(appClicks.calls == 1);
    CHECK(childClicks.calls == 1);
    panel->setPassThrough(false);
    CHECK(panel->getControlAt(2, 2) == panel);
    panel->hide();
    CHECK(panel->getControlAt(15, 10) == nullptr);
}

TEST_CASE("OverlayPanel: opacity marks its subtree alone without layout or animation")
{
    Scene scene;
    auto *app=scene.canvas.newChild<controls::Base>();
    app->setSize(100, 100);
    auto *panel=scene.panel();
    auto *child=panel->newChild<controls::Base>();
    child->setSize(20, 10);
    scene.frame();
    scene.frame();
    panel->setOpacity(0.5f, 0.25f);
    CHECK(child->effectiveSurfaceOpacity() == 0.5f);
    CHECK(child->effectiveTextOpacity() == 0.25f);
    CHECK(app->getStateChange() == controls::StateChange_Nothing);
    scene.frame();
    CHECK(scene.canvas.getLayoutStats().passes == 0);
    CHECK(scene.canvas.getUpdateStats().animsRun == 0);
    const size_t rendered=controls::getChangeStats().visited;
    scene.frame();
    CHECK(controls::getChangeStats().visited == rendered);
}

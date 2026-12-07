/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  OverlayPanel's owner placement at four corners and four edge centres at
 *  two canvas sizes, offsets and an oversized panel, and inside a control's
 *  corners and edge centres as the control moves. A control anchor uses
 *  Popup's placement and follows a pure ancestor move and a ZoomPanel pan in
 *  one pass, with layout verification off and on; a deleted anchor is safe.
 *  The canvas band survives app additions and reordering below popups,
 *  floating menus, modals, toasts, addOverlay and the tooltip; modal input
 *  cannot reach it. Detaching and moving between canvases unregisters it.
 *  Pass-through background/gaps add no hit-test visit; an interactive child
 *  gets its click, a decorative one passes through. Opacity uses Base's
 *  inherited levels and marks only its subtree with no layout or animation.
 *  A stepped clock and recording skin verify the auto-hide timer, local
 *  primitive/glyph writes, fade reversal and hover through gaps, hidden and
 *  detached cleanup, opacity restoration, and idle endpoints. Shared header
 *  toggles fire user-only events; collapse keeps the anchor and fixed expanded
 *  request, including an animated reveal, in one layout pass.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/overlayPanel.h>
#include <gweni/controls/toast.h>
#include <gweni/controls/toolTip.h>
#include <gweni/controls/zoomPanel.h>
#include <gweni/inputHandler.h>
#include <gweni/anim.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

using namespace gweni;
using controls::OverlayPanel;
using controls::OverlayEdge;
using controls::PopupPlacement;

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
        std::vector<size_t> primitives, texts;
        appendIds(primitives, texts);
        for(size_t id : texts)
            renderer->renderText(id, Font(), Point(0, 0), control->getZIndex(), "ab");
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
        controls::setLayoutVerify(false);
        platform::setTimeSource(nullptr);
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

TEST_CASE("OverlayPanel: a control anchor's corners and edge centres place it inside the control")
{
    Scene scene;
    auto *top=scene.canvas.newChild<controls::Base>();
    top->setDock(DockPosition::Top);
    top->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
    top->setHeight(30);
    auto *view=scene.canvas.newChild<controls::Base>();
    view->setDock(DockPosition::Center);
    OverlayPanel *panel=scene.panel();
    // the view is 400x270 at (0, 30)
    const struct { Corner corner; Point pos; } corners[]={
        {Corner::TopLeft, Point(4, 36)}, {Corner::TopRight, Point(400-80-4, 36)},
        {Corner::BottomLeft, Point(4, 300-40-6)}, {Corner::BottomRight, Point(400-80-4, 300-40-6)}};
    for(const auto &entry : corners)
    {
        const bool right=entry.corner == Corner::TopRight || entry.corner == Corner::BottomRight;
        const bool bottom=entry.corner == Corner::BottomLeft || entry.corner == Corner::BottomRight;
        panel->setAnchor(view, entry.corner, Point(right ? -4 : 4, bottom ? -6 : 6));
        CHECK(panel->isAnchoredInside());
        scene.frame();
        at(panel, entry.pos.x, entry.pos.y);
    }
    panel->setAnchor(view, OverlayEdge::Bottom);
    scene.frame();
    at(panel, (400-80)/2, 300-40);
    panel->setAnchor(view, OverlayEdge::Left);
    scene.frame();
    at(panel, 0, 30+(270-40)/2);
    // the view moves down and shrinks: the panel follows in one pass
    top->setHeight(70);
    scene.frame();
    at(panel, 0, 70+(230-40)/2);
    scene.settled();
    // a dropped anchor keeps the edge, on the canvas
    delete view;
    scene.frame();
    CHECK(panel->getAnchor() == nullptr);
    at(panel, 0, (300-40)/2);
    panel->setAnchor(Corner::TopLeft);
    CHECK_FALSE(panel->isAnchoredInside());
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
    panel->setHeight(100);
    app->setHeight(100);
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
    const Rect buttonRect=button->getCanvasBounds();
    CHECK(scene.canvas.getControlAt(buttonRect.x+2, buttonRect.y+2) == button);
    const Rect content=panel->getContent()->getCanvasBounds();
    const size_t gapVisits=input::hitTestVisits();
    CHECK(panel->getControlAt(content.x+1, content.y+1) == nullptr);
    CHECK(input::hitTestVisits() == gapVisits);
    auto click=[&](int x, int y)
    {
        scene.canvas.inputMouseMoved(x, y, 0, 0);
        scene.canvas.inputMouseButton(0, true);
        scene.canvas.inputMouseButton(0, false);
    };
    click(2, 2);
    CHECK(appClicks.calls == 1);
    CHECK(childClicks.calls == 0);
    click(buttonRect.x+2, buttonRect.y+2);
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

namespace
{
void subtreeIds(controls::Base *control, std::vector<size_t> &primitives, std::vector<size_t> &texts)
{
    if(const skin::Control *skin=control->getSkinControl())
        skin->appendIds(primitives, texts);
    for(auto *child : control->getActualChildren())
        subtreeIds(child, primitives, texts);
}

void onlyPanelWritten(Scene &scene, OverlayPanel *panel)
{
    std::vector<size_t> primitives, texts;
    subtreeIds(panel, primitives, texts);
    for(size_t id : scene.renderer.writtenPrimitiveIds())
        CHECK(std::find(primitives.begin(), primitives.end(), id) != primitives.end());
    for(const auto &written : scene.renderer.writtenTextIds())
        CHECK(std::find(texts.begin(), texts.end(), written.textId) != texts.end());
    CHECK(scene.canvas.getLayoutStats().passes == 0);
}
}

TEST_CASE("OverlayPanel: auto-hide waits on a timer then fades only its subtree and settles")
{
    Scene scene;
    auto *app=scene.canvas.newChild<controls::Button>();
    app->setBounds(10, 10, 80, 25);
    auto *panel=scene.panel();
    auto *text=panel->newChild<test::StubText>();
    text->setSize(20, 10);
    panel->setOpacity(0.8f, 0.6f);
    scene.frame();
    scene.settled();
    panel->setAutoHide(1.0);
    scene.frame();
    CHECK_FALSE(panel->isFading());
    CHECK(anim::activeCount(panel) == 0);
    CHECK(scene.canvas.nextWorkTime() == doctest::Approx(1.0));
    scene.step(0.99);
    CHECK(panel->getFade() == 1.0f);
    CHECK(scene.canvas.getUpdateStats().animsRun == 0);
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
    scene.step(0.01);
    REQUIRE(panel->isFading());
    CHECK(anim::activeCount(panel) == 1);
    for(int frame=1; frame <= 12; ++frame)
    {
        scene.clock=1.0+frame*(OverlayPanel::FadeSeconds/12);
        scene.frame();
        onlyPanelWritten(scene, panel);
        CHECK(scene.renderer.frameStats().primitiveSlotsWritten > 0);
        CHECK(scene.renderer.frameStats().textSlotsWritten > 0);
        CHECK(text->effectiveSurfaceOpacity() == panel->effectiveSurfaceOpacity());
        CHECK(app->effectiveSurfaceOpacity() == 1.0f);
    }
    CHECK(panel->getFade() == 0.0f);
    CHECK(panel->effectiveTextOpacity() == 0.0f);
    CHECK_FALSE(panel->hidden());
    CHECK_FALSE(panel->isFading());
    CHECK(anim::activeCount(panel) == 0);
    scene.settled();
    CHECK(scene.canvas.nextWorkTime() == controls::Canvas::NoWork);
}

TEST_CASE("OverlayPanel: hover restores pass-through gaps and reverses a fade from its current level")
{
    Scene scene;
    auto *panel=scene.panel();
    panel->setAnchor(Corner::TopLeft, Point(10, 10));
    panel->setPassThrough(true);
    scene.frame();
    panel->setAutoHide(0.5);
    scene.step(0.5);
    scene.step(OverlayPanel::FadeSeconds/2);
    const float from=panel->getFade();
    REQUIRE(from == doctest::Approx(0.5f));
    // Padding is pass-through but still counts as being over the panel.
    scene.canvas.inputMouseMoved(12, 12, 0, 0);
    CHECK(HoveredControl != panel);
    CHECK(panel->getFade() == from);
    scene.step(OverlayPanel::FadeSeconds/4);
    CHECK(panel->getFade() > from);
    scene.step(OverlayPanel::FadeSeconds/4+0.001);
    CHECK(panel->getFade() == 1.0f);
    scene.step(2.0);
    CHECK(panel->getFade() == 1.0f);
    scene.settled();
    // A move between descendants is not an exit or a new deadline.
    const Rect header=panel->getHeader()->getCanvasBounds();
    scene.canvas.inputMouseMoved(header.x+4, header.y+4, 0, 0);
    scene.step(2.0);
    CHECK(panel->getFade() == 1.0f);
    scene.canvas.inputMouseLeave();
    scene.frame(); // drain the header's hover paint
    const double due=scene.clock+0.5;
    CHECK(scene.canvas.nextWorkTime() == doctest::Approx(due));
    scene.step(0.49);
    CHECK_FALSE(panel->isFading());
    scene.step(0.01);
    scene.step(OverlayPanel::FadeSeconds+0.001);
    CHECK(panel->getFade() == 0.0f);
    scene.canvas.inputMouseMoved(12, 12, 0, 0);
    scene.step(OverlayPanel::FadeSeconds+0.001);
    CHECK(panel->getFade() == 1.0f);
    scene.settled();
    // A panel moved under a resting pointer restores without another move.
    panel->setAnchor(Corner::BottomRight);
    scene.frame();
    scene.step(0.5);
    scene.step(OverlayPanel::FadeSeconds+0.001);
    CHECK(panel->getFade() == 0.0f);
    panel->setAnchor(Corner::TopLeft, Point(10, 10));
    scene.frame();
    scene.step(OverlayPanel::FadeSeconds+0.001);
    CHECK(panel->getFade() == 1.0f);
}

TEST_CASE("OverlayPanel: auto-hide cancels hidden detached and deleted work and starts fresh on show")
{
    Scene scene;
    auto *panel=scene.panel();
    scene.frame();
    panel->setAutoHide(1.0);
    panel->hide();
    scene.frame();
    CHECK(scene.canvas.nextWorkTime() == controls::Canvas::NoWork);
    scene.step(2.0);
    CHECK(anim::activeCount(panel) == 0);
    panel->show();
    scene.frame();
    CHECK(scene.canvas.nextWorkTime() == doctest::Approx(scene.clock+1.0));
    scene.step(1.0);
    REQUIRE(panel->isFading());
    panel->hide();
    CHECK_FALSE(panel->isFading());
    CHECK(anim::activeCount(panel) == 0);
    panel->show();
    scene.frame();
    CHECK(panel->getFade() == 1.0f);
    scene.step(1.0);
    REQUIRE(panel->isFading());
    panel->setParent(nullptr);
    CHECK_FALSE(panel->isFading());
    scene.frame();
    scene.step(2.0);
    panel->setParent(&scene.canvas);
    scene.frame();
    CHECK(scene.canvas.nextWorkTime() == doctest::Approx(scene.clock+1.0));
    delete panel;
    scene.frame();
    scene.step(2.0);
    CHECK(scene.canvas.nextWorkTime() == controls::Canvas::NoWork);
}

TEST_CASE("OverlayPanel: auto-hide preserves app opacity and disabling restores inheritance")
{
    Scene scene;
    scene.canvas.setOpacity(0.7f, 0.9f);
    auto *panel=scene.panel();
    auto *independent=panel->newChild<controls::Base>();
    independent->setOpacity(0.3f);
    scene.frame();
    panel->setAutoHide(0.5);
    scene.step(0.5);
    scene.step(OverlayPanel::FadeSeconds/2);
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.35f));
    controls::Base *asBase=panel;
    asBase->setOpacity(0.4f, 0.2f);
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.2f));
    CHECK(panel->effectiveTextOpacity() == doctest::Approx(0.1f));
    asBase->clearOpacity();
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.35f));
    panel->setOpacity(0.4f, 0.2f);
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.2f));
    CHECK(panel->effectiveTextOpacity() == doctest::Approx(0.1f));
    panel->clearOpacity();
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.35f));
    panel->setAutoHide(0);
    CHECK_FALSE(panel->isFading());
    CHECK_FALSE(panel->hasOwnOpacity());
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.7f));
    CHECK(independent->effectiveSurfaceOpacity() == doctest::Approx(0.3f));
    panel->setOpacity(0.6f, 0.4f);
    panel->setAutoHide(0.5);
    scene.step(0.5);
    scene.step(OverlayPanel::FadeSeconds+0.001);
    CHECK(panel->getFade() == 0.0f);
    panel->setOpacity(0.8f, 0.5f); // an app change while fully faded
    CHECK(panel->effectiveSurfaceOpacity() == 0.0f);
    panel->setAutoHide(-1);
    CHECK(panel->effectiveSurfaceOpacity() == doctest::Approx(0.8f));
    CHECK(panel->effectiveTextOpacity() == doctest::Approx(0.5f));
    scene.frame();
    scene.settled();
}

TEST_CASE("OverlayPanel: collapse keeps the anchor and expanded request with user-only header events")
{
    for(bool verify : {false, true})
    {
        controls::setLayoutVerify(verify);
        const size_t failures=controls::layoutVerifyFailures();
        Scene scene;
        auto *panel=scene.panel();
        panel->setSize(180, 150);
        panel->setTitle("View settings");
        panel->setAnchor(Corner::BottomRight, Point(-10, -10));
        auto *child=panel->newChild<controls::Button>();
        child->setDock(DockPosition::Top);
        child->setText("Grid");
        auto *action=panel->addHeaderAction("?");
        Clicks changes;
        panel->onExpandedChanged.add(&changes, &Clicks::click);
        scene.frame();
        CHECK(child->getActualParent() == panel->getContent());
        REQUIRE(panel->getHeight() == 150);
        const int bottom=panel->getY()+panel->getHeight();
        panel->setExpanded(false);
        scene.frame();
        CHECK_FALSE(panel->getContent()->visible());
        CHECK(panel->getHeight() == panel->getHeader()->getHeight()+12);
        CHECK(panel->getY()+panel->getHeight() == bottom);
        CHECK(changes.calls == 0);
        scene.settled();
        const Rect header=panel->getHeader()->getCanvasBounds();
        scene.canvas.inputMouseMoved(header.x+4, header.y+4, 0, 0);
        scene.canvas.inputMouseButton(0, true);
        scene.canvas.inputMouseButton(0, false);
        scene.frame();
        CHECK(panel->isExpanded());
        CHECK(panel->getHeight() == 150);
        CHECK(changes.calls == 1);
        panel->getHeader()->onKeySpace(false);
        scene.frame();
        CHECK_FALSE(panel->isExpanded());
        CHECK(changes.calls == 2);
        action->onPress(event::Info(action));
        CHECK_FALSE(panel->isExpanded());
        CHECK(changes.calls == 2);
        // The shared reveal hook also respects the fixed expanded height.
        panel->setAnimated(true);
        panel->setExpanded(true);
        scene.step(controls::CollapsiblePanel::RevealSeconds/2);
        CHECK(panel->getHeight() > panel->getHeader()->getHeight()+12);
        CHECK(panel->getHeight() < 150);
        CHECK(panel->getY()+panel->getHeight() == bottom);
        scene.step(controls::CollapsiblePanel::RevealSeconds);
        CHECK(panel->getHeight() == 150);
        scene.frame();
        scene.settled();
        CHECK(controls::layoutVerifyFailures() == failures);
    }
}

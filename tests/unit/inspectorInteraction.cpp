/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * Inspector's visible picker on a headless Canvas: real button activation,
 * hover and selection without application input, lazy ancestor expansion and
 * row reveal, empty targets/Escape, post-layout stationary retargeting and
 * lookup settling, runtime selection lifetimes, embedded use, canvas transfers
 * and existing row interactions. Stub drawing counts changed slots; no GL
 * context is used.
 */
#include "headlessFixture.h"
#include <gweni/controls/button.h>
#include <gweni/controls/groupBox.h>
#include <gweni/inputHandler.h>
#include <gweni/tools/inspector.h>
#include <gweni/tools/statsOverlay.h>
#include <doctest/doctest.h>

using namespace gweni;
namespace
{
class DrawingControl: public test::StubControl
{
public:
    using StubControl::StubControl;
    void update(renderer::Base *renderer, controls::Base *control) override
    {
        if(control->getStateChange() == controls::StateChange_Nothing) return;
        for(size_t id: getPrimitives())
            renderer->drawFilledRect(id, control->getRenderBounds(), control->getZIndex());
    }
};
class DrawingSkin: public test::StubSkin
{
public:
    using StubSkin::StubSkin;
    std::unique_ptr<skin::Control> getControlRenderer(std::string type) override
    { return std::make_unique<DrawingControl>(this, false, type); }
};
struct Scene: event::Handler
{
    test::StubRenderer renderer;
    DrawingSkin skin{&renderer};
    controls::Canvas *canvas=new controls::Canvas(&skin);
    tools::Inspector *inspector;
    controls::Button *button;
    int presses=0;
    Scene()
    {
        input::resetPointerState();
        canvas->setSize(1024, 768);
        button=add<controls::Button>(canvas, Rect(10, 10, 100, 25));
        button->onPressCaller.add(this, &Scene::pressed);
        inspector=tools::Inspector::open(canvas);
        frames();
    }
    ~Scene() { delete canvas; input::resetPointerState(); }
    template<class T> T *add(controls::Base *parent, Rect rect)
    {
        auto *c=parent->newChild<T>();
        c->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        c->setBounds(rect);
        return c;
    }
    void pressed(event::Info) { ++presses; }
    void frame() { canvas->updateCanvas(); canvas->renderCanvas(); }
    void frames(int n=8) { while(n--) frame(); }
    void move(int x, int y) { canvas->inputMouseMoved(x, y, 0, 0); }
    void click() { canvas->inputMouseButton(0, true); canvas->inputMouseButton(0, false); }
    void start() { REQUIRE(inspector->beginPicking()); frame(); REQUIRE(inspector->picking()); }
};
class OtherCapture: public controls::InputCapture {};
}

TEST_CASE("Inspector interaction: visible action selects and consumes the entire gesture")
{
    Scene s;
    const Point action=s.inspector->pickButton()->localPosToCanvas(Point(10, 10));
    s.move(action.x, action.y);
    INFO("action " << action.x << "," << action.y << " bounds " << s.inspector->pickButton()->getWidth() << "," << s.inspector->pickButton()->getHeight() << " hover " << String(HoveredControl?HoveredControl->getTypeName():"null"));
    CHECK(HoveredControl == s.inspector->pickButton());
    s.click();
    INFO(s.inspector->pickStatus());
    REQUIRE(s.inspector->pickingPending());
    CHECK(s.canvas->inputCapture() == nullptr);
    s.frame(); REQUIRE(s.inspector->picking());
    CHECK(s.inspector->pickStatus() == "Click a control; Escape cancels");
    s.move(20, 20); s.frame();
    CHECK(s.inspector->highlightTarget() == s.button);
    CHECK_FALSE(s.inspector->highlight()->hidden());
    s.canvas->inputMouseButton(0, true);
    CHECK(s.inspector->selected() == s.button);
    CHECK_FALSE(s.inspector->picking());
    REQUIRE(s.canvas->inputCapture() != nullptr);
    CHECK(s.presses == 0);
    s.canvas->inputMouseButton(0, false);
    CHECK(s.canvas->inputCapture() == nullptr);
    CHECK(s.presses == 0);
    s.frames();
    CHECK(s.inspector->nodeFor(s.button)->isSelected());
    CHECK(s.inspector->detailLines()[0].find("Button #") != String::npos);
    s.move(20, 20); s.click(); CHECK(s.presses == 1);
    OtherCapture other; s.canvas->setInputCapture(&other);
    s.inspector->pickButton()->onPressCaller.call(s.inspector->pickButton());
    CHECK(s.inspector->pickStatus() == "Finish the gesture or close the other input tool");
    CHECK(s.canvas->inputCapture() == &other);
    s.canvas->setInputCapture(nullptr);
}

TEST_CASE("Inspector interaction: picked lazy descendants reveal after layout including embedded use")
{
    Scene s;
    auto *page=s.add<controls::Base>(s.canvas, Rect(0, 0, 1024, 768));
    s.inspector->setParent(page);
    s.inspector->setPos(450, 10);
    auto *group=s.add<controls::Base>(page, Rect(0, 0, 300, 600));
    for(int i=0; i < 65; ++i)
        s.add<controls::Base>(group, Rect(0, 300, 50, 10));
    auto *branch=s.add<controls::Base>(group, Rect(10, 10, 200, 100));
    auto *target=s.add<controls::Base>(branch, Rect(5, 5, 80, 25));
    target->setName("deep target");
    s.frames();
    REQUIRE(s.inspector->nodeFor(target) == nullptr);
    s.inspector->select(s.button); s.frames();
    REQUIRE(s.inspector->nodeFor(s.button)->isSelected());
    s.start(); s.move(20, 20); s.frame();
    REQUIRE(s.inspector->highlightTarget() == target);
    s.click(); s.frames();
    REQUIRE(s.inspector->selected() == target);
    auto *row=s.inspector->nodeFor(target);
    REQUIRE(row != nullptr);
    CHECK(row->isSelected());
    CHECK_FALSE(s.inspector->nodeFor(s.button)->isSelected());
    CHECK(s.inspector->nodeFor(branch)->isOpen());
    CHECK(s.inspector->nodeFor(group)->isOpen());
    auto *scroller=s.inspector->tree()->scroller();
    CHECK(scroller->getVerticalScrollOffset() > 0);
    const Rect bounds=row->GetButton()->getCanvasBounds();
    const Point local=scroller->canvasPosToLocal(Point(bounds.x, bounds.y));
    CHECK(local.y >= scroller->getViewport().y);
    CHECK(local.y+bounds.h <= scroller->getViewport().y+scroller->getViewport().h);
    CHECK(s.inspector->detailLines()[0].find("deep target") != String::npos);
    // Re-selecting an existing descendant also opens a collapsed ancestor.
    s.inspector->nodeFor(group)->close(); s.frames();
    s.inspector->select(target); s.frames();
    CHECK(s.inspector->nodeFor(group)->isOpen());
}

TEST_CASE("Inspector interaction: empty picking and Escape retain selection and tree hover")
{
    Scene s;
    s.inspector->select(s.button); s.frames();
    s.start(); s.move(300, 700); s.frame();
    CHECK(s.inspector->highlightTarget() == nullptr);
    CHECK(s.inspector->highlight()->hidden());
    s.click(); CHECK(s.inspector->picking());
    CHECK(s.inspector->selected() == s.button);
    s.move(20, 20); s.frame();
    s.canvas->inputModifierKey(keys::Escape, true);
    CHECK_FALSE(s.inspector->picking());
    CHECK(s.inspector->selected() == s.button);
    s.canvas->inputModifierKey(keys::Escape, false); s.frames();
    auto *other=s.add<controls::Base>(s.canvas, Rect(10, 80, 80, 25));
    s.frames();
    auto *node=s.inspector->nodeFor(other);
    REQUIRE(node != nullptr);
    const Point row=node->GetButton()->localPosToCanvas(Point(3, 3));
    s.move(row.x, row.y); s.frames();
    CHECK(s.inspector->highlightTarget() == other);
    s.click(); s.frames(); CHECK(s.inspector->selected() == other);
}

TEST_CASE("Inspector interaction: stationary picking follows layout and stops geometry visits")
{
    Scene s;
    tools::StatsOverlay::open(s.canvas);
    auto *back=s.add<controls::Base>(s.canvas, Rect(10, 10, 100, 25));
    back->setDisabled(true); back->setMouseInputEnabled(false);
    s.frames(); s.start(); s.move(20, 20); s.frames();
    REQUIRE(s.inspector->highlightTarget() == back);
    const size_t visits=s.inspector->targetLookupVisits();
    s.frames(); CHECK(s.inspector->targetLookupVisits() == visits);
    CHECK(s.renderer.frameStats().primitiveSlotsWritten == 0);
    CHECK(s.renderer.frameStats().textSlotsWritten == 0);
    CHECK(s.inspector->counterLines()[tools::Inspector::SlotsLine] == "slots written: 0 primitive, 0 text");
    back->hide(); s.frame(); CHECK(s.inspector->highlightTarget() == s.button);
    back->show(); back->setPos(200, 200); s.frame();
    CHECK(s.inspector->highlightTarget() == s.button);
    back->setPos(10, 10); s.frame(); CHECK(s.inspector->highlightTarget() == back);
    back->delayedDelete(); s.frame(); CHECK(s.inspector->highlightTarget() == s.button);
    auto *panel=s.add<controls::Base>(s.canvas, Rect(10, 10, 200, 25));
    auto *docked=s.add<controls::Base>(panel, Rect(0, 0, 100, 25));
    docked->setDock(DockPosition::Right);
    s.frames(); CHECK(s.inspector->highlightTarget() == panel);
    panel->setWidth(100); // right docking moves the child during layout
    s.frame(); CHECK(s.inspector->highlightTarget() == docked);
    s.inspector->cancelPicking(); s.frames();
    const size_t ended=s.inspector->targetLookupVisits();
    s.button->setPos(40, 40); s.frames();
    CHECK(s.inspector->targetLookupVisits() == ended);
    CHECK(s.renderer.frameStats().primitiveSlotsWritten == 0);
}

TEST_CASE("Inspector interaction: selection identities retire on deletion removal and queued ancestors")
{
    Scene s;
    auto *parent=s.add<controls::Base>(s.canvas, Rect(10, 100, 100, 100));
    auto *target=s.add<controls::Base>(parent, Rect(0, 0, 30, 20));
    const size_t id=target->getControlId();
    s.inspector->select(target); s.frames();
    SUBCASE("immediate deletion") { delete target; }
    SUBCASE("queued ancestor") { parent->delayedDelete(); }
    SUBCASE("detached") { target->setParent(nullptr); }
    SUBCASE("other canvas")
    {
        controls::Canvas other(&s.skin);
        target->setParent(&other);
        CHECK(s.inspector->selected() == nullptr);
        s.frame(); CHECK(s.inspector->highlight()->hidden());
        return;
    }
    CHECK(s.inspector->selected() == nullptr);
    s.frames();
    CHECK(s.inspector->highlightTarget() == nullptr);
    CHECK(s.inspector->highlight()->hidden());
    CHECK(s.inspector->detailLines()[0] == "no control selected");
    if(auto *remaining=controls::Base::getControlById(id))
        if(remaining->getActualParent() == nullptr) delete remaining;
}

TEST_CASE("Inspector interaction: embedded highlight uses its actual parent coordinates")
{
    Scene s;
    s.canvas->setScale(1.5f);
    auto *group=s.add<controls::GroupBox>(s.canvas, Rect(0, 0, 1024, 768));
    s.inspector->setParent(group);
    auto *target=s.add<controls::Base>(group, Rect(10, 10, 60, 25));
    s.frames();
    REQUIRE(s.inspector->highlight()->getActualParent() != s.inspector->highlight()->getParent());
    const Point point=target->localPosToCanvas(Point(5, 5));
    s.start(); s.move(point.x, point.y); s.frames();
    REQUIRE(s.inspector->highlightTarget() == target);
    const Rect targetRect=target->getCanvasBounds();
    const Rect frame=s.inspector->highlight()->getCanvasBounds();
    CHECK(frame.x == targetRect.x-tools::InspectorHighlight::Edge);
    CHECK(frame.y == targetRect.y-tools::InspectorHighlight::Edge);
    CHECK(frame.w == targetRect.w+2*tools::InspectorHighlight::Edge);
    CHECK(frame.h == targetRect.h+2*tools::InspectorHighlight::Edge);
}

TEST_CASE("Inspector interaction: canvas transfer rebuilds rows despite equal tree revisions")
{
    auto verify=[](bool embedded, bool immediate)
    {
        Scene s;
        controls::Canvas destination(&s.skin);
        destination.setSize(1024, 768);
        controls::Base *moving=s.inspector;
        unsigned transferChanges=2; // inspector and sibling highlight added
        if(embedded)
        {
            moving=s.add<controls::Base>(s.canvas, Rect(0, 0, 1024, 768));
            s.inspector->setParent(moving);
            transferChanges=1;
        }
        // Put a lazy child below the viewport to require expansion and scrolling.
        for(int i=0; i < 45; ++i)
            s.add<controls::Base>(&destination, Rect(0, 0, 1, 1));
        auto *parent=s.add<controls::Base>(&destination, Rect(10, 10, 100, 25));
        auto *target=s.add<controls::Base>(parent, Rect(0, 0, 20, 20));
        while(s.canvas->treeSerial() < destination.treeSerial()+transferChanges)
            s.canvas->invalidateZOrder();
        s.inspector->select(s.button);
        s.frames();
        const unsigned cachedSerial=s.canvas->treeSerial();
        // Make the canvas-local revisions coincide after the transfer.
        while(destination.treeSerial()+transferChanges < cachedSerial)
            destination.invalidateZOrder();
        moving->setParent(&destination);
        REQUIRE(destination.treeSerial() == cachedSerial);
        if(!immediate)
        {
            for(int i=0; i < 8; ++i) { destination.updateCanvas(); destination.renderCanvas(); }
        }
        s.inspector->select(target);
        for(int i=0; i < 8; ++i) { destination.updateCanvas(); destination.renderCanvas(); }
        CHECK(s.inspector->selected() == target);
        CHECK(s.inspector->nodeFor(s.button) == nullptr);
        auto *node=s.inspector->nodeFor(target);
        CHECK(node != nullptr);
        if(!node) return;
        CHECK(node->isSelected());
        const Rect row=node->GetButton()->getCanvasBounds();
        const Rect view=s.inspector->tree()->scroller()->getCanvasBounds();
        CHECK(row.y >= view.y);
        CHECK(row.y+row.h <= view.y+view.h);
        CHECK(s.inspector->highlightTarget() == target);
    };
    SUBCASE("direct immediate") { verify(false, true); }
    SUBCASE("direct after updates") { verify(false, false); }
    SUBCASE("embedded immediate") { verify(true, true); }
    SUBCASE("embedded after updates") { verify(true, false); }
}

TEST_CASE("Inspector interaction: ending picking restores the resting pointer for ordinary input")
{
    Scene s;
    const Point action=s.inspector->pickButton()->localPosToCanvas(Point(5, 5));
    s.move(action.x, action.y);
    s.start();
    SUBCASE("selection release")
    {
        s.move(20, 20);
        s.click();
    }
    SUBCASE("Escape")
    {
        s.move(20, 20);
        s.canvas->inputModifierKey(keys::Escape, true);
        s.canvas->inputModifierKey(keys::Escape, false);
    }
    SUBCASE("close while held")
    {
        s.move(300, 700); s.canvas->inputMouseButton(0, true);
        s.move(20, 20);
        tools::Inspector::close(s.canvas);
        s.frames();
        s.canvas->inputMouseButton(0, false);
    }
    SUBCASE("delete while held")
    {
        s.move(300, 700); s.canvas->inputMouseButton(0, true);
        s.move(20, 20);
        delete s.inspector;
        s.canvas->inputMouseButton(0, false);
    }
    REQUIRE(s.canvas->inputCapture() == nullptr);
    CHECK(s.presses == 0);
    CHECK(input::getMousePosition().x == 20);
    CHECK(input::getMousePosition().y == 20);
    CHECK(HoveredControl == s.button);
    // A browser sends no new mousemove before a click at the same position.
    s.click();
    CHECK(s.presses == 1);
}

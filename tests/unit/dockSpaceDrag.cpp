/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A DockSpace drag through the canvas's input: a press on a tab that moves
 *  less than DragThreshold is a click (the tab chosen, no drag); past it the
 *  space takes the canvas's input (an InputCapture), the tab's press look is
 *  given back and the overlay shows the edge targets and the compass of the
 *  group under the mouse, the one under it lit with its preview. A release
 *  on a compass target docks the panel as a tab or beside the group, on an
 *  edge target at the space's edge, each firing onLayoutChanged once; on
 *  nothing, for a panel that does not float, it cancels, as Escape does, with the layout as it was, no event
 *  and the later release clicking nothing. A title bar's or a strip's drag
 *  moves the whole group. The targets the panel's masks or the layout refuse
 *  are not shown; a move that keeps the target marks nothing on the overlay,
 *  one that changes it marks the overlay alone. A panel or the space deleted
 *  mid-drag ends it with the canvas's input given back.
 */
#include "headlessFixture.h"

#include <gweni/controls/dockSpace.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <cmath>
#include <string>

using namespace gweni;
using controls::DockArea;
using controls::DockLayout;
using controls::DockPanel;
using controls::DockSpace;
using Overlay=controls::internal::DockDragOverlay;
using Kind=DockSpace::DropTarget::Kind;

namespace
{

struct Counter: public event::Handler
{
    int count=0;
    void changed(event::Info) { ++count; }
};

std::string str(const Rect &r)
{
    return "("+std::to_string(r.x)+", "+std::to_string(r.y)+", "+std::to_string(r.w)+", "+std::to_string(r.h)+")";
}

Point centre(const Rect &r)
{
    return Point(r.x+r.w/2, r.y+r.h/2);
}

//! A 640x480 space: a ("Alpha") and b ("Beta") tabbed on the left, c
//! ("Gamma") on the right.
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    DockSpace *space=nullptr;
    DockPanel *a=nullptr;
    DockPanel *b=nullptr;
    DockPanel *c=nullptr;
    Counter changes;
    double clock=nextClock();

    static double nextClock()
    {
        static double start=0.0;

        start+=1000.0;
        return start;
    }

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
        space=canvas->newChild<DockSpace>("space");
        space->setDock(DockPosition::Center);
        space->onLayoutChanged.add(&changes, &Counter::changed);
        a=space->newPanel("a", "Alpha");
        b=space->newPanel("b", "Beta");
        c=space->newPanel("c", "Gamma");
        space->dock(a, nullptr, DockArea::Center);
        space->dock(b, a, DockArea::Center);
        space->dock(c, a, DockArea::Right);
        space->activate(a);
        settle();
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

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void settle()
    {
        for(int i=0; i<10; ++i)
        {
            frame();
            if(canvas->getLayoutStats().passes == 0)
                break;
        }
    }

    void move(const Point &p) { canvas->inputMouseMoved(p.x, p.y, 0, 0); }

    void press(const Point &p)
    {
        clock+=1.0;
        move(p);
        canvas->inputMouseButton(0, true);
    }

    void release() { canvas->inputMouseButton(0, false); }

    //! A press on \p source's centre moved \p by: past the threshold, a drag.
    void startDrag(controls::Base *source, const Point &by=Point(0, 40))
    {
        const Point at=centre(source->getCanvasBounds());

        press(at);
        move(Point(at.x+by.x/2, at.y+by.y/2));
        move(Point(at.x+by.x, at.y+by.y));
    }

    controls::internal::DockGroup *groupOf(DockPanel *panel) { return space->getGroup(panel); }
};

}//namespace

TEST_CASE("DockSpace drag: a press moved less than the threshold is a click on the tab")
{
    Scene scene;
    const Point at=centre(scene.b->getTabButton()->getCanvasBounds());

    scene.press(at);
    scene.move(Point(at.x+DockSpace::DragThreshold-2, at.y));
    CHECK_FALSE(scene.space->isDragging());
    scene.release();
    scene.frame();
    CHECK(scene.groupOf(scene.a)->getCurrentButton() == scene.b->getTabButton());
    CHECK(scene.changes.count == 1);
    CHECK(scene.canvas->inputCapture() == nullptr);
}

TEST_CASE("DockSpace drag: past the threshold the space holds the input and shows the targets")
{
    Scene scene;

    scene.startDrag(scene.b->getTabButton());
    REQUIRE(scene.space->isDragging());
    CHECK(scene.space->getDraggedPanel() == scene.b);
    CHECK(scene.canvas->inputCapture() != nullptr);
    CHECK_FALSE(scene.b->getTabButton()->isDepressed());
    CHECK(MouseFocus == nullptr);

    Overlay *overlay=scene.space->getDragOverlay();
    REQUIRE(overlay);
    CHECK(overlay->visible());
    // the edge targets, and the compass of the group under the mouse, its
    // own: beside it, not into it
    for(int i=Overlay::FirstEdge; i < Overlay::TargetCount; ++i)
        CHECK(overlay->getTarget(i).shown);
    CHECK_FALSE(overlay->getTarget(0).shown);
    for(int i=1; i < Overlay::FirstEdge; ++i)
        CHECK(overlay->getTarget(i).shown);
    CHECK_FALSE(overlay->isPreviewShown());

    // over c's group's Left target: lit, the preview its left half
    const DockLayout::NodeId cGroup=scene.space->getLayout().groupOf("c");
    scene.move(centre(scene.space->compassTargetRect(cGroup, DockArea::Left)));
    CHECK(scene.space->getDropTarget().kind == Kind::Leaf);
    CHECK(scene.space->getDropTarget().group == cGroup);
    CHECK(scene.space->getDropTarget().area == DockArea::Left);
    CHECK(overlay->getTarget(1).hot);
    CHECK(overlay->isPreviewShown());
    const Rect g=scene.groupOf(scene.c)->getCanvasBounds();
    CHECK(str(overlay->getPreview()) == str(Rect(g.x, g.y, static_cast<int>(std::lround(g.w*DockSpace::LeafShare)), g.h)));

    scene.release();
    CHECK_FALSE(scene.space->isDragging());
    CHECK(scene.canvas->inputCapture() == nullptr);
    CHECK_FALSE(overlay->visible());
    CHECK(scene.changes.count == 1);
    // b beside c, on its left
    const DockLayout::Node *split=scene.space->getLayout().node(
        scene.space->getLayout().node(cGroup)->parent);
    REQUIRE(split);
    CHECK(split->kind == DockLayout::Kind::Split);
    CHECK(split->children[0] == scene.space->getLayout().groupOf("b"));
    CHECK(split->children[1] == cGroup);
}

TEST_CASE("DockSpace drag: a drop on a Center target makes a tab, on an edge target the space's edge")
{
    Scene scene;
    const DockLayout::NodeId cGroup=scene.space->getLayout().groupOf("c");

    scene.startDrag(scene.b->getTabButton());
    scene.move(centre(scene.space->compassTargetRect(cGroup, DockArea::Center)));
    scene.release();
    CHECK(scene.space->getLayout().groupOf("b") == cGroup);
    CHECK(scene.changes.count == 1);
    scene.settle();

    scene.startDrag(scene.a->getTabButton());
    scene.move(centre(scene.space->edgeTargetRect(DockArea::Bottom)));
    CHECK(scene.space->getDropTarget().kind == Kind::Edge);
    CHECK(scene.space->getDragOverlay()->getPreview().h ==
        static_cast<int>(std::lround(scene.space->getCanvasBounds().h*DockSpace::EdgeShare)));
    scene.release();
    CHECK(scene.changes.count == 2);
    const DockLayout::Node *top=scene.space->getLayout().node(scene.space->getLayout().root());
    CHECK(top->orientation == DockLayout::Orientation::Vertical);
    CHECK(top->children[1] == scene.space->getLayout().groupOf("a"));
}

TEST_CASE("DockSpace drag: a drop on nothing of a panel that does not float and Escape cancel, the layout and the tab as they were")
{
    Scene scene;
    const std::string before=scene.space->getLayout().toJson();

    SUBCASE("a drop on nothing, of a panel that does not float")
    {
        scene.b->setFloatable(false);
        scene.startDrag(scene.b->getTabButton(), Point(0, 120));
        REQUIRE(scene.space->isDragging());
        CHECK(scene.space->getDropTarget().kind == Kind::None);
        scene.release();
    }
    SUBCASE("Escape, then the release")
    {
        scene.startDrag(scene.b->getTabButton());
        scene.move(centre(scene.space->edgeTargetRect(DockArea::Left)));
        CHECK(scene.space->getDropTarget().kind == Kind::Edge);
        scene.canvas->inputModifierKey(keys::Escape, true);
        scene.canvas->inputModifierKey(keys::Escape, false);
        CHECK_FALSE(scene.space->isDragging());
        CHECK(scene.canvas->inputCapture() == nullptr);
        scene.release();
    }
    scene.frame();
    CHECK_FALSE(scene.space->isDragging());
    CHECK(scene.space->getLayout().toJson() == before);
    CHECK(scene.changes.count == 0);
    CHECK(scene.groupOf(scene.a)->getCurrentButton() == scene.a->getTabButton());
    CHECK_FALSE(scene.b->getTabButton()->isDepressed());
    CHECK_FALSE(scene.space->getDragOverlay()->visible());
}

TEST_CASE("DockSpace drag: a title bar's or a strip's drag moves the whole group")
{
    Scene scene;
    const DockLayout::NodeId abGroup=scene.space->getLayout().groupOf("a");

    SUBCASE("the strip, between the tabs and the group's edge")
    {
        const Rect strip=scene.groupOf(scene.a)->getTabStrip()->getCanvasBounds();
        const Point at(strip.x+strip.w-8, strip.y+strip.h/2);

        REQUIRE(scene.canvas->getControlAt(at.x, at.y) == scene.groupOf(scene.a));
        scene.press(at);
        scene.move(Point(at.x, at.y+40));
        REQUIRE(scene.space->isDragging());
        CHECK(scene.space->getDraggedPanel() == nullptr);
        CHECK(scene.space->getDraggedGroup() == abGroup);
        // the group cannot go into or beside itself
        for(int i=0; i < Overlay::FirstEdge; ++i)
            CHECK_FALSE(scene.space->getDragOverlay()->getTarget(i).shown);

        const DockLayout::NodeId cGroup=scene.space->getLayout().groupOf("c");
        scene.move(centre(scene.space->compassTargetRect(cGroup, DockArea::Center)));
        scene.release();
        CHECK(scene.space->getLayout().groupOf("a") == cGroup);
        CHECK(scene.space->getLayout().groupOf("b") == cGroup);
    }
    SUBCASE("the title bar of a one-panel group")
    {
        controls::internal::DockTitleBar *title=scene.groupOf(scene.c)->getTitleBar();
        REQUIRE_FALSE(title->hidden());

        scene.startDrag(title);
        REQUIRE(scene.space->isDragging());
        CHECK(scene.space->getDraggedGroup() == scene.space->getLayout().groupOf("c"));
        scene.move(centre(scene.space->edgeTargetRect(DockArea::Top)));
        scene.release();
        const DockLayout::Node *top=scene.space->getLayout().node(scene.space->getLayout().root());
        CHECK(top->orientation == DockLayout::Orientation::Vertical);
        CHECK(top->children[0] == scene.space->getLayout().groupOf("c"));
        CHECK(scene.space->getLayout().groupOf("a") == abGroup);
    }
    CHECK(scene.changes.count == 1);
}

TEST_CASE("DockSpace drag: the targets the panel's masks refuse are not shown")
{
    Scene scene;

    scene.b->setFloatable(false);
    scene.b->setDockAreas(controls::dockAreaBit(DockArea::Center));
    scene.b->setEdgeAreas(controls::dockAreaBit(DockArea::Bottom));
    scene.startDrag(scene.b->getTabButton());

    const DockLayout::NodeId cGroup=scene.space->getLayout().groupOf("c");
    scene.move(centre(scene.groupOf(scene.c)->getCanvasBounds()));
    Overlay *overlay=scene.space->getDragOverlay();
    CHECK(overlay->getTarget(0).shown);
    for(int i=1; i < Overlay::FirstEdge; ++i)
        CHECK_FALSE(overlay->getTarget(i).shown);
    CHECK_FALSE(overlay->getTarget(Overlay::FirstEdge).shown);  // Left
    CHECK(overlay->getTarget(Overlay::TargetCount-1).shown);    // Bottom

    // where a refused target would be is nothing
    scene.move(centre(scene.space->compassTargetRect(cGroup, DockArea::Left)));
    CHECK(scene.space->getDropTarget().kind == Kind::None);
    scene.release();
    CHECK(scene.changes.count == 0);
}

TEST_CASE("DockSpace drag: a move that keeps the target marks nothing, one that changes it the overlay alone")
{
    Scene scene;
    const DockLayout::NodeId cGroup=scene.space->getLayout().groupOf("c");
    const Rect left=scene.space->compassTargetRect(cGroup, DockArea::Left);

    scene.startDrag(scene.b->getTabButton());
    scene.move(centre(left));
    scene.frame();

    Overlay *overlay=scene.space->getDragOverlay();
    REQUIRE(overlay->getStateChange() == controls::StateChange_Nothing);
    scene.move(Point(left.x+2, left.y+2));
    CHECK(overlay->getStateChange() == controls::StateChange_Nothing);
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 0);

    scene.move(centre(scene.space->compassTargetRect(cGroup, DockArea::Top)));
    CHECK(overlay->getStateChange() == controls::StateChange_Background);
    CHECK(scene.groupOf(scene.c)->getStateChange() == controls::StateChange_Nothing);
    CHECK(scene.b->getTabButton()->getStateChange() == controls::StateChange_Nothing);
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    scene.canvas->inputModifierKey(keys::Escape, true);
}

TEST_CASE("DockSpace drag: a panel or the space deleted mid-drag ends it and gives the input back")
{
    SUBCASE("the panel")
    {
        Scene scene;
        scene.startDrag(scene.b->getTabButton());
        REQUIRE(scene.space->isDragging());
        delete scene.b;
        CHECK_FALSE(scene.space->isDragging());
        CHECK(scene.canvas->inputCapture() == nullptr);
        scene.release();
        scene.settle();
    }
    SUBCASE("the space")
    {
        Scene scene;
        scene.startDrag(scene.b->getTabButton());
        REQUIRE(scene.space->isDragging());
        delete scene.space;
        CHECK(scene.canvas->inputCapture() == nullptr);
        scene.release();
        scene.settle();
    }
}

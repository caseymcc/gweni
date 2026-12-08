/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A DockSpace's floating windows: floatPanel() puts a panel in a
 *  DockFloatWindow on the canvas at the rect given, titled by the panel (its
 *  group showing no title bar of its own) and closable with it. A floatable
 *  panel's tab dropped on nothing floats there, a plain one's cancels. A press
 *  on a window's title bar drags it: it moves with the mouse, kept inside the
 *  canvas, and its release on nothing keeps the new rect in the layout (one
 *  onLayoutChanged), on a target of the space docks the window's group there
 *  and the window goes; Escape puts it back with nothing changed. A window's
 *  group takes a dragged tab, and a tab dragged out of a window docks in the
 *  main tree. A resize keeps its rect; the window's close button closes its
 *  panel. A window made in a parent's constructor, before the space has a
 *  skin of its own, is skinned with it. A window the app deletes takes its
 *  panels with it, and the space deleted takes its windows.
 */
#include "headlessFixture.h"

#include <gweni/controls/dockSpace.h>
#include <gweni/controls/resizer.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;
using controls::DockArea;
using controls::DockLayout;
using controls::DockPanel;
using controls::DockSpace;
using Window=controls::internal::DockFloatWindow;

namespace
{

std::string str(const Rect &r)
{
    return "("+std::to_string(r.x)+", "+std::to_string(r.y)+", "+std::to_string(r.w)+", "+std::to_string(r.h)+")";
}

Point centre(const Rect &r)
{
    return Point(r.x+r.w/2, r.y+r.h/2);
}

bool inside(controls::Base *control, controls::Base *ancestor)
{
    for(controls::Base *at=control; at; at=at->getParent())
    {
        if(at == ancestor)
            return true;
    }
    return false;
}

struct Counter: public event::Handler
{
    int count=0;
    void changed(event::Info) { ++count; }
};

//! A 640x480 space: a on the left, b on the right, f floating at
//! (300, 100, 240, 180).
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    DockSpace *space=nullptr;
    DockPanel *a=nullptr;
    DockPanel *b=nullptr;
    DockPanel *f=nullptr;
    Counter changes;
    Counter closes;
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
        space->onPanelClosed.add(&closes, &Counter::changed);
        a=space->newPanel("a", "Alpha");
        b=space->newPanel("b", "Beta");
        f=space->newPanel("f", "Float");
        space->dock(a, nullptr, DockArea::Center);
        space->dock(b, a, DockArea::Right);
        space->floatPanel(f, Rect(300, 100, 240, 180));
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

    void startDrag(controls::Base *source, const Point &by)
    {
        const Point at=centre(source->getCanvasBounds());

        press(at);
        move(Point(at.x+by.x/2, at.y+by.y/2));
        move(Point(at.x+by.x, at.y+by.y));
    }

    Window *window() { return space->getWindow(f); }

    Point titleAt()
    {
        const Rect r=window()->getTitleBar()->getCanvasBounds();
        return Point(r.x+40, r.y+r.h/2);
    }
};

}//namespace

TEST_CASE("DockSpace float: floatPanel puts the panel in a window on the canvas at its rect")
{
    Scene scene;
    Window *window=scene.window();

    REQUIRE(window);
    CHECK(window->getParent() == static_cast<controls::Base *>(scene.canvas));
    CHECK(str(window->getBounds()) == "(300, 100, 240, 180)");
    CHECK(inside(scene.f, window));
    CHECK(scene.f->visible());
    CHECK(window->getTitle() == "Float");
    CHECK(scene.space->getGroup(scene.f)->getTitleBar()->hidden());
    CHECK(scene.space->getWindow(scene.a) == nullptr);
    CHECK(scene.space->getLayout().floating().size() == 1);
    // a window's only panel cannot float again
    CHECK_FALSE(scene.space->floatPanel(scene.f, Rect(0, 0, 100, 100)));
    CHECK(scene.changes.count == 0);
}

TEST_CASE("DockSpace float: a floatable panel's tab dropped on nothing floats there, a plain one's cancels")
{
    Scene scene;
    DockPanel *c=scene.space->newPanel("c", "Gamma");

    scene.space->dock(c, scene.a, DockArea::Center);
    scene.settle();

    SUBCASE("floatable")
    {
        scene.startDrag(c->getTabButton(), Point(30, 150));
        REQUIRE(scene.space->isDragging());
        REQUIRE(scene.space->getDropTarget().kind == DockSpace::DropTarget::Kind::None);
        const Point at=centre(c->getTabButton()->getCanvasBounds());
        scene.release();
        Window *window=scene.space->getWindow(c);
        REQUIRE(window);
        CHECK(scene.changes.count == 1);
        // under the mouse, kept inside the canvas
        const Rect r=window->getBounds();
        CHECK(str(scene.space->getLayout().floating().back().rect) == str(r));
        CHECK(r.x >= 0);
        CHECK(r.x <= at.x+30);
        CHECK(at.x+30 < r.x+r.w);
        CHECK(r.w >= DockSpace::FloatMinWidth);
    }
    SUBCASE("not floatable")
    {
        c->setFloatable(false);
        const std::string before=scene.space->getLayout().toJson();
        scene.startDrag(c->getTabButton(), Point(30, 150));
        REQUIRE(scene.space->isDragging());
        scene.release();
        CHECK(scene.space->getWindow(c) == nullptr);
        CHECK(scene.space->getLayout().toJson() == before);
        CHECK(scene.changes.count == 0);
    }
}

TEST_CASE("DockSpace float: a window dragged by its title moves inside the canvas and keeps its rect")
{
    Scene scene;
    Window *window=scene.window();
    const Point at=scene.titleAt();

    scene.press(at);
    REQUIRE(scene.space->isDragging());
    CHECK(scene.space->getDraggedWindow() == window->getFloat());
    scene.move(Point(at.x-100, at.y+50));
    scene.frame();
    CHECK(str(window->getBounds()) == "(200, 150, 240, 180)");
    // the layout keeps the rect it had until the release
    CHECK(str(scene.space->getLayout().floating()[0].rect) == "(300, 100, 240, 180)");

    // far past the canvas's corner: kept inside it
    scene.move(Point(at.x+1000, at.y+1000));
    scene.frame();
    CHECK(str(window->getBounds()) == "(400, 300, 240, 180)");
    scene.release();
    CHECK_FALSE(scene.space->isDragging());
    CHECK(str(scene.space->getLayout().floating()[0].rect) == "(400, 300, 240, 180)");
    CHECK(scene.changes.count == 1);
    CHECK(scene.space->getWindow(scene.f) == window);
}

TEST_CASE("DockSpace float: Escape puts a dragged window back, nothing changed")
{
    Scene scene;
    Window *window=scene.window();
    const Point at=scene.titleAt();
    const std::string before=scene.space->getLayout().toJson();

    scene.press(at);
    scene.move(Point(at.x-150, at.y+60));
    scene.frame();
    REQUIRE(str(window->getBounds()) != "(300, 100, 240, 180)");
    scene.canvas->inputModifierKey(keys::Escape, true);
    scene.canvas->inputModifierKey(keys::Escape, false);
    CHECK_FALSE(scene.space->isDragging());
    scene.release();
    scene.move(Point(at.x-200, at.y+100));
    scene.frame();
    CHECK(str(window->getBounds()) == "(300, 100, 240, 180)");
    CHECK(scene.space->getLayout().toJson() == before);
    CHECK(scene.changes.count == 0);
}

TEST_CASE("DockSpace float: a window dropped on a target docks its group there and goes")
{
    Scene scene;
    const DockLayout::NodeId aGroup=scene.space->getLayout().groupOf("a");
    const Point at=scene.titleAt();

    scene.press(at);
    REQUIRE(scene.space->isDragging());
    const Point target=centre(scene.space->compassTargetRect(aGroup, DockArea::Center));
    scene.move(target);
    CHECK(scene.space->getDropTarget().kind == DockSpace::DropTarget::Kind::Leaf);
    CHECK(scene.space->getDropTarget().group == aGroup);
    scene.release();
    CHECK(scene.space->getLayout().groupOf("f") == aGroup);
    CHECK(scene.space->getLayout().floating().empty());
    CHECK(scene.space->getWindow(scene.f) == nullptr);
    CHECK(scene.changes.count == 1);
    scene.settle();
    CHECK(scene.f->visible());
    CHECK(inside(scene.f, scene.space));
}

TEST_CASE("DockSpace float: a window's group takes a tab, and a tab dragged out of it docks in the main tree")
{
    Scene scene;
    const DockLayout::NodeId fGroup=scene.space->getLayout().groupOf("f");

    // c's tab into the window's group
    DockPanel *c=scene.space->newPanel("c", "Gamma");
    scene.space->dock(c, scene.a, DockArea::Center);
    scene.settle();
    scene.startDrag(c->getTabButton(), Point(0, 40));
    REQUIRE(scene.space->isDragging());
    scene.move(centre(scene.space->compassTargetRect(fGroup, DockArea::Center)));
    REQUIRE(scene.space->getDropTarget().group == fGroup);
    scene.release();
    CHECK(scene.space->getLayout().groupOf("c") == fGroup);
    CHECK(scene.space->getWindow(c) == scene.window());
    scene.settle();
    // two tabs now: the window's group shows its strip
    CHECK_FALSE(scene.space->getGroup(scene.f)->getTabStrip()->hidden());

    // f's tab out of the window, to the space's left edge
    scene.startDrag(scene.f->getTabButton(), Point(0, 40));
    REQUIRE(scene.space->isDragging());
    scene.move(centre(scene.space->edgeTargetRect(DockArea::Left)));
    scene.release();
    CHECK(scene.space->getWindow(scene.f) == nullptr);
    CHECK(scene.space->getLayout().floatingOf(scene.space->getLayout().groupOf("f")) == DockLayout::NoFloat);
    CHECK(scene.space->getWindow(c) != nullptr);
    CHECK(scene.changes.count == 2);
}

TEST_CASE("DockSpace float: a resize keeps the window's rect, its close button closes its panel")
{
    Scene scene;
    Window *window=scene.window();

    // the bottom-right corner's resizer
    const Rect r=window->getCanvasBounds();
    const Point corner(r.x+r.w-2, r.y+r.h-2);
    REQUIRE(gweni_cast<controls::internal::Resizer>(scene.canvas->getControlAt(corner.x, corner.y)));
    scene.press(corner);
    scene.move(Point(corner.x+30, corner.y+20));
    scene.release();
    scene.frame();
    CHECK(str(scene.space->getLayout().floating()[0].rect) == str(window->getBounds()));
    CHECK(window->getWidth()+window->getHeight() > 240+180);
    CHECK(scene.changes.count == 1);

    CHECK_FALSE(window->getChildren().empty());
    scene.f->setClosable(true);
    scene.settle();
    controls::Base *close=window->findChildByName("closeButton", true);
    REQUIRE(close);
    REQUIRE_FALSE(close->hidden());
    scene.move(centre(close->getCanvasBounds()));
    scene.canvas->inputMouseButton(0, true);
    scene.release();
    CHECK(scene.closes.count == 1);
    CHECK(scene.changes.count == 2);
    CHECK_FALSE(scene.space->isDocked(scene.f));
    CHECK(scene.space->getLayout().floating().empty());
}

TEST_CASE("DockSpace float: a window the app deletes takes its panels, the space takes its windows")
{
    const size_t before=controls::liveControlCount();
    {
        Scene scene;
        delete scene.window();
        CHECK_FALSE(scene.space->findPanel("f"));
        CHECK_FALSE(scene.space->getLayout().contains("f"));
        CHECK(scene.space->getLayout().floating().empty());
        scene.settle();

        scene.space->floatPanel(scene.b, Rect(10, 10, 200, 200));
        scene.settle();
        REQUIRE(scene.space->getWindow(scene.b));
        scene.space->delayedDelete();
        scene.settle();
    }
    CHECK(controls::liveControlCount() == before);
}

namespace
{

//! A control that builds a DockSpace with a floating panel in its own
//! constructor, before it or the space has a skin of its own (a demo page).
class FloatingHost: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(FloatingHost, controls::Base)
    {
        space=newChild<DockSpace>();
        space->setDock(DockPosition::Center);
        DockPanel *main=space->newPanel("main", "Main");
        floating=space->newPanel("floating", "Floating");
        label=floating->newChild<controls::Label>();
        label->setText("floating content");
        space->dock(main, nullptr, DockArea::Center);
        space->floatPanel(floating, Rect(50, 50, 200, 150));
    }

    DockSpace *space=nullptr;
    DockPanel *floating=nullptr;
    controls::Label *label=nullptr;
};

}//namespace

TEST_CASE("DockSpace float: a window made in a parent's constructor is skinned with the space")
{
    Scene scene;
    FloatingHost *host=scene.canvas->newChild<FloatingHost>();

    scene.settle();
    REQUIRE(host->space->getWindow(host->floating));
    CHECK(host->label->getSkinControl() != nullptr);
    CHECK(host->floating->getSkinControl() != nullptr);
}

TEST_CASE("DockSpace float: the space deleted lets go of its windows' groups, splits and tabs")
{
    Scene scene;
    DockPanel *c=scene.space->newPanel("c", "Gamma");

    REQUIRE(scene.space->dock(c, scene.f, DockArea::Right));
    scene.settle();
    controls::internal::DockGroup *group=scene.space->getGroup(scene.f);
    controls::internal::DockSplit *split=scene.space->getSplit(scene.space->getLayout().node(group->getNode())->parent);
    auto *tab=gweni_cast<controls::internal::DockTab>(scene.f->getTabButton());
    REQUIRE(group);
    REQUIRE(split);
    REQUIRE(tab);
    REQUIRE(inside(group, scene.window()));
    REQUIRE(group->getSpace() == scene.space);

    // the windows wait for their delayed delete: what they hold must not
    // reach back into the space gone
    delete scene.space;
    CHECK(group->getSpace() == nullptr);
    CHECK(split->getSpace() == nullptr);
    CHECK(tab->getSpace() == nullptr);
    scene.settle();
}

TEST_CASE("DockSpace float: a window deleted ends a drag or a press held inside it")
{
    SUBCASE("a drag of one of its tabs")
    {
        Scene scene;
        DockPanel *c=scene.space->newPanel("c", "Gamma");

        REQUIRE(scene.space->dock(c, scene.f, DockArea::Center));
        scene.settle();
        scene.startDrag(c->getTabButton(), Point(0, 40));
        REQUIRE(scene.space->getDraggedPanel() == c);
        delete scene.window();
        CHECK_FALSE(scene.space->isDragging());
        CHECK(scene.space->getDraggedPanel() == nullptr);
        CHECK(scene.canvas->inputCapture() == nullptr);
        scene.move(Point(100, 100));
        scene.release();
        scene.settle();
    }
    SUBCASE("a press held on one of its tabs")
    {
        Scene scene;
        DockPanel *c=scene.space->newPanel("c", "Gamma");

        REQUIRE(scene.space->dock(c, scene.f, DockArea::Center));
        scene.settle();
        scene.press(centre(c->getTabButton()->getCanvasBounds()));
        REQUIRE(scene.space->getPressSource() == c->getTabButton());
        delete scene.window();
        CHECK(scene.space->getPressSource() == nullptr);
        scene.release();
        scene.settle();
    }
}

TEST_CASE("DockSpace float: a window's close button with two tabs closes the shown one, the window and the other stay")
{
    Scene scene;
    DockPanel *c=scene.space->newPanel("c", "Gamma");

    scene.f->setClosable(true);
    c->setClosable(true);
    REQUIRE(scene.space->dock(c, scene.f, DockArea::Center));
    scene.settle();
    REQUIRE(scene.space->getLayout().shownPanel(scene.space->getLayout().groupOf("c")) == "c");
    Window *window=scene.window();
    controls::Base *close=window->findChildByName("closeButton", true);
    REQUIRE(close);
    REQUIRE_FALSE(close->hidden());
    scene.move(centre(close->getCanvasBounds()));
    scene.canvas->inputMouseButton(0, true);
    scene.release();
    scene.settle();
    CHECK(scene.closes.count == 1);
    CHECK_FALSE(scene.space->isDocked(c));
    CHECK(scene.space->isDocked(scene.f));
    CHECK(scene.space->getWindow(scene.f) == window);
    CHECK_FALSE(window->hidden());
    CHECK(scene.f->visible());
}

TEST_CASE("DockSpace float: off a canvas a group that goes is deleted once, and nothing floats")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    const size_t before=controls::liveControlCount();
    {
        DockSpace *owned=controls::newControl<DockSpace>();
        DockSpace &space=*owned;
        space.setSkin(&skin);
        DockPanel *a=space.newPanel("a", "Alpha");
        DockPanel *b=space.newPanel("b", "Beta");

        REQUIRE(space.dock(a, nullptr, DockArea::Center));
        REQUIRE(space.dock(b, a, DockArea::Right));
        // b's group goes: deleted at once off a canvas, its entry taken out
        // once
        REQUIRE(space.dock(b, a, DockArea::Center));
        CHECK(space.findPanel("b") == b);
        CHECK(space.getGroup(a) == space.getGroup(b));
        // no window to make: refused, a kept
        CHECK_FALSE(space.floatPanel(a, Rect(10, 10, 200, 150)));
        CHECK(space.findPanel("a") == a);
        CHECK(space.isDocked(a));
        b->setClosable(true);
        REQUIRE(space.close(b));
        a->setClosable(true);
        REQUIRE(space.close(a));
        CHECK(space.findPanel("a") == a);
        CHECK(a->getParent() == &space);
        delete owned;
    }
    CHECK(controls::liveControlCount() == before);
}

TEST_CASE("DockSpace float: off a canvas a restore that drops a split inside a split deletes each once")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    const size_t before=controls::liveControlCount();
    {
        DockSpace *owned=controls::newControl<DockSpace>();
        DockSpace &space=*owned;
        space.setSkin(&skin);
        DockPanel *a=space.newPanel("a", "Alpha");
        DockPanel *b=space.newPanel("b", "Beta");
        DockPanel *c=space.newPanel("c", "Gamma");

        REQUIRE(space.dock(a, nullptr, DockArea::Center));
        REQUIRE(space.dock(b, a, DockArea::Center));
        REQUIRE(space.dock(c, a, DockArea::Center));
        const String tabbed=space.saveLayout();
        // a split holding a split, the outer one made last: both go in the one
        // restore
        REQUIRE(space.dock(b, a, DockArea::Left));
        REQUIRE(space.dock(c, nullptr, DockArea::Bottom));
        REQUIRE(space.getSplit(space.getLayout().node(space.getLayout().node(space.getLayout().groupOf("b"))->parent)->parent));
        REQUIRE(space.restoreLayout(tabbed));
        CHECK(space.getGroup(a) == space.getGroup(b));
        CHECK(space.getGroup(a) == space.getGroup(c));
        CHECK(space.saveLayout() == tabbed);
        delete owned;
    }
    CHECK(controls::liveControlCount() == before);
}

TEST_CASE("DockSpace float: off a canvas a group's last panel deleted is deleted once")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    const size_t before=controls::liveControlCount();
    {
        DockSpace *owned=controls::newControl<DockSpace>();
        DockSpace &space=*owned;
        space.setSkin(&skin);
        DockPanel *a=space.newPanel("a", "Alpha");
        DockPanel *b=space.newPanel("b", "Beta");

        REQUIRE(space.dock(a, nullptr, DockArea::Center));
        REQUIRE(space.dock(b, a, DockArea::Right));
        const DockLayout::NodeId bGroup=space.getLayout().groupOf("b");
        REQUIRE(space.getGroup(b));
        // b's group goes with it: deleted at once off a canvas, b not with it
        delete b;
        CHECK(space.findPanel("b") == nullptr);
        CHECK(space.getLayout().node(bGroup) == nullptr);
        CHECK(space.findPanel("a") == a);
        CHECK(space.isDocked(a));
        delete owned;
    }
    CHECK(controls::liveControlCount() == before);
}

TEST_CASE("DockSpace float: a click on a window's title over a target docks nothing and shows no target")
{
    Scene scene;
    Window *window=nullptr;
    const auto contains=[](const Rect &r, const Point &p) {
        return (p.x >= r.x) && (p.y >= r.y) && (p.x < r.x+r.w) && (p.y < r.y+r.h);
    };

    SUBCASE("the Top edge target")
    {
        REQUIRE(scene.space->dock(scene.f, scene.a, DockArea::Center));
        REQUIRE(scene.space->floatPanel(scene.f, Rect(220, 0, 240, 180)));
        scene.settle();
        window=scene.window();
        const Rect top=scene.space->edgeTargetRect(DockArea::Top);
        const Point at(top.x+top.w/2, top.y+top.h*3/8);
        REQUIRE(contains(window->getTitleBar()->getCanvasBounds(), at));
        scene.press(at);
    }
    SUBCASE("b's compass Center target")
    {
        const DockLayout::NodeId bGroup=scene.space->getLayout().groupOf("b");
        const Point target=centre(scene.space->compassTargetRect(bGroup, DockArea::Center));
        const Point title=scene.titleAt();
        const Rect was=scene.window()->getBounds();
        REQUIRE(scene.space->dock(scene.f, scene.a, DockArea::Center));
        REQUIRE(scene.space->floatPanel(scene.f, Rect(target.x-was.w+60, was.y+target.y-title.y, was.w, was.h)));
        scene.settle();
        window=scene.window();
        REQUIRE(contains(window->getTitleBar()->getCanvasBounds(), target));
        scene.press(target);
    }
    REQUIRE(window);
    const std::string moved=scene.space->getLayout().toJson();
    // pressed, not moved: no target and no overlay
    CHECK(scene.space->getDropTarget().kind == DockSpace::DropTarget::Kind::None);
    CHECK((scene.space->getDragOverlay() == nullptr || scene.space->getDragOverlay()->hidden()));
    scene.release();
    CHECK_FALSE(scene.space->isDragging());
    CHECK(scene.space->getWindow(scene.f) == window);
    CHECK(scene.space->getLayout().toJson() == moved);
    CHECK(scene.changes.count == 0);
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DockSpace builds its controls from its DockLayout: the first panel docked
 *  is a root DockGroup filling the space, the panel its page laid out in it,
 *  an edge area a DockSplit of the two groups at the share asked, Center a
 *  second tab (the strip shown, the title hidden; one shown panel the other
 *  way round, with no header at all for a panel that shows no title). A
 *  hidden panel's group gives its pane's room and its bar to the other pane
 *  and gets them back on show; a folded group is its header's height in a
 *  vertical split; a closable panel closes (parked in the space, hidden, its
 *  tab no group's, its group gone), a plain one does not; the panels' least
 *  and largest sizes hold the split; the panels' area masks and filter refuse
 *  a dock. The setters fire nothing, while a tab pressed, a bar moved, a
 *  title double-clicked or a close button pressed fires onLayoutChanged once
 *  (and onPanelClosed for the close). A panel deleted leaves the layout, and
 *  deleting the space gives every control back.
 */
#include "headlessFixture.h"

#include <gweni/controls/dockSpace.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;
using controls::DockArea;
using controls::DockPanel;
using controls::DockSpace;

namespace
{

std::string rect(controls::Base *control)
{
    const Rect &r=control->getBounds();

    return "("+std::to_string(r.x)+", "+std::to_string(r.y)+", "+
        std::to_string(r.w)+", "+std::to_string(r.h)+")";
}

struct Counter: public event::Handler
{
    int count=0;
    controls::Base *last=nullptr;
    void changed(event::Info info) { ++count; last=info.control; }
};

//! A 640x480 canvas filled by a DockSpace, its bar 5 units.
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    DockSpace *space=nullptr;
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
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    const controls::LayoutStats &frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
        return canvas->getLayoutStats();
    }

    void settle()
    {
        for(int i=0; i<10 && frame().passes != 0; ++i)
            ;
    }

    void click(controls::Base *control)
    {
        const Rect r=control->getCanvasBounds();

        clock+=1.0;
        canvas->inputMouseMoved(r.x+r.w/2, r.y+r.h/2, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    void doubleClick(controls::Base *control)
    {
        const Rect r=control->getCanvasBounds();

        clock+=1.0;
        canvas->inputMouseMoved(r.x+r.w/2, r.y+r.h/2, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        clock+=0.1;
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        frame();
    }
};

}//namespace

TEST_CASE("DockSpace: the first panel fills the space, an edge area splits it at the share asked")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    REQUIRE(a);
    CHECK_FALSE(scene.space->newPanel("a", "again"));
    CHECK_FALSE(scene.space->newPanel("", "none"));
    CHECK(scene.space->findPanel("b") == b);
    CHECK_FALSE(scene.space->isDocked(a));
    CHECK(a->hidden());

    REQUIRE(scene.space->dock(a, nullptr, DockArea::Center));
    controls::internal::DockGroup *group=scene.space->getGroup(a);
    REQUIRE(group);
    CHECK(scene.space->getRootControl() == group);
    scene.settle();
    CHECK(rect(group) == "(0, 0, 640, 480)");
    CHECK(a->visible());
    // the panel is its group's page, laid out inside it
    CHECK(a->getWidth() > 600);
    CHECK(a->getHeight() > 400);

    // Center of the space once it has a root is refused; an edge splits it
    CHECK_FALSE(scene.space->dock(b, nullptr, DockArea::Center));
    REQUIRE(scene.space->dock(b, a, DockArea::Right, 0.25f));
    controls::internal::DockSplit *split=scene.space->getSplit(scene.space->getLayout().root());
    REQUIRE(split);
    CHECK(scene.space->getRootControl() == split);
    scene.settle();
    // the room is 635: a's group 476 (0.75), the bar, b's 159
    CHECK(rect(group) == "(0, 0, 476, 480)");
    CHECK(rect(scene.space->getGroup(b)) == "(481, 0, 159, 480)");
    CHECK(scene.changes.count == 0);
}

TEST_CASE("DockSpace: two shown tabs show the strip, one shows its title, or nothing when it shows none")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    scene.space->dock(a, nullptr, DockArea::Center);
    controls::internal::DockGroup *group=scene.space->getGroup(a);
    scene.settle();
    CHECK(group->getTabStrip()->hidden());
    CHECK_FALSE(group->getTitleBar()->hidden());
    CHECK(group->getTitleBar()->getText() == "Alpha");

    REQUIRE(scene.space->dock(b, a, DockArea::Center));
    scene.settle();
    CHECK_FALSE(group->getTabStrip()->hidden());
    CHECK(group->getTitleBar()->hidden());
    CHECK(group->getCurrentButton() == b->getTabButton());
    CHECK(b->visible());
    CHECK_FALSE(a->visible());

    REQUIRE(scene.space->activate(a));
    scene.settle();
    CHECK(group->getCurrentButton() == a->getTabButton());

    // b hidden: one shown tab, so the title again, a's
    REQUIRE(scene.space->hide(b));
    scene.settle();
    CHECK(group->getTabStrip()->hidden());
    CHECK(group->getTitleBar()->getText() == "Alpha");
    a->setTitle("Renamed");
    CHECK(group->getTitleBar()->getText() == "Renamed");
    CHECK(a->getTabButton()->getText() == "Renamed");

    a->setShowTitleBar(false);
    CHECK(group->getTitleBar()->hidden());
    CHECK(scene.changes.count == 0);
}

TEST_CASE("DockSpace: a hidden panel's group gives its room and its bar to the other pane")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    scene.space->dock(a, nullptr, DockArea::Center);
    scene.space->dock(b, a, DockArea::Bottom, 0.5f);
    scene.settle();

    controls::internal::DockGroup *top=scene.space->getGroup(a);
    controls::internal::DockGroup *bottom=scene.space->getGroup(b);
    controls::internal::DockSplit *split=scene.space->getSplit(scene.space->getLayout().root());
    const std::string before=rect(top);

    CHECK(rect(top) == "(0, 0, 640, 238)");
    REQUIRE(scene.space->hide(b));
    CHECK(scene.space->isPanelHidden(b));
    scene.settle();
    CHECK(rect(top) == "(0, 0, 640, 480)");
    CHECK(bottom->hidden());
    CHECK(split->getBarSize() == 0);
    CHECK_FALSE(split->getBar()->getMouseInputEnabled());

    REQUIRE(scene.space->show(b));
    scene.settle();
    CHECK(rect(top) == before);
    CHECK_FALSE(bottom->hidden());
    CHECK(split->getBarSize() == 5);

    // the root's only panel hidden hides the root
    DockPanel *c=scene.space->newPanel("c", "Gamma");
    scene.space->hide(a);
    scene.space->hide(b);
    CHECK(scene.space->getRootControl()->hidden());
    scene.space->show(a);
    CHECK_FALSE(scene.space->getRootControl()->hidden());
    (void)c;
}

TEST_CASE("DockSpace: a folded group is its header's height and gives the rest back on unfold")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    scene.space->dock(a, nullptr, DockArea::Center);
    scene.space->dock(b, a, DockArea::Bottom, 0.5f);
    scene.settle();

    controls::internal::DockGroup *bottom=scene.space->getGroup(b);
    const std::string before=rect(bottom);

    REQUIRE(scene.space->collapse(b));
    CHECK(scene.space->isCollapsed(b));
    CHECK(bottom->isFolded());
    CHECK(scene.frame().passes == 1);
    scene.settle();

    const int header=bottom->getTitleBar()->getHeight()+bottom->getPadding().top+bottom->getPadding().bottom;
    CHECK(bottom->getHeight() == header);
    CHECK(bottom->getY()+bottom->getHeight() == 480);
    CHECK(scene.space->getGroup(a)->getHeight() == 480-5-header);
    CHECK_FALSE(b->visible());

    REQUIRE(scene.space->collapse(b, false));
    scene.settle();
    CHECK(rect(bottom) == before);
    CHECK(b->visible());
    CHECK(scene.changes.count == 0);
}

TEST_CASE("DockSpace: close takes a closable panel out and keeps it, a plain one stays")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    scene.space->dock(a, nullptr, DockArea::Center);
    scene.space->dock(b, a, DockArea::Right);
    scene.settle();

    CHECK_FALSE(scene.space->close(b));
    CHECK(scene.space->isDocked(b));

    b->setClosable(true);
    controls::internal::DockGroup *group=scene.space->getGroup(b);
    REQUIRE(scene.space->close(b));
    CHECK_FALSE(scene.space->isDocked(b));
    CHECK(b->getParent() == scene.space);
    CHECK(b->hidden());
    // its tab is no group's, so drawing it after its group goes reads nothing
    // of that group
    CHECK(b->getTabButton()->getTabControl() == nullptr);
    CHECK(group->hidden());
    CHECK(scene.space->getRootControl() == scene.space->getGroup(a));
    scene.settle();
    CHECK(rect(scene.space->getGroup(a)) == "(0, 0, 640, 480)");
    CHECK(scene.closes.count == 0);
    CHECK(scene.changes.count == 0);

    // docked again, it is where it is put
    REQUIRE(scene.space->dock(b, a, DockArea::Left));
    scene.settle();
    CHECK(b->visible());
}

TEST_CASE("DockSpace: the panels' least and largest sizes hold the split")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    scene.space->dock(a, nullptr, DockArea::Center);
    scene.space->dock(b, a, DockArea::Left, 0.1f);
    scene.settle();
    CHECK(scene.space->getGroup(b)->getWidth() == 64);

    b->setMinimumSize(Point(200, 0));
    scene.settle();
    CHECK(scene.space->getGroup(b)->getWidth() == 200);

    b->setMinimumSize(Point(0, 0));
    a->setMaximumSize(Point(300, 0));
    scene.settle();
    CHECK(scene.space->getGroup(a)->getWidth() == 300);
    CHECK(scene.space->getGroup(b)->getWidth() == 335);
}

TEST_CASE("DockSpace: a panel's area masks and filter refuse a dock")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");
    DockPanel *c=scene.space->newPanel("c", "Gamma");

    scene.space->dock(a, nullptr, DockArea::Center);
    b->setDockAreas(controls::dockAreaBit(DockArea::Center));
    CHECK_FALSE(scene.space->dock(b, a, DockArea::Left));
    CHECK(scene.space->dock(b, a, DockArea::Center));

    c->setEdgeAreas(controls::dockAreaBit(DockArea::Bottom));
    CHECK_FALSE(scene.space->dock(c, nullptr, DockArea::Left));
    c->setDockFilter([&](const DockPanel *target, DockArea) { return target != a; });
    CHECK_FALSE(scene.space->dock(c, a, DockArea::Right));
    CHECK(scene.space->dock(c, nullptr, DockArea::Bottom));
    CHECK(scene.space->getLayout().panels() == std::vector<std::string>{"a", "b", "c"});
}

TEST_CASE("DockSpace: the user's tab press, bar move, fold and close fire onLayoutChanged once each")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");
    DockPanel *c=scene.space->newPanel("c", "Gamma");

    scene.space->dock(a, nullptr, DockArea::Center);
    scene.space->dock(b, a, DockArea::Center);
    scene.space->dock(c, a, DockArea::Bottom);
    c->setClosable(true);
    scene.settle();
    REQUIRE(scene.changes.count == 0);

    // a's tab pressed
    scene.click(a->getTabButton());
    CHECK(scene.changes.count == 1);
    CHECK(scene.space->getLayout().node(scene.space->getLayout().groupOf("a"))->active == "a");
    // pressed again: no change
    scene.click(a->getTabButton());
    CHECK(scene.changes.count == 1);

    // the bar moved by a key
    controls::internal::DockSplit *split=scene.space->getSplit(scene.space->getLayout().root());
    const float fraction=scene.space->getLayout().node(split->getNode())->fraction;
    split->keyMove(10);
    CHECK(scene.changes.count == 2);
    CHECK(scene.space->getLayout().node(split->getNode())->fraction != fraction);
    CHECK(scene.space->getLayout().node(split->getNode())->fraction == split->getSplitFraction());

    // c's title double-clicked folds its group, a second unfolds it
    controls::internal::DockGroup *bottom=scene.space->getGroup(c);
    scene.settle();
    scene.doubleClick(bottom->getTitleBar());
    CHECK(scene.changes.count == 3);
    CHECK(scene.space->isCollapsed(c));
    scene.settle();
    scene.doubleClick(bottom->getTitleBar());
    CHECK(scene.changes.count == 4);
    CHECK_FALSE(scene.space->isCollapsed(c));

    // its title's close button
    scene.settle();
    REQUIRE_FALSE(bottom->getTitleBar()->getCloseButton()->hidden());
    scene.click(bottom->getTitleBar()->getCloseButton());
    CHECK(scene.closes.count == 1);
    CHECK(scene.closes.last == c);
    CHECK(scene.changes.count == 5);
    CHECK_FALSE(scene.space->isDocked(c));

    // a closable tab's close button on the strip
    b->setClosable(true);
    scene.settle();
    scene.click(b->getTabButton());
    scene.settle();
    REQUIRE(b->getTabButton()->getCloseButton());
    const int before=scene.changes.count;
    scene.click(b->getTabButton()->getCloseButton());
    CHECK(scene.closes.count == 2);
    CHECK(scene.closes.last == b);
    CHECK(scene.changes.count == before+1);
    CHECK(scene.space->getLayout().panels() == std::vector<std::string>{"a"});
}

TEST_CASE("DockSpace: a deleted panel leaves the layout, and the space gives its controls back")
{
    const size_t controlsBefore=controls::liveControlCount();
    {
        Scene scene;
        DockPanel *a=scene.space->newPanel("a", "Alpha");
        DockPanel *b=scene.space->newPanel("b", "Beta");

        scene.space->dock(a, nullptr, DockArea::Center);
        scene.space->dock(b, a, DockArea::Right);
        scene.settle();

        delete b;
        CHECK_FALSE(scene.space->findPanel("b"));
        CHECK(scene.space->getLayout().panels() == std::vector<std::string>{"a"});
        scene.settle();
        CHECK(rect(scene.space->getGroup(a)) == "(0, 0, 640, 480)");

        scene.space->delayedDelete();
        scene.settle();
    }
    CHECK(controls::liveControlCount() == controlsBefore);
}

TEST_CASE("DockSpace: after the user's close the hover is what is under the resting mouse")
{
    Scene scene;
    DockPanel *a=scene.space->newPanel("a", "Alpha");
    DockPanel *b=scene.space->newPanel("b", "Beta");

    scene.space->dock(a, nullptr, DockArea::Center);
    scene.space->dock(b, a, DockArea::Right);
    b->setClosable(true);
    scene.settle();
    controls::Base *close=scene.space->getGroup(b)->getTitleBar()->getCloseButton();
    REQUIRE_FALSE(close->hidden());

    // a takes the whole width: its title bar is under the mouse now
    scene.click(close);
    scene.settle();
    REQUIRE_FALSE(scene.space->isDocked(b));
    controls::Base *title=scene.space->getGroup(a)->getTitleBar();
    const Point at=input::getMousePosition();
    REQUIRE(scene.canvas->getControlAt(at.x, at.y) == title);
    CHECK(HoveredControl == title);
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SplitContainer's split arithmetic (SplitState) and its placement: the bar
 *  at round(room*fraction) of the room it has (the extent less the bar), or
 *  where a fixed pane's size puts it, kept inside the minimums while both fit
 *  and the room shared in the minimums' proportion when they do not, so the
 *  bar never leaves the extent; the maximums held too, below the minimums,
 *  the room shared in their proportion when both are smaller than it; a
 *  collapsed pane at 0 with the bar at its
 *  edge, and the split it had given back on restore; a user's move of the bar
 *  (setPosition) going into the fraction or the fixed size. The control
 *  places its two panes and its bar from that in either orientation, keeps a
 *  fraction or a fixed pane through a canvas resize in one pass, lays a
 *  nested SplitContainer out in that pass too, and a settled frame lays
 *  nothing out. A pane deleted or moved away clears its slot before the
 *  next layout, and a later replacement is placed normally.
 */
#include "headlessFixture.h"

#include <gweni/controls/splitContainer.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;

namespace
{

using Geometry=controls::SplitState::Geometry;
constexpr int NoPane=controls::SplitState::NoPane;

//! "(first, bar@pos, second@pos)": geometries compared as these print both.
std::string str(const Geometry &g)
{
    return "("+std::to_string(g.first)+", "+std::to_string(g.bar)+"@"+std::to_string(g.barPos)+
        ", "+std::to_string(g.second)+"@"+std::to_string(g.secondPos)+")";
}

std::string geometry(int first, int bar, int second)
{
    Geometry g;

    g.first=first;
    g.barPos=first;
    g.bar=bar;
    g.secondPos=first+bar;
    g.second=second;
    return str(g);
}

std::string rect(const Rect &r)
{
    return "("+std::to_string(r.x)+", "+std::to_string(r.y)+", "+
        std::to_string(r.w)+", "+std::to_string(r.h)+")";
}

std::string rect(controls::Base *control)
{
    return rect(control->getBounds());
}

//! A SplitContainer docked to fill a canvas.
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;
    controls::SplitContainer *split;

    Scene(int width=640, int height=480)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(width, height);

        split=canvas->newChild<controls::SplitContainer>("split");
        split->setDock(DockPosition::Center);
    }

    ~Scene()
    {
        delete canvas;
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
};

}//namespace

TEST_CASE("SplitState: a fraction of the room the bar has")
{
    controls::SplitState s;

    CHECK(s.room(105) == 100);
    CHECK(str(s.geometry(105)) == geometry(50, 5, 50));

    s.fraction=0.25f;
    CHECK(str(s.geometry(105)) == geometry(25, 5, 75));
    // the same fraction at another extent: round(room*fraction)
    CHECK(str(s.geometry(405)) == geometry(100, 5, 300));
    CHECK(str(s.geometry(15)) == geometry(3, 5, 7));

    s.fraction=0.0f;
    CHECK(str(s.geometry(105)) == geometry(0, 5, 100));
    s.fraction=1.0f;
    CHECK(str(s.geometry(105)) == geometry(100, 5, 0));
}

TEST_CASE("SplitState: a fixed pane keeps its size at any extent")
{
    controls::SplitState s;

    s.fixedPane=0;
    s.fixedSize=120;
    CHECK(str(s.geometry(405)) == geometry(120, 5, 280));
    CHECK(str(s.geometry(1005)) == geometry(120, 5, 880));

    s.fixedPane=1;
    CHECK(str(s.geometry(405)) == geometry(280, 5, 120));
    CHECK(str(s.geometry(1005)) == geometry(880, 5, 120));

    // a fixed size larger than the room is held to it
    CHECK(str(s.geometry(105)) == geometry(0, 5, 100));
    s.fixedPane=0;
    CHECK(str(s.geometry(105)) == geometry(100, 5, 0));
}

TEST_CASE("SplitState: the minimums hold while both fit, the room shared when they do not")
{
    controls::SplitState s;

    s.minimum[0]=60;
    s.minimum[1]=30;

    s.fraction=0.1f;
    CHECK(str(s.geometry(205)) == geometry(60, 5, 140));
    s.fraction=0.95f;
    CHECK(str(s.geometry(205)) == geometry(170, 5, 30));
    s.fraction=0.5f;
    CHECK(str(s.geometry(205)) == geometry(100, 5, 100));

    // exactly room for both
    CHECK(str(s.geometry(95)) == geometry(60, 5, 30));

    // too small for both: the room shared 60:30, the bar inside the extent
    CHECK(str(s.geometry(50)) == geometry(30, 5, 15));
    CHECK(str(s.geometry(5)) == geometry(0, 5, 0));

    // a fixed pane is held to the minimums as well
    s.fixedPane=1;
    s.fixedSize=500;
    CHECK(str(s.geometry(205)) == geometry(60, 5, 140));

    // both minimums 0 and an extent smaller than the bar: nothing negative
    controls::SplitState t;
    CHECK(str(t.geometry(3)) == geometry(0, 3, 0));
    CHECK(str(t.geometry(0)) == geometry(0, 0, 0));
    CHECK(str(t.geometry(-4)) == geometry(0, 0, 0));
}

TEST_CASE("SplitState: the maximums hold, the minimums over them, the room shared when both are less")
{
    controls::SplitState s;

    s.maximum[0]=30;
    CHECK(str(s.geometry(105)) == geometry(30, 5, 70));
    s.maximum[0]=0;
    s.maximum[1]=20;
    CHECK(str(s.geometry(105)) == geometry(80, 5, 20));

    // both maximums less than the room: shared in their proportion
    s.maximum[0]=20;
    s.maximum[1]=60;
    CHECK(str(s.geometry(105)) == geometry(25, 5, 75));

    // a minimum over a maximum wins
    s.maximum[0]=10;
    s.maximum[1]=0;
    s.minimum[0]=40;
    CHECK(str(s.geometry(105)) == geometry(40, 5, 60));

    // a user's move is held to them as well
    s.minimum[0]=0;
    s.setPosition(90, 105);
    CHECK(str(s.geometry(105)) == geometry(10, 5, 90));
}

TEST_CASE("SplitState: a collapsed pane is empty and restoring gives the split back")
{
    controls::SplitState s;

    s.fraction=0.3f;
    s.minimum[0]=40;
    s.minimum[1]=40;
    const std::string before=str(s.geometry(205));
    CHECK(before == geometry(60, 5, 140));

    s.collapsed=0;
    CHECK(str(s.geometry(205)) == geometry(0, 5, 200));
    s.collapsed=1;
    CHECK(str(s.geometry(205)) == geometry(200, 5, 0));

    s.collapsed=NoPane;
    CHECK(str(s.geometry(205)) == before);

    // a fixed pane collapsed and restored the same
    s.fixedPane=1;
    s.fixedSize=70;
    s.collapsed=1;
    CHECK(str(s.geometry(205)) == geometry(200, 5, 0));
    s.collapsed=NoPane;
    CHECK(str(s.geometry(205)) == geometry(130, 5, 70));
}

TEST_CASE("SplitState::setPosition takes the bar's new place into the fraction or the fixed size")
{
    controls::SplitState s;

    s.setPosition(30, 105);
    CHECK(s.fraction == doctest::Approx(0.3f));
    CHECK(s.position(105) == 30);
    CHECK(s.position(205) == 60);

    // clamped to the room and the minimums
    s.minimum[1]=20;
    s.setPosition(1000, 105);
    CHECK(s.fraction == doctest::Approx(0.8f));
    s.setPosition(-10, 105);
    CHECK(s.fraction == doctest::Approx(0.0f));

    // a fixed pane takes the size the position gives it
    s.fixedPane=1;
    s.setPosition(60, 105);
    CHECK(s.fixedSize == 40);
    CHECK(s.position(305) == 260);
    s.fixedPane=0;
    s.setPosition(25, 105);
    CHECK(s.fixedSize == 25);

    // it uncollapses, and with no room keeps the fraction it had
    s.fixedPane=NoPane;
    s.fraction=0.4f;
    s.collapsed=0;
    s.setPosition(0, 3);
    CHECK(s.collapsed == NoPane);
    CHECK(s.fraction == 0.4f);
}

TEST_CASE("SplitContainer places its panes and bar in either orientation")
{
    Scene scene(645, 485);
    scene.settle();

    controls::SplitContainer *split=scene.split;
    REQUIRE(split->getWidth() == 645);
    REQUIRE(split->getHeight() == 485);

    CHECK(rect(split->getFirst()) == rect(Rect(0, 0, 320, 485)));
    CHECK(rect(split->getBar()) == rect(Rect(320, 0, 5, 485)));
    CHECK(rect(split->getSecond()) == rect(Rect(325, 0, 320, 485)));

    split->setOrientation(controls::SplitContainer::Orientation::Vertical);
    split->setSplitFraction(0.25f);
    CHECK(scene.frame().passes == 1);
    CHECK(rect(split->getFirst()) == rect(Rect(0, 0, 645, 120)));
    CHECK(rect(split->getBar()) == rect(Rect(0, 120, 645, 5)));
    CHECK(rect(split->getSecond()) == rect(Rect(0, 125, 645, 360)));
    CHECK(split->getSplitPosition() == 120);
}

TEST_CASE("SplitContainer keeps a fraction or a fixed pane through a resize, in one pass")
{
    Scene scene(405, 300);
    controls::SplitContainer *split=scene.split;

    split->setSplitFraction(0.25f);
    scene.settle();
    CHECK(split->getFirst()->getWidth() == 100);

    scene.canvas->setSize(805, 300);
    CHECK(scene.frame().passes == 1);
    CHECK(split->getFirst()->getWidth() == 200);
    CHECK(split->getSecond()->getWidth() == 600);

    split->setFixedSize(0, 150);
    scene.settle();
    for(int width: {405, 1005, 305})
    {
        INFO("canvas width ", width);
        scene.canvas->setSize(width, 300);
        CHECK(scene.frame().passes == 1);
        CHECK(split->getFirst()->getWidth() == 150);
        CHECK(split->getSecond()->getWidth() == width-155);
    }

    split->setFixedSize(1, 80);
    scene.settle();
    CHECK(split->getSecond()->getWidth() == 80);
    CHECK(split->getFirst()->getWidth() == 220);
}

TEST_CASE("SplitContainer's minimums on a narrow canvas keep the bar inside it")
{
    Scene scene(605, 300);
    controls::SplitContainer *split=scene.split;

    split->setMinimumSize(0, 200);
    split->setMinimumSize(1, 100);
    split->setSplitFraction(0.9f);
    scene.settle();
    CHECK(split->getSecond()->getWidth() == 100);

    scene.canvas->setSize(155, 300);
    scene.settle();
    CHECK(rect(split->getBar()) == rect(Rect(100, 0, 5, 300)));
    CHECK(split->getFirst()->getWidth() == 100);
    CHECK(split->getSecond()->getWidth() == 50);

    // the fraction survives: wide again, the bar is where it was
    scene.canvas->setSize(605, 300);
    scene.settle();
    CHECK(split->getSecond()->getWidth() == 100);
    CHECK(split->getSplitFraction() == 0.9f);
}

TEST_CASE("SplitContainer::setCollapsed hides the pane and restores the split")
{
    Scene scene(405, 300);
    controls::SplitContainer *split=scene.split;

    split->setSplitFraction(0.75f);
    scene.settle();
    const std::string first=rect(split->getFirst());
    const std::string bar=rect(split->getBar());
    const std::string second=rect(split->getSecond());

    split->setCollapsed(1, true);
    scene.settle();
    CHECK(split->isCollapsed(1));
    CHECK(split->getSecond()->hidden());
    CHECK_FALSE(split->getFirst()->hidden());
    CHECK(rect(split->getFirst()) == rect(Rect(0, 0, 400, 300)));
    CHECK(rect(split->getBar()) == rect(Rect(400, 0, 5, 300)));

    // collapsing the other restores this one
    split->setCollapsed(0, true);
    scene.settle();
    CHECK_FALSE(split->getSecond()->hidden());
    CHECK(split->getFirst()->hidden());
    CHECK(rect(split->getBar()) == rect(Rect(0, 0, 5, 300)));

    split->setCollapsed(0, false);
    scene.settle();
    CHECK(split->getCollapsedPane() == NoPane);
    CHECK_FALSE(split->getFirst()->hidden());
    CHECK(rect(split->getFirst()) == first);
    CHECK(rect(split->getBar()) == bar);
    CHECK(rect(split->getSecond()) == second);
}

TEST_CASE("SplitContainer::setPane owner-places the app's control, and a nested split lays out in one pass")
{
    Scene scene(605, 405);
    controls::SplitContainer *outer=scene.split;

    auto *inner=outer->newChild<controls::SplitContainer>();
    inner->setOrientation(controls::SplitContainer::Orientation::Vertical);
    outer->setPane(1, inner);
    CHECK(outer->getSecond() == inner);
    CHECK(inner->getParent() == outer);
    scene.settle();
    // the pane it made deleted: the first pane, the bar and inner are left
    CHECK(outer->getChildren().size() == 3);
    CHECK(rect(inner) == rect(Rect(305, 0, 300, 405)));
    CHECK(rect(inner->getFirst()) == rect(Rect(0, 0, 300, 200)));
    CHECK(rect(inner->getSecond()) == rect(Rect(0, 205, 300, 200)));

    outer->setSplitFraction(0.25f);
    CHECK(scene.frame().passes == 1);
    CHECK(rect(inner) == rect(Rect(155, 0, 450, 405)));
    CHECK(inner->getFirst()->getWidth() == 450);

    // an app's pane taken out stays a child, the generic arrange's again
    auto *panel=outer->newChild<controls::Base>();
    outer->setPane(0, panel);
    outer->setPane(0, nullptr);
    CHECK(panel->getParent() == outer);
    CHECK(panel->getPlacement() == controls::Placement::Parent);
    CHECK(outer->getFirst() == nullptr);
    scene.settle();
}

TEST_CASE("a settled SplitContainer lays nothing out")
{
    Scene scene;
    scene.settle();

    CHECK(scene.frame().passes == 0);
    scene.split->setSplitFraction(scene.split->getSplitFraction());
    scene.split->setMinimumSize(0, 0);
    CHECK(scene.frame().passes == 0);
}

TEST_CASE("SplitContainer: a pane deleted or moved away clears its slot before layout")
{
    bool deleting=true;

    SUBCASE("delayed deletion") {}
    SUBCASE("moved to another parent") { deleting=false; }

    for(bool appPane: {false, true})
    for(int pane: {0, 1})
    {
        INFO("app pane ", appPane, ", pane ", pane);
        Scene scene(405, 300);
        controls::SplitContainer *split=scene.split;

        if(appPane)
            split->setPane(pane, split->newChild<controls::Base>("app-pane"));
        scene.settle();
        controls::Base *removed=split->getPane(pane);
        controls::Base *other=split->getPane(1-pane);
        auto *destination=scene.canvas->newChild<controls::Base>("destination");

        if(deleting)
        {
            removed->delayedDelete();
            scene.canvas->processDelayedDeletes();
            // Assert before layout so a stale pointer fails here, without
            // dereferencing the freed control in placeChild().
            REQUIRE(split->getPane(pane) == nullptr);
        }
        else
        {
            removed->setParent(destination);
            REQUIRE(split->getPane(pane) == nullptr);
            removed->setBounds(17, 23, 61, 47);
            scene.settle();
            split->setSplitFraction(0.75f);
            scene.frame();
            CHECK(removed->getParent() == destination);
            CHECK(rect(removed) == rect(Rect(17, 23, 61, 47)));
        }

        CHECK(split->getPane(1-pane) == other);
        split->setSplitFraction(0.25f);
        CHECK(scene.frame().passes <= 1);
        CHECK(rect(split->getBar()) == rect(Rect(100, 0, 5, 300)));

        auto *replacement=split->newChild<controls::Base>("replacement");
        split->setPane(pane, replacement);
        CHECK(scene.frame().passes == 1);
        CHECK(split->getPane(pane) == replacement);
        CHECK(rect(replacement) == rect(pane == 0 ?
            Rect(0, 0, 100, 300) : Rect(105, 0, 300, 300)));
        CHECK(scene.frame().passes == 0);
    }
}

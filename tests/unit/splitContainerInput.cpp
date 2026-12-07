/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SplitContainer's bar under the mouse, through Canvas::inputMouseMoved and
 *  input::onMouseClicked: a drag moves the split with the mouse (the press's
 *  hold kept), clamped to the minimums, each move a frame laying out in one
 *  pass, and onSplitChanged fires once on the release of a drag that moved
 *  it, never on its frames nor for a press with no motion; a drag of a fixed
 *  pane's split changes its size, not the fraction, and a drag from a
 *  collapsed pane gives it back. Escape mid-drag gives back the split and
 *  the bars' place as the press found them, firing nothing, its release
 *  firing nothing either, and goes on up when there is no drag. A
 *  double-click on the bar collapses the pane setCollapseOnDoubleClick()
 *  names and a second one restores the split it had, each firing
 *  onSplitChanged once; with no pane named it does nothing.
 */
#include "headlessFixture.h"

#include <gweni/controls/splitContainer.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;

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
    void changed(event::Info) { ++count; }
};

//! A 405x300 SplitContainer at the canvas's top-left, its bar at x 200.
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::SplitContainer *split=nullptr;
    Counter changes;
    double clock=nextClock();

    //! The input handler keeps the last click's time and place across cases.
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
        canvas->inputMouseMoved(630, 470, 0, 0);

        split=canvas->newChild<controls::SplitContainer>("split");
        split->setPos(0, 0);
        split->setSize(405, 300);
        split->onSplitChanged.add(&changes, &Counter::changed);
        settle();
        REQUIRE(rect(split->getBar()) == "(200, 0, 5, 300)");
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

    void move(int x, int y) { canvas->inputMouseMoved(x, y, 0, 0); }

    void press(int x, int y)
    {
        clock+=1.0;
        move(x, y);
        input::onMouseClicked(canvas, 0, true);
    }

    void release() { input::onMouseClicked(canvas, 0, false); }

    //! Two clicks at (x, y), the second 0.1 s after the first.
    void doubleClick(int x, int y)
    {
        press(x, y);
        release();
        clock+=0.1;
        input::onMouseClicked(canvas, 0, true);
        release();
        frame();
    }

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
    }
};

}//namespace

TEST_CASE("SplitContainer: a drag moves the split and onSplitChanged fires on its release only")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;

    // grabbed 2 units into the bar, the hold is kept
    scene.press(202, 150);
    CHECK(split->isDragging());
    CHECK(split->getBar()->isDepressed());

    for(int x: {180, 150, 101})
    {
        INFO("mouse at ", x);
        scene.move(x, 140);
        const controls::LayoutStats &stats=scene.frame();
        CHECK(stats.passes == 1);
        CHECK(rect(split->getBar()) == "("+std::to_string(x-2)+", 0, 5, 300)");
        CHECK(split->getFirst()->getWidth() == x-2);
        CHECK(scene.changes.count == 0);
    }

    scene.release();
    scene.frame();
    CHECK_FALSE(split->isDragging());
    CHECK_FALSE(split->getBar()->isDepressed());
    CHECK(scene.changes.count == 1);
    CHECK(split->getSplitFraction() == doctest::Approx(99.0f/400.0f));

    // a press and release with no motion changes nothing and fires nothing
    scene.press(100, 150);
    scene.release();
    scene.frame();
    CHECK(scene.changes.count == 1);

    // the minimums hold the drag
    split->setMinimumSize(0, 50);
    scene.settle();
    scene.press(100, 150);
    scene.move(10, 150);
    scene.frame();
    CHECK(rect(split->getBar()) == "(50, 0, 5, 300)");
    scene.release();
    CHECK(scene.changes.count == 2);
}

TEST_CASE("SplitContainer: a drag of a fixed pane's split sets its size, and one from a collapsed pane restores it")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;

    split->setFixedSize(1, 205);
    scene.settle();
    REQUIRE(rect(split->getBar()) == "(195, 0, 5, 300)");

    scene.press(196, 10);
    scene.move(301, 10);
    scene.frame();
    scene.release();
    CHECK(split->getFixedPane() == 1);
    CHECK(split->getFixedSize() == 100);
    CHECK(split->getSplitFraction() == 0.5f);

    split->setCollapsed(1, true);
    scene.settle();
    REQUIRE(rect(split->getBar()) == "(400, 0, 5, 300)");
    REQUIRE(split->getSecond()->hidden());

    scene.press(401, 10);
    scene.move(251, 10);
    scene.frame();
    CHECK_FALSE(split->isCollapsed(1));
    CHECK_FALSE(split->getSecond()->hidden());
    CHECK(rect(split->getBar()) == "(250, 0, 5, 300)");
    scene.release();
}

TEST_CASE("SplitContainer: Escape mid-drag gives back the split the press found, firing nothing")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;

    split->setSplitFraction(0.75f);
    scene.settle();
    const std::string first=rect(split->getFirst());
    const std::string bar=rect(split->getBar());
    const std::string second=rect(split->getSecond());

    scene.press(301, 100);
    scene.move(120, 100);
    scene.frame();
    REQUIRE(rect(split->getBar()) != bar);

    scene.key(keys::Escape);
    CHECK(scene.frame().passes == 1);
    CHECK_FALSE(split->isDragging());
    CHECK_FALSE(split->getBar()->isDepressed());
    CHECK(split->getSplitFraction() == 0.75f);
    CHECK(rect(split->getFirst()) == first);
    CHECK(rect(split->getBar()) == bar);
    CHECK(rect(split->getSecond()) == second);

    // the mouse moved on and let go: nothing more happens
    scene.move(60, 100);
    scene.release();
    scene.frame();
    CHECK(rect(split->getBar()) == bar);
    CHECK(scene.changes.count == 0);

    // with no drag Escape is not the bar's
    CHECK(KeyboardFocus == split->getBar());
    CHECK_FALSE(split->getBar()->onKeyEscape(true));
}

TEST_CASE("SplitContainer: a double-click on the bar collapses the named pane and a second restores it")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;

    split->setSplitFraction(0.25f);
    scene.settle();
    const std::string bar=rect(split->getBar());
    REQUIRE(bar == "(100, 0, 5, 300)");

    // no pane named: nothing
    scene.doubleClick(102, 50);
    scene.settle();
    CHECK(split->getCollapsedPane() == controls::SplitState::NoPane);
    CHECK(rect(split->getBar()) == bar);
    CHECK(scene.changes.count == 0);

    split->setCollapseOnDoubleClick(0);
    scene.doubleClick(102, 50);
    scene.settle();
    CHECK(split->isCollapsed(0));
    CHECK(split->getFirst()->hidden());
    CHECK(rect(split->getBar()) == "(0, 0, 5, 300)");
    CHECK(scene.changes.count == 1);

    scene.doubleClick(2, 50);
    scene.settle();
    CHECK_FALSE(split->isCollapsed(0));
    CHECK_FALSE(split->getFirst()->hidden());
    CHECK(rect(split->getBar()) == bar);
    CHECK(split->getSplitFraction() == 0.25f);
    CHECK(scene.changes.count == 2);
}

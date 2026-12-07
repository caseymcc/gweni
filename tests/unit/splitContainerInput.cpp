/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SplitContainer's bar under the mouse, through Canvas::inputMouseMoved and
 *  input::onMouseClicked: a drag moves the split with the mouse (the press's
 *  hold kept), clamped to the minimums, each move a frame laying out in one
 *  pass, and onSplitChanged fires once on the release of a drag that moved
 *  it, never on its frames nor for a press with no motion (a move to the
 *  press's point included, which keeps a fraction the room does not hold
 *  exactly); a drag of a fixed pane's split changes its size, not the
 *  fraction, and a drag from a collapsed pane gives it back (a press and
 *  release where its bar is does not). Escape mid-drag gives back the split
 *  and the bars' place as the press found them, firing nothing, its release
 *  firing nothing either, and goes on up when there is no drag. A
 *  double-click on the bar collapses the pane setCollapseOnDoubleClick()
 *  names and a second one restores the split it had, each firing
 *  onSplitChanged once; with no pane named it does nothing. The bar is a Tab
 *  stop between the panes' controls; the arrows along the split move it
 *  KeyStep units, CoarseKeyStep with Shift, each firing onSplitChanged, out
 *  of a collapsed pane too, and the two across it are not taken. A SplitContainer in a pane of another drags and
 *  steps its own bar alone. The textured renderer paints the bar
 *  SplitContainerBar at rest, -Hover under the mouse, -Down while dragged,
 *  -Focus while focused and not hovered, and -Disabled.
 *  A key or drag toward a collapsed pane's edge keeps it folded despite its
 *  minimum; a move away restores it. Escape re-hit-tests the resting mouse
 *  after putting the bar back, so a later press in a pane cannot drag it.
 */
#include "headlessFixture.h"

#include <gweni/controls/splitContainer.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedControls.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;
namespace tn=gweni::skin::textured::tokyonight;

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

//! Records the surfaces the bar's renderer paints, by their fill.
class DrawRecorder: public test::StubRenderer
{
public:
    void drawRoundedRect(size_t primitiveId, Rect rect, float radius, float border, Color top,
        Color bottom, Color borderColor, int zIndex) override
    {
        test::StubRenderer::drawRoundedRect(primitiveId, rect, radius, border, top, bottom,
            borderColor, zIndex);
        last={top, borderColor, border};
        ++draws;
    }

    struct Look
    {
        Color top;
        Color border;
        float borderWidth=0.0f;
    };

    Look last;
    int draws=0;
};

//! The textured skin's SplitContainerBar renderer, a StubControl for the rest.
class BarSkin: public test::StubSkin
{
public:
    explicit BarSkin(test::StubRenderer *renderer): StubSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        if(typeName == "SplitContainerBar")
            return std::make_unique<skin::textured::SplitContainerBar>();
        return StubSkin::getControlRenderer(typeName);
    }
};

//! Whether the bar's last paint was \p surface's fill, border and width.
bool painted(const DrawRecorder &renderer, const tn::Surface &surface)
{
    return renderer.last.top == surface.top && renderer.last.border == surface.border &&
        renderer.last.borderWidth == surface.borderWidth;
}

//! A 405x300 SplitContainer at the canvas's top-left, its bar at x 200.
struct Scene
{
    DrawRecorder renderer;
    BarSkin skin{&renderer};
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
        input::onKeyEvent(canvas, keys::Shift, false);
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

    // a press and a move to where it pressed, on a fraction the room does not
    // hold exactly, changes nothing and fires nothing
    split->setSplitFraction(0.3333f);
    scene.settle();
    REQUIRE(rect(split->getBar()) == "(133, 0, 5, 300)");
    scene.press(135, 150);
    scene.move(135, 150);
    scene.frame();
    scene.release();
    scene.frame();
    CHECK(split->getSplitFraction() == 0.3333f);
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

    // pressed and let go where it is, the bar stays folded, though the
    // second pane's minimum would move a drag out of the fold
    split->setMinimumSize(1, 50);
    scene.settle();
    const int changes=scene.changes.count;
    scene.press(401, 10);
    scene.move(401, 10);
    scene.frame();
    scene.release();
    scene.frame();
    CHECK(split->isCollapsed(1));
    CHECK(rect(split->getBar()) == "(400, 0, 5, 300)");
    CHECK(scene.changes.count == changes);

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

TEST_CASE("SplitContainer: the bar is a Tab stop and the arrows along the split move it")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;
    controls::Base *fields[2];

    for(int i=0; i<2; ++i)
    {
        fields[i]=split->getPane(i)->newChild<controls::Base>("field");
        fields[i]->setKeyboardInputEnabled(true);
        fields[i]->setTabable(true);
    }
    scene.settle();

    // Tab's order: the first pane, the bar, the second pane
    fields[0]->focus();
    scene.key(keys::Tab);
    CHECK(KeyboardFocus == split->getBar());
    scene.key(keys::Tab);
    CHECK(KeyboardFocus == fields[1]);
    split->getBar()->focus();

    scene.key(keys::Right);
    scene.frame();
    CHECK(rect(split->getBar()) == "(210, 0, 5, 300)");
    CHECK(scene.changes.count == 1);
    scene.key(keys::Left);
    scene.key(keys::Left);
    scene.frame();
    CHECK(rect(split->getBar()) == "(190, 0, 5, 300)");
    CHECK(scene.changes.count == 3);

    input::onKeyEvent(scene.canvas, keys::Shift, true);
    scene.key(keys::Right);
    input::onKeyEvent(scene.canvas, keys::Shift, false);
    scene.frame();
    CHECK(rect(split->getBar()) == "(290, 0, 5, 300)");
    CHECK(scene.changes.count == 4);

    // across the split they are not the bar's, and at the end nothing moves
    CHECK_FALSE(split->getBar()->onKeyUp(true));
    CHECK_FALSE(split->getBar()->onKeyDown(true));
    // (at a fraction the room does not hold exactly, which a step that
    // cannot move the bar leaves as it is)
    split->setSplitFraction(0.9999f);
    scene.settle();
    REQUIRE(rect(split->getBar()) == "(400, 0, 5, 300)");
    scene.key(keys::Right);
    CHECK(scene.changes.count == 4);
    CHECK(split->getSplitFraction() == 0.9999f);

    // out of a collapsed pane
    split->setCollapsed(0, true);
    scene.settle();
    scene.key(keys::Right);
    scene.frame();
    CHECK_FALSE(split->isCollapsed(0));
    CHECK_FALSE(split->getFirst()->hidden());
    CHECK(rect(split->getBar()) == "(10, 0, 5, 300)");
    CHECK(scene.changes.count == 5);

    // a vertical split's arrows are Up and Down
    split->setOrientation(controls::SplitContainer::Orientation::Vertical);
    split->setSplitFraction(0.5f);
    scene.settle();
    REQUIRE(rect(split->getBar()) == "(0, 148, 405, 5)");
    CHECK_FALSE(split->getBar()->onKeyRight(true));
    scene.key(keys::Up);
    scene.frame();
    CHECK(rect(split->getBar()) == "(0, 138, 405, 5)");
}

TEST_CASE("SplitContainer: a split in a pane of another drags and steps its own bar")
{
    Scene scene;
    controls::SplitContainer *outer=scene.split;
    auto *inner=outer->newChild<controls::SplitContainer>("inner");

    outer->setPane(1, inner);
    inner->onSplitChanged.add(&scene.changes, &Counter::changed);
    scene.settle();
    REQUIRE(rect(inner) == "(205, 0, 200, 300)");
    REQUIRE(rect(inner->getBar()) == "(98, 0, 5, 300)");
    const std::string outerBar=rect(outer->getBar());

    // the inner bar at canvas x 303..307, grabbed 1 in and dragged 40 right
    scene.press(304, 100);
    scene.move(344, 110);
    CHECK(scene.frame().passes == 1);
    scene.release();
    CHECK(rect(inner->getBar()) == "(138, 0, 5, 300)");
    CHECK(rect(outer->getBar()) == outerBar);
    CHECK(scene.changes.count == 1);

    scene.key(keys::Right);
    scene.frame();
    CHECK(rect(inner->getBar()) == "(148, 0, 5, 300)");
    CHECK(rect(outer->getBar()) == outerBar);
    CHECK(scene.changes.count == 2);
}

TEST_CASE("SplitContainer: the textured bar's rest, hover, drag, focus and disabled looks")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;

    scene.frame();
    CHECK(painted(scene.renderer, tn::SplitContainerBar));

    scene.move(202, 100);
    scene.frame();
    CHECK(painted(scene.renderer, tn::SplitContainerBarHover));

    scene.press(202, 100);
    scene.frame();
    CHECK(painted(scene.renderer, tn::SplitContainerBarDown));
    scene.release();
    scene.frame();
    CHECK(painted(scene.renderer, tn::SplitContainerBarHover));

    // focused by the press, the mouse gone
    scene.move(630, 470);
    scene.frame();
    CHECK(KeyboardFocus == split->getBar());
    CHECK(painted(scene.renderer, tn::SplitContainerBarFocus));

    split->getBar()->unfocus();
    scene.frame();
    CHECK(painted(scene.renderer, tn::SplitContainerBar));

    split->getBar()->setDisabled(true);
    scene.frame();
    CHECK(painted(scene.renderer, tn::SplitContainerBarDisabled));

    // a settled bar paints nothing more
    const int draws=scene.renderer.draws;
    scene.frame();
    CHECK(scene.renderer.draws == draws);
}

TEST_CASE("SplitContainer: a key or drag toward a folded pane's edge leaves it folded")
{
    bool dragging=false;

    SUBCASE("arrows") {}
    SUBCASE("drag") { dragging=true; }

    for(bool vertical: {false, true})
    for(int pane: {0, 1})
    {
        INFO("vertical ", vertical, ", pane ", pane);
        Scene scene;
        controls::SplitContainer *split=scene.split;

        if(vertical)
            split->setOrientation(controls::SplitContainer::Orientation::Vertical);
        split->setMinimumSize(0, 60);
        split->setMinimumSize(1, 60);
        split->setCollapsed(pane, true);
        scene.settle();
        const controls::SplitState folded=split->getState();
        const std::string bar=rect(split->getBar());
        const int edge=split->getSplitPosition();
        const int outward=pane == 0 ? -1 : 1;
        const int outwardKey=vertical ? (pane == 0 ? keys::Up : keys::Down) :
            (pane == 0 ? keys::Left : keys::Right);
        const int inwardKey=vertical ? (pane == 0 ? keys::Down : keys::Up) :
            (pane == 0 ? keys::Right : keys::Left);

        auto moveAlong=[&](int pos)
        {
            if(vertical)
                scene.move(150, pos);
            else
                scene.move(pos, 150);
        };
        auto pressBar=[&]()
        {
            if(vertical)
                scene.press(150, edge+2);
            else
                scene.press(edge+2, 150);
        };

        if(!dragging)
        {
            split->getBar()->focus();
            scene.settle();
            scene.key(outwardKey);
            input::onKeyEvent(scene.canvas, keys::Shift, true);
            scene.key(outwardKey);
            input::onKeyEvent(scene.canvas, keys::Shift, false);
            scene.frame();
            CHECK(split->getState() == folded);
            CHECK(rect(split->getBar()) == bar);
            CHECK(split->getPane(pane)->hidden());
            CHECK(scene.changes.count == 0);
            CHECK(scene.frame().passes == 0);

            scene.key(inwardKey);
            CHECK(scene.frame().passes == 1);
            CHECK_FALSE(split->isCollapsed(pane));
            CHECK_FALSE(split->getPane(pane)->hidden());
            CHECK(split->getSplitPosition() == (pane == 0 ? 60 : edge-60));
            CHECK(scene.changes.count == 1);
        }
        else
        {
            pressBar();
            REQUIRE(split->isDragging());
            scene.frame();

            moveAlong(edge+2+outward*20);
            CHECK(scene.frame().passes == 0);
            CHECK(split->getState() == folded);
            CHECK(rect(split->getBar()) == bar);
            CHECK(split->getPane(pane)->hidden());
            scene.release();
            scene.frame();
            CHECK(scene.changes.count == 0);

            // The same folded bar still opens when pulled back into the split.
            pressBar();
            moveAlong(edge+2-outward*100);
            CHECK(scene.frame().passes == 1);
            CHECK_FALSE(split->isCollapsed(pane));
            CHECK_FALSE(split->getPane(pane)->hidden());
            CHECK(split->getSplitPosition() == (pane == 0 ? 100 : edge-100));
            CHECK(scene.changes.count == 0);
            scene.release();
            CHECK(scene.changes.count == 1);
        }
    }
}

TEST_CASE("SplitContainer: Escape re-hit-tests hover before the next press in a pane")
{
    Scene scene;
    controls::SplitContainer *split=scene.split;

    scene.press(202, 150);
    scene.move(120, 150);
    scene.frame();
    REQUIRE(rect(split->getBar()) == "(118, 0, 5, 300)");
    REQUIRE(HoveredControl == split->getBar());

    scene.key(keys::Escape);
    CHECK(scene.frame().passes == 1);
    CHECK(rect(split->getBar()) == "(200, 0, 5, 300)");
    CHECK(HoveredControl == split->getFirst());
    CHECK(painted(scene.renderer, tn::SplitContainerBarFocus));
    scene.release();
    scene.frame();

    // No mouse move between the cancelled drag's release and this press.
    scene.clock+=1.0;
    input::onMouseClicked(scene.canvas, 0, true);
    CHECK_FALSE(split->isDragging());
    scene.move(130, 150);
    scene.frame();
    CHECK(rect(split->getBar()) == "(200, 0, 5, 300)");
    scene.release();
    scene.frame();
    CHECK(scene.changes.count == 0);
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Mouse capture and hover, through the input handler on a real Canvas: while
 *  a control holds the mouse (MouseFocus) it is the hovered control, so a move
 *  sends no leave or enter to anything and marks no other control, and a
 *  control with a tooltip the mouse crosses does not become the tooltip's
 *  owner; capture taken while another control is hovered gives that one a
 *  single leave. When the capture ends, by the release or by its holder being
 *  hidden, hover is hit-tested once and goes to the control under the mouse. A
 *  Button released off itself is not clicked (a toggle does not toggle), one
 *  released on itself is clicked once.
 *
 *  The drag goes across the capturing control's parent and a sibling and sends
 *  no onHoverEnter/onHoverLeave. A hidden holder's capture is dropped by
 *  onCanvasThink; when a capture ends, hover moves with one leave and one
 *  enter. The Button cases cover the left and right buttons, a toggle and a
 *  button in a moved parent. The control with a tooltip does not become
 *  toolTipOwner().
 *  Disable cancels local presses while retaining capture until physical up;
 *  hiding across an update and recycling a row cancel stale holder state.
 *  Re-enabling cannot revive a cancelled press. Existing Slider immediate
 *  release, disabled down guards and enabled children of disabled panels stay
 *  intact. A SplitContainer bar also cancels its owner's drag and releases
 *  capture on physical up after disable, re-enable or hide.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/dataTable.h>
#include <gweni/controls/dragger.h>
#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/splitContainer.h>
#include <gweni/controls/switch.h>
#include <gweni/controls/virtualList.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;

namespace
{

//! Counts a Caller's calls.
class Counter: public event::Handler
{
public:
    void count(event::Info)
    {
        ++calls;
    }

    void listen(event::Caller &caller)
    {
        caller.add(this, &Counter::count);
    }

    int calls=0;
};

//! A control's hover enters and leaves.
struct HoverCount
{
    Counter enters, leaves;

    explicit HoverCount(controls::Base *control)
    {
        enters.listen(control->onHoverEnter);
        leaves.listen(control->onHoverLeave);
    }
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;
    float clock=nextClock();

    //! The double-click state is process-global too: each scene starts its
    //! clock far past the last one's, so its first press is never a double
    //! click with the last scene's press at the same point.
    static float nextClock()
    {
        static float start=0.0f;
        start+=1000.0f;
        return start;
    }

    Scene()
    {
        // a second apart per click, so two clicks are never a double click
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        // the hovered control, the captures and the button state are process-global
        input::onMouseClicked(canvas, 0, false);
        input::onMouseClicked(canvas, 1, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    template<typename T>
    T *place(controls::Base *parent, int x, int y, int w, int h)
    {
        T *control=parent->newChild<T>();
        control->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        control->setBounds(x, y, w, h);
        return control;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    //! Moves the mouse and runs the update phase, but not the render, so the
    //! state changes the move raised can still be read.
    void moveUpdate(int x, int y)
    {
        canvas->inputMouseMoved(x, y, 0, 0);
        canvas->updateCanvas();
    }

    void moveTo(int x, int y)
    {
        canvas->inputMouseMoved(x, y, 0, 0);
        frame();
    }

    void press(int button=0)
    {
        clock+=1.0f;
        canvas->inputMouseButton(button, true);
        frame();
    }

    void release(int button=0)
    {
        clock+=1.0f;
        canvas->inputMouseButton(button, false);
        frame();
    }
};

} // namespace

TEST_CASE("Mouse capture: a cancelled SplitContainer bar ends its owner's drag and releases")
{
    for(int mode=0; mode < 3; ++mode)
    {
        CAPTURE(mode); // disabled, disabled then enabled, hidden across an update
        Scene scene;
        auto *split=scene.place<controls::SplitContainer>(scene.canvas, 10, 10, 300, 200);
        auto *next=scene.place<controls::Button>(scene.canvas, 320, 10, 70, 30);
        Counter clicks, changes;
        clicks.listen(next->onPressCaller);
        changes.listen(split->onSplitChanged);
        scene.frame();
        auto *bar=split->getBar();
        const Point at=bar->localPosToCanvas();
        const int x=at.x+bar->getWidth()/2;
        const int y=at.y+bar->getHeight()/2;
        scene.moveTo(x, y);
        scene.press();
        REQUIRE(MouseFocus == bar);
        REQUIRE(split->isDragging());
        scene.moveTo(x+20, y);
        const int stopped=split->getSplitPosition();

        if(mode < 2)
            bar->setDisabled(true);
        else
        {
            bar->setHidden(true);
            scene.frame();
        }
        CHECK_FALSE(bar->isDepressed());
        CHECK_FALSE(split->isDragging());
        CHECK(changes.calls == 0);
        CHECK(MouseFocus == (mode < 2 ? bar : nullptr));
        if(mode == 1)
            bar->setDisabled(false);
        else if(mode == 2)
            bar->setHidden(false);
        scene.moveTo(x+30, y);
        CHECK(split->getSplitPosition() == stopped);
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK_FALSE(input::isLeftMouseDown());
        CHECK_FALSE(split->isDragging());
        CHECK(changes.calls == 0);
        bar->setDisabled(false);
        scene.moveTo(330, 20);
        CHECK(HoveredControl == next);
        scene.press();
        scene.release();
        CHECK(clicks.calls == 1);
    }
}

TEST_CASE("Mouse capture: a drag sends no hover leave or enter and marks no other control")
{
    Scene scene;
    controls::Base *parent=scene.place<controls::Base>(scene.canvas, 0, 0, 300, 200);
    controls::internal::Dragger *dragger=scene.place<controls::internal::Dragger>(parent, 10, 10, 20, 20);
    controls::Base *sibling=scene.place<controls::Base>(parent, 100, 10, 50, 50);
    scene.frame();

    HoverCount parentHover(parent), draggerHover(dragger), siblingHover(sibling);
    Counter drags;
    drags.listen(dragger->onDragged);

    scene.moveTo(20, 20);
    REQUIRE(HoveredControl == dragger);
    CHECK(draggerHover.enters.calls == 1);
    draggerHover.enters.calls=0;

    scene.press();
    REQUIRE(MouseFocus == dragger);

    // across the parent, onto the sibling, back onto the parent
    const Point path[]={Point(50, 20), Point(80, 40), Point(120, 30), Point(140, 50), Point(200, 150)};
    for(const Point &at : path)
    {
        scene.moveUpdate(at.x, at.y);
        CHECK(parent->getStateChange() == controls::StateChange_Nothing);
        CHECK(sibling->getStateChange() == controls::StateChange_Nothing);
        CHECK(dragger->getStateChange() == controls::StateChange_Nothing);
        CHECK(HoveredControl == dragger);
        CHECK(dragger->isHovered());
        scene.canvas->renderCanvas();
    }

    CHECK(drags.calls == 5);
    CHECK(parentHover.enters.calls == 0);
    CHECK(parentHover.leaves.calls == 0);
    CHECK(siblingHover.enters.calls == 0);
    CHECK(siblingHover.leaves.calls == 0);
    CHECK(draggerHover.enters.calls == 0);
    CHECK(draggerHover.leaves.calls == 0);

    // released over the sibling: one leave, one enter, hover on the sibling
    scene.moveTo(120, 30);
    scene.canvas->inputMouseButton(0, false);
    CHECK(MouseFocus == nullptr);
    CHECK(HoveredControl == sibling);
    CHECK(draggerHover.leaves.calls == 1);
    CHECK(siblingHover.enters.calls == 1);
    CHECK(parentHover.enters.calls == 0);
    CHECK(parentHover.leaves.calls == 0);
    // the old holder is repainted in the frame of the release
    CHECK((dragger->getStateChange() & controls::StateChange_Background) != 0);
    scene.frame();

    // and the hover follows the mouse again
    scene.moveTo(50, 100);
    CHECK(HoveredControl == parent);
    CHECK(siblingHover.leaves.calls == 1);
    CHECK(parentHover.enters.calls == 1);
}

TEST_CASE("Mouse capture: a release over the holder keeps it hovered with no leave or enter")
{
    Scene scene;
    controls::internal::Dragger *dragger=scene.place<controls::internal::Dragger>(scene.canvas, 10, 10, 20, 20);
    scene.frame();

    scene.moveTo(20, 20);
    HoverCount hover(dragger);
    scene.press();
    scene.moveTo(200, 200);
    scene.moveTo(25, 25);
    scene.release();

    CHECK(HoveredControl == dragger);
    CHECK(hover.enters.calls == 0);
    CHECK(hover.leaves.calls == 0);
}

TEST_CASE("Mouse capture: taken while another control is hovered, that one gets one leave")
{
    Scene scene;
    controls::Base *hovered=scene.place<controls::Base>(scene.canvas, 0, 0, 100, 100);
    controls::Base *holder=scene.place<controls::Base>(scene.canvas, 200, 0, 100, 100);
    scene.frame();

    scene.moveTo(50, 50);
    REQUIRE(HoveredControl == hovered);
    HoverCount hoveredHover(hovered), holderHover(holder);

    MouseFocus=holder;
    scene.moveTo(60, 50);
    CHECK(HoveredControl == holder);
    CHECK(hoveredHover.leaves.calls == 1);

    scene.moveTo(250, 50);
    scene.moveTo(40, 40);
    CHECK(HoveredControl == holder);
    CHECK(hoveredHover.leaves.calls == 1);
    CHECK(hoveredHover.enters.calls == 0);
    CHECK(holderHover.enters.calls == 0);
    CHECK(holderHover.leaves.calls == 0);
}

TEST_CASE("Mouse capture: a Button released off itself is not clicked, released on itself it is, once")
{
    Scene scene;
    controls::Button *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 20);
    controls::Button *toggle=scene.place<controls::Button>(scene.canvas, 10, 50, 80, 20);
    toggle->setIsToggle(true);
    scene.frame();

    Counter presses, rightPresses, toggles;
    presses.listen(button->onPressCaller);
    rightPresses.listen(button->onRightPressCaller);
    toggles.listen(toggle->onToggleCaller);

    // pressed, dragged off, released: cancelled, and hover goes to the canvas
    scene.moveTo(50, 20);
    scene.press();
    scene.moveTo(200, 200);
    CHECK(button->isHovered());
    scene.release();
    CHECK(presses.calls == 0);
    CHECK_FALSE(button->isDepressed());
    CHECK_FALSE(button->isHovered());
    CHECK(MouseFocus == nullptr);

    // pressed and released on it: one click
    scene.moveTo(50, 20);
    scene.press();
    scene.release();
    CHECK(presses.calls == 1);
    CHECK(button->isHovered());

    // off and back on before the release still clicks
    scene.press();
    scene.moveTo(200, 200);
    scene.moveTo(20, 15);
    scene.release();
    CHECK(presses.calls == 2);

    // the right button the same
    scene.press(1);
    scene.moveTo(200, 200);
    scene.release(1);
    CHECK(rightPresses.calls == 0);
    scene.moveTo(50, 20);
    scene.press(1);
    scene.release(1);
    CHECK(rightPresses.calls == 1);

    // a toggle released off itself does not toggle
    scene.moveTo(50, 60);
    scene.press();
    scene.moveTo(50, 100);
    scene.release();
    CHECK(toggles.calls == 0);
    CHECK_FALSE(toggle->getToggleState());

    scene.moveTo(50, 60);
    scene.press();
    scene.release();
    CHECK(toggles.calls == 1);
    CHECK(toggle->getToggleState());
}

TEST_CASE("Mouse capture: a Button in a moved parent tests the release in its own bounds")
{
    Scene scene;
    controls::Base *parent=scene.place<controls::Base>(scene.canvas, 100, 80, 200, 100);
    controls::Button *button=scene.place<controls::Button>(parent, 20, 30, 60, 20);
    scene.frame();

    Counter presses;
    presses.listen(button->onPressCaller);

    // the button's canvas rect is 120..179 x 110..129
    scene.moveTo(121, 111);
    scene.press();
    scene.moveTo(179, 129);
    scene.release();
    CHECK(presses.calls == 1);

    scene.moveTo(150, 120);
    scene.press();
    scene.moveTo(180, 120);
    scene.release();
    CHECK(presses.calls == 1);

    scene.moveTo(150, 120);
    scene.press();
    scene.moveTo(150, 130);
    scene.release();
    CHECK(presses.calls == 1);
}

TEST_CASE("Mouse capture: its holder hidden mid-drag, hover goes to the control under the mouse")
{
    Scene scene;
    controls::Base *under=scene.place<controls::Base>(scene.canvas, 100, 0, 100, 100);
    controls::internal::Dragger *dragger=scene.place<controls::internal::Dragger>(scene.canvas, 10, 10, 20, 20);
    controls::Base *target=scene.place<controls::Base>(scene.canvas, 250, 150, 20, 20);
    dragger->setTarget(target);
    scene.frame();

    scene.moveTo(20, 20);
    scene.press();
    scene.moveTo(150, 50);
    REQUIRE(HoveredControl == dragger);

    HoverCount underHover(under), draggerHover(dragger);
    dragger->hide();
    scene.frame();
    CHECK(MouseFocus == nullptr);
    CHECK(HoveredControl == under);
    CHECK(underHover.enters.calls == 1);
    CHECK(draggerHover.leaves.calls == 1);
    CHECK_FALSE(dragger->isDepressed());
    scene.release();
    dragger->show();
    scene.frame();
    const Point stopped=target->getPos();
    scene.moveTo(20, 20);
    scene.moveTo(25, 25);
    CHECK(target->getX() == stopped.x);
    CHECK(target->getY() == stopped.y);
}

TEST_CASE("Mouse capture: a control with a tooltip the drag crosses does not become the tooltip's owner")
{
    Scene scene;
    controls::internal::Dragger *dragger=scene.place<controls::internal::Dragger>(scene.canvas, 10, 10, 20, 20);
    controls::Base *tipped=scene.place<controls::Base>(scene.canvas, 100, 10, 100, 50);
    tipped->setToolTipText("Tip");
    scene.frame();

    scene.moveTo(20, 20);
    scene.press();
    scene.moveTo(150, 30);
    scene.clock+=scene.canvas->getToolTipDelay();
    scene.frame();
    scene.moveTo(160, 30);
    CHECK(HoveredControl == dragger);
    CHECK(scene.canvas->toolTipOwner() != tipped);
    CHECK_FALSE(scene.canvas->toolTipShown());

    // released over it, it is hovered and its tooltip may follow
    scene.release();
    CHECK(HoveredControl == tipped);
}

TEST_CASE("Mouse capture: disabling a held Button cancels either mouse button")
{
    for(int mouseButton : {0, 1})
    {
        CAPTURE(mouseButton);
        Scene scene;
        auto *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 30);
        auto *next=scene.place<controls::Button>(scene.canvas, 120, 10, 80, 30);
        Counter down, up, clicks, rightClicks, nextClicks;
        down.listen(button->onDownCaller);
        up.listen(button->onUpCaller);
        clicks.listen(button->onPressCaller);
        rightClicks.listen(button->onRightPressCaller);
        nextClicks.listen(next->onPressCaller);
        scene.frame();
        scene.moveTo(20, 20);
        scene.press(mouseButton);
        REQUIRE(MouseFocus == button);
        REQUIRE(button->isDepressed());
        button->setDisabled(true);
        CHECK(MouseFocus == button);
        CHECK_FALSE(button->isDepressed());
        CHECK(down.calls == 1);
        CHECK(up.calls == 0);
        scene.release(mouseButton);
        CHECK(MouseFocus == nullptr);
        CHECK_FALSE(button->isDepressed());
        CHECK(clicks.calls == 0);
        CHECK(rightClicks.calls == 0);
        CHECK(up.calls == 1);
        CHECK_FALSE(input::isLeftMouseDown());
        CHECK_FALSE(input::isRightMouseDown());
        scene.moveTo(130, 20);
        CHECK(HoveredControl == next);
        scene.press();
        scene.release();
        CHECK(nextClicks.calls == 1);
    }
}

TEST_CASE("Mouse capture: disabling from onDown cancels synchronously")
{
    struct Disable: event::Handler
    {
        void down(event::Info info) { info.control->setDisabled(true); }
    } disable;
    Scene scene;
    auto *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 30);
    button->onDownCaller.add(&disable, &Disable::down);
    Counter down, up, clicks;
    down.listen(button->onDownCaller);
    up.listen(button->onUpCaller);
    clicks.listen(button->onPressCaller);
    scene.frame();
    scene.moveTo(20, 20);
    scene.clock+=1;
    scene.canvas->inputMouseButton(0, true); // inspect before any update
    CHECK(MouseFocus == button);
    CHECK_FALSE(button->isDepressed());
    CHECK(down.calls == 1);
    CHECK(up.calls == 0);
    scene.release();
    CHECK(MouseFocus == nullptr);
    CHECK(up.calls == 1);
    CHECK(clicks.calls == 0);
    CHECK_FALSE(input::isLeftMouseDown());
}

TEST_CASE("Mouse capture: re-enabling a Button does not revive either cancelled press")
{
    for(int mouseButton : {0, 1})
    {
        CAPTURE(mouseButton);
        Scene scene;
        auto *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 30);
        Counter clicks, rightClicks, up;
        clicks.listen(button->onPressCaller);
        rightClicks.listen(button->onRightPressCaller);
        up.listen(button->onUpCaller);
        scene.frame();
        scene.moveTo(20, 20);
        scene.press(mouseButton);
        button->setDisabled(true);
        button->setDisabled(false);
        CHECK(MouseFocus == button);
        CHECK_FALSE(button->isDepressed());
        scene.release(mouseButton);
        CHECK(clicks.calls == 0);
        CHECK(rightClicks.calls == 0);
        CHECK(up.calls == 1);
        CHECK(MouseFocus == nullptr);
    }
}

TEST_CASE("Mouse capture: a cancelled Switch stays off and the next Switch toggles")
{
    for(bool reenable : {false, true})
    {
        CAPTURE(reenable);
        Scene scene;
        auto *first=scene.place<controls::Switch>(scene.canvas, 10, 10, 80, 30);
        auto *next=scene.place<controls::Switch>(scene.canvas, 120, 10, 80, 30);
        Counter toggles;
        toggles.listen(first->onToggled);
        scene.frame();
        scene.moveTo(20, 20);
        scene.press();
        REQUIRE(MouseFocus == first);
        first->setDisabled(true);
        CHECK_FALSE(first->isDepressed());
        CHECK(MouseFocus == first);
        if(reenable) first->setDisabled(false);
        scene.release();
        CHECK_FALSE(first->isOn());
        CHECK(toggles.calls == 0);
        CHECK(MouseFocus == nullptr);
        scene.moveTo(130, 20);
        CHECK(HoveredControl == next);
        scene.press();
        scene.release();
        CHECK(next->isOn());
    }
}

TEST_CASE("Mouse capture: disabling a direct Dragger cancels motion until another press")
{
    for(bool reenable : {false, true})
    {
        CAPTURE(reenable);
        Scene scene;
        auto *target=scene.place<controls::Base>(scene.canvas, 240, 150, 20, 20);
        auto *dragger=scene.place<controls::internal::Dragger>(scene.canvas, 10, 10, 30, 30);
        dragger->setTarget(target);
        Counter starts, ends, moves;
        starts.listen(dragger->onDragStart);
        ends.listen(dragger->onDragEnd);
        moves.listen(dragger->onDragged);
        scene.frame();
        scene.moveTo(20, 20);
        scene.press();
        scene.moveTo(25, 25);
        REQUIRE(moves.calls == 1);
        const Point stopped=target->getPos();
        dragger->setDisabled(true);
        CHECK_FALSE(dragger->isDepressed());
        CHECK(MouseFocus == dragger);
        CHECK(starts.calls == 1);
        CHECK(ends.calls == 0);
        scene.moveTo(30, 30);
        CHECK(target->getX() == stopped.x);
        CHECK(target->getY() == stopped.y);
        if(reenable) dragger->setDisabled(false);
        scene.moveTo(35, 35);
        CHECK(target->getX() == stopped.x);
        CHECK(target->getY() == stopped.y);
        CHECK(moves.calls == 1);
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(ends.calls == 0);
        dragger->setDisabled(false);
        scene.moveTo(20, 20);
        CHECK(target->getX() == stopped.x);
        CHECK(target->getY() == stopped.y);
        scene.moveTo(25, 25);
        CHECK(target->getX() == stopped.x);
        CHECK(target->getY() == stopped.y);
    }
}

TEST_CASE("Mouse capture: disabling a real table grip stops resizing and retains release")
{
    Scene scene;
    auto *table=scene.place<controls::DataTable>(scene.canvas, 10, 10, 300, 200);
    table->setColumnCount(2);
    table->setColumnWidth(0, 100);
    scene.frame();
    auto *grip=table->getHeader()->getCells()[0]->getGrip();
    const Point at=grip->localPosToCanvas();
    scene.moveTo(at.x+2, at.y+5);
    scene.press();
    REQUIRE(MouseFocus == grip);
    REQUIRE(grip->isDragging());
    scene.moveTo(at.x+12, at.y+5);
    const int stopped=table->getColumnWidth(0);
    REQUIRE(stopped == 110);
    grip->setDisabled(true);
    CHECK_FALSE(grip->isDragging());
    CHECK(MouseFocus == grip);
    scene.moveTo(at.x+22, at.y+5);
    CHECK(table->getColumnWidth(0) == stopped);
    scene.release();
    CHECK(MouseFocus == nullptr);
    CHECK_FALSE(grip->isDragging());
    grip->setDisabled(false);
    scene.moveTo(at.x+32, at.y+5);
    CHECK(table->getColumnWidth(0) == stopped);
}

TEST_CASE("Mouse capture: a hidden then shown Button forgets its press before unrelated release")
{
    Scene scene;
    auto *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 30);
    auto *bare=scene.place<controls::Base>(scene.canvas, 120, 10, 80, 30);
    Counter clicks, up;
    clicks.listen(button->onPressCaller);
    up.listen(button->onUpCaller);
    scene.frame();
    scene.moveTo(20, 20);
    scene.press();
    button->hide();
    scene.frame();
    CHECK(MouseFocus == nullptr);
    CHECK_FALSE(button->isDepressed());
    CHECK(up.calls == 0);
    scene.moveTo(130, 20);
    scene.release();
    button->show();
    scene.frame();
    CHECK_FALSE(button->isDepressed());
    scene.press();
    REQUIRE(HoveredControl == bare);
    REQUIRE(MouseFocus == nullptr);
    scene.moveTo(20, 20);
    scene.release();
    CHECK(clicks.calls == 0);
    CHECK_FALSE(button->isDepressed());
}

TEST_CASE("Mouse capture: recycling a VirtualList row cancels a non-Button holder")
{
    Scene scene;
    auto *list=scene.place<controls::VirtualList>(scene.canvas, 10, 10, 200, 100);
    list->setRowHeight(25);
    list->setRowFactory([](controls::Base *parent) {
        auto *row=parent->newChild<controls::Base>();
        auto *dragger=row->newChild<controls::internal::Dragger>();
        dragger->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        dragger->setBounds(0, 0, 100, 20);
        dragger->setDoMove(false);
        return row;
    });
    list->setItemCount(100);
    scene.frame();
    auto *row=list->rowForItem(0);
    REQUIRE(row != nullptr);
    const Point at=row->localPosToCanvas();
    scene.moveTo(at.x+10, at.y+10);
    scene.press();
    auto *held=gweni_cast<controls::internal::Dragger>(MouseFocus);
    REQUIRE(held != nullptr);
    REQUIRE(held->isDepressed());
    Counter moves;
    moves.listen(held->onDragged);
    list->scrollByRows(10);
    scene.frame();
    CHECK(MouseFocus == nullptr);
    CHECK_FALSE(held->isDepressed());
    scene.release();
    const Point recycled=held->localPosToCanvas();
    scene.moveTo(recycled.x+10, recycled.y+10);
    CHECK(moves.calls == 0);
}

TEST_CASE("Mouse capture: a disabled panel preserves its enabled child's press")
{
    Scene scene;
    auto *panel=scene.place<controls::Base>(scene.canvas, 10, 10, 150, 100);
    auto *button=scene.place<controls::Button>(panel, 10, 10, 80, 30);
    Counter clicks;
    clicks.listen(button->onPressCaller);
    scene.frame();
    scene.moveTo(30, 30);
    scene.press();
    panel->setDisabled(true);
    CHECK_FALSE(button->isDisabled());
    CHECK(button->isDepressed());
    CHECK(MouseFocus == button);
    scene.release();
    CHECK(clicks.calls == 1);
    CHECK(MouseFocus == nullptr);
}

TEST_CASE("Mouse capture: disabled Buttons refuse new presses from either mouse button")
{
    for(int mouseButton : {0, 1})
    {
        CAPTURE(mouseButton);
        Scene scene;
        auto *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 30);
        Counter down, clicks, rightClicks;
        down.listen(button->onDownCaller);
        clicks.listen(button->onPressCaller);
        rightClicks.listen(button->onRightPressCaller);
        button->setDisabled(true);
        scene.frame();
        scene.moveTo(20, 20);
        scene.press(mouseButton);
        CHECK(MouseFocus == nullptr);
        CHECK_FALSE(button->isDepressed());
        CHECK(down.calls == 0);
        scene.release(mouseButton);
        CHECK(clicks.calls == 0);
        CHECK(rightClicks.calls == 0);
    }
}

TEST_CASE("Mouse capture: disabling a Slider thumb immediately releases and commits its edit")
{
    struct Edits: event::Handler
    {
        std::vector<controls::EditPhase> phases;
        void changed(event::Info info) { phases.push_back(static_cast<controls::EditPhase>(info.integer)); }
    } edits;
    Scene scene;
    auto *slider=scene.place<controls::HorizontalSlider>(scene.canvas, 10, 10, 200, 30);
    slider->setRange(0, 100);
    slider->setFloatValue(50);
    slider->asValueEditor()->onEdit.add(&edits, &Edits::changed);
    scene.frame();
    auto *thumb=slider->getSliderBar();
    const Point at=thumb->localPosToCanvas();
    scene.moveTo(at.x+thumb->getWidth()/2, at.y+thumb->getHeight()/2);
    scene.press();
    REQUIRE(MouseFocus == thumb);
    scene.moveTo(at.x+thumb->getWidth()/2+20, at.y+thumb->getHeight()/2);
    const float stopped=slider->getFloatValue();
    slider->setDisabled(true);
    CHECK(MouseFocus == nullptr);
    CHECK_FALSE(thumb->isDepressed());
    REQUIRE_FALSE(edits.phases.empty());
    CHECK(edits.phases.back() == controls::EditPhase::Commit);
    slider->setDisabled(false);
    scene.moveTo(at.x+80, at.y+5);
    CHECK(slider->getFloatValue() == stopped);
    scene.release();
}

TEST_CASE("Mouse capture: hiding and showing between updates preserves a Button press")
{
    Scene scene;
    auto *button=scene.place<controls::Button>(scene.canvas, 10, 10, 80, 30);
    Counter clicks;
    clicks.listen(button->onPressCaller);
    scene.frame();
    scene.moveTo(20, 20);
    scene.press();
    button->hide();
    button->show();
    scene.frame();
    CHECK(MouseFocus == button);
    CHECK(button->isDepressed());
    scene.release();
    CHECK(clicks.calls == 1);
}

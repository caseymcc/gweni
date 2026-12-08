/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::MultiStateButton on a real Canvas with the StubSkin, driven
 *  through the canvas's mouse and input::onKeyEvent:
 *  - a click goes to the next state and a Shift+click to the previous one,
 *    wrapping at both ends, each firing onStateChanged once; Space (on its
 *    release alone) and Shift+Space do the same;
 *  - setState fires nothing (onStateChanged, onEdit), an index past the last
 *    changes nothing, and a handler that puts the state back leaves no edit;
 *  - each state's text, icon and tooltip are shown with it;
 *  - the button is as wide as its widest state, whichever is shown, and a
 *    cycle lays nothing out and calls no Base::invalidate();
 *  - with one state a click changes nothing and fires nothing;
 *  - disabled, it takes no press, key, focus or Tab, and gives up the focus;
 *  - read-only, clicks and Space (with Shift too) cycle nothing and fire no
 *    events, but the button takes the focus and Ctrl+C still copies its value.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/controls/imagePanel.h>
#include <gweni/controls/multiStateButton.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;
using controls::MultiStateButton;

namespace
{

//! Counts a Caller's calls, and onEdit's phases.
class Counter: public event::Handler
{
public:
    void count(event::Info)
    {
        ++calls;
    }

    void edited(event::Info info)
    {
        phases.push_back(static_cast<controls::EditPhase>(info.integer));
    }

    int calls=0;
    std::vector<controls::EditPhase> phases;
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    double clock=10.0;

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        // the hovered control, the focus and the button state are process-global
        canvas->inputMouseButton(0, false);
        input::onKeyEvent(canvas, keys::Shift, false);
        input::onKeyEvent(canvas, keys::Space, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    //! Visibility's three states, text only.
    MultiStateButton *button()
    {
        MultiStateButton *control=canvas->newChild<MultiStateButton>();

        control->addState({"Shown", "", "", "Visible in the viewport"});
        control->addState({"Hidden", "", "", "Hidden in the viewport"});
        control->addState({"Locked in place", "", "", "Visible, not selectable"});
        control->setPos(20, 20);
        return control;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    //! A whole left click at the control's centre, then a frame; a second on,
    //! so two clicks are never a double click.
    void click(controls::Base *control, bool shift=false)
    {
        clock+=1.0;
        const Point at=control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));

        if(shift)
            input::onKeyEvent(canvas, keys::Shift, true);
        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        if(shift)
            input::onKeyEvent(canvas, keys::Shift, false);
        frame();
    }

    void key(int key, bool shift=false)
    {
        if(shift)
            input::onKeyEvent(canvas, keys::Shift, true);
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        if(shift)
            input::onKeyEvent(canvas, keys::Shift, false);
        frame();
    }
};

} //namespace

TEST_CASE("MultiStateButton: a click cycles forward and a Shift+click back, wrapping, each one onStateChanged")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    Counter changed, edits;

    control->onStateChanged.add(&changed, &Counter::count);
    control->asValueEditor()->onEdit.add(&edits, &Counter::edited);
    scene.frame();
    REQUIRE(control->getState() == 0);

    const std::vector<size_t> forward{1, 2, 0};

    for(size_t i=0; i < forward.size(); ++i)
    {
        CAPTURE(i);
        scene.click(control);
        CHECK(control->getState() == forward[i]);
        CHECK(changed.calls == int(i+1));
    }
    CHECK(KeyboardFocus == control);

    // back from 0 wraps to the last
    scene.click(control, true);
    CHECK(control->getState() == 2);
    scene.click(control, true);
    CHECK(control->getState() == 1);
    CHECK(changed.calls == 5);
    // each cycle one discrete edit
    CHECK(edits.phases.size() == 15);
    CHECK(control->asValueEditor()->valueText() == "Hidden");
}

TEST_CASE("MultiStateButton: Space cycles on its release, Shift+Space back")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    Counter changed;

    control->onStateChanged.add(&changed, &Counter::count);
    scene.frame();
    control->focus();
    scene.frame();

    // the press alone does nothing: a key held repeats its press
    input::onKeyEvent(scene.canvas, keys::Space, true);
    CHECK(control->getState() == 0);
    input::onKeyEvent(scene.canvas, keys::Space, false);
    scene.frame();
    CHECK(control->getState() == 1);
    CHECK(changed.calls == 1);

    scene.key(keys::Space, true);
    scene.key(keys::Space, true);
    CHECK(control->getState() == 2);
    CHECK(changed.calls == 3);
}

TEST_CASE("MultiStateButton: setState fires nothing and shows the state's text and tooltip")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    Counter changed, edits;

    control->onStateChanged.add(&changed, &Counter::count);
    control->asValueEditor()->onEdit.add(&edits, &Counter::edited);
    scene.frame();
    CHECK(control->getText() == "Shown");
    CHECK(control->getToolTipText() == "Visible in the viewport");

    control->setState(2);
    scene.frame();
    CHECK(control->getState() == 2);
    CHECK(control->getText() == "Locked in place");
    CHECK(control->getToolTipText() == "Visible, not selectable");
    // past the last: nothing
    control->setState(3);
    CHECK(control->getState() == 2);
    CHECK(control->asValueEditor()->setValueText("Hidden"));
    CHECK(control->getState() == 1);
    CHECK_FALSE(control->asValueEditor()->setValueText("Gone"));
    CHECK(control->getState() == 1);
    CHECK(changed.calls == 0);
    CHECK(edits.phases.empty());

    // a click's tooltip is the new state's
    scene.click(control);
    CHECK(control->getToolTipText() == "Visible, not selectable");
}

TEST_CASE("MultiStateButton: a handler that puts the state back leaves no edit")
{
    struct Back: public event::Handler
    {
        void changed(event::Info info)
        {
            static_cast<MultiStateButton *>(info.controlCaller)->setState(0);
        }
    };
    Scene scene;
    MultiStateButton *control=scene.button();
    Back back;
    Counter edits;

    control->onStateChanged.add(&back, &Back::changed);
    control->asValueEditor()->onEdit.add(&edits, &Counter::edited);
    scene.frame();
    scene.click(control);
    CHECK(control->getState() == 0);
    CHECK(edits.phases.empty());
}

TEST_CASE("MultiStateButton: as wide as its widest state, and a cycle lays nothing out")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    MultiStateButton *widest=scene.canvas->newChild<MultiStateButton>();

    widest->addState({"Locked in place", "", "", ""});
    widest->setPos(20, 60);
    scene.frame();
    scene.frame();

    const int width=control->getWidth();

    CHECK(width == widest->getWidth());
    CHECK(width > 0);

    for(int i=0; i < 4; ++i)
    {
        CAPTURE(i);
        const size_t invalidations=controls::invalidateCalls();

        scene.click(control, i == 3);
        CHECK(control->getWidth() == width);
        CHECK(scene.canvas->getLayoutStats().passes == 0);
        CHECK(controls::invalidateCalls() == invalidations);
    }
}

TEST_CASE("MultiStateButton: an icon is shown with its state, its room kept while any state has one")
{
    Scene scene;
    MultiStateButton *control=scene.canvas->newChild<MultiStateButton>();

    control->addState({"Grid", "", "", ""});
    CHECK(control->getImagePanel() == nullptr);
    control->addState({"Vertex", "vertex.png", "", ""});
    REQUIRE(control->getImagePanel() != nullptr);
    CHECK(control->getTextPadding().left
        == MultiStateButton::IconGap+MultiStateButton::IconSize+MultiStateButton::IconGap);
    scene.frame();
    CHECK(control->getImageName().empty());
    control->setState(1);
    CHECK(control->getImageName() == "vertex.png");
    control->setState(0);
    CHECK(control->getImageName().empty());
}

TEST_CASE("MultiStateButton: one state cycles nowhere")
{
    Scene scene;
    MultiStateButton *control=scene.canvas->newChild<MultiStateButton>();
    Counter changed, edits;

    control->addState({"Only", "", "", ""});
    control->onStateChanged.add(&changed, &Counter::count);
    control->asValueEditor()->onEdit.add(&edits, &Counter::edited);
    scene.frame();
    scene.click(control);
    CHECK(control->getState() == 0);
    CHECK(changed.calls == 0);
    CHECK(edits.phases.empty());
}

TEST_CASE("MultiStateButton: disabled, it takes no press, key, focus or Tab")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    Counter changed;

    control->onStateChanged.add(&changed, &Counter::count);
    scene.frame();
    control->focus();
    REQUIRE(KeyboardFocus == control);
    control->setDisabled(true);
    CHECK(KeyboardFocus != control);
    CHECK_FALSE(control->isTabable());
    CHECK_FALSE(control->getKeyboardInputEnabled());

    scene.click(control);
    CHECK(KeyboardFocus != control);
    control->focus();
    scene.key(keys::Space);
    control->acceleratePressed();
    CHECK(control->getState() == 0);
    CHECK(changed.calls == 0);

    control->setDisabled(false);
    CHECK(control->isTabable());
    scene.click(control);
    CHECK(control->getState() == 1);
}

TEST_CASE("MultiStateButton: read-only takes no cycle or events, keeps focus and Ctrl+C")
{
    Scene scene;
    MultiStateButton *control=scene.button();
    Counter changed, edits;

    control->setState(1);
    control->onStateChanged.add(&changed, &Counter::count);
    control->asValueEditor()->onEdit.add(&edits, &Counter::edited);
    control->asValueEditor()->setReadOnly(true);
    scene.frame();

    SUBCASE("click")
    {
        scene.click(control);
    }
    SUBCASE("Shift+click")
    {
        scene.click(control, true);
    }
    SUBCASE("Space")
    {
        control->focus();
        scene.key(keys::Space);
    }
    SUBCASE("Shift+Space")
    {
        control->focus();
        scene.key(keys::Space, true);
    }

    CHECK(control->getState() == 1);
    CHECK(changed.calls == 0);
    CHECK(edits.phases.empty());
    CHECK(KeyboardFocus == control);
    CHECK(control->isTabable());

    platform::setClipboardText("");
    input::onKeyEvent(scene.canvas, keys::Control, true);
    scene.canvas->inputCharacter('c');
    input::onKeyEvent(scene.canvas, keys::Control, false);
    CHECK(platform::getClipboardText() == "Hidden");
    CHECK(control->getState() == 1);
    CHECK(changed.calls == 0);
    CHECK(edits.phases.empty());
    platform::setClipboardText("");

    control->asValueEditor()->setReadOnly(false);
    scene.click(control);
    CHECK(control->getState() == 2);
    CHECK(changed.calls == 1);
    CHECK(edits.phases.size() == 3);
}

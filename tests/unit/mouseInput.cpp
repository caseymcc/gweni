/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The mouse as a terminal needs it (docs/architecture.md -> "The raw key
 *  path"), on a real Canvas with a StubRenderer:
 *  - the middle button's press and release reach Base::onMouseClickMiddle
 *    at the mouse's point, the press focusing the control, with
 *    input::isMiddleMouseDown() between them;
 *  - a control that holds the mouse focus from its press gets that button's
 *    release off it too, for the left, right and middle buttons;
 *  - input::mouseClickCount() counts a run of presses of one button at one
 *    point, each within the double-click time of the one before: 1, 2, 3, 4;
 *    a slow press, a moved one or another button starts again at 1; and the
 *    double-click hooks are called as before (the second press, and a third
 *    within the double-click time of the first);
 *  - the modifiers held (input::heldRawModifiers(), input::isAltDown()) are
 *    readable in a button's hook and in the wheel's, Shift+Alt held through
 *    the GLFW translator's key events, and Ctrl+Alt+Super as a GLFW button
 *    event's mods give them (gweni::keys lets Control go under Alt);
 *  - a right press on a control that takes it (Base::takesRightPress) opens
 *    no context menu, its own or its ancestor's, and still reaches its
 *    onMouseClickRight; one that does not take it opens the menu as before.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/controls/menu.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;

namespace
{

//! What reaches a control from the mouse, with the click count and the
//! modifiers each event's hook read.
struct Click
{
    int button;
    bool down;
    Point at;
    int count;
    int mods;
};

class MouseRecorder: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(MouseRecorder, controls::Base)
    {
        setKeyboardInputEnabled(true);
        setMouseInputEnabled(true);
    }

    void onMouseClickLeft(int x, int y, bool down) override { record(0, down, x, y); }
    void onMouseClickRight(int x, int y, bool down) override { record(1, down, x, y); }
    void onMouseClickMiddle(int x, int y, bool down) override { record(2, down, x, y); }

    void onMouseDoubleClickLeft(int x, int y) override
    {
        ++doubleClicks;
        record(0, true, x, y);
    }

    bool onMouseWheeled(int delta) override
    {
        wheels.push_back({delta, input::heldRawModifiers()});
        return true;
    }

    bool onMouseWheeledH(int delta) override
    {
        wheelsH.push_back({delta, input::heldRawModifiers()});
        return true;
    }

    bool takesRightPress() const override { return takesRight; }

    void record(int button, bool down, int x, int y)
    {
        clicks.push_back({button, down, Point(x, y), input::mouseClickCount(), input::heldRawModifiers()});
        if(down)
        {
            middleDownSeen=input::isMiddleMouseDown();
            altSeen=input::isAltDown();
        }

        // hold the mouse from a press to its release, as a drag does
        if(capture)
            MouseFocus=down ? this : nullptr;
    }

    bool capture=false;
    bool takesRight=false;
    int doubleClicks=0;
    bool middleDownSeen=false;
    bool altSeen=false;
    std::vector<Click> clicks;
    std::vector<std::pair<int, int>> wheels, wheelsH;
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    MouseRecorder *control=nullptr;
    input::GLFW3 glfw;
    double clock=100.0;

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });

        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
        glfw.initialize(canvas);

        control=canvas->newChild<MouseRecorder>();
        control->setBounds(20, 20, 100, 50);
        frame();
    }

    ~Scene()
    {
        canvas->closeMenus();
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        HoveredControl=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
        input::resetPointerState();
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void move(int x, int y)
    {
        canvas->inputMouseMoved(x, y, 0, 0);
    }

    void click(int button, int x, int y)
    {
        move(x, y);
        canvas->inputMouseButton(button, true);
        canvas->inputMouseButton(button, false);
    }
};

}//namespace

TEST_CASE("Mouse input: the middle button's press and release reach onMouseClickMiddle")
{
    Scene scene;

    scene.move(40, 30);
    CHECK(scene.canvas->inputMouseButton(2, true));
    CHECK(input::isMiddleMouseDown());
    CHECK(scene.canvas->inputMouseButton(2, false));
    CHECK(!input::isMiddleMouseDown());

    REQUIRE(scene.control->clicks.size() == 2);
    CHECK(scene.control->clicks[0].button == 2);
    CHECK(scene.control->clicks[0].down);
    CHECK(scene.control->clicks[0].at.x == 40);
    CHECK(scene.control->clicks[0].at.y == 30);
    CHECK(scene.control->middleDownSeen);
    CHECK(scene.control->clicks[1].button == 2);
    CHECK(!scene.control->clicks[1].down);
    // the press focused it, as a left press does
    CHECK(KeyboardFocus == scene.control);
}

TEST_CASE("Mouse input: a control holding the mouse gets each button's release off it")
{
    for(int button=0; button < 3; ++button)
    {
        Scene scene;

        CAPTURE(button);
        scene.control->capture=true;
        scene.move(40, 30);
        scene.canvas->inputMouseButton(button, true);
        REQUIRE(MouseFocus == scene.control);

        // off the control, on the bare canvas
        scene.move(300, 250);
        scene.canvas->inputMouseButton(button, false);

        REQUIRE(scene.control->clicks.size() == 2);
        CHECK(scene.control->clicks[1].button == button);
        CHECK(!scene.control->clicks[1].down);
        CHECK(scene.control->clicks[1].at.x == 300);
        CHECK(MouseFocus == nullptr);
    }
}

TEST_CASE("Mouse input: the click count runs 1, 2, 3 and starts again")
{
    Scene scene;

    // the left button, three quick presses at one point and a fourth
    for(int i=0; i < 4; ++i)
    {
        scene.click(0, 50, 40);
        scene.clock+=0.2;
    }
    std::vector<int> counts;
    for(const Click &click : scene.control->clicks)
        if(click.down)
            counts.push_back(click.count);
    CHECK(counts == std::vector<int>{1, 2, 3, 4});
    // the double-click hooks as before: the second press, and the third
    // (within the double-click time of the first, from which they count)
    CHECK(scene.control->doubleClicks == 2);

    // too slow: a new run
    scene.control->clicks.clear();
    scene.clock+=1.0;
    scene.click(0, 50, 40);
    // moved: a new run
    scene.clock+=0.1;
    scene.click(0, 51, 40);
    // another button: a new run, and the middle one counts too
    scene.clock+=0.1;
    scene.click(2, 51, 40);
    scene.clock+=0.1;
    scene.click(2, 51, 40);
    counts.clear();
    for(const Click &click : scene.control->clicks)
        if(click.down)
            counts.push_back(click.count);
    CHECK(counts == std::vector<int>{1, 1, 1, 2});
}

TEST_CASE("Mouse input: the modifiers held are readable for the buttons and the wheel")
{
    Scene scene;

    scene.glfw.processKeyEvent(input::GLFW3::KeyEvent{GLFW_KEY_LEFT_SHIFT, 0, GLFW_PRESS, 0});
    scene.glfw.processKeyEvent(input::GLFW3::KeyEvent{GLFW_KEY_LEFT_ALT, 0, GLFW_PRESS, GLFW_MOD_SHIFT});

    scene.click(2, 40, 30);
    REQUIRE(scene.control->clicks.size() == 2);
    CHECK(scene.control->clicks[0].mods == (rawkeys::ModShift | rawkeys::ModAlt));
    CHECK(scene.control->altSeen);

    // Shift+wheel is the horizontal wheel, as for every translator
    scene.canvas->inputMouseWheel(120);
    REQUIRE(scene.control->wheelsH.size() == 1);
    CHECK(scene.control->wheelsH[0].second == (rawkeys::ModShift | rawkeys::ModAlt));

    scene.glfw.processKeyEvent(input::GLFW3::KeyEvent{GLFW_KEY_LEFT_SHIFT, 0, GLFW_RELEASE, GLFW_MOD_SHIFT | GLFW_MOD_ALT});
    scene.canvas->inputMouseWheel(-60);
    REQUIRE(scene.control->wheels.size() == 1);
    CHECK(scene.control->wheels[0].first == -60);
    CHECK(scene.control->wheels[0].second == rawkeys::ModAlt);

    scene.glfw.processKeyEvent(input::GLFW3::KeyEvent{GLFW_KEY_LEFT_ALT, 0, GLFW_RELEASE, GLFW_MOD_ALT});
    scene.click(0, 40, 30);
    CHECK(scene.control->clicks.back().mods == 0);
    CHECK(!scene.control->altSeen);
}

TEST_CASE("Mouse input: a button event's own modifiers are what its hook reads")
{
    Scene scene;

    // Ctrl, Alt and Super held before the window had the keyboard: no key
    // event told them, the button's mods do
    scene.move(40, 30);
    scene.glfw.processMouseButtons(GLFW_MOUSE_BUTTON_MIDDLE, GLFW_PRESS,
        GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SUPER);
    scene.glfw.processMouseButtons(GLFW_MOUSE_BUTTON_MIDDLE, GLFW_RELEASE, GLFW_MOD_CONTROL);
    REQUIRE(scene.control->clicks.size() == 2);
    CHECK(scene.control->clicks[0].mods == (rawkeys::ModControl|rawkeys::ModAlt|rawkeys::ModSuper));
    CHECK(scene.control->clicks[1].mods == rawkeys::ModControl);
}

TEST_CASE("Mouse input: a control that takes the right press opens no context menu")
{
    SUBCASE("its own menu")
    {
        Scene scene;

        scene.control->createContextMenu()->addItem("Copy");
        scene.frame();

        scene.control->takesRight=true;
        scene.move(40, 30);
        scene.canvas->inputMouseButton(1, true);
        CHECK(scene.canvas->shownContextMenu() == nullptr);
        scene.canvas->inputMouseButton(1, false);
        REQUIRE(scene.control->clicks.size() == 2);
        CHECK(scene.control->clicks[0].button == 1);
        CHECK(scene.control->clicks[0].down);

        // not taking it: the menu opens as before
        scene.control->takesRight=false;
        scene.canvas->inputMouseButton(1, true);
        CHECK(scene.canvas->shownContextMenu() == scene.control->getContextMenu());
        scene.canvas->inputMouseButton(1, false);
    }

    SUBCASE("an ancestor's menu")
    {
        Scene scene;
        auto *child=scene.control->newChild<MouseRecorder>();

        child->setBounds(10, 10, 40, 20);
        scene.control->createContextMenu()->addItem("Paste");
        scene.frame();

        child->takesRight=true;
        scene.move(40, 40);
        REQUIRE(HoveredControl == child);
        scene.canvas->inputMouseButton(1, true);
        CHECK(scene.canvas->shownContextMenu() == nullptr);
        scene.canvas->inputMouseButton(1, false);
        CHECK(child->clicks.size() == 2);

        child->takesRight=false;
        scene.canvas->inputMouseButton(1, true);
        CHECK(scene.canvas->shownContextMenu() == scene.control->getContextMenu());
        scene.canvas->inputMouseButton(1, false);
    }
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The raw key path (docs/architecture.md -> "The raw key path"): a focused
 *  control that asks for raw keys (Base::wantsRawKeys) gets every key as the
 *  keyboard names it (rawkeys::), through input::GLFW3 as a window's key
 *  callback drives it, before the canvas's accelerators and the key hooks:
 *  - every raw key, with each of the 16 sets of Shift, Control, Alt and
 *    Super, reaches it as one Press with those modifiers and one Release,
 *    and nothing of it reaches onKeyPress (but a modifier key, which goes on
 *    the usual way too, so the held state stays right);
 *  - a held key repeats on the canvas clock (gweni's own repeat: the OS's
 *    are dropped), after the keys:: delay and at its rate, with the
 *    modifiers held then, stops at its release, and the canvas's next work
 *    time wakes for it;
 *  - a release goes to its press's control wherever the focus went since,
 *    and a key whose control lost the focus repeats no more; a deleted
 *    control's release goes nowhere;
 *  - Ctrl+C, Ctrl+Shift+C, Alt+x and F1 arrive as raw keys and run no
 *    accelerator, and the character a Ctrl or Alt chord types (and its OS
 *    repeats) is dropped, while a plain key's character still reaches
 *    onChar;
 *  - a key the control gives back (onRawKey false: its filter) goes the usual
 *    way: Ctrl+Shift+P runs the canvas's accelerator, Left reaches
 *    onKeyPress;
 *  - a control that does not ask gets no raw key, and its accelerators, key
 *    hooks and characters are as before (Alt+x types x);
 *  - an input capture gets the keys as keys:: as before, a hidden control or
 *    one outside the top modal gets no raw key, an Escape that closes the
 *    shown popup (the focus outside it) is not offered, and one with the
 *    focus inside the popup is;
 *  - the window losing its focus releases the raw keys held;
 *  - the modifiers a repeat carries and input::heldRawModifiers() reads are
 *    the keyboard's (as the translator tells them): Ctrl with Alt, Super, one
 *    side let go while the other is held, and across a focus change;
 *  - a press not offered (the focus does not ask) ends a hold whose release
 *    was lost, so its control does not repeat it once focused again.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/popup.h>
#include <gweni/controls/windowControl.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace gweni;

namespace
{

//! A focusable control that records what reaches it: its raw keys, the
//! gweni::keys its key hook gets, and its characters.
class RawRecorder: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(RawRecorder, controls::Base)
    {
        setKeyboardInputEnabled(true);
    }

    bool wantsRawKeys() const override { return wants; }

    bool onRawKey(const RawKeyEvent &event) override
    {
        raw.push_back(event);
        return filter ? filter(event) : true;
    }

    bool onKeyPress(int key, bool press) override
    {
        if(press)
            keyPresses.push_back(key);
        return true;
    }

    bool onChar(UnicodeChar c) override
    {
        chars.push_back(c);
        return true;
    }

    void clear()
    {
        raw.clear();
        keyPresses.clear();
        chars.clear();
    }

    int count(RawKeyAction action) const
    {
        int n=0;

        for(const RawKeyEvent &event : raw)
            n+=(event.action == action) ? 1 : 0;
        return n;
    }

    bool wants=true;
    std::function<bool(const RawKeyEvent &)> filter;
    std::vector<RawKeyEvent> raw;
    std::vector<int> keyPresses;
    std::vector<UnicodeChar> chars;
};

struct Counter: public event::Handler
{
    void count(event::Info) { ++calls; }
    int calls=0;
};

struct Capture: public controls::InputCapture
{
    void captureKey(int key, bool down) override { keys.push_back({key, down}); }
    std::vector<std::pair<int, bool>> keys;
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    RawRecorder *recorder=nullptr;
    RawRecorder *other=nullptr;
    input::GLFW3 glfw;
    double clock=100.0;

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });

        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
        glfw.initialize(canvas);

        recorder=canvas->newChild<RawRecorder>();
        recorder->setBounds(10, 10, 100, 40);
        other=canvas->newChild<RawRecorder>();
        other->setBounds(10, 60, 100, 40);
        frame();
        recorder->focus();
    }

    ~Scene()
    {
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

    bool glfwKey(int key, int action, int mods=0)
    {
        return glfw.processKeyEvent(input::GLFW3::KeyEvent{key, 0, action, mods});
    }

    // a chord as a keyboard sends it: the modifiers down, the key down and
    // up with their bits, the modifiers up
    void chord(int key, int mods)
    {
        int held=0;

        if(mods & GLFW_MOD_CONTROL)
            glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, held|=GLFW_MOD_CONTROL);
        if(mods & GLFW_MOD_SHIFT)
            glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, held|=GLFW_MOD_SHIFT);
        if(mods & GLFW_MOD_ALT)
            glfwKey(GLFW_KEY_LEFT_ALT, GLFW_PRESS, held|=GLFW_MOD_ALT);

        glfwKey(key, GLFW_PRESS, mods);
        glfwKey(key, GLFW_RELEASE, mods);

        if(mods & GLFW_MOD_ALT)
            glfwKey(GLFW_KEY_LEFT_ALT, GLFW_RELEASE, held&=~GLFW_MOD_ALT);
        if(mods & GLFW_MOD_SHIFT)
            glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE, held&=~GLFW_MOD_SHIFT);
        if(mods & GLFW_MOD_CONTROL)
            glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, held&=~GLFW_MOD_CONTROL);
    }

    // the raw events of one key alone, the modifiers' left out
    static std::vector<RawKeyEvent> of(const std::vector<RawKeyEvent> &events, int key)
    {
        std::vector<RawKeyEvent> kept;

        for(const RawKeyEvent &event : events)
            if(event.key == key)
                kept.push_back(event);
        return kept;
    }
};

bool isModifierKey(int key)
{
    return key == keys::Shift || key == keys::Control || key == keys::Alt || key == keys::Command;
}

bool isModifier(int raw)
{
    return raw >= rawkeys::LeftShift && raw <= rawkeys::RightSuper;
}

}//namespace

TEST_CASE("Raw key path: every raw key with every set of modifiers reaches the control once per press and release")
{
    Scene scene;

    for(int code=0; code <= GLFW_KEY_LAST; ++code)
    {
        const int raw=input::GLFW3::rawKeyCode(code);

        if(raw == rawkeys::Unknown)
            continue;

        for(int mods=0; mods < 16; ++mods)
        {
            const std::string name=rawkeys::name(raw);

            CAPTURE(name);
            CAPTURE(mods);
            scene.recorder->clear();

            CHECK(scene.glfwKey(code, GLFW_PRESS, mods));
            REQUIRE(scene.recorder->raw.size() == 1);
            CHECK(scene.recorder->raw[0].key == raw);
            CHECK(scene.recorder->raw[0].mods == mods);
            CHECK((scene.recorder->raw[0].action == RawKeyAction::Press));
            CHECK(input::isRawKeyDown(raw));

            CHECK(scene.glfwKey(code, GLFW_RELEASE, mods));
            REQUIRE(scene.recorder->raw.size() == 2);
            CHECK(scene.recorder->raw[1].key == raw);
            CHECK((scene.recorder->raw[1].action == RawKeyAction::Release));
            CHECK(!input::isRawKeyDown(raw));

            // the keys:: path saw none of it, but the modifiers: a raw
            // modifier key goes on the usual way, and the event's mods are
            // synced there (input::GLFW3::syncModifiers) as before
            for(int key : scene.recorder->keyPresses)
            {
                CAPTURE(key);
                CHECK(isModifierKey(key));
                if(!isModifier(raw))
                    CHECK(key != input::GLFW3().translateKeyCode(code));
            }
            CHECK(scene.recorder->chars.empty());
            CHECK(scene.other->raw.empty());
        }
    }
}

TEST_CASE("Raw key path: a held key repeats on the canvas clock until its release")
{
    Scene scene;

    scene.glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, 0);
    scene.glfwKey(GLFW_KEY_UP, GLFW_PRESS, GLFW_MOD_SHIFT);
    scene.recorder->clear();

    // the OS's repeats are dropped, and taken (the press was)
    CHECK(scene.glfwKey(GLFW_KEY_UP, GLFW_REPEAT, GLFW_MOD_SHIFT));
    CHECK(scene.recorder->raw.empty());

    // the canvas wakes for the first repeat, after the keys:: delay (Shift,
    // a modifier, does not repeat)
    const double pressed=scene.clock;
    scene.frame();
    CHECK(scene.canvas->nextWorkTime() > pressed+0.29);
    CHECK(scene.canvas->nextWorkTime() < pressed+0.31);

    scene.clock=pressed+0.29;
    scene.frame();
    CHECK(scene.recorder->raw.empty());

    scene.clock=pressed+0.31;
    scene.frame();
    REQUIRE(scene.recorder->raw.size() == 1);
    CHECK(scene.recorder->raw[0].key == rawkeys::Up);
    CHECK((scene.recorder->raw[0].action == RawKeyAction::Repeat));
    // the modifiers held as it repeats
    CHECK(scene.recorder->raw[0].mods == rawkeys::ModShift);

    // then at the keys:: rate, Shift let go meanwhile
    scene.glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE, GLFW_MOD_SHIFT);
    scene.recorder->clear();
    scene.clock+=0.031;
    scene.frame();
    scene.clock+=0.031;
    scene.frame();
    REQUIRE(scene.recorder->count(RawKeyAction::Repeat) == 2);
    CHECK(scene.recorder->raw.back().mods == 0);

    // released: no more
    scene.glfwKey(GLFW_KEY_UP, GLFW_RELEASE, 0);
    scene.recorder->clear();
    scene.clock+=1.0;
    scene.frame();
    CHECK(scene.recorder->raw.empty());
    CHECK(scene.canvas->nextWorkTime() == controls::Canvas::NoWork);
}

TEST_CASE("Raw key path: a release goes to its press's control, and only the focus repeats")
{
    Scene scene;

    scene.glfwKey(GLFW_KEY_F5, GLFW_PRESS);
    scene.other->focus();
    scene.recorder->clear();

    // the press's control has lost the focus: no repeat for either
    scene.clock+=1.0;
    scene.frame();
    CHECK(scene.recorder->raw.empty());
    CHECK(scene.other->raw.empty());

    // the release is still the press's
    scene.glfwKey(GLFW_KEY_F5, GLFW_RELEASE);
    REQUIRE(scene.recorder->raw.size() == 1);
    CHECK(scene.recorder->raw[0].key == rawkeys::F5);
    CHECK((scene.recorder->raw[0].action == RawKeyAction::Release));
    CHECK(scene.other->raw.empty());

    // a deleted control's release goes nowhere
    scene.glfwKey(GLFW_KEY_F6, GLFW_PRESS);
    REQUIRE(scene.other->raw.size() == 1);
    RawRecorder *gone=scene.other;
    scene.other=nullptr;
    delete gone;
    scene.recorder->focus();
    scene.recorder->clear();
    CHECK(scene.glfwKey(GLFW_KEY_F6, GLFW_RELEASE));
    CHECK(scene.recorder->raw.empty());
    CHECK(!input::isRawKeyDown(rawkeys::F6));
}

TEST_CASE("Raw key path: Ctrl+C, Ctrl+Shift+C, Alt+x and F1 run no accelerator, and a chord types nothing")
{
    Scene scene;
    Counter ctrlC, ctrlShiftC, ctrlL;

    scene.canvas->addAccelerator("CTRL+C", &Counter::count, &ctrlC);
    scene.canvas->addAccelerator("CTRL+SHIFT+C", &Counter::count, &ctrlShiftC);
    scene.canvas->addAccelerator("CTRL+L", &Counter::count, &ctrlL);

    scene.chord(GLFW_KEY_C, GLFW_MOD_CONTROL);
    scene.chord(GLFW_KEY_C, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT);
    // emscripten-glfw sends Ctrl+letter's letter as a char too
    scene.glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, 0);
    scene.glfwKey(GLFW_KEY_L, GLFW_PRESS, GLFW_MOD_CONTROL);
    scene.glfw.processCharEvent('l');
    scene.glfwKey(GLFW_KEY_L, GLFW_RELEASE, GLFW_MOD_CONTROL);
    scene.glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, GLFW_MOD_CONTROL);

    CHECK(ctrlC.calls == 0);
    CHECK(ctrlShiftC.calls == 0);
    CHECK(ctrlL.calls == 0);

    const std::vector<RawKeyEvent> c=Scene::of(scene.recorder->raw, rawkeys::C);
    REQUIRE(c.size() == 4);
    CHECK(c[0].mods == rawkeys::ModControl);
    CHECK(c[2].mods == (rawkeys::ModControl | rawkeys::ModShift));
    REQUIRE(Scene::of(scene.recorder->raw, rawkeys::L).size() == 2);

    // Alt+x: GLFW types x as the key goes down, and its OS repeats type x
    // again while it is held; the chord's character is the control's key
    scene.glfwKey(GLFW_KEY_LEFT_ALT, GLFW_PRESS, 0);
    scene.glfwKey(GLFW_KEY_X, GLFW_PRESS, GLFW_MOD_ALT);
    CHECK(scene.glfw.processCharEvent('x'));
    scene.glfwKey(GLFW_KEY_X, GLFW_REPEAT, GLFW_MOD_ALT);
    scene.glfw.processCharEvent('x');
    scene.glfwKey(GLFW_KEY_X, GLFW_RELEASE, GLFW_MOD_ALT);
    scene.glfwKey(GLFW_KEY_LEFT_ALT, GLFW_RELEASE, GLFW_MOD_ALT);

    const std::vector<RawKeyEvent> x=Scene::of(scene.recorder->raw, rawkeys::X);
    REQUIRE(x.size() == 2);
    CHECK(x[0].mods == rawkeys::ModAlt);
    CHECK(scene.recorder->chars.empty());

    // F1
    scene.chord(GLFW_KEY_F1, 0);
    REQUIRE(Scene::of(scene.recorder->raw, rawkeys::F1).size() == 2);

    // a plain key's character still comes as text, after its raw press
    scene.recorder->clear();
    scene.glfwKey(GLFW_KEY_Y, GLFW_PRESS, 0);
    scene.glfw.processCharEvent('y');
    scene.glfwKey(GLFW_KEY_Y, GLFW_RELEASE, 0);
    REQUIRE(scene.recorder->raw.size() == 2);
    CHECK(scene.recorder->raw[0].key == rawkeys::Y);
    REQUIRE(scene.recorder->chars.size() == 1);
    CHECK(scene.recorder->chars[0] == 'y');
    CHECK(scene.recorder->keyPresses.empty());
}

TEST_CASE("Raw key path: a key the control gives back goes the usual way")
{
    Scene scene;
    Counter palette;

    scene.canvas->addAccelerator("CTRL+SHIFT+P", &Counter::count, &palette);
    scene.recorder->filter=[](const RawKeyEvent &event)
    {
        if(event.key == rawkeys::P && event.mods == (rawkeys::ModControl | rawkeys::ModShift))
            return false;
        return event.key != rawkeys::Left;
    };

    scene.chord(GLFW_KEY_P, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT);
    CHECK(palette.calls == 1);
    // offered, given back: no release comes for it
    CHECK(Scene::of(scene.recorder->raw, rawkeys::P).size() == 1);

    scene.recorder->clear();
    scene.chord(GLFW_KEY_LEFT, 0);
    REQUIRE(scene.recorder->keyPresses.size() == 1);
    CHECK(scene.recorder->keyPresses[0] == keys::Left);
    CHECK(Scene::of(scene.recorder->raw, rawkeys::Left).size() == 1);

    // one it keeps takes no accelerator
    scene.chord(GLFW_KEY_P, GLFW_MOD_CONTROL);
    CHECK(palette.calls == 1);
}

TEST_CASE("Raw key path: a control that does not ask gets its keys as before")
{
    Scene scene;
    Counter ctrlC;

    scene.recorder->wants=false;
    scene.canvas->addAccelerator("CTRL+C", &Counter::count, &ctrlC);

    scene.chord(GLFW_KEY_C, GLFW_MOD_CONTROL);
    CHECK(ctrlC.calls == 1);

    scene.recorder->keyPresses.clear();
    scene.chord(GLFW_KEY_LEFT, 0);
    scene.chord(GLFW_KEY_F1, 0);
    REQUIRE(scene.recorder->keyPresses.size() == 1);
    CHECK(scene.recorder->keyPresses[0] == keys::Left);

    // Alt+x types x, as it always has
    scene.glfwKey(GLFW_KEY_LEFT_ALT, GLFW_PRESS, 0);
    scene.glfwKey(GLFW_KEY_X, GLFW_PRESS, GLFW_MOD_ALT);
    scene.glfw.processCharEvent('x');
    scene.glfwKey(GLFW_KEY_X, GLFW_RELEASE, GLFW_MOD_ALT);
    scene.glfwKey(GLFW_KEY_LEFT_ALT, GLFW_RELEASE, GLFW_MOD_ALT);
    REQUIRE(scene.recorder->chars.size() == 1);
    CHECK(scene.recorder->chars[0] == 'x');

    CHECK(scene.recorder->raw.empty());
    CHECK(!scene.canvas->inputRawKey(rawkeys::F2, 0, true));
}

TEST_CASE("Raw key path: a capture, a hidden control, a modal and the shown popup's Escape")
{
    SUBCASE("an input capture gets its keys as keys::")
    {
        Scene scene;
        Capture capture;

        scene.canvas->setInputCapture(&capture);
        scene.chord(GLFW_KEY_LEFT, 0);
        scene.chord(GLFW_KEY_F1, 0);
        scene.canvas->setInputCapture(nullptr);
        CHECK(scene.recorder->raw.empty());
        CHECK(scene.recorder->keyPresses.empty());
        const std::pair<int, bool> leftDown(keys::Left, true), leftUp(keys::Left, false);
        CHECK(std::count(capture.keys.begin(), capture.keys.end(), leftDown) == 1);
        CHECK(std::count(capture.keys.begin(), capture.keys.end(), leftUp) == 1);
    }

    SUBCASE("a hidden control")
    {
        Scene scene;

        scene.recorder->hide();
        CHECK(!scene.canvas->inputRawKey(rawkeys::F2, 0, true));
        CHECK(scene.recorder->raw.empty());
    }

    SUBCASE("a control outside the top modal")
    {
        Scene scene;
        auto *window=scene.canvas->newChild<controls::WindowControl>();

        window->setBounds(150, 10, 200, 150);
        scene.frame();
        // the focus stays outside, as a modal pushed over a focused control
        // that it does not take leaves it
        scene.canvas->pushModal(window);
        scene.recorder->clear();
        KeyboardFocus=scene.recorder;
        CHECK(!scene.canvas->inputRawKey(rawkeys::F2, 0, true));
        CHECK(scene.recorder->raw.empty());
        KeyboardFocus=nullptr;
        scene.canvas->popModal(window);
    }

    SUBCASE("Escape with the shown popup")
    {
        Scene scene;
        auto *anchor=scene.canvas->newChild<controls::Button>();

        anchor->setBounds(200, 10, 60, 20);
        controls::Popup *popup=anchor->createPopup();
        auto *inside=popup->newChild<RawRecorder>();

        inside->setBounds(0, 0, 60, 20);
        scene.frame();

        // the focus outside it: the canvas closes the popup, the control
        // gets nothing
        popup->open(anchor);
        scene.frame();
        REQUIRE(scene.canvas->shownPopup() == popup);
        scene.recorder->focus();
        scene.recorder->clear();
        scene.chord(GLFW_KEY_ESCAPE, 0);
        CHECK(scene.canvas->shownPopup() == nullptr);
        CHECK(scene.recorder->raw.empty());

        // the focus inside it: the control is offered it first
        popup->open(anchor);
        scene.frame();
        inside->focus();
        REQUIRE(KeyboardFocus == inside);
        scene.chord(GLFW_KEY_ESCAPE, 0);
        CHECK(scene.canvas->shownPopup() == popup);
        CHECK(Scene::of(inside->raw, rawkeys::Escape).size() == 2);
    }
}

TEST_CASE("Raw key path: the window losing its focus releases the raw keys held")
{
    Scene scene;

    scene.glfwKey(GLFW_KEY_INSERT, GLFW_PRESS, 0);
    scene.glfwKey(GLFW_KEY_KP_5, GLFW_PRESS, 0);
    scene.recorder->clear();
    scene.glfw.processFocus(false);

    CHECK(scene.recorder->count(RawKeyAction::Release) == 2);
    CHECK(!input::isRawKeyDown(rawkeys::Insert));
    CHECK(!input::isRawKeyDown(rawkeys::Kp5));
}

TEST_CASE("Raw key path: the modifiers held are the keyboard's, Ctrl with Alt and Super included")
{
    Scene scene;

    // Ctrl+Alt+Up: gweni::keys lets Control go under Alt (the AltGr rule),
    // the raw path keeps both, and Super, for the press and its repeats
    scene.glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, 0);
    scene.glfwKey(GLFW_KEY_LEFT_ALT, GLFW_PRESS, GLFW_MOD_CONTROL);
    scene.glfwKey(GLFW_KEY_LEFT_SUPER, GLFW_PRESS, GLFW_MOD_CONTROL|GLFW_MOD_ALT);
    const int all=rawkeys::ModControl|rawkeys::ModAlt|rawkeys::ModSuper;
    CHECK(input::heldRawModifiers() == all);

    scene.glfwKey(GLFW_KEY_UP, GLFW_PRESS, GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SUPER);
    scene.recorder->clear();
    scene.clock+=0.31;
    scene.frame();
    REQUIRE(scene.recorder->raw.size() == 1);
    CHECK((scene.recorder->raw[0].action == RawKeyAction::Repeat));
    CHECK(scene.recorder->raw[0].mods == all);

    // one side let go while the other is held keeps the bit
    scene.glfwKey(GLFW_KEY_RIGHT_ALT, GLFW_PRESS, GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SUPER);
    scene.glfwKey(GLFW_KEY_LEFT_ALT, GLFW_RELEASE, GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SUPER);
    CHECK(input::heldRawModifiers() == all);
    scene.glfwKey(GLFW_KEY_RIGHT_ALT, GLFW_RELEASE, GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SUPER);
    CHECK(input::heldRawModifiers() == (rawkeys::ModControl|rawkeys::ModSuper));

    scene.glfwKey(GLFW_KEY_UP, GLFW_RELEASE, GLFW_MOD_CONTROL|GLFW_MOD_SUPER);
    scene.glfwKey(GLFW_KEY_LEFT_SUPER, GLFW_RELEASE, GLFW_MOD_CONTROL|GLFW_MOD_SUPER);
    scene.glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, GLFW_MOD_CONTROL);
    CHECK(input::heldRawModifiers() == 0);
}

TEST_CASE("Raw key path: a modifier held stays held when the focus moves")
{
    Scene scene;

    scene.other->focus();
    scene.glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, 0);
    scene.recorder->focus();
    scene.frame();
    CHECK(input::heldRawModifiers() == rawkeys::ModShift);

    // and a key pressed now repeats with it
    scene.glfwKey(GLFW_KEY_DOWN, GLFW_PRESS, GLFW_MOD_SHIFT);
    scene.recorder->clear();
    scene.clock+=0.31;
    scene.frame();
    REQUIRE(scene.recorder->raw.size() == 1);
    CHECK(scene.recorder->raw[0].mods == rawkeys::ModShift);

    // the window losing its focus lets it go
    scene.glfw.processFocus(false);
    CHECK(input::heldRawModifiers() == 0);
}

TEST_CASE("Raw key path: a press not offered ends a hold whose release was lost")
{
    Scene scene;

    // the release of the recorder's Backspace is lost
    scene.glfwKey(GLFW_KEY_BACKSPACE, GLFW_PRESS);
    REQUIRE(input::isRawKeyDown(rawkeys::Backspace));

    // pressed and let go again over a control that does not ask
    scene.other->wants=false;
    scene.other->focus();
    scene.glfwKey(GLFW_KEY_BACKSPACE, GLFW_PRESS);
    scene.glfwKey(GLFW_KEY_BACKSPACE, GLFW_RELEASE);
    CHECK(!input::isRawKeyDown(rawkeys::Backspace));

    // the recorder focused again gets no repeat
    scene.recorder->focus();
    scene.recorder->clear();
    scene.clock+=1.0;
    scene.frame();
    scene.clock+=1.0;
    scene.frame();
    CHECK(scene.recorder->raw.empty());
    CHECK(scene.canvas->nextWorkTime() == controls::Canvas::NoWork);
}

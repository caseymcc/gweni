/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::KeyBindingEditor's capture rules, on a real Canvas with the
 *  (un-init()'d) textured skin on a StubRenderer, driven through
 *  input::GLFW3 as a window's key and button callbacks drive it:
 *  - a click, Return or Space starts a capture: the field shows CaptureText
 *    and asks for raw keys; modifier presses alone complete nothing, and the
 *    first other key completes it with the modifiers held (Ctrl+Shift+P, F5,
 *    Backspace itself), shown by name, running none of the canvas's
 *    accelerators and typing nothing;
 *  - a completed capture of another binding fires onBindingChanged once and
 *    one discrete onEdit (Begin, Update, Commit); one of the binding it holds
 *    fires nothing, and one (or a clear) onBindingChanged turns back with
 *    setBinding() reports no onEdit;
 *  - disabled mid-capture, the capture ends: the next key binds nothing;
 *  - Escape and a lost focus cancel it, the binding and its text as before,
 *    firing nothing;
 *  - outside a capture Backspace and Delete clear to None, one edit each, and
 *    on None they do nothing; typed characters change nothing;
 *  - the mouse completes a capture only with setCaptureMouse(true): the
 *    middle and right buttons (takesRightPress() while it captures, so no
 *    context menu), and the left one with a modifier, a plain left press
 *    keeping it capturing;
 *  - the conflict check's message is on the validation line after a user's
 *    change and after setBinding(), cleared when the binding no longer
 *    conflicts, and setBinding() fires nothing;
 *  - asValueEditor(): valueText() is toText(), setValueText() parses and
 *    fires no onEdit or onBindingChanged, Ctrl+C copies it, Ctrl+V of a
 *    binding's text is one discrete edit with onBindingChanged, and text that
 *    is no binding changes nothing;
 *  - read-only, a click, Return and Space start no capture and Backspace
 *    clears nothing, while Ctrl+C still copies; mixed, the field shows the
 *    dash and has no valueText(), a cancelled capture leaves it mixed and a
 *    completed one or a clear gives it its value in one discrete edit;
 *    inherited, the box's own editor is inherited (its TextBoxInheritedText
 *    look).
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/keyBindingEditor.h>
#include <gweni/controls/menu.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;
using controls::EditPhase;
using controls::KeyBindingEditor;

namespace
{

struct Recorder: public event::Handler
{
    void changed(event::Info) { ++changes; }
    void edit(event::Info info) { phases.push_back(static_cast<EditPhase>(info.integer)); }
    void accel(event::Info) { ++accels; }

    int changes=0;
    int accels=0;
    std::vector<EditPhase> phases;
};

const std::vector<EditPhase> Discrete={EditPhase::Begin, EditPhase::Update, EditPhase::Commit};

struct Scene
{
    test::StubRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    KeyBindingEditor *field=nullptr;
    controls::Button *other=nullptr;
    input::GLFW3 glfw;
    Recorder recorder;

    static double &clock()
    {
        static double now=9000.0;
        return now;
    }

    Scene()
    {
        input::resetPointerState();
        clock()+=100.0;
        platform::setTimeSource([]() { return clock(); });
        platform::setClipboardText("");

        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
        glfw.initialize(canvas);
        // the accelerator a capture of Ctrl+Shift+P must not reach
        canvas->addAccelerator("Ctrl + Shift + P", &Recorder::accel, &recorder);

        field=canvas->newChild<KeyBindingEditor>();
        field->setBounds(20, 20, 200, 20);
        field->onBindingChanged.add(&recorder, &Recorder::changed);
        field->asValueEditor()->onEdit.add(&recorder, &Recorder::edit);
        other=canvas->newChild<controls::Button>();
        other->setBounds(20, 200, 80, 20);
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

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

    void key(int key, int action, int mods=0)
    {
        glfw.processKeyEvent(input::GLFW3::KeyEvent{key, 0, action, mods});
    }

    // as a keyboard sends it: the modifiers down, the key down and up with
    // their bits, the modifiers up
    void chord(int code, int mods=0)
    {
        int held=0;

        if(mods & GLFW_MOD_CONTROL)
            key(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, held|=GLFW_MOD_CONTROL);
        if(mods & GLFW_MOD_SHIFT)
            key(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, held|=GLFW_MOD_SHIFT);
        if(mods & GLFW_MOD_ALT)
            key(GLFW_KEY_LEFT_ALT, GLFW_PRESS, held|=GLFW_MOD_ALT);

        key(code, GLFW_PRESS, mods);
        key(code, GLFW_RELEASE, mods);

        if(mods & GLFW_MOD_ALT)
            key(GLFW_KEY_LEFT_ALT, GLFW_RELEASE, held&=~GLFW_MOD_ALT);
        if(mods & GLFW_MOD_SHIFT)
            key(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE, held&=~GLFW_MOD_SHIFT);
        if(mods & GLFW_MOD_CONTROL)
            key(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, held&=~GLFW_MOD_CONTROL);
        frame();
    }

    // every press a second after the last: none is a double-click
    void click(controls::Base *on, int button=GLFW_MOUSE_BUTTON_LEFT, int mods=0)
    {
        const Point at=on->localPosToCanvas();

        clock()+=1.0;
        canvas->inputMouseMoved(at.x+on->getWidth()/2, at.y+on->getHeight()/2, 0, 0);
        glfw.processMouseButtons(button, GLFW_PRESS, mods);
        glfw.processMouseButtons(button, GLFW_RELEASE, mods);
        frame();
    }

    void startByClick()
    {
        click(field);
        REQUIRE(field->isCapturing());
    }

    void clearRecord()
    {
        recorder.changes=0;
        recorder.phases.clear();
    }
};

String clipboardAfterCopy(Scene &scene)
{
    platform::setClipboardText("");
    scene.chord(GLFW_KEY_C, GLFW_MOD_CONTROL);
    return platform::getClipboardText();
}

}//namespace

TEST_CASE("KeyBindingEditor: a click starts a capture and the first key that is no modifier completes it")
{
    Scene scene;

    CHECK(scene.field->getText() == "None");
    CHECK(!scene.field->wantsRawKeys());

    scene.startByClick();
    CHECK(scene.field->getText() == KeyBindingEditor::CaptureText);
    CHECK(scene.field->wantsRawKeys());
    CHECK(scene.field->isFocussed());

    // the modifiers alone complete nothing
    scene.key(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, GLFW_MOD_CONTROL);
    scene.key(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, GLFW_MOD_CONTROL|GLFW_MOD_SHIFT);
    CHECK(scene.field->isCapturing());
    scene.key(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE, GLFW_MOD_CONTROL);
    scene.key(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, 0);
    CHECK(scene.field->isCapturing());
    CHECK(scene.recorder.phases.empty());

    scene.chord(GLFW_KEY_P, GLFW_MOD_CONTROL|GLFW_MOD_SHIFT);
    CHECK(!scene.field->isCapturing());
    CHECK(!scene.field->wantsRawKeys());
    CHECK((scene.field->getBinding() == KeyBinding::ofKey(rawkeys::P, rawkeys::ModControl|rawkeys::ModShift)));
    CHECK(scene.field->getText() == "Ctrl+Shift+P");
    CHECK(scene.recorder.changes == 1);
    CHECK(scene.recorder.phases == Discrete);
    CHECK(scene.recorder.accels == 0);
    CHECK(scene.field->isFocussed());
}

TEST_CASE("KeyBindingEditor: Return and Space start a capture, which takes F5, Backspace and Return")
{
    Scene scene;

    scene.field->focus();
    scene.chord(GLFW_KEY_ENTER);
    REQUIRE(scene.field->isCapturing());
    scene.chord(GLFW_KEY_F5);
    CHECK(scene.field->getText() == "F5");

    scene.chord(GLFW_KEY_SPACE);
    // the space Space types is no edit of the field
    scene.glfw.processCharEvent(' ');
    REQUIRE(scene.field->isCapturing());
    CHECK(scene.field->getText() == KeyBindingEditor::CaptureText);
    scene.chord(GLFW_KEY_BACKSPACE);
    CHECK((scene.field->getBinding() == KeyBinding::ofKey(rawkeys::Backspace)));

    scene.chord(GLFW_KEY_ENTER);
    REQUIRE(scene.field->isCapturing());
    scene.chord(GLFW_KEY_ENTER, GLFW_MOD_ALT);
    CHECK(scene.field->getText() == "Alt+Return");
    CHECK(scene.recorder.changes == 3);
    CHECK(scene.field->isFocussed());
}

TEST_CASE("KeyBindingEditor: a capture of the binding it holds changes nothing")
{
    Scene scene;

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::F5));
    scene.startByClick();
    scene.chord(GLFW_KEY_F5);
    CHECK(!scene.field->isCapturing());
    CHECK(scene.field->getText() == "F5");
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: a capture or a clear onBindingChanged turns back is no edit")
{
    // the app refusing the change from its handler
    struct Refuse: public event::Handler
    {
        KeyBinding keep;
        void changed(event::Info info)
        {
            static_cast<KeyBindingEditor *>(info.controlCaller)->setBinding(keep);
        }
    } refuse;

    Scene scene;

    refuse.keep=KeyBinding::ofKey(rawkeys::F5);
    scene.field->setBinding(refuse.keep);
    scene.field->onBindingChanged.add(&refuse, &Refuse::changed);

    scene.startByClick();
    scene.chord(GLFW_KEY_F6);
    CHECK(scene.field->getText() == "F5");
    CHECK(scene.recorder.changes == 1);
    CHECK(scene.recorder.phases.empty());

    scene.chord(GLFW_KEY_BACKSPACE);
    CHECK(scene.field->getText() == "F5");
    CHECK(scene.recorder.changes == 2);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: disabled mid-capture, the capture ends and no key binds")
{
    Scene scene;

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::F5));
    scene.startByClick();
    scene.field->setDisabled(true);
    scene.frame();
    CHECK(!scene.field->isCapturing());
    CHECK(!scene.field->wantsRawKeys());
    CHECK(scene.field->getText() == "F5");

    scene.chord(GLFW_KEY_F6);
    scene.chord(GLFW_KEY_BACKSPACE);
    CHECK(scene.field->getText() == "F5");
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: Escape and a lost focus cancel a capture")
{
    Scene scene;

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::S, rawkeys::ModControl));
    scene.startByClick();
    scene.chord(GLFW_KEY_ESCAPE);
    CHECK(!scene.field->isCapturing());
    CHECK(scene.field->getText() == "Ctrl+S");
    CHECK((scene.field->getBinding() == KeyBinding::ofKey(rawkeys::S, rawkeys::ModControl)));
    CHECK(scene.field->isFocussed());

    scene.startByClick();
    scene.click(scene.other);
    CHECK(!scene.field->isFocussed());
    CHECK(!scene.field->isCapturing());
    CHECK(scene.field->getText() == "Ctrl+S");

    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: Backspace and Delete outside a capture clear the binding")
{
    Scene scene;

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::F5));
    scene.field->focus();
    scene.chord(GLFW_KEY_BACKSPACE);
    CHECK(scene.field->getBinding().isNone());
    CHECK(scene.field->getText() == "None");
    CHECK(scene.recorder.changes == 1);
    CHECK(scene.recorder.phases == Discrete);

    // nothing to clear
    scene.clearRecord();
    scene.chord(GLFW_KEY_DELETE);
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::F6));
    scene.chord(GLFW_KEY_DELETE);
    CHECK(scene.field->getBinding().isNone());
    CHECK(scene.recorder.changes == 1);

    // typing is no edit
    scene.glfw.processCharEvent('x');
    scene.frame();
    CHECK(scene.field->getText() == "None");
}

TEST_CASE("KeyBindingEditor: the mouse completes a capture only with setCaptureMouse")
{
    Scene scene;

    scene.startByClick();
    scene.click(scene.field, GLFW_MOUSE_BUTTON_MIDDLE);
    CHECK(scene.field->isCapturing());
    CHECK(!scene.field->takesRightPress());
    scene.chord(GLFW_KEY_ESCAPE);

    scene.field->setCaptureMouse(true);
    CHECK(!scene.field->takesRightPress());
    scene.startByClick();
    CHECK(scene.field->takesRightPress());
    scene.click(scene.field, GLFW_MOUSE_BUTTON_MIDDLE);
    CHECK(scene.field->getText() == "Middle mouse");
    CHECK(scene.recorder.changes == 1);
    CHECK(scene.recorder.phases == Discrete);

    // a menu of its own, which a capture's right press must not open
    scene.field->createContextMenu()->addItem("Copy");
    scene.startByClick();
    scene.click(scene.field, GLFW_MOUSE_BUTTON_RIGHT, GLFW_MOD_SHIFT);
    CHECK((scene.field->getBinding() == KeyBinding::ofMouse(KeyBinding::Mouse::Right, rawkeys::ModShift)));
    CHECK(scene.canvas->shownContextMenu() == nullptr);

    // a plain left press keeps capturing, one with a modifier completes it
    scene.startByClick();
    scene.click(scene.field);
    CHECK(scene.field->isCapturing());
    scene.click(scene.field, GLFW_MOUSE_BUTTON_LEFT, GLFW_MOD_CONTROL);
    CHECK(!scene.field->isCapturing());
    CHECK(scene.field->getText() == "Ctrl+Left mouse");
    CHECK(scene.recorder.changes == 3);
}

TEST_CASE("KeyBindingEditor: the conflict check's message is on the validation line")
{
    Scene scene;
    const KeyBinding taken=KeyBinding::ofKey(rawkeys::F5);

    scene.field->setConflictCheck([taken](const KeyBinding &binding) -> String {
        return (binding == taken)?String("F5 runs Build"):String();
    });
    CHECK(!scene.field->hasError());

    scene.startByClick();
    scene.chord(GLFW_KEY_F5);
    CHECK(scene.field->hasError());
    CHECK(scene.field->getError() == "F5 runs Build");
    CHECK((scene.field->getBinding() == taken));

    scene.startByClick();
    scene.chord(GLFW_KEY_F6);
    CHECK(!scene.field->hasError());

    // the app's set asks too, and fires nothing
    scene.clearRecord();
    scene.field->setBinding(taken);
    CHECK(scene.field->getError() == "F5 runs Build");
    scene.field->setBinding(KeyBinding());
    CHECK(!scene.field->hasError());
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: its value is the binding's text, copied and pasted")
{
    Scene scene;
    controls::ValueEditor *edits=scene.field->asValueEditor();

    REQUIRE(edits != nullptr);
    CHECK(edits->setValueText("ctrl+shift+p"));
    CHECK(scene.field->getText() == "Ctrl+Shift+P");
    CHECK(edits->valueText() == "Ctrl+Shift+P");
    CHECK(!edits->setValueText("Ctrl+Nothing"));
    CHECK(scene.field->getText() == "Ctrl+Shift+P");
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());

    scene.field->focus();
    CHECK(clipboardAfterCopy(scene) == "Ctrl+Shift+P");

    platform::setClipboardText("Middle mouse");
    scene.chord(GLFW_KEY_V, GLFW_MOD_CONTROL);
    CHECK((scene.field->getBinding() == KeyBinding::ofMouse(KeyBinding::Mouse::Middle)));
    CHECK(scene.recorder.changes == 1);
    CHECK(scene.recorder.phases == Discrete);

    scene.clearRecord();
    platform::setClipboardText("not a key");
    scene.chord(GLFW_KEY_V, GLFW_MOD_CONTROL);
    CHECK(scene.field->getText() == "Middle mouse");
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: read-only starts no capture and clears nothing, but copies")
{
    Scene scene;

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::F5));
    scene.field->asValueEditor()->setReadOnly(true);

    scene.click(scene.field);
    CHECK(scene.field->isFocussed());
    CHECK(!scene.field->isCapturing());
    scene.chord(GLFW_KEY_SPACE);
    scene.chord(GLFW_KEY_ENTER);
    CHECK(!scene.field->isCapturing());
    scene.chord(GLFW_KEY_BACKSPACE);
    CHECK(scene.field->getText() == "F5");
    CHECK(clipboardAfterCopy(scene) == "F5");

    // made read-only mid-capture, the capture ends
    scene.field->asValueEditor()->setReadOnly(false);
    scene.startByClick();
    scene.field->asValueEditor()->setReadOnly(true);
    CHECK(!scene.field->isCapturing());
    CHECK(scene.field->getText() == "F5");
    CHECK(scene.recorder.changes == 0);
    CHECK(scene.recorder.phases.empty());
}

TEST_CASE("KeyBindingEditor: mixed shows the dash until a capture or a clear gives it a value")
{
    Scene scene;
    controls::ValueEditor *edits=scene.field->asValueEditor();

    scene.field->setBinding(KeyBinding::ofKey(rawkeys::F5));
    edits->setMixed(true);
    CHECK(scene.field->getText() == controls::ValueEditor::MixedText);
    CHECK(edits->valueText().empty());

    scene.startByClick();
    CHECK(scene.field->getText() == KeyBindingEditor::CaptureText);
    scene.chord(GLFW_KEY_ESCAPE);
    CHECK(edits->isMixed());
    CHECK(scene.field->getText() == controls::ValueEditor::MixedText);

    // the binding beneath is captured again: still the user's value
    scene.startByClick();
    scene.chord(GLFW_KEY_F5);
    CHECK(!edits->isMixed());
    CHECK(scene.field->getText() == "F5");
    CHECK(scene.recorder.changes == 1);
    CHECK(scene.recorder.phases == Discrete);

    scene.clearRecord();
    scene.field->setBinding(KeyBinding());
    edits->setMixed(true);
    scene.chord(GLFW_KEY_BACKSPACE);
    CHECK(!edits->isMixed());
    CHECK(scene.field->getText() == "None");
    CHECK(scene.recorder.phases == Discrete);
}

TEST_CASE("KeyBindingEditor: inherited is the box's inherited look")
{
    Scene scene;
    controls::ValueEditor *box=scene.field->controls::TextBox::asValueEditor();

    CHECK(!box->isInherited());
    scene.field->asValueEditor()->setInherited(true);
    CHECK(box->isInherited());
    scene.field->asValueEditor()->setInherited(false);
    CHECK(!box->isInherited());
}

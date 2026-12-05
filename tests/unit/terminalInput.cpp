/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * controls::Terminal's keys and output flow (#948), through the canvas's raw
 * key path: Ctrl+C sends ^C whatever else is going on and Shift+Enter a CR;
 * the cursor keys follow DECCKM; typed text (an IME's commit too) goes out
 * as UTF-8, once; Alt+x is ESC x; Ctrl+Shift+V and Shift+Insert paste the
 * clipboard, bracketed under 2004; a chord that sends nothing and a key the
 * filter refuses are given back to the canvas; mode 1004's focus reports;
 * what the user sends brings a scrolled-up view back to the end;
 * Shift+PageUp scrolls the view and sends nothing; the alternate screen's
 * wheel is Up and Down with no mouse reporting; and output under mode 2026
 * is held undrawn until the mode is reset or its 1 s runs out.
 */
#include "terminalFixture.h"

#include <gweni/platforms/inputEvent.h>

using namespace test_terminal;

namespace
{

//! A key pressed and let go on the canvas with \p mods held; whether the
//! press was taken
bool press(Scene &scene, int key, int mods=0)
{
    scene.canvas->inputHeldModifiers(mods);

    const bool taken=scene.canvas->inputRawKey(key, mods, true);

    scene.canvas->inputRawKey(key, mods, false);
    scene.canvas->inputHeldModifiers(0);
    return taken;
}

std::string sent(Scene &scene)
{
    std::string all;

    for(const std::string &input : scene.inputs)
        all+=input;
    scene.inputs.clear();
    return all;
}

}//namespace

TEST_CASE("Terminal input: Ctrl+C is ^C, Shift+Enter a CR and the cursor keys follow DECCKM")
{
    Scene scene;

    scene.terminal->focus();
    scene.frame();
    scene.inputs.clear();

    CHECK(press(scene, rawkeys::C, rawkeys::ModControl));
    CHECK(sent(scene) == "\x03");
    CHECK(press(scene, rawkeys::Enter, rawkeys::ModShift));
    CHECK(sent(scene) == "\r");
    CHECK(press(scene, rawkeys::Up));
    CHECK(sent(scene) == "\x1b[A");
    scene.terminal->feed("\x1b[?1h");
    scene.inputs.clear();
    CHECK(press(scene, rawkeys::Up));
    CHECK(sent(scene) == "\x1bOA");
    CHECK(press(scene, rawkeys::F1));
    CHECK(sent(scene) == "\x1bOP");
    CHECK(press(scene, rawkeys::Tab));
    CHECK(sent(scene) == "\t");
    // Ctrl+Shift+- is ^_, read off the US layout's text
    CHECK(press(scene, rawkeys::Minus, rawkeys::ModControl | rawkeys::ModShift));
    CHECK(sent(scene) == "\x1f");
}

TEST_CASE("Terminal input: typed text goes out as UTF-8 once, Alt+x as ESC x")
{
    Scene scene;

    scene.terminal->focus();
    scene.frame();
    scene.inputs.clear();

    // a plain key: taken, its text from the characters it types
    CHECK(press(scene, rawkeys::A));
    CHECK(scene.inputs.empty());
    scene.canvas->inputCharacter('a');
    scene.canvas->inputCharacter(0xe9);
    scene.canvas->inputCharacter(0x65e5);
    CHECK(sent(scene) == "a\xc3\xa9\xe6\x97\xa5");

    CHECK(press(scene, rawkeys::X, rawkeys::ModAlt));
    CHECK(sent(scene) == "\x1bx");

    // an input method's commit
    scene.canvas->inputCompositionCommit("\xe6\x97\xa5\xe6\x9c\xac");
    CHECK(sent(scene) == "\xe6\x97\xa5\xe6\x9c\xac");
}

TEST_CASE("Terminal input: Ctrl+Shift+V and Shift+Insert paste, bracketed under 2004")
{
    Scene scene;

    scene.terminal->focus();
    scene.frame();
    scene.inputs.clear();
    platform::setClipboardText("one\ntwo");

    CHECK(press(scene, rawkeys::V, rawkeys::ModControl | rawkeys::ModShift));
    CHECK(sent(scene) == "one\rtwo");
    scene.terminal->feed("\x1b[?2004h");
    CHECK(press(scene, rawkeys::Insert, rawkeys::ModShift));
    CHECK(sent(scene) == "\x1b[200~one\rtwo\x1b[201~");
    platform::setClipboardText("");
}

TEST_CASE("Terminal input: a chord that sends nothing and a filtered key are given back")
{
    Scene scene;

    scene.terminal->focus();
    scene.frame();
    scene.inputs.clear();

    // Ctrl+Shift+P sends nothing: the canvas's to keep
    CHECK_FALSE(press(scene, rawkeys::P, rawkeys::ModControl | rawkeys::ModShift));
    CHECK(scene.inputs.empty());

    // the filter gives Ctrl+L up
    scene.terminal->setKeyFilter([](const RawKeyEvent &event)
        {
            return !(event.key == rawkeys::L && event.mods == rawkeys::ModControl);
        });
    CHECK_FALSE(press(scene, rawkeys::L, rawkeys::ModControl));
    CHECK(scene.inputs.empty());
    CHECK(press(scene, rawkeys::K, rawkeys::ModControl));
    CHECK(sent(scene) == "\x0b");
}

TEST_CASE("Terminal input: mode 1004 reports the focus")
{
    Scene scene;

    scene.terminal->focus();
    scene.terminal->unfocus();
    CHECK(scene.inputs.empty());

    scene.terminal->feed("\x1b[?1004h");
    scene.terminal->focus();
    CHECK(sent(scene) == "\x1b[I");
    scene.terminal->unfocus();
    CHECK(sent(scene) == "\x1b[O");
}

TEST_CASE("Terminal input: what the user sends brings the view back to the end, Shift+PageUp scrolls it")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    for(int i=0; i < 80; ++i)
        terminal->feed("line "+std::to_string(i)+"\r\n");
    terminal->focus();
    scene.frame();
    scene.frame();
    scene.inputs.clear();
    REQUIRE(terminal->isFollowing());

    // a page up: nothing sent, no longer following
    const int bottom=terminal->getVerticalScrollOffset();

    CHECK(press(scene, rawkeys::PageUp, rawkeys::ModShift));
    scene.frame();
    CHECK(scene.inputs.empty());
    CHECK_FALSE(terminal->isFollowing());
    CHECK(terminal->getVerticalScrollOffset() == bottom-(scene.rows()-1)*terminal->getLineHeight());

    // a typed character: back at the end
    scene.canvas->inputCharacter('q');
    scene.frame();
    CHECK(sent(scene) == "q");
    CHECK(terminal->isFollowing());
    CHECK(terminal->getVerticalScrollOffset() == bottom);
}

TEST_CASE("Terminal input: the alternate screen's wheel is the cursor keys with no mouse reporting")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->feed("\x1b[?1049h");
    scene.frame();
    scene.inputs.clear();

    CHECK(terminal->onMouseWheeled(60));
    CHECK(sent(scene) == "\x1b[A\x1b[A\x1b[A");
    terminal->feed("\x1b[?1h");
    scene.inputs.clear();
    CHECK(terminal->onMouseWheeled(-60));
    CHECK(sent(scene) == "\x1bOB\x1bOB\x1bOB");
    // a third of a notch: a line
    CHECK(terminal->onMouseWheeled(-20));
    CHECK(sent(scene) == "\x1bOB");

    // the normal screen scrolls its scrollback instead
    terminal->feed("\x1b[?1049l");
    scene.inputs.clear();
    terminal->onMouseWheeled(60);
    CHECK(scene.inputs.empty());
}

TEST_CASE("Terminal input: output under mode 2026 is held until the mode is reset or 1 s passes")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    TerminalRow *row=scene.screenRow(2);
    const size_t binds=terminal->getBindCount();

    terminal->feed("\x1b[?2026h\x1b[3;1Hheld");
    scene.frame();
    CHECK(terminal->isOutputHeld());
    CHECK(terminal->getBindCount() == binds);
    CHECK(trimmed(row->getText()) == "row 2");
    CHECK(scene.renderer.writtenTextIds().empty());
    CHECK(scene.renderer.writtenPrimitiveIds().empty());

    // the program's frame ends: drawn
    terminal->feed("\x1b[?2026l");
    scene.frame();
    CHECK_FALSE(terminal->isOutputHeld());
    CHECK(trimmed(row->getText()) == "held2");
    CHECK(terminal->getBindCount() == binds+1);

    // one that never ends: drawn once its second is up, and as it comes after
    terminal->feed("\x1b[?2026h\x1b[3;1Hstuck");
    scene.clock+=Terminal::SyncHoldSeconds-0.1;
    scene.frame();
    CHECK(trimmed(row->getText()) == "held2");
    scene.clock+=0.2;
    scene.frame();
    CHECK_FALSE(terminal->isOutputHeld());
    CHECK(trimmed(row->getText()) == "stuck");
    terminal->feed("\x1b[3;1Hafter");
    scene.frame();
    CHECK(trimmed(row->getText()) == "after");
}

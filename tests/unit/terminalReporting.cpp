/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * controls::Terminal's mouse reporting, OSC 8 links and input method (#948),
 * through the canvas: under mode 1000 with SGR (1006) a left, middle and
 * right press and release go to the program at the viewport's cell, select
 * nothing and open no menu, X10 encodes the same in bytes, 1002 reports a
 * drag's moves and 1003 the bare moves, the wheel is buttons 64 and 65 with
 * the modifiers held, and a Shift+press is the terminal's own (a
 * selection, the menu) again; the mouse over an OSC 8 link underlines its
 * cells, binding only the row holding it, with cursor::Finger, and a press
 * and release on it fire onLinkClicked with its URI while a drag over it
 * does not; and an input method's composition shows over the cursor's cells
 * with an underline at the overlay z+1, sends nothing until it is
 * committed (then its UTF-8) or cancelled, and platform::setTextInputRect()
 * is told the cursor's cell in device px while the terminal is focused and
 * let go when it is not. And the terminal leaves Base::updateCursor() (what
 * the canvas calls on the hovered control to show its mouse cursor) alone, so
 * the I-beam and a link's hand reach the platform.
 */
#include "terminalFixture.h"

#include <gweni/platforms/inputEvent.h>

using namespace test_terminal;

namespace
{

Point cellPoint(Scene &scene, int row, int column)
{
    Terminal *terminal=scene.terminal;
    const Rect viewport=terminal->getViewport();
    const size_t line=terminal->getEmulator().scrollbackLines()+static_cast<size_t>(row);
    const int y=viewport.y+static_cast<int>(line)*terminal->getLineHeight()-terminal->getVerticalScrollOffset()+7;

    return terminal->localPosToCanvas(Point(viewport.x+terminal->columnX(column)+3, y));
}

void moveTo(Scene &scene, Point at)
{
    scene.canvas->inputMouseMoved(at.x, at.y, 0, 0);
}

void button(Scene &scene, int which, bool down, int mods=0)
{
    scene.canvas->inputHeldModifiers(mods);
    scene.canvas->inputMouseButton(which, down);
    scene.canvas->inputHeldModifiers(0);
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

TEST_CASE("Terminal reporting: the buttons go to the program under 1000, SGR and X10, Shift keeps them")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();
    terminal->feed("\x1b[?1000h\x1b[?1006h");
    scene.inputs.clear();
    REQUIRE(terminal->isMouseReporting());

    // row 2, column 3: 1-based in the report
    moveTo(scene, cellPoint(scene, 2, 3));
    button(scene, 0, true);
    button(scene, 0, false);
    CHECK(sent(scene) == "\x1b[<0;4;3M\x1b[<0;4;3m");
    CHECK_FALSE(terminal->hasSelection());

    button(scene, 2, true);
    button(scene, 2, false);
    CHECK(sent(scene) == "\x1b[<1;4;3M\x1b[<1;4;3m");

    // the right press is the program's, and opens no menu
    button(scene, 1, true);
    button(scene, 1, false);
    scene.frame();
    CHECK(sent(scene) == "\x1b[<2;4;3M\x1b[<2;4;3m");
    CHECK(scene.canvas->shownContextMenu() == nullptr);

    // with Shift the terminal's own: the menu opens, nothing is sent
    scene.clock+=1.0;
    button(scene, 1, true, rawkeys::ModShift);
    button(scene, 1, false, rawkeys::ModShift);
    scene.frame();
    CHECK(scene.inputs.empty());
    CHECK(scene.canvas->shownContextMenu() != nullptr);
    scene.canvas->closeContextMenu();
    scene.frame();

    // X10's bytes: button, column and row each plus 32
    terminal->feed("\x1b[?1006l");
    scene.inputs.clear();
    scene.clock+=1.0;
    button(scene, 0, true);
    button(scene, 0, false);
    CHECK(sent(scene) == "\x1b[M $#\x1b[M#$#");
}

TEST_CASE("Terminal reporting: 1002 reports a drag's moves, 1003 bare moves, the wheel 64 and 65")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();
    terminal->feed("\x1b[?1002h\x1b[?1006h");
    scene.inputs.clear();

    // a bare move: nothing under 1002
    moveTo(scene, cellPoint(scene, 1, 1));
    CHECK(scene.inputs.empty());
    button(scene, 0, true);
    moveTo(scene, cellPoint(scene, 1, 2));
    // a move in the same cell is not reported again
    moveTo(scene, cellPoint(scene, 1, 2));
    button(scene, 0, false);
    CHECK(sent(scene) == "\x1b[<0;2;2M\x1b[<32;3;2M\x1b[<0;3;2m");

    terminal->feed("\x1b[?1003h");
    scene.inputs.clear();
    moveTo(scene, cellPoint(scene, 3, 5));
    CHECK(sent(scene) == "\x1b[<35;6;4M");

    // the wheel, a report a notch, Ctrl in its code
    CHECK(terminal->onMouseWheeled(60));
    CHECK(sent(scene) == "\x1b[<64;6;4M");
    scene.canvas->inputHeldModifiers(rawkeys::ModControl);
    CHECK(terminal->onMouseWheeled(-120));
    scene.canvas->inputHeldModifiers(0);
    CHECK(sent(scene) == "\x1b[<81;6;4M\x1b[<81;6;4M");
}

TEST_CASE("Terminal reporting: an OSC 8 link underlines on hover and a click fires onLinkClicked")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    std::vector<std::string> clicked;
    struct Clicks: event::Handler
    {
        std::vector<std::string> *urls=nullptr;
        void onLink(event::Info info) { urls->push_back(info.string); }
    } clicks;

    clicks.urls=&clicked;
    terminal->onLinkClicked.add(&clicks, &Clicks::onLink);
    scene.fill();
    terminal->feed("\x1b[3;1H\x1b]8;;https://example.com/a\x1b\\a link\x1b]8;;\x1b\\ after");
    scene.frame();

    TerminalRow *row=scene.screenRow(2);
    const size_t binds=terminal->getBindCount();

    CHECK(row->getRules().empty());
    REQUIRE(row->getLinks().size() == 1);

    moveTo(scene, cellPoint(scene, 2, 2));
    scene.frame();
    CHECK(terminal->getHoveredLink() == row->getLinks()[0]);
    CHECK(terminal->getCursor() == cursor::Finger);
    // that row alone bound again, its link's six cells underlined
    CHECK(terminal->getBindCount() == binds+1);
    REQUIRE(row->getRules().size() == 1);
    CHECK(row->getRules()[0].kind == controls::TerminalRule::Kind::Underline);
    CHECK(row->getRules()[0].column == 0);
    CHECK(row->getRules()[0].columns == 6);

    // off it
    moveTo(scene, cellPoint(scene, 2, 9));
    scene.frame();
    CHECK(terminal->getHoveredLink() == 0);
    CHECK(terminal->getCursor() == cursor::Beam);
    CHECK(row->getRules().empty());

    // a click on it
    moveTo(scene, cellPoint(scene, 2, 1));
    button(scene, 0, true);
    button(scene, 0, false);
    REQUIRE(clicked.size() == 1);
    CHECK(clicked[0] == "https://example.com/a");

    // a drag from it selects and clicks nothing
    scene.clock+=1.0;
    button(scene, 0, true);
    moveTo(scene, cellPoint(scene, 2, 4));
    button(scene, 0, false);
    CHECK(clicked.size() == 1);
    CHECK(terminal->hasSelection());
}

TEST_CASE("Terminal reporting: the I-beam and a link's hand reach the platform as the mouse moves")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    std::vector<unsigned char> shown;
    struct Restore
    {
        ~Restore() { platform::setCursorHandler(nullptr); }
    } restore;

    scene.fill();
    terminal->feed("\x1b[3;1H\x1b]8;;https://example.com/a\x1b\\a link\x1b]8;;\x1b\\ after");
    scene.frame();
    platform::setCursorHandler([&shown](unsigned char cursor) { shown.push_back(cursor); });

    // the canvas shows the hovered control's cursor after each move
    moveTo(scene, cellPoint(scene, 2, 9));
    REQUIRE_FALSE(shown.empty());
    CHECK(shown.back() == cursor::Beam);
    moveTo(scene, cellPoint(scene, 2, 2));
    CHECK(shown.back() == cursor::Finger);
    moveTo(scene, cellPoint(scene, 2, 9));
    CHECK(shown.back() == cursor::Beam);
}

TEST_CASE("Terminal reporting: an input method composes over the cursor and sends only its commit")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    std::vector<std::pair<bool, Rect>> told;
    // the platform's own given back however the case ends
    struct Restore
    {
        ~Restore() { platform::setTextInputHandler(nullptr); }
    } restore;

    platform::setTextInputHandler([&told](bool active, const Rect &rect, platform::TextInputKind)
        {
            told.push_back({active, rect});
        });
    terminal->feed("\x1b[2;3H");
    terminal->focus();
    scene.frame();
    scene.inputs.clear();

    // told the cursor's cell, in device px
    REQUIRE_FALSE(told.empty());
    CHECK(told.back().first);

    const Rect cell=terminal->getCursorLook().rect;

    CHECK((told.back().second == terminal->localRectToDevice(cell)));

    scene.canvas->inputCompositionUpdate("\xe6\x97\xa5\xe6\x9c\xac", 6);
    scene.frame();
    CHECK(scene.inputs.empty());
    CHECK(terminal->getComposition() == "\xe6\x97\xa5\xe6\x9c\xac");

    const controls::TerminalCursorLook &look=terminal->getCursorLook();

    CHECK(look.composing);
    CHECK(look.glyph == "\xe6\x97\xa5\xe6\x9c\xac");
    // two wide characters: four cells from the cursor's
    CHECK(look.rect.x == cell.x);
    CHECK(look.rect.w == terminal->columnX(2+4)-terminal->columnX(2));

    // its underline at the overlay z+1, along its bottom
    bool underlined=false;

    for(const auto &icon : scene.renderer.icons)
    {
        if(icon.second.z == terminal->getOverlayZIndex()+1)
        {
            underlined=true;
            CHECK(icon.second.rect.w == look.rect.w);
        }
    }
    CHECK(underlined);

    scene.canvas->inputCompositionCommit("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e");
    scene.frame();
    CHECK(sent(scene) == "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e");
    CHECK_FALSE(terminal->getCursorLook().composing);

    scene.canvas->inputCompositionUpdate("x", 1);
    scene.canvas->inputCompositionCancel();
    scene.frame();
    CHECK(scene.inputs.empty());
    CHECK_FALSE(terminal->getCursorLook().composing);

    // the focus gone: the platform's text input let go
    terminal->unfocus();
    REQUIRE_FALSE(told.empty());
    CHECK_FALSE(told.back().first);
}

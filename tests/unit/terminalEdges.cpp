/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * controls::Terminal at the edges of its state (#948's review): under a
 * mode 2026 hold whose output shrank the emulator's lines (ED 3, a clear)
 * while the list keeps its old count, a mouse move, a word's and a line's
 * click, selectAll() and getSelectedText() read no line past the emulator's;
 * a selection on a scrolled-up view stays drawn on the row showing its line
 * as the cap trims a line under it (the rows' own begin and end, not the
 * text); a left release lets go of the mouse when a buffer switch ended the
 * drag's selection, and when reporting was turned off since the press it
 * reported; a report off the grid (past its right and bottom edges, in the
 * inset left of column 0) is clamped to the grid's edge cells as xterm.js's
 * getCoords clamps it, so a drag let go outside is a release; and a change
 * of the drawn colours (setPalette()'s default foreground and selection,
 * OSC 10 and OSC 11) draws every row and the background again.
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

//! The text ids of a control's skin Control
std::set<size_t> textIds(Scene &scene, const controls::Base *control)
{
    std::set<size_t> primitives;
    std::set<size_t> texts;

    scene.ids(control, primitives, texts);
    return texts;
}

bool sameColor(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

}//namespace

TEST_CASE("Terminal edges: a 2026 hold that shrank the lines reads none past the emulator's")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    for(int i=0; i < 300; ++i)
        terminal->feed("L"+std::to_string(i)+"\r\n");
    scene.frame();
    scene.frame();

    // held: ED 3 drops the scrollback, the list keeps its count
    terminal->feed("\x1b[?2026h\x1b[3J\x1b[H\x1b[2J");
    scene.frame();

    const terminal::Emulator &emulator=terminal->getEmulator();
    const size_t lines=emulator.scrollbackLines()+static_cast<size_t>(emulator.rows());

    REQUIRE(terminal->getItemCount() > lines);

    // the viewport is at the list's end, past the emulator's lines
    const Rect viewport=terminal->getViewport();
    const Point middle=terminal->localPosToCanvas(Point(viewport.x+viewport.w/2, viewport.y+viewport.h/2));

    moveTo(scene, middle);
    // a word's and a line's click there
    button(scene, 0, true);
    button(scene, 0, false);
    button(scene, 0, true);
    button(scene, 0, false);
    button(scene, 0, true);
    button(scene, 0, false);
    scene.clock+=1.0;
    terminal->selectAll();
    CHECK(terminal->getSelectedText().size() < 4096);

    // the hold's end gives the list the emulator's count
    terminal->feed("\x1b[?2026l");
    scene.frame();
    CHECK(terminal->getItemCount() == lines);
}

TEST_CASE("Terminal edges: a scrolled-up selection stays on its line's row as the cap trims")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->setScrollbackLines(50);
    for(int i=0; i < 80; ++i)
        terminal->feed("line "+std::to_string(i)+"\r\n");
    scene.frame();

    // scrolled up: the rows stay on their lines as output comes
    terminal->setFollowing(false);
    terminal->setVerticalScrollOffset(20*terminal->getLineHeight());
    scene.frame();
    scene.frame();

    const size_t line=25;
    auto *selected=gweni_cast<TerminalRow>(terminal->rowForItem(line));

    REQUIRE(selected != nullptr);

    const std::string text=trimmed(selected->getText());

    terminal->select(line, 0, line, 7);
    scene.frame();

    // one line at the cap: every line moves up one
    terminal->feed("line 80\r\n");
    scene.frame();
    REQUIRE(terminal->getSelectedText() == text);

    for(size_t item=line-6; item <= line+6; ++item)
    {
        auto *row=gweni_cast<TerminalRow>(terminal->rowForItem(item));

        if(!row)
            continue;
        CAPTURE(item);
        if(item == line-1)
        {
            CHECK(trimmed(row->getText()) == text);
            CHECK(row->getSelectionBegin() == 0);
            CHECK(row->getSelectionEnd() == 7);
        }
        else
            CHECK(row->getSelectionEnd() == row->getSelectionBegin());
    }
}

TEST_CASE("Terminal edges: a release lets go of the mouse when the drag's selection or report has ended")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    // a drag whose selection a buffer switch ends
    moveTo(scene, cellPoint(scene, 1, 1));
    button(scene, 0, true);
    moveTo(scene, cellPoint(scene, 1, 5));
    REQUIRE(gweni::MouseFocus == terminal);
    terminal->feed("\x1b[?1049h");
    button(scene, 0, false);
    CHECK(gweni::MouseFocus == nullptr);
    scene.clock+=1.0;

    // a reported press, reporting turned off before its release
    terminal->feed("\x1b[?1000h");
    button(scene, 0, true);
    REQUIRE(gweni::MouseFocus == terminal);
    terminal->feed("\x1b[?1000l");
    button(scene, 0, false);
    CHECK(gweni::MouseFocus == nullptr);
}

TEST_CASE("Terminal edges: a report off the grid is clamped to its edge cells")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();
    terminal->feed("\x1b[?1002h\x1b[?1006h");
    scene.inputs.clear();

    const std::string cols=std::to_string(scene.cols());
    const std::string rows=std::to_string(scene.rows());

    // a drag let go past the bottom-right corner: the release is reported
    moveTo(scene, cellPoint(scene, 2, 3));
    button(scene, 0, true);
    CHECK(sent(scene) == "\x1b[<0;4;3M");

    const Rect bounds=terminal->getBounds();

    moveTo(scene, terminal->localPosToCanvas(Point(bounds.w+40, bounds.h+40)));
    button(scene, 0, false);
    CHECK(sent(scene) == "\x1b[<32;"+cols+";"+rows+"M\x1b[<0;"+cols+";"+rows+"m");
    CHECK(gweni::MouseFocus == nullptr);
    scene.clock+=1.0;

    // a press in the inset left of column 0 is column 1's
    const Rect viewport=terminal->getViewport();

    moveTo(scene, terminal->localPosToCanvas(Point(viewport.x, viewport.y+7)));
    button(scene, 0, true);
    button(scene, 0, false);
    CHECK(sent(scene) == "\x1b[<0;1;1M\x1b[<0;1;1m");
}

TEST_CASE("Terminal edges: setPalette(), OSC 10 and OSC 11 draw every row and the background again")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    TerminalRow *row=scene.screenRow(0);
    const std::set<size_t> texts=textIds(scene, row);

    REQUIRE_FALSE(texts.empty());

    const auto textColor=[&]()
        {
            REQUIRE(scene.renderer.textColors.count(*texts.begin()) == 1);
            return scene.renderer.textColors[*texts.begin()];
        };

    // the default foreground, which the row's runs do not hold
    controls::TerminalPalette own=terminal->getPalette();

    own.foreground=Color(0x12, 0x34, 0x56);
    terminal->setPalette(own);
    scene.frame();
    CHECK(sameColor(textColor(), Color(0x12, 0x34, 0x56)));

    // the selection's colour
    const size_t line=terminal->getEmulator().scrollbackLines();

    terminal->select(line, 0, line, 3);
    scene.frame();

    std::set<size_t> before;
    std::set<size_t> unused;

    scene.ids(row, before, unused);
    own.selection=Color(0x21, 0x43, 0x65);
    terminal->setPalette(own);
    scene.frame();

    bool found=false;

    for(size_t id : before)
    {
        auto drawn=scene.renderer.rects.find(id);

        if(drawn != scene.renderer.rects.end() && drawn->second.z == row->getZIndex()+1)
            found=sameColor(drawn->second.top, Color(0x21, 0x43, 0x65));
    }
    CHECK(found);
    terminal->clearSelection();
    scene.frame();

    // OSC 10: the program's default foreground, on text already there
    terminal->feed("\x1b]10;rgb:65/43/21\x07");
    scene.frame();
    CHECK(sameColor(textColor(), Color(0x65, 0x43, 0x21)));

    // OSC 11: its background, the terminal's own slot
    std::set<size_t> own0;

    scene.ids(terminal, own0, unused);
    terminal->feed("\x1b]11;rgb:01/02/03\x07");
    scene.frame();

    bool background=false;

    for(size_t id : own0)
    {
        auto drawn=scene.renderer.rects.find(id);

        if(drawn != scene.renderer.rects.end() && sameColor(drawn->second.top, Color(1, 2, 3)))
            background=true;
    }
    CHECK(background);
}

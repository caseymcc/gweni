/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * controls::Terminal's selection and clipboard (#948), through the canvas's
 * mouse and raw keys: a drag selects characters between cell edges, its
 * rows drawing one rect at z+1 and the frame writing those rows' selection
 * slots alone; a press with no drag clears it; a double-click selects a
 * word and a triple-click the line with the lines it wraps over; a
 * Shift+press extends it; the text drops a line's trailing blanks and joins
 * a wrapped line without a newline; Ctrl+Shift+C copies it while Ctrl+C
 * still sends ^C; the release makes it the primary, which a middle press
 * pastes (bracketed under 2004), and copies it to the clipboard only with
 * setCopyOnSelect; the right press's menu has Copy (disabled with no
 * selection) and Paste; and the selection stays on its lines as the cap
 * trims them, and is cleared by a deleted line and a resize.
 */
#include "terminalFixture.h"

#include <gweni/controls/menu.h>
#include <gweni/platforms/inputEvent.h>

using namespace test_terminal;

namespace
{

//! The canvas point at the middle of cell (row, column) of the screen
//! (\p left: at its left edge instead)
Point cellPoint(Scene &scene, int row, int column, bool left=false)
{
    Terminal *terminal=scene.terminal;
    const Rect viewport=terminal->getViewport();
    const size_t line=terminal->getEmulator().scrollbackLines()+static_cast<size_t>(row);
    const int y=viewport.y+static_cast<int>(line)*terminal->getLineHeight()-terminal->getVerticalScrollOffset()+7;
    const int x=viewport.x+terminal->columnX(column)+(left?0:3);

    return terminal->localPosToCanvas(Point(x, y));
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

void drag(Scene &scene, Point from, Point to)
{
    moveTo(scene, from);
    button(scene, 0, true);
    moveTo(scene, to);
    button(scene, 0, false);
    // the next press starts a run of its own
    scene.clock+=1.0;
}

void click(Scene &scene, Point at, int times=1)
{
    moveTo(scene, at);
    for(int i=0; i < times; ++i)
    {
        button(scene, 0, true);
        button(scene, 0, false);
    }
    scene.clock+=1.0;
}

bool press(Scene &scene, int key, int mods=0)
{
    scene.canvas->inputHeldModifiers(mods);

    const bool taken=scene.canvas->inputRawKey(key, mods, true);

    scene.canvas->inputRawKey(key, mods, false);
    scene.canvas->inputHeldModifiers(0);
    return taken;
}

controls::MenuItem *findItem(controls::Base *parent, const std::string &text)
{
    for(controls::Base *child : parent->getChildren())
    {
        auto *item=gweni_cast<controls::MenuItem>(child);

        if(item && item->getText() == text)
            return item;
        if(controls::MenuItem *found=findItem(child, text))
            return found;
    }
    return nullptr;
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

TEST_CASE("Terminal selection: a drag selects characters, drawn at z+1 on its rows alone")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    TerminalRow *first=scene.screenRow(1);
    TerminalRow *second=scene.screenRow(2);
    std::set<size_t> primitives;
    std::set<size_t> texts;

    // from the left edge of row 1's column 2 to row 2's column 3's
    drag(scene, cellPoint(scene, 1, 2, true), cellPoint(scene, 2, 3, true));
    scene.frame();
    // the selection slots are taken in that frame
    scene.ids(first, primitives, texts);
    scene.ids(second, primitives, texts);
    // and the cursor's: the press focused the terminal
    scene.ids(terminal, primitives, texts);

    REQUIRE(terminal->hasSelection());
    CHECK(terminal->getSelectedText() == "w 1\nrow");
    CHECK(first->getSelectionBegin() == 2);
    CHECK(first->getSelectionEnd() == scene.cols());
    CHECK(second->getSelectionBegin() == 0);
    CHECK(second->getSelectionEnd() == 3);
    CHECK(scene.screenRow(0)->getSelectionEnd() == 0);
    CHECK(terminal->getPrimary() == "w 1\nrow");

    // the frame wrote the two rows' selection slots alone, and the cursor's
    REQUIRE_FALSE(scene.renderer.writtenPrimitiveIds().empty());
    for(size_t id : scene.renderer.writtenPrimitiveIds())
        CHECK(primitives.count(id) == 1);
    for(const renderer::WrittenText &written : scene.renderer.writtenTextIds())
        CHECK(texts.count(written.textId) == 1);

    // drawn at z+1 over the row's columns
    bool found=false;

    for(const auto &drawn : scene.renderer.rects)
    {
        if(drawn.second.z == second->getZIndex()+1 && primitives.count(drawn.first))
        {
            const Rect bounds=second->getRenderBounds();

            if(drawn.second.rect.y != bounds.y)
                continue;
            found=true;
            CHECK(drawn.second.rect.x == bounds.x+terminal->columnX(0));
            CHECK(drawn.second.rect.w == terminal->columnX(3)-terminal->columnX(0));
        }
    }
    CHECK(found);

    // settled: nothing written
    scene.frame();
    CHECK(scene.renderer.writtenPrimitiveIds().empty());

    // a click with no drag clears it, the primary kept
    click(scene, cellPoint(scene, 4, 1));
    scene.frame();
    CHECK_FALSE(terminal->hasSelection());
    CHECK(first->getSelectionEnd() == 0);
    CHECK(terminal->getPrimary() == "w 1\nrow");
}

TEST_CASE("Terminal selection: a double-click selects a word, a triple-click the wrapped line, Shift extends")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    const int cols=scene.cols();

    // a word between separators; a line long enough to wrap onto the next
    terminal->feed("\x1b[Hsay (hello) world\r\n");
    terminal->feed(std::string(static_cast<size_t>(cols), 'x')+"tail");
    scene.frame();

    click(scene, cellPoint(scene, 0, 7), 2);
    CHECK(terminal->getSelectedText() == "hello");

    // on a separator: the one cell
    click(scene, cellPoint(scene, 0, 4), 2);
    CHECK(terminal->getSelectedText() == "(");

    // on either row of the wrapped line: both
    click(scene, cellPoint(scene, 1, 1), 3);
    CHECK(terminal->getSelectedText() == std::string(static_cast<size_t>(cols), 'x')+"tail");
    click(scene, cellPoint(scene, 2, 1), 3);
    CHECK(terminal->getSelectedText() == std::string(static_cast<size_t>(cols), 'x')+"tail");

    // Shift+press from the selection's start
    drag(scene, cellPoint(scene, 0, 0, true), cellPoint(scene, 0, 3, true));
    REQUIRE(terminal->getSelectedText() == "say");
    moveTo(scene, cellPoint(scene, 0, 12, true));
    button(scene, 0, true, rawkeys::ModShift);
    button(scene, 0, false);
    CHECK(terminal->getSelectedText() == "say (hello)");
}

TEST_CASE("Terminal selection: Ctrl+Shift+C copies, Ctrl+C is still ^C, the primary pastes on a middle press")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();
    terminal->focus();
    platform::setClipboardText("before");
    drag(scene, cellPoint(scene, 3, 0, true), cellPoint(scene, 3, 5, true));
    REQUIRE(terminal->getSelectedText() == "row 3");
    // copy-on-select is off: the clipboard is as it was
    CHECK(platform::getClipboardText() == "before");
    scene.inputs.clear();

    CHECK(press(scene, rawkeys::C, rawkeys::ModControl));
    CHECK(sent(scene) == "\x03");
    CHECK(platform::getClipboardText() == "before");
    CHECK(press(scene, rawkeys::C, rawkeys::ModControl | rawkeys::ModShift));
    CHECK(scene.inputs.empty());
    CHECK(platform::getClipboardText() == "row 3");

    // the primary, read from no clipboard
    platform::setClipboardText("other");
    moveTo(scene, cellPoint(scene, 5, 0));
    button(scene, 2, true);
    button(scene, 2, false);
    CHECK(sent(scene) == "row 3");
    terminal->feed("\x1b[?2004h");
    scene.inputs.clear();
    button(scene, 2, true);
    button(scene, 2, false);
    CHECK(sent(scene) == "\x1b[200~row 3\x1b[201~");

    // with copy-on-select the release copies too
    terminal->setCopyOnSelect(true);
    scene.clock+=1.0;
    drag(scene, cellPoint(scene, 4, 0, true), cellPoint(scene, 4, 3, true));
    CHECK(platform::getClipboardText() == "row");
    platform::setClipboardText("");
}

TEST_CASE("Terminal selection: the right press's menu has Copy and Paste")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();
    moveTo(scene, cellPoint(scene, 2, 2));
    button(scene, 1, true);
    button(scene, 1, false);
    scene.frame();

    controls::Menu *menu=terminal->getContextMenu();

    REQUIRE(menu != nullptr);
    CHECK(scene.canvas->shownContextMenu() == menu);

    controls::MenuItem *copy=findItem(menu, "Copy");
    controls::MenuItem *paste=findItem(menu, "Paste");
    REQUIRE(copy != nullptr);
    REQUIRE(paste != nullptr);
    CHECK(copy->isDisabled());

    // Paste through the menu: a click on the item
    platform::setClipboardText("menu");
    scene.inputs.clear();
    click(scene, paste->localPosToCanvas(Point(paste->getWidth()/2, paste->getHeight()/2)));
    scene.frame();
    CHECK(sent(scene) == "menu");

    // with a selection Copy is enabled at the next open
    drag(scene, cellPoint(scene, 1, 0, true), cellPoint(scene, 1, 3, true));
    moveTo(scene, cellPoint(scene, 1, 1));
    button(scene, 1, true);
    button(scene, 1, false);
    scene.frame();
    CHECK_FALSE(copy->isDisabled());
    platform::setClipboardText("");
}

TEST_CASE("Terminal selection: it stays on its lines as the cap trims them, a deleted line and a resize clear it")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->setScrollbackLines(50);
    for(int i=0; i < 80; ++i)
        terminal->feed("line "+std::to_string(i)+"\r\n");
    scene.frame();

    const size_t line=terminal->getEmulator().scrollbackLines()+3;
    const std::string expected=trimmed(gweni_cast<TerminalRow>(terminal->rowForItem(line))->getText());

    terminal->select(line, 0, line, 7);
    REQUIRE(terminal->getSelectedText() == expected);

    // 10 lines more: the cap trims 10, the selection moves up with its line
    for(int i=80; i < 90; ++i)
        terminal->feed("line "+std::to_string(i)+"\r\n");
    scene.frame();
    CHECK(terminal->getSelectedText() == expected);

    // DL over a selected line on the screen
    const size_t screen=terminal->getEmulator().scrollbackLines()+2;

    terminal->select(screen, 0, screen, 4);
    REQUIRE(terminal->hasSelection());
    terminal->feed("\x1b[3;1H\x1b[M");
    CHECK_FALSE(terminal->hasSelection());

    // a resize
    const size_t at=terminal->getEmulator().scrollbackLines();

    terminal->select(at, 0, at, 4);
    REQUIRE(terminal->hasSelection());
    terminal->setBounds(10, 10, terminal->getWidth()+20, terminal->getHeight());
    scene.frame();
    CHECK_FALSE(terminal->hasSelection());
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal modes, as xterm.js 6.0.0's InputHandler sets them: each
 *  DEC private mode the module covers set and reset (1, 6, 7, 45, 66, 1004,
 *  2004, 2026, the mouse protocols 9/1000/1002/1003, the encodings 1006 and
 *  1016), several in one sequence; DECKPAM/DECKPNM; IRM (4) inserting; LNM
 *  (20) making LF a new line; DECAWM off keeping the cursor on the last
 *  column and dropping a wide character there (the one before it losing
 *  its second half, as in xterm.js); DECOM homing to the region
 *  and addressing inside it; DECTCEM (25) and DECSCUSR's shapes and blink
 *  (0 back to the default, a code past 6 setting the blink alone), mode 12
 *  the blink of the default shape; DECSTR resetting the modes, the cursor's
 *  shape and visibility, but not the mouse; RIS resetting them and the mouse
 *  but leaving the cursor hidden and mode 12's blink, as xterm.js does.
 */
#include "terminalTesting.h"

using gweni::terminal::CursorShape;
using gweni::terminal::Emulator;
using gweni::terminal::Modes;
using gweni::terminal::MouseEncoding;
using gweni::terminal::MouseProtocol;
using test::Grid;

namespace
{

Modes modesAfter(const char *bytes)
{
    Emulator emulator(3, 10);

    emulator.feed(bytes);
    return emulator.modes();
}

}//namespace

TEST_CASE("Terminal modes: the DEC private modes, set and reset")
{
    const Modes defaults=modesAfter("");

    CHECK_FALSE(defaults.applicationCursorKeys);
    CHECK(defaults.wraparound);
    CHECK(defaults.mouseProtocol == MouseProtocol::None);

    CHECK(modesAfter("\x1b[?1h").applicationCursorKeys);
    CHECK_FALSE(modesAfter("\x1b[?1h\x1b[?1l").applicationCursorKeys);
    CHECK(modesAfter("\x1b[?6h").origin);
    CHECK_FALSE(modesAfter("\x1b[?7l").wraparound);
    CHECK(modesAfter("\x1b[?7l\x1b[?7h").wraparound);
    CHECK(modesAfter("\x1b[?45h").reverseWraparound);
    CHECK(modesAfter("\x1b[?66h").applicationKeypad);
    CHECK(modesAfter("\x1b[?1004h").sendFocus);
    CHECK(modesAfter("\x1b[?2004h").bracketedPaste);
    CHECK_FALSE(modesAfter("\x1b[?2004h\x1b[?2004l").bracketedPaste);
    CHECK(modesAfter("\x1b[?2026h").synchronizedOutput);
    CHECK(modesAfter("\x1b[?9h").mouseProtocol == MouseProtocol::X10);
    CHECK(modesAfter("\x1b[?1000h").mouseProtocol == MouseProtocol::Vt200);
    CHECK(modesAfter("\x1b[?1002h").mouseProtocol == MouseProtocol::Drag);
    CHECK(modesAfter("\x1b[?1003h").mouseProtocol == MouseProtocol::Any);
    CHECK(modesAfter("\x1b[?1003h\x1b[?1000l").mouseProtocol == MouseProtocol::None);
    CHECK(modesAfter("\x1b[?1006h").mouseEncoding == MouseEncoding::Sgr);
    CHECK(modesAfter("\x1b[?1016h").mouseEncoding == MouseEncoding::SgrPixels);
    CHECK(modesAfter("\x1b[?1006h\x1b[?1016l").mouseEncoding == MouseEncoding::Default);
    // several in one sequence
    const Modes many=modesAfter("\x1b[?1;1000;1006;2004h");

    CHECK(many.applicationCursorKeys);
    CHECK(many.mouseProtocol == MouseProtocol::Vt200);
    CHECK(many.mouseEncoding == MouseEncoding::Sgr);
    CHECK(many.bracketedPaste);
}

TEST_CASE("Terminal modes: DECKPAM and DECKPNM")
{
    CHECK(modesAfter("\x1b=").applicationKeypad);
    CHECK_FALSE(modesAfter("\x1b=\x1b>").applicationKeypad);
}

TEST_CASE("Terminal modes: IRM inserts, LNM makes LF a new line")
{
    Emulator irm(1, 6);

    irm.feed("abcd\x1b[1;2H\x1b[4hXY\x1b[4lZ");
    CHECK(irm.modes().insert == false);
    CHECK(test::screen(irm) == Grid{"aXYZcd"});

    Emulator lnm(3, 6);

    lnm.feed("ab\x1b[20h\ncd\x1b[20l\nef");
    CHECK(test::screen(lnm) == Grid{"ab....", "cd....", "..ef.."});
}

TEST_CASE("Terminal modes: DECAWM off")
{
    Emulator emulator(2, 5);

    emulator.feed("\x1b[?7labcdefg");
    CHECK(test::screen(emulator) == Grid{"abcdg", "....."});
    CHECK(test::cursor(emulator) == std::make_pair(0, 5));
    // a wide character that does not fit is dropped, and the cursor put on
    // the last column clears the second half of the one before it there, as
    // xterm.js's print() leaves it
    emulator.feed("\r\n123\xe4\xb8\xad\xe4\xb8\xad");
    CHECK(test::screen(emulator) == Grid{"abcdg", "123\xe4\xb8\xad."});
}

TEST_CASE("Terminal modes: DECOM addresses inside the region")
{
    Emulator emulator(5, 6);

    emulator.feed("\x1b[2;4r\x1b[?6h");
    CHECK(test::cursor(emulator) == std::make_pair(1, 0));
    emulator.feed("\x1b[2;3Hx\x1b[9;1Hy");
    CHECK(test::screen(emulator) == Grid{"......", "......", "..x...", "y.....", "......"});
    emulator.feed("\x1b[?6l");
    CHECK(test::cursor(emulator) == std::make_pair(0, 0));
}

TEST_CASE("Terminal modes: DECTCEM, DECSCUSR and mode 12")
{
    Emulator emulator(2, 5);

    CHECK(emulator.cursor().visible);
    CHECK(emulator.cursor().shape == CursorShape::Block);
    CHECK_FALSE(emulator.cursor().blink);
    emulator.feed("\x1b[?25l");
    CHECK_FALSE(emulator.cursor().visible);
    emulator.feed("\x1b[?25h");
    CHECK(emulator.cursor().visible);

    const std::pair<const char *, std::pair<CursorShape, bool>> styles[]={
        {"1", {CursorShape::Block, true}}, {"2", {CursorShape::Block, false}},
        {"3", {CursorShape::Underline, true}}, {"4", {CursorShape::Underline, false}},
        {"5", {CursorShape::Bar, true}}, {"6", {CursorShape::Bar, false}}};

    for(const auto &style:styles)
    {
        CAPTURE(style.first);
        emulator.feed(std::string("\x1b[")+style.first+" q");
        CHECK(emulator.cursor().shape == style.second.first);
        CHECK(emulator.cursor().blink == style.second.second);
    }
    // past 6: the blink alone
    emulator.feed("\x1b[7 q");
    CHECK(emulator.cursor().shape == CursorShape::Bar);
    CHECK(emulator.cursor().blink);
    // 0: the default again, whose blink is mode 12's
    emulator.feed("\x1b[0 q");
    CHECK(emulator.cursor().shape == CursorShape::Block);
    CHECK_FALSE(emulator.cursor().blink);
    emulator.feed("\x1b[?12h");
    CHECK(emulator.cursor().blink);
    emulator.feed("\x1b[4 q");
    CHECK_FALSE(emulator.cursor().blink);
}

TEST_CASE("Terminal modes: DECSTR and RIS")
{
    Emulator decstr(2, 5);

    decstr.feed("\x1b[?1;6;2004;1000;1006h\x1b=\x1b[4h\x1b[?25l\x1b[5 q\x1b[!p");

    const Modes soft=decstr.modes();

    CHECK_FALSE(soft.applicationCursorKeys);
    CHECK_FALSE(soft.origin);
    CHECK_FALSE(soft.bracketedPaste);
    CHECK_FALSE(soft.applicationKeypad);
    CHECK_FALSE(soft.insert);
    CHECK(soft.mouseProtocol == MouseProtocol::Vt200);
    CHECK(soft.mouseEncoding == MouseEncoding::Sgr);
    CHECK(decstr.cursor().visible);
    CHECK(decstr.cursor().shape == CursorShape::Block);

    Emulator ris(2, 5);

    ris.feed("\x1b[?1;2004;1000;1006;12h\x1b[?25l\x1b[5 q\x1b" "c");

    const Modes hard=ris.modes();

    CHECK_FALSE(hard.applicationCursorKeys);
    CHECK_FALSE(hard.bracketedPaste);
    CHECK(hard.mouseProtocol == MouseProtocol::None);
    CHECK(hard.mouseEncoding == MouseEncoding::Default);
    CHECK_FALSE(ris.cursor().visible);
    CHECK(ris.cursor().shape == CursorShape::Block);
    CHECK(ris.cursor().blink);
}

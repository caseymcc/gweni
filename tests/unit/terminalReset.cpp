/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal resets: RIS (ESC c, xterm.js's Terminal.reset()) giving a
 *  blank screen, no scrollback, the cursor home, the default attributes,
 *  charsets, tab stops and scroll region, the normal screen; DECSTR (CSI ! p,
 *  InputHandler.softReset()) keeping the screen and the cursor but resetting
 *  the attributes, the scroll region, the charsets and the saved cursor
 *  (home); Emulator::reset() a fresh emulator at the same size, dropping a
 *  sequence or a UTF-8 character fed in part; reset(rows, cols) one at a new
 *  size.
 */
#include "terminalTesting.h"

using gweni::terminal::Color;
using gweni::terminal::Emulator;
using test::Grid;

TEST_CASE("Terminal reset: RIS")
{
    Emulator emulator(2, 10);

    emulator.feed("0\r\n1\r\n2\x1b[1;31m\x1b(0\x1b[3g\x1b[2;2r\x1b[?1049hx\x1b" "c");
    CHECK_FALSE(emulator.alternateScreen());
    CHECK(emulator.scrollbackLines() == 0);
    CHECK(test::screen(emulator) == Grid{"..........", ".........."});
    CHECK(test::cursor(emulator) == std::make_pair(0, 0));
    emulator.feed("q\tq");
    CHECK(test::screen(emulator) == Grid{"q.......q.", ".........."});
    CHECK(test::cell(emulator, 0, 0).fg == Color());
    // the region is the whole screen: the LFs scroll the first row away
    emulator.feed("\r\n\n");
    CHECK(test::scrollback(emulator) == Grid{"q.......q."});
}

TEST_CASE("Terminal reset: DECSTR")
{
    Emulator emulator(3, 6);

    emulator.feed("ab\x1b[2;3r\x1b[3;3H\x1b" "7\x1b[1;31m\x1b(0\x1b[2;4H\x1b[!p");
    CHECK(test::screen(emulator) == Grid{"ab....", "......", "......"});
    CHECK(test::cursor(emulator) == std::make_pair(1, 3));
    emulator.feed("q");
    CHECK(test::cell(emulator, 1, 3).text == "q");
    CHECK(test::cell(emulator, 1, 3).fg == Color());
    // the saved cursor is home
    emulator.feed("\x1b" "8x");
    CHECK(test::cell(emulator, 0, 0).text == "x");
    // the region is the whole screen
    emulator.feed("\x1b[3;1H\n");
    CHECK(test::scrollback(emulator) == Grid{"xb...."});
}

TEST_CASE("Terminal reset: reset() and reset(rows, cols)")
{
    Emulator emulator(3, 6);

    emulator.feed("0\r\n1\r\n2\r\n3\x1b[1;31m\x1b[3");
    REQUIRE(emulator.scrollbackLines() == 1);
    emulator.reset();
    CHECK(emulator.rows() == 3);
    CHECK(emulator.cols() == 6);
    CHECK(emulator.scrollbackLines() == 0);
    // the CSI fed in part is gone: "1mX" is text, in the default colour
    emulator.feed("1mX");
    CHECK(test::screen(emulator) == Grid{"1mX...", "......", "......"});
    CHECK(test::cell(emulator, 0, 2).fg == Color());

    // a UTF-8 character fed in part is gone too
    emulator.feed("\xe4\xb8");
    emulator.reset(2, 4);
    CHECK(emulator.rows() == 2);
    CHECK(emulator.cols() == 4);
    emulator.feed("\xad" "a");
    CHECK(test::screen(emulator) == Grid{"a...", "...."});
}

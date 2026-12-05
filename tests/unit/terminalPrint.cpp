/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal printing, each grid written by hand from xterm.js 6.0.0's
 *  InputHandler.print(): text and the cursor after it; the deferred wrap at
 *  the last column (the cursor at cols until the next character, which
 *  wraps and marks the next row wrapped; CR and LF there); a wide character
 *  that does not fit in the last column (that cell cleared, the character on
 *  the next row); combining marks joining the cell before them (after a wide
 *  character too, and at the pending wrap), a mark after an escape sequence
 *  printed alone at width 0, and a lone one at the pending wrap taking the
 *  cursor past cols as xterm.js's does; overwriting either half of a wide
 *  character clearing the other; and the cell's attributes being the ones
 *  in effect when it was printed.
 */
#include "terminalTesting.h"

using gweni::terminal::Color;
using gweni::terminal::Emulator;
using test::Grid;

TEST_CASE("Terminal print: text and the cursor")
{
    Emulator emulator(3, 10);

    emulator.feed("hello");
    CHECK(test::screen(emulator) == Grid{"hello.....", "..........", ".........."});
    CHECK(test::cursor(emulator) == std::make_pair(0, 5));
    emulator.feed("\r\nab");
    CHECK(test::screen(emulator) == Grid{"hello.....", "ab........", ".........."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 2));
}

TEST_CASE("Terminal print: the deferred wrap at the last column")
{
    Emulator emulator(3, 10);

    emulator.feed("0123456789");
    CHECK(test::cursor(emulator) == std::make_pair(0, 10));
    CHECK(test::screen(emulator) == Grid{"0123456789", "..........", ".........."});
    CHECK_FALSE(test::wrapped(emulator, 1));
    emulator.feed("A");
    CHECK(test::screen(emulator) == Grid{"0123456789", "A.........", ".........."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 1));
    CHECK(test::wrapped(emulator, 1));

    // CR at the pending wrap goes back to the line's start
    Emulator cr(2, 10);

    cr.feed("0123456789\rX");
    CHECK(test::screen(cr) == Grid{"X123456789", ".........."});

    // LF there goes down a row and back to the last column
    Emulator lf(2, 10);

    lf.feed("0123456789\n");
    CHECK(test::cursor(lf) == std::make_pair(1, 9));
    CHECK_FALSE(test::wrapped(lf, 1));
}

TEST_CASE("Terminal print: a wide character that does not fit in the last column")
{
    Emulator emulator(3, 10);

    emulator.feed("012345678\xe4\xb8\xad");
    CHECK(test::screen(emulator) == Grid{"012345678.", "\xe4\xb8\xad~........", ".........."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 2));
    CHECK(test::wrapped(emulator, 1));
    CHECK(test::cell(emulator, 1, 0).width == 2);
    CHECK(test::cell(emulator, 1, 1).width == 0);

    Emulator three(2, 5);

    three.feed("\xe4\xb8\xad\xe6\x96\x87\xe5\xad\x97");
    CHECK(test::screen(three) == Grid{"\xe4\xb8\xad~\xe6\x96\x87~.", "\xe5\xad\x97~..."});
}

TEST_CASE("Terminal print: combining marks join the cell before them")
{
    Emulator emulator(2, 10);

    // e + U+0301; x + U+0323 + U+0301; a wide character with a mark
    emulator.feed("e\xcc\x81x\xcc\xa3\xcc\x81\xe4\xb8\xad\xcc\x81!");
    CHECK(test::screen(emulator) == Grid{"e\xcc\x81x\xcc\xa3\xcc\x81\xe4\xb8\xad\xcc\x81~!.....", ".........."});
    CHECK(test::cell(emulator, 0, 0).width == 1);
    CHECK(test::cell(emulator, 0, 2).width == 2);
    CHECK(test::cursor(emulator) == std::make_pair(0, 5));

    // a mark at the pending wrap joins the last cell and leaves the cursor
    Emulator pending(2, 10);

    pending.feed("0123456789\xcc\x81");
    CHECK(test::cell(pending, 0, 9).text == "9\xcc\x81");
    CHECK(test::cursor(pending) == std::make_pair(0, 10));
}

TEST_CASE("Terminal print: a mark after an escape sequence is printed alone, at width 0")
{
    Emulator emulator(2, 10);

    emulator.feed("a\x1b[m\xcc\x81" "b");
    CHECK(test::cell(emulator, 0, 0).text == "a");
    CHECK(test::cell(emulator, 0, 1).text == "\xcc\x81");
    CHECK(test::cell(emulator, 0, 1).width == 0);
    CHECK(test::cell(emulator, 0, 2).text == "b");
    CHECK(test::cursor(emulator) == std::make_pair(0, 3));

    // at the pending wrap it is written past the line, which keeps nothing,
    // and takes the cursor to cols + 1; the next character wraps
    Emulator pending(2, 10);

    pending.feed("0123456789\x1b[m\xcc\x81");
    CHECK(test::cursor(pending) == std::make_pair(0, 11));
    CHECK(test::screen(pending) == Grid{"0123456789", ".........."});
    pending.feed("Z");
    CHECK(test::screen(pending) == Grid{"0123456789", "Z........."});
    CHECK(test::cursor(pending) == std::make_pair(1, 1));
}

TEST_CASE("Terminal print: overwriting half of a wide character clears the other half")
{
    Emulator second(1, 10);

    second.feed("\xe4\xb8\xad\x1b[1;2Hx");
    CHECK(test::screen(second) == Grid{".x........"});

    Emulator first(1, 10);

    first.feed("\xe4\xb8\xad\x1b[1;1Hx");
    CHECK(test::screen(first) == Grid{"x........."});

    // a wide character over a wide character's second half
    Emulator over(1, 10);

    over.feed("\xe4\xb8\xad\xe6\x96\x87\x1b[1;2H\xe5\xad\x97");
    CHECK(test::screen(over) == Grid{".\xe5\xad\x97~......."});
}

TEST_CASE("Terminal print: a cell keeps the attributes it was printed with")
{
    Emulator emulator(1, 10);

    emulator.feed("\x1b[1;31mA\x1b[0mB");
    CHECK(test::cell(emulator, 0, 0).fg == test::palette16(1));
    CHECK((test::cell(emulator, 0, 0).flags & gweni::terminal::Bold));
    CHECK(test::cell(emulator, 0, 1).fg == Color());
    CHECK(test::cell(emulator, 0, 1).flags == 0);
    // an empty cell has the default attributes
    CHECK(test::cell(emulator, 0, 2).fg == Color());
}

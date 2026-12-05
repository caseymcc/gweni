/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal line and character editing, as xterm.js 6.0.0's
 *  InputHandler and BufferLine edit: IL and DL inside the scroll region
 *  (the cursor to column 0, nothing outside the region, new lines in the
 *  background colour, a count past the region's height); ICH and DCH (the
 *  cursor kept, a wide character cut by the shift cleared as BufferLine does,
 *  a stray second half left where xterm.js leaves it); ECH (the background
 *  colour, a count past the line); REP repeating the last printed cell (a
 *  wide one, one with marks, a charset's replacement) and wrapping, and
 *  nothing after an escape sequence.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;
using test::Grid;

namespace
{

void numbered(Emulator &emulator)
{
    emulator.feed("1\r\n2\r\n3\r\n4");
}

Grid edited(const char *bytes, int rows=1, int cols=6)
{
    Emulator emulator(rows, cols);

    emulator.feed(bytes);
    return test::screen(emulator);
}

}//namespace

TEST_CASE("Terminal edit: IL")
{
    Emulator emulator(4, 3);

    numbered(emulator);
    emulator.feed("\x1b[2;2H\x1b[L");
    CHECK(test::screen(emulator) == Grid{"1..", "...", "2..", "3.."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 0));

    Emulator region(4, 3);

    numbered(region);
    region.feed("\x1b[44m\x1b[1;3r\x1b[2;1H\x1b[L\x1b[0m");
    CHECK(test::screen(region) == Grid{"1..", "...", "2..", "4.."});
    CHECK(test::cell(region, 1, 0).bg == test::palette16(4));
    // outside the region: nothing
    region.feed("\x1b[4;2H\x1b[L");
    CHECK(test::screen(region) == Grid{"1..", "...", "2..", "4.."});
    CHECK(test::cursor(region) == std::make_pair(3, 1));
    // a count past the region
    region.feed("\x1b[2;1H\x1b[99L");
    CHECK(test::screen(region) == Grid{"1..", "...", "...", "4.."});
}

TEST_CASE("Terminal edit: DL")
{
    Emulator emulator(4, 3);

    numbered(emulator);
    emulator.feed("\x1b[2;2H\x1b[M");
    CHECK(test::screen(emulator) == Grid{"1..", "3..", "4..", "..."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 0));

    Emulator region(4, 3);

    numbered(region);
    region.feed("\x1b[1;3r\x1b[1;1H\x1b[2M");
    CHECK(test::screen(region) == Grid{"3..", "...", "...", "4.."});
}

TEST_CASE("Terminal edit: ICH and DCH")
{
    CHECK(edited("abcdef\x1b[1;2H\x1b[2@") == Grid{"a..bcd"});
    CHECK(edited("abcdef\x1b[1;2H\x1b[99@") == Grid{"a....."});
    CHECK(edited("abcdef\x1b[1;2H\x1b[2P") == Grid{"adef.."});
    CHECK(edited("abcdef\x1b[1;2H\x1b[P") == Grid{"acdef."});
    {
        Emulator emulator(1, 6);

        emulator.feed("abcdef\x1b[1;2H\x1b[2@");
        CHECK(test::cursor(emulator) == std::make_pair(0, 1));
    }
    // a wide character the shift cuts: its first half cleared, its second
    // half moved along as xterm.js moves it
    CHECK(edited("\xe4\xb8\xad\xe4\xb8\xad\xe4\xb8\xad\x1b[1;2H\x1b[@") == Grid{"..~\xe4\xb8\xad~."});
    CHECK(edited("\xe4\xb8\xad\xe4\xb8\xad\xe4\xb8\xad\x1b[1;2H\x1b[P") == Grid{".\xe4\xb8\xad~\xe4\xb8\xad~."});
}

TEST_CASE("Terminal edit: ECH")
{
    CHECK(edited("abcdef\x1b[1;2H\x1b[3X") == Grid{"a...ef"});
    CHECK(edited("abcdef\x1b[1;2H\x1b[X") == Grid{"a.cdef"});
    CHECK(edited("abcdef\x1b[1;2H\x1b[2147483647X") == Grid{"a....."});

    Emulator emulator(1, 6);

    emulator.feed("abcdef\x1b[1;2H\x1b[42m\x1b[2X");
    CHECK(test::cell(emulator, 0, 2).bg == test::palette16(2));
    CHECK(test::cell(emulator, 0, 3).bg == gweni::terminal::Color());
    CHECK(test::cursor(emulator) == std::make_pair(0, 1));
}

TEST_CASE("Terminal edit: REP")
{
    CHECK(edited("ab\x1b[3b") == Grid{"abbbb."});
    CHECK(edited("ab\x1b[b") == Grid{"abb..."});
    CHECK(edited("\xe4\xb8\xad\x1b[2b") == Grid{"\xe4\xb8\xad~\xe4\xb8\xad~\xe4\xb8\xad~"});
    CHECK(edited("e\xcc\x81\x1b[2b") == Grid{"e\xcc\x81" "e\xcc\x81" "e\xcc\x81..."});
    CHECK(edited("\x1b(0q\x1b[2b") == Grid{"\xe2\x94\x80\xe2\x94\x80\xe2\x94\x80..."});
    CHECK(edited("abcde\x1b[3b", 2) == Grid{"abcdee", "ee...."});
    // after an escape sequence there is nothing to repeat
    CHECK(edited("a\x1b[m\x1b[3b") == Grid{"a....."});
    CHECK(edited("a\r\x1b[3b") == Grid{"a....."});
}

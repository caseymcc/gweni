/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal resize, as xterm.js 6.0.0's Buffer.resize() does it with
 *  no reflow (its path for a buffer that does not reflow; reflow is an
 *  accepted divergence): rows shrinking push the lines above the cursor into
 *  the scrollback, keeping the cursor on its line, and drop the rows below
 *  it; rows growing take lines back from the scrollback while the cursor is
 *  on the last row, else add blank rows; columns shrinking hide the cells
 *  past the new width and keep them (growing again shows them), the cursor
 *  clamped; columns growing add blank cells and extend the tab stops every
 *  8 columns from the last one; the scroll region back to the whole screen;
 *  the scrollback cap kept; the same size changing nothing.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;
using test::Grid;

TEST_CASE("Terminal resize: rows shrinking push the lines above the cursor into the scrollback")
{
    Emulator emulator(4, 3);

    emulator.feed("1\r\n2\r\n3\r\n4");
    emulator.resize(2, 3);
    CHECK(test::scrollback(emulator) == Grid{"1..", "2.."});
    CHECK(test::screen(emulator) == Grid{"3..", "4.."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 1));

    // the cursor on the top row: the rows below it go
    Emulator top(4, 3);

    top.feed("1\r\n2\r\n3\r\n4\x1b[1;1H");
    top.resize(2, 3);
    CHECK(top.scrollbackLines() == 0);
    CHECK(test::screen(top) == Grid{"1..", "2.."});

    // with a cap the oldest go
    Emulator capped(4, 3, 1);

    capped.feed("1\r\n2\r\n3\r\n4");
    capped.resize(1, 3);
    CHECK(test::scrollback(capped) == Grid{"3.."});
    CHECK(test::screen(capped) == Grid{"4.."});
}

TEST_CASE("Terminal resize: rows growing take lines back from the scrollback")
{
    Emulator emulator(2, 3);

    emulator.feed("1\r\n2\r\n3\r\n4");
    REQUIRE(emulator.scrollbackLines() == 2);
    emulator.resize(3, 3);
    CHECK(test::scrollback(emulator) == Grid{"1.."});
    CHECK(test::screen(emulator) == Grid{"2..", "3..", "4.."});
    CHECK(test::cursor(emulator) == std::make_pair(2, 1));

    // the cursor not on the last row: blank rows below
    Emulator above(2, 3);

    above.feed("1\r\n2\r\n3\r\n4\x1b[1;1H");
    above.resize(4, 3);
    CHECK(test::scrollback(above) == Grid{"1..", "2.."});
    CHECK(test::screen(above) == Grid{"3..", "4..", "...", "..."});
}

TEST_CASE("Terminal resize: columns shrinking keep the hidden cells")
{
    Emulator emulator(2, 6);

    emulator.feed("abcdef\r\nghij");
    emulator.resize(2, 3);
    CHECK(test::screen(emulator) == Grid{"abc", "ghi"});
    CHECK(test::cursor(emulator) == std::make_pair(1, 2));
    emulator.resize(2, 6);
    CHECK(test::screen(emulator) == Grid{"abcdef", "ghij.."});
    // growing past the old width adds blank cells
    emulator.resize(2, 8);
    CHECK(test::screen(emulator) == Grid{"abcdef..", "ghij...."});
}

TEST_CASE("Terminal resize: tab stops, the scroll region and the same size")
{
    Emulator emulator(4, 10);

    emulator.feed("\x1b[2;3r");
    emulator.resize(4, 30);
    emulator.feed("\x1b[1;1H\t\t\tx");
    CHECK(test::cursor(emulator) == std::make_pair(0, 25));
    // the region is the whole screen again: LF at the bottom scrolls it all
    emulator.feed("\x1b[4;1Hlast\n");
    CHECK(emulator.scrollbackLines() == 1);

    Emulator same(3, 5);

    same.feed("ab\x1b[2;3r\x1b[3;1H");
    same.resize(3, 5);
    CHECK(test::cursor(same) == std::make_pair(2, 0));
    same.feed("\n");
    CHECK(test::screen(same) == Grid{"ab...", ".....", "....."});
}

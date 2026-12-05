/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal scrolling, as xterm.js 6.0.0 scrolls: LF at the bottom
 *  pushing the top line into the scrollback; DECSTBM (a region homing the
 *  cursor, an invalid one ignored, CSI r the whole screen, a bottom past the
 *  screen as its last row), LF at a region's bottom scrolling only it (into
 *  the scrollback only when the region starts at the top) and LF below a
 *  region at the last row doing nothing; IND (ESC D, C1 U+0084) as LF from
 *  the pending wrap; NEL (ESC E, U+0085) back to column 0; RI (ESC M) at the
 *  region's top inserting a line in the background colour, elsewhere moving
 *  up; SU and SD moving the region's lines with no scrollback, SU's new lines
 *  in the background colour and SD's in the default one.
 */
#include "terminalTesting.h"

using gweni::terminal::Color;
using gweni::terminal::Emulator;
using test::Grid;

namespace
{

//! A 4 x 3 screen of rows "1", "2", "3", "4", the cursor on the last
void numbered(Emulator &emulator)
{
    emulator.feed("1\r\n2\r\n3\r\n4");
}

}//namespace

TEST_CASE("Terminal scroll: LF at the bottom pushes the top line into the scrollback")
{
    Emulator emulator(3, 3);

    emulator.feed("a\r\nb\r\nc\r\nd");
    CHECK(test::scrollback(emulator) == Grid{"a.."});
    CHECK(test::screen(emulator) == Grid{"b..", "c..", "d.."});
    CHECK(test::cursor(emulator) == std::make_pair(2, 1));
}

TEST_CASE("Terminal scroll: DECSTBM sets the region and homes the cursor")
{
    Emulator emulator(4, 3);

    numbered(emulator);
    emulator.feed("\x1b[2;3r");
    CHECK(test::cursor(emulator) == std::make_pair(0, 0));
    // LF at the region's bottom scrolls the region alone, into no scrollback
    emulator.feed("\x1b[3;1H\n");
    CHECK(test::screen(emulator) == Grid{"1..", "3..", "...", "4.."});
    CHECK(emulator.scrollbackLines() == 0);
    // LF below the region at the last row does nothing
    emulator.feed("\x1b[4;2H\n");
    CHECK(test::screen(emulator) == Grid{"1..", "3..", "...", "4.."});
    CHECK(test::cursor(emulator) == std::make_pair(3, 1));
    // an invalid region is ignored: the cursor stays
    emulator.feed("\x1b[3;2r");
    CHECK(test::cursor(emulator) == std::make_pair(3, 1));
    // CSI r is the whole screen again
    emulator.feed("\x1b[r\x1b[4;1H\n");
    CHECK(test::screen(emulator) == Grid{"3..", "...", "4..", "..."});
    CHECK(test::scrollback(emulator) == Grid{"1.."});
}

TEST_CASE("Terminal scroll: a region from the top scrolls into the scrollback")
{
    Emulator emulator(4, 3);

    numbered(emulator);
    emulator.feed("\x1b[1;2r\x1b[2;1H\n");
    CHECK(test::scrollback(emulator) == Grid{"1.."});
    CHECK(test::screen(emulator) == Grid{"2..", "...", "3..", "4.."});

    // a bottom past the screen is its last row
    Emulator past(4, 3);

    numbered(past);
    past.feed("\x1b[2;99r\x1b[4;1H\n");
    CHECK(test::screen(past) == Grid{"1..", "3..", "4..", "..."});
}

TEST_CASE("Terminal scroll: IND and NEL")
{
    Emulator emulator(3, 4);

    emulator.feed("abcd\x1b" "Dx");
    CHECK(test::screen(emulator) == Grid{"abcd", "...x", "...."});
    emulator.feed("\xc2\x84y");
    CHECK(test::screen(emulator) == Grid{"abcd", "...x", "...y"});
    emulator.feed("\x1b" "Ez\xc2\x85w");
    CHECK(test::scrollback(emulator) == Grid{"abcd", "...x"});
    CHECK(test::screen(emulator) == Grid{"...y", "z...", "w..."});
}

TEST_CASE("Terminal scroll: RI")
{
    Emulator emulator(4, 3);

    numbered(emulator);
    emulator.feed("\x1b[44m\x1b[1;2H\x1bM\x1b[0m");
    CHECK(test::screen(emulator) == Grid{"...", "1..", "2..", "3.."});
    CHECK(test::cell(emulator, 0, 0).bg == test::palette16(4));
    CHECK(test::cursor(emulator) == std::make_pair(0, 1));
    // elsewhere it moves up
    emulator.feed("\x1b[3;1H\x1bM");
    CHECK(test::cursor(emulator) == std::make_pair(1, 0));
    // at a region's top it scrolls the region down
    emulator.feed("\x1b[2;3r\x1b[2;1H\x1bM");
    CHECK(test::screen(emulator) == Grid{"...", "...", "1..", "3.."});
}

TEST_CASE("Terminal scroll: SU and SD")
{
    Emulator su(4, 3);

    numbered(su);
    su.feed("\x1b[44m\x1b[S\x1b[0m");
    CHECK(test::screen(su) == Grid{"2..", "3..", "4..", "..."});
    CHECK(su.scrollbackLines() == 0);
    CHECK(test::cell(su, 3, 0).bg == test::palette16(4));
    CHECK(test::cursor(su) == std::make_pair(3, 1));

    Emulator sd(4, 3);

    numbered(sd);
    sd.feed("\x1b[44m\x1b[2T\x1b[0m");
    CHECK(test::screen(sd) == Grid{"...", "...", "1..", "2.."});
    CHECK(test::cell(sd, 0, 0).bg == Color());

    Emulator region(4, 3);

    numbered(region);
    region.feed("\x1b[2;3r\x1b[2S");
    CHECK(test::screen(region) == Grid{"1..", "...", "...", "4.."});
    region.feed("\x1b[r\x1b[1;1H1\x1b[2;1H2\x1b[3;1H3\x1b[2;3r\x1b[99T");
    CHECK(test::screen(region) == Grid{"1..", "...", "...", "4.."});
}

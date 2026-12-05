/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal's alternate screen, as xterm.js 6.0.0's BufferSet
 *  switches: 1049 saving the cursor, entering a screen filled with the
 *  background colour at the same cursor position, and on leaving it giving
 *  back the normal screen as it was and restoring the cursor; 47 and 1047
 *  doing so with no save, the normal screen taking the alternate's cursor
 *  position when it is left (as xterm.js copies it); 1048 saving and
 *  restoring the cursor alone; the alternate screen keeping no scrollback,
 *  the normal one's not shown meanwhile; leaving it clearing it, so the next
 *  entry is blank; entering twice changing nothing; and an alternate screen
 *  entered after the rows shrank while it was unused keeping the lines its
 *  stale capacity holds above it, as xterm.js's does.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;
using test::Grid;

TEST_CASE("Terminal alternate screen: 1049")
{
    Emulator emulator(3, 4);

    emulator.feed("ab\r\ncd\x1b[44m\x1b[?1049h\x1b[0m");
    CHECK(emulator.alternateScreen());
    CHECK(test::screen(emulator) == Grid{"....", "....", "...."});
    CHECK(test::cell(emulator, 0, 0).bg == test::palette16(4));
    CHECK(test::cursor(emulator) == std::make_pair(1, 2));
    emulator.feed("\x1b[1;1Hxyz");
    CHECK(test::screen(emulator) == Grid{"xyz.", "....", "...."});
    emulator.feed("\x1b[?1049l");
    CHECK_FALSE(emulator.alternateScreen());
    CHECK(test::screen(emulator) == Grid{"ab..", "cd..", "...."});
    CHECK(test::cursor(emulator) == std::make_pair(1, 2));
    // the next entry is blank
    emulator.feed("\x1b[?1049h");
    CHECK(test::screen(emulator) == Grid{"....", "....", "...."});
}

TEST_CASE("Terminal alternate screen: 47 and 1047 leave the alternate's cursor")
{
    for(const char *mode:{"47", "1047"})
    {
        CAPTURE(mode);

        Emulator emulator(3, 4);

        emulator.feed(std::string("ab\x1b[?")+mode+"h\x1b[3;3Hq\x1b[?"+mode+"l");
        CHECK(test::screen(emulator) == Grid{"ab..", "....", "...."});
        CHECK(test::cursor(emulator) == std::make_pair(2, 3));
        emulator.feed(std::string("\x1b[?")+mode+"h");
        CHECK(test::screen(emulator) == Grid{"....", "....", "...."});
    }
}

TEST_CASE("Terminal alternate screen: 1048 saves and restores the cursor")
{
    Emulator emulator(3, 4);

    emulator.feed("\x1b[2;3H\x1b[?1048h\x1b[3;1H\x1b[?1048lx");
    CHECK_FALSE(emulator.alternateScreen());
    CHECK(test::screen(emulator) == Grid{"....", "..x.", "...."});
}

TEST_CASE("Terminal alternate screen: no scrollback, and entering twice changes nothing")
{
    Emulator emulator(2, 4);

    emulator.feed("0\r\n1\r\n2");
    REQUIRE(emulator.scrollbackLines() == 1);
    emulator.feed("\x1b[?1049h");
    CHECK(emulator.scrollbackLines() == 0);
    emulator.feed("a\r\nb\r\nc");
    CHECK(emulator.scrollbackLines() == 0);
    CHECK(test::screen(emulator) == Grid{"b...", "c..."});
    emulator.feed("\x1b[?1049h");
    CHECK(test::screen(emulator) == Grid{"b...", "c..."});
    emulator.feed("\x1b[?1049l");
    CHECK(test::scrollback(emulator) == Grid{"0..."});
    CHECK(test::screen(emulator) == Grid{"1...", "2..."});
}

TEST_CASE("Terminal alternate screen: entered after the rows shrank it keeps lines above it")
{
    // xterm.js sets the alternate buffer's lines.maxLength from the rows when
    // it is cleared and lowers it in a resize only while the buffer has
    // lines: made at 4 rows and shrunk to 2 unused, it holds 4 lines, 2 of
    // them above the screen
    Emulator emulator(4, 5);

    emulator.resize(2, 5);
    emulator.feed("\x1b[?1049ha\r\nb\r\nc");
    CHECK(test::scrollback(emulator) == Grid{"a...."});
    CHECK(test::screen(emulator) == Grid{"b....", "c...."});
    emulator.feed("\r\nd\r\ne");
    CHECK(test::scrollback(emulator) == Grid{"b....", "c...."});
    // left, it is cleared at 2 rows: the next entry keeps none
    emulator.feed("\x1b[?1049l\x1b[?1049h\x1b[1;1Hx\r\ny\r\nz");
    CHECK(emulator.scrollbackLines() == 0);
    CHECK(test::screen(emulator) == Grid{"y....", "z...."});
}

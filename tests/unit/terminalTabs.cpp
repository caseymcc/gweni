/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal tab stops, as xterm.js 6.0.0's Buffer keeps them: every
 *  8 columns from 0 at the start; HT to the next stop, or the last column
 *  past the last stop, and nothing at the pending wrap; HTS (ESC H and C1
 *  U+0088) setting a stop; TBC 0 clearing the one under the cursor and TBC 3
 *  every one; CHT and CBT with counts, CBT stopping at column 0.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;
using test::Grid;

namespace
{

int column(const char *bytes, int cols=20)
{
    Emulator emulator(2, cols);

    emulator.feed(bytes);
    return emulator.cursor().col;
}

}//namespace

TEST_CASE("Terminal tabs: the default stops every 8 columns")
{
    Emulator emulator(2, 20);

    emulator.feed("\ta\tb\tc");
    CHECK(test::screen(emulator) == Grid{"........a.......b..c", "...................."});
    CHECK(column("\t") == 8);
    CHECK(column("abc\t") == 8);
    CHECK(column("\t\t") == 16);
    CHECK(column("\t\t\t") == 19);
    // at the pending wrap HT does nothing
    CHECK(column("01234567890123456789\t") == 20);
}

TEST_CASE("Terminal tabs: HTS, TBC 0 and TBC 3")
{
    CHECK(column("\x1b[4G\x1bH\r\t") == 3);
    CHECK(column("\x1b[4G\xc2\x88\r\t") == 3);
    CHECK(column("\x1b[9G\x1b[0g\r\t") == 16);
    CHECK(column("\x1b[9G\x1b[g\r\t") == 16);
    CHECK(column("\x1b[3g\t") == 19);
    CHECK(column("\x1b[3g\x1b[6G\x1bH\x1b[12G\x1bH\r\t\t") == 11);
}

TEST_CASE("Terminal tabs: CHT and CBT")
{
    CHECK(column("\x1b[2I") == 16);
    CHECK(column("\x1b[I") == 8);
    CHECK(column("\x1b[15G\x1b[Z") == 8);
    CHECK(column("\x1b[15G\x1b[2Z") == 0);
    CHECK(column("\x1b[15G\x1b[9Z") == 0);
    CHECK(column("\x1b[9G\x1b[Z") == 0);
}

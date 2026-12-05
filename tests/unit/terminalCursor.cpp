/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal cursor movement, as xterm.js 6.0.0's InputHandler moves
 *  it: CUP and HVP (1-based, empty and 0 parameters as 1, clamped to the
 *  screen), CUU, CUD, CUF, CUB (a count, 0 as 1, clamped), CNL and CPL (to
 *  the line's start), CHA and HPA, VPA, HPR and VPR; a relative move from the
 *  pending wrap starting from the last column; BS (stopping at 0, from the
 *  pending wrap); DECSC/DECRC and CSI s/u saving and restoring the position
 *  and the colours and flags, a restore with nothing saved going home, and
 *  the saved row being xterm.js's absolute one, so a scroll into the
 *  scrollback moves it up; and a count of 2^31 (the parameters' cap,
 *  2^31 - 1) added to the cursor reaching the screen's edge, as xterm.js's
 *  doubles do, not wrapping round.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;
using test::Grid;

namespace
{

std::pair<int, int> after(const char *bytes, int rows=5, int cols=10)
{
    Emulator emulator(rows, cols);

    emulator.feed(bytes);
    return test::cursor(emulator);
}

}//namespace

TEST_CASE("Terminal cursor: CUP and HVP")
{
    CHECK(after("\x1b[3;5H") == std::make_pair(2, 4));
    CHECK(after("\x1b[3;5f") == std::make_pair(2, 4));
    CHECK(after("\x1b[3;5H\x1b[H") == std::make_pair(0, 0));
    CHECK(after("\x1b[;5H") == std::make_pair(0, 4));
    CHECK(after("\x1b[2H") == std::make_pair(1, 0));
    CHECK(after("\x1b[0;0H") == std::make_pair(0, 0));
    CHECK(after("\x1b[99;99H") == std::make_pair(4, 9));
}

TEST_CASE("Terminal cursor: CUU, CUD, CUF, CUB with counts")
{
    CHECK(after("\x1b[3;5H\x1b[A") == std::make_pair(1, 4));
    CHECK(after("\x1b[3;5H\x1b[0A") == std::make_pair(1, 4));
    CHECK(after("\x1b[3;5H\x1b[9A") == std::make_pair(0, 4));
    CHECK(after("\x1b[3;5H\x1b[B") == std::make_pair(3, 4));
    CHECK(after("\x1b[3;5H\x1b[9B") == std::make_pair(4, 4));
    CHECK(after("\x1b[3;5H\x1b[2C") == std::make_pair(2, 6));
    CHECK(after("\x1b[3;5H\x1b[99C") == std::make_pair(2, 9));
    CHECK(after("\x1b[3;5H\x1b[3D") == std::make_pair(2, 1));
    CHECK(after("\x1b[3;5H\x1b[99D") == std::make_pair(2, 0));
}

TEST_CASE("Terminal cursor: CNL, CPL, CHA, HPA, VPA, HPR, VPR")
{
    CHECK(after("\x1b[3;5H\x1b[E") == std::make_pair(3, 0));
    CHECK(after("\x1b[3;5H\x1b[2F") == std::make_pair(0, 0));
    CHECK(after("\x1b[3;5H\x1b[7G") == std::make_pair(2, 6));
    CHECK(after("\x1b[3;5H\x1b[G") == std::make_pair(2, 0));
    CHECK(after("\x1b[3;5H\x1b[8`") == std::make_pair(2, 7));
    CHECK(after("\x1b[3;5H\x1b[5d") == std::make_pair(4, 4));
    CHECK(after("\x1b[3;5H\x1b[3a") == std::make_pair(2, 7));
    CHECK(after("\x1b[3;5H\x1b[e") == std::make_pair(3, 4));
}

TEST_CASE("Terminal cursor: a move from the pending wrap starts at the last column")
{
    CHECK(after("0123456789") == std::make_pair(0, 10));
    CHECK(after("0123456789\x1b[D") == std::make_pair(0, 8));
    CHECK(after("0123456789\x1b[B") == std::make_pair(1, 9));
    CHECK(after("0123456789\b") == std::make_pair(0, 8));
    CHECK(after("\b\b") == std::make_pair(0, 0));
    CHECK(after("ab\b") == std::make_pair(0, 1));
}

TEST_CASE("Terminal cursor: DECSC/DECRC and CSI s/u save the position and the attributes")
{
    for(const auto &pair:{std::make_pair("\x1b" "7", "\x1b" "8"), std::make_pair("\x1b[s", "\x1b[u")})
    {
        Emulator emulator(5, 10);

        emulator.feed(std::string("\x1b[2;3H\x1b[1;31m")+pair.first+"\x1b[0m\x1b[5;5Hy"+pair.second+"X");
        CHECK(test::screen(emulator) == Grid{"..........", "..X.......", "..........", "..........", "....y....."});
        CHECK(test::cell(emulator, 1, 2).fg == test::palette16(1));
        CHECK((test::cell(emulator, 1, 2).flags & gweni::terminal::Bold));
        CHECK(test::cursor(emulator) == std::make_pair(1, 3));
    }

    // nothing saved: home, the default attributes
    Emulator home(3, 10);

    home.feed("\x1b[1;31m\x1b[3;3H\x1b" "8X");
    CHECK(test::cursor(home) == std::make_pair(0, 1));
    CHECK(test::cell(home, 0, 0).fg == gweni::terminal::Color());
}

TEST_CASE("Terminal cursor: the saved row moves up with a scroll into the scrollback")
{
    Emulator emulator(3, 10);

    emulator.feed("\x1b[3;4H\x1b" "7\n\n\x1b" "8X");
    // two lines scrolled into the scrollback: the saved row 2 is now row 0
    CHECK(emulator.scrollbackLines() == 2);
    CHECK(test::screen(emulator) == Grid{"...X......", "..........", ".........."});
}

TEST_CASE("Terminal cursor: a count of 2^31 added to the cursor reaches the edge")
{
    // the fuzzer's seeds 2, 5 and 8, shrunk to "~ CSI 2147483648 a"
    CHECK(after("~\x1b[2147483648a") == std::make_pair(0, 9));
    CHECK(after("~\x1b[2147483648C") == std::make_pair(0, 9));
    CHECK(after("\x1b[2;2H\x1b[2147483648e") == std::make_pair(4, 1));
    CHECK(after("\x1b[2;2H\x1b[2147483648B") == std::make_pair(4, 1));
    CHECK(after("\x1b[2;2H\x1b[2147483648D") == std::make_pair(1, 0));
    // the origin mode adds the region's top to the row
    CHECK(after("\x1b[2;4r\x1b[?6h\x1b[2147483648;2147483648H") == std::make_pair(3, 9));
    CHECK(after("\x1b[2;4r\x1b[?6h\x1b[2147483648d") == std::make_pair(3, 0));
}

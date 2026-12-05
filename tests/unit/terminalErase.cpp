/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal ED 0/1/2 and EL 0/1/2, as xterm.js 6.0.0's InputHandler
 *  erases: from the cursor, to it (inclusive) and all; erased cells taking
 *  the current background colour and nothing else (background-colour erase:
 *  no flags, the default foreground); EL 0 at column 0, EL 2 and ED clearing
 *  the wrapped flag, EL 1 not; an erase cutting a wide character clearing its
 *  other half; ED 1 at the last column clearing the wrapped flag xterm.js
 *  clears (lines.get(j + 1), an index into its whole list: the scrollback's
 *  line, while there is one) and carrying on at the bottom row with no
 *  scrollback, where xterm.js throws; and DECSED/DECSEL (CSI ? J, CSI ? K)
 *  leaving DECSCA-protected cells, which ED and EL erase.
 */
#include "terminalTesting.h"

#include <memory>

using gweni::terminal::Color;
using gweni::terminal::Emulator;
using test::Grid;

namespace
{

Emulator *filled(int rows=4, int cols=6)
{
    Emulator *emulator=new Emulator(rows, cols);
    const char rowsText[]="abcdef";

    for(int row=0; row < rows; ++row)
    {
        const std::string line(static_cast<size_t>(cols), rowsText[row]);

        emulator->feed("\x1b["+std::to_string(row+1)+";1H"+line);
    }
    return emulator;
}

}//namespace

TEST_CASE("Terminal erase: EL 0, 1 and 2")
{
    std::unique_ptr<Emulator> emulator(filled());

    emulator->feed("\x1b[1;3H\x1b[K\x1b[2;3H\x1b[1K\x1b[3;3H\x1b[2K");
    CHECK(test::screen(*emulator) == Grid{"aa....", "...bbb", "......", "dddddd"});
    CHECK(test::cursor(*emulator) == std::make_pair(2, 2));
    emulator->feed("\x1b[4;1H\x1b[0K");
    CHECK(test::screen(*emulator) == Grid{"aa....", "...bbb", "......", "......"});
}

TEST_CASE("Terminal erase: ED 0, 1 and 2")
{
    std::unique_ptr<Emulator> ed0(filled());

    ed0->feed("\x1b[2;3H\x1b[J");
    CHECK(test::screen(*ed0) == Grid{"aaaaaa", "bb....", "......", "......"});

    std::unique_ptr<Emulator> ed1(filled());

    ed1->feed("\x1b[3;3H\x1b[1J");
    CHECK(test::screen(*ed1) == Grid{"......", "......", "...ccc", "dddddd"});

    std::unique_ptr<Emulator> ed2(filled());

    ed2->feed("\x1b[3;3H\x1b[2J");
    CHECK(test::screen(*ed2) == Grid{"......", "......", "......", "......"});
    CHECK(test::cursor(*ed2) == std::make_pair(2, 2));
}

TEST_CASE("Terminal erase: erased cells take the background colour alone")
{
    std::unique_ptr<Emulator> emulator(filled());

    emulator->feed("\x1b[1;4;31;44m\x1b[2;3H\x1b[K\x1b[0m");
    for(int col=2; col < 6; ++col)
    {
        const gweni::terminal::CellView cell=test::cell(*emulator, 1, col);

        CHECK(cell.text.empty());
        CHECK(cell.bg == test::palette16(4));
        CHECK(cell.fg == Color());
        CHECK(cell.flags == 0);
    }
    CHECK(test::cell(*emulator, 1, 1).bg == Color());

    // ED with a 256-colour background, then 2J
    emulator->feed("\x1b[48;5;100m\x1b[2J");
    CHECK(test::cell(*emulator, 3, 5).bg == test::palette256(100));
}

TEST_CASE("Terminal erase: the wrapped flag")
{
    // EL 1 keeps it, EL 0 at column 0 and EL 2 clear it
    const std::pair<const char *, bool> cases[]={
        {"\x1b[1K", true}, {"\x1b[3G\x1b[K", true}, {"\x1b[G\x1b[K", false}, {"\x1b[2K", false},
        {"\x1b[J", true}, {"\x1b[1;1H\x1b[J", false}, {"\x1b[2J", false}};

    for(const auto &erase:cases)
    {
        Emulator emulator(3, 4);

        emulator.feed("abcdefgh\x1b[2;2H");
        REQUIRE(test::wrapped(emulator, 1));
        emulator.feed(erase.first);
        CAPTURE(erase.first);
        CHECK(test::wrapped(emulator, 1) == erase.second);
    }
}

TEST_CASE("Terminal erase: cutting a wide character clears its other half")
{
    Emulator el0(1, 8);

    el0.feed("\xe4\xb8\xad\xe4\xb8\xad\xe4\xb8\xadx\x1b[1;4H\x1b[K");
    CHECK(test::screen(el0) == Grid{"\xe4\xb8\xad~......"});

    Emulator el1(1, 8);

    el1.feed("\xe4\xb8\xad\xe4\xb8\xad\xe4\xb8\xadx\x1b[1;3H\x1b[1K");
    CHECK(test::screen(el1) == Grid{"....\xe4\xb8\xad~x."});
}

TEST_CASE("Terminal erase: ED 1 at the last column clears the wrapped flag xterm.js clears")
{
    // no scrollback: lines.get(1) is the second row
    Emulator top(3, 4);

    top.feed("abcdefgh\x1b[1;4H\x1b[1J");
    CHECK(test::screen(top) == Grid{"....", "efgh", "...."});
    CHECK_FALSE(test::wrapped(top, 1));

    // three lines in the scrollback: lines.get(1) is the scrollback's second
    // line, and the screen's second row keeps its flag
    Emulator scrolled(2, 2);

    scrolled.feed("abcdefghij");
    REQUIRE(test::scrollback(scrolled) == Grid{"ab", "cd", "ef"});
    REQUIRE(scrolled.line(1).wrapped);
    scrolled.feed("\x1b[1;2H\x1b[1J");
    CHECK(test::screen(scrolled) == Grid{"..", "ij"});
    CHECK_FALSE(scrolled.line(1).wrapped);
    CHECK(scrolled.line(2).wrapped);
    CHECK(test::wrapped(scrolled, 1));

    // the bottom row with no scrollback: xterm.js throws (lines.get(2) is
    // undefined) and drops the rest of the write; gweni goes on
    Emulator bottom(2, 4, 0);

    bottom.feed("abcdefgh\x1b[2;4H\x1b[1Jz");
    CHECK(test::screen(bottom) == Grid{"....", "...z"});
}

TEST_CASE("Terminal erase: DECSED and DECSEL leave protected cells")
{
    Emulator emulator(2, 8);

    emulator.feed("\x1b[1\"qAB\x1b[0\"qCD\r\n\x1b[1\"qEF\x1b[2\"qGH\x1b[1;1H\x1b[?K");
    CHECK(test::screen(emulator) == Grid{"AB......", "EFGH...."});
    emulator.feed("\x1b[?2J");
    CHECK(test::screen(emulator) == Grid{"AB......", "EF......"});
    // ED and EL erase them
    emulator.feed("\x1b[2K");
    CHECK(test::screen(emulator) == Grid{"........", "EF......"});
    emulator.feed("\x1b[2J");
    CHECK(test::screen(emulator) == Grid{"........", "........"});
}

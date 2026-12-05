/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal's scrollback: a ring of compressed lines (CompressedLine:
 *  the cells' UTF-8 text and runs of equal attributes). A line scrolled into
 *  it reads back cell for cell as it was on the screen (text, marks, wide
 *  characters, colours, flags, underline styles, the wrapped flag, the
 *  serial); a line of plain text takes a small part of its cells' size; the
 *  ring keeps the newest lines up to its cap (none with a cap of 0); and
 *  ED 3 empties it, leaving the screen and the cursor as they were.
 */
#include "terminalTesting.h"

#include <gweni/terminal/screen.h>

using gweni::terminal::Emulator;
using gweni::terminal::LineView;
using test::Grid;

namespace
{

bool sameCells(const LineView &a, const LineView &b)
{
    if(a.cells.size() != b.cells.size() || a.wrapped != b.wrapped)
        return false;
    for(size_t i=0; i < a.cells.size(); ++i)
    {
        const gweni::terminal::CellView &x=a.cells[i], &y=b.cells[i];

        if(x.text != y.text || x.width != y.width || x.fg != y.fg || x.bg != y.bg || x.flags != y.flags
            || x.underline != y.underline || x.link != y.link)
            return false;
    }
    return true;
}

}//namespace

TEST_CASE("Terminal scrollback: a line reads back as it was on the screen")
{
    Emulator emulator(2, 12);

    // colours, flags, an underline style, a wide character, marks, a lone
    // mark at width 0, blanks between, and a wrap onto the next row
    emulator.feed("\x1b[1;31mab\x1b[0m \x1b[4:3;48;5;200m\xe4\xb8\xad\x1b[0m"
        "e\xcc\x81\x1b[m\xcc\x81 \x1b[38;2;1;2;3mz\x1b[7mqrstu");

    const LineView first=emulator.line(0);
    const LineView second=emulator.line(1);
    const uint64_t serial=emulator.lineSerial(0);

    REQUIRE(second.wrapped);
    emulator.feed("\r\n\r\n");
    REQUIRE(emulator.scrollbackLines() == 2);
    CHECK(sameCells(emulator.line(0), first));
    CHECK(sameCells(emulator.line(1), second));
    CHECK(emulator.lineSerial(0) == serial);
}

TEST_CASE("Terminal scrollback: a line of plain text is stored small")
{
    gweni::terminal::Line line(200, gweni::terminal::Cell());

    for(int i=0; i < 200; ++i)
        line.setCellFromCodepoint(i, static_cast<uint32_t>('a'+i%26), 1, gweni::terminal::Attributes());

    const gweni::terminal::CompressedLine compressed(line);

    // 200 cells of 20 bytes each are 4000 bytes
    CHECK(compressed.bytes() < 400);
    CHECK(compressed.expand().toString() == line.toString());
}

TEST_CASE("Terminal scrollback: the ring keeps the newest lines up to its cap")
{
    Emulator emulator(2, 4, 3);

    for(int i=0; i < 10; ++i)
        emulator.feed(std::to_string(i)+"\r\n");
    CHECK(test::scrollback(emulator) == Grid{"6...", "7...", "8..."});
    CHECK(test::screen(emulator) == Grid{"9...", "...."});

    Emulator none(2, 4, 0);

    none.feed("0\r\n1\r\n2\r\n");
    CHECK(none.scrollbackLines() == 0);
    CHECK(test::screen(none) == Grid{"2...", "...."});
}

TEST_CASE("Terminal scrollback: ED 3 empties it")
{
    Emulator emulator(2, 4);

    emulator.feed("0\r\n1\r\n2\r\n3\x1b[1;2H");
    REQUIRE(emulator.scrollbackLines() == 2);
    emulator.feed("\x1b[3J");
    CHECK(emulator.scrollbackLines() == 0);
    CHECK(test::screen(emulator) == Grid{"2...", "3..."});
    CHECK(test::cursor(emulator) == std::make_pair(0, 1));
}

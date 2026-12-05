/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal's per-line change serials (Emulator::lineSerial(),
 *  Line::serial()), which controls::Terminal compares to find the rows to
 *  draw again: every line starts with a serial of its own; a write gives a
 *  new serial to exactly the lines it changes (a print to its row, a wrap to
 *  the two rows, an erase to the rows it erased) and to no other; printing a
 *  cell over itself, erasing a blank row and moving the cursor or setting
 *  SGR change nothing; and a scroll moves the lines with their serials, so
 *  every row's serial is new and the line that moved up keeps its own.
 */
#include "terminalTesting.h"

#include <set>

using gweni::terminal::Emulator;

namespace
{

std::vector<uint64_t> serials(const Emulator &emulator)
{
    std::vector<uint64_t> out;

    for(int row=0; row < emulator.rows(); ++row)
        out.push_back(emulator.lineSerial(emulator.scrollbackLines()+static_cast<size_t>(row)));
    return out;
}

//! The rows whose serial differs between two snapshots
std::vector<int> changed(const std::vector<uint64_t> &before, const std::vector<uint64_t> &after)
{
    std::vector<int> rows;

    for(size_t i=0; i < before.size(); ++i)
        if(before[i] != after[i])
            rows.push_back(static_cast<int>(i));
    return rows;
}

//! The rows a write changes
std::vector<int> rowsChanged(Emulator &emulator, const char *bytes)
{
    const std::vector<uint64_t> before=serials(emulator);

    emulator.feed(bytes);
    return changed(before, serials(emulator));
}

using Rows=std::vector<int>;

}//namespace

TEST_CASE("Terminal serials: every line has its own")
{
    Emulator emulator(5, 10);
    const std::vector<uint64_t> start=serials(emulator);

    CHECK(std::set<uint64_t>(start.begin(), start.end()).size() == start.size());
}

TEST_CASE("Terminal serials: a write bumps exactly the lines it changes")
{
    Emulator emulator(5, 10);

    CHECK(rowsChanged(emulator, "\x1b[3;1Hhello") == Rows{2});
    CHECK(rowsChanged(emulator, "\x1b[3;1Hhello") == Rows{});
    CHECK(rowsChanged(emulator, "\x1b[3;1Hh") == Rows{});
    CHECK(rowsChanged(emulator, "\x1b[3;2HE") == Rows{2});
    CHECK(rowsChanged(emulator, "\x1b[1;1H\x1b[5B\x1b[31m\x1b[0m\x1b[3;3H") == Rows{});
    // a wrap: the row it leaves and the row it marks wrapped
    CHECK(rowsChanged(emulator, "\x1b[1;8Habcde") == Rows{0, 1});
    // erases
    CHECK(rowsChanged(emulator, "\x1b[3;1H\x1b[K") == Rows{2});
    CHECK(rowsChanged(emulator, "\x1b[3;1H\x1b[K") == Rows{});
    CHECK(rowsChanged(emulator, "\x1b[5;1H\x1b[2K") == Rows{});
    CHECK(rowsChanged(emulator, "\x1b[2J") == Rows{0, 1});
    CHECK(rowsChanged(emulator, "\x1b[2J") == Rows{});
    // an erase with a new background changes the blank rows too
    CHECK(rowsChanged(emulator, "\x1b[44m\x1b[4;1H\x1b[K\x1b[0m") == Rows{3});
}

TEST_CASE("Terminal serials: a scroll moves the lines with their serials")
{
    Emulator emulator(3, 10);

    emulator.feed("a\r\nb\r\nc");

    const std::vector<uint64_t> before=serials(emulator);

    emulator.feed("\n");

    const std::vector<uint64_t> after=serials(emulator);

    CHECK(changed(before, after) == Rows{0, 1, 2});
    CHECK(after[0] == before[1]);
    CHECK(after[1] == before[2]);
    CHECK(emulator.lineSerial(0) == before[0]);
}

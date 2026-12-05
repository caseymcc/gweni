/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Emulator::takeLineEdits(), the line list's edits controls::Terminal
 *  replays as its VirtualList's removeItems()/insertItems(): a new emulator,
 *  a resize, RIS and either buffer made active count as the list replaced
 *  (false); a full-screen scroll into a scrollback not full reports nothing
 *  (the list grows at its end); a scroll at the cap trims the top, a run of
 *  them one merged trim; ED 3 trims the scrollback; IL, DL and a region's
 *  scroll report their deletes and inserts at the lines' indexes. And over
 *  seeded random streams (scrolls, IL/DL, SU/SD, regions, RI, ED 3, the cap
 *  and the alternate screen), the edits replayed on the old list, then the
 *  list extended or cut at its end to the new count, put every line that is
 *  still there at its new index: a line keeps its serial, so the replayed
 *  serial at each index is the emulator's wherever that line was there before.
 */
#include "terminalTesting.h"

#include <gweni/terminal/screen.h>

#include <map>
#include <random>
#include <string>
#include <vector>

using gweni::terminal::Emulator;
using gweni::terminal::LineEdit;

namespace
{

std::vector<uint64_t> serials(const Emulator &emulator)
{
    std::vector<uint64_t> out;
    const size_t count=emulator.scrollbackLines()+static_cast<size_t>(emulator.rows());

    for(size_t i=0; i < count; ++i)
        out.push_back(emulator.lineSerial(i));
    return out;
}

//! The edits replayed on the old serials as a VirtualList replays them, the
//! list then extended (with 0s, which are no serial) or cut at its end
std::vector<uint64_t> replay(std::vector<uint64_t> list, const std::vector<LineEdit> &edits, size_t count)
{
    for(const LineEdit &edit:edits)
    {
        const size_t index=std::min(static_cast<size_t>(edit.index), list.size());
        const size_t amount=static_cast<size_t>(edit.amount);

        switch(edit.kind)
        {
        case LineEdit::Kind::Trim:
            list.erase(list.begin(), list.begin()+static_cast<long>(std::min(amount, list.size())));
            break;
        case LineEdit::Kind::Insert:
            list.insert(list.begin()+static_cast<long>(index), amount, 0);
            break;
        case LineEdit::Kind::Delete:
            list.erase(list.begin()+static_cast<long>(index),
                list.begin()+static_cast<long>(std::min(index+amount, list.size())));
            break;
        }
    }
    list.resize(count, 0);
    return list;
}

std::vector<LineEdit> take(Emulator &emulator)
{
    std::vector<LineEdit> edits;

    REQUIRE(emulator.takeLineEdits(edits));
    return edits;
}

//! The edits so far dropped, whatever they were
void settle(Emulator &emulator)
{
    std::vector<LineEdit> edits;

    emulator.takeLineEdits(edits);
}

LineEdit trim(long long amount) { return {LineEdit::Kind::Trim, 0, amount}; }
LineEdit insert(long long index, long long amount) { return {LineEdit::Kind::Insert, index, amount}; }
LineEdit erase(long long index, long long amount) { return {LineEdit::Kind::Delete, index, amount}; }

}//namespace

TEST_CASE("Terminal line edits: a new list, a resize, RIS and a buffer switch replace it")
{
    Emulator emulator(4, 10, 5);
    std::vector<LineEdit> edits;

    CHECK_FALSE(emulator.takeLineEdits(edits));
    CHECK(emulator.takeLineEdits(edits));
    CHECK(edits.empty());

    emulator.resize(4, 10);
    CHECK(emulator.takeLineEdits(edits));
    emulator.resize(5, 10);
    CHECK_FALSE(emulator.takeLineEdits(edits));

    emulator.feed("\x1b[?1049h");
    CHECK_FALSE(emulator.takeLineEdits(edits));
    emulator.feed("\x1b[?1049l");
    CHECK_FALSE(emulator.takeLineEdits(edits));

    emulator.feed("\x1b" "c");
    CHECK_FALSE(emulator.takeLineEdits(edits));
    emulator.reset(3, 8);
    CHECK_FALSE(emulator.takeLineEdits(edits));
    CHECK(emulator.takeLineEdits(edits));
}

TEST_CASE("Terminal line edits: scrolls, the cap and ED 3")
{
    Emulator emulator(3, 10, 2);

    settle(emulator);
    // into a scrollback with room: nothing moves, the list grows at its end
    emulator.feed("a\r\nb\r\nc\r\nd");
    CHECK(take(emulator).empty());
    CHECK(emulator.scrollbackLines() == 1);

    emulator.feed("\r\ne");
    CHECK(take(emulator).empty());
    CHECK(emulator.scrollbackLines() == 2);

    // at the cap each scroll trims the top, a run of them one trim
    emulator.feed("\r\nf\r\ng\r\nh");
    CHECK(take(emulator) == std::vector<LineEdit>{trim(3)});
    CHECK(emulator.scrollbackLines() == 2);

    emulator.feed("\x1b[3J");
    CHECK(take(emulator) == std::vector<LineEdit>{trim(2)});
    CHECK(emulator.scrollbackLines() == 0);
}

TEST_CASE("Terminal line edits: IL, DL and a region's scroll at the lines' indexes")
{
    Emulator emulator(5, 10, 100);

    settle(emulator);
    emulator.feed("1\r\n2\r\n3\r\n4\r\n5\r\n6");
    take(emulator);
    REQUIRE(emulator.scrollbackLines() == 1);

    // IL at row 1: the bottom line deleted, a line inserted at the cursor's
    emulator.feed("\x1b[2;1H\x1b[L");
    CHECK(take(emulator) == std::vector<LineEdit>{erase(1+4, 1), insert(1+1, 1)});

    // DL at row 2
    emulator.feed("\x1b[3;1H\x1b[M");
    CHECK(take(emulator) == std::vector<LineEdit>{erase(1+2, 1), insert(1+4, 1)});

    // a scroll of the region rows 0..2 from its top: its top line goes to the
    // scrollback, a line comes in after the region's end
    emulator.feed("\x1b[1;3r\x1b[3;1H\n");
    CHECK(take(emulator) == std::vector<LineEdit>{insert(1+3, 1)});
    CHECK(emulator.scrollbackLines() == 2);
}

TEST_CASE("Terminal line edits: replayed, every line that stays is at its new index")
{
    for(unsigned seed=1; seed <= 200; ++seed)
    {
        CAPTURE(seed);

        std::mt19937 random(seed);
        const auto pick=[&random](int n) { return static_cast<int>(random()%static_cast<unsigned>(n)); };
        const int rows=2+pick(7);
        Emulator emulator(rows, 6+pick(10), static_cast<size_t>(pick(12)));
        std::vector<LineEdit> edits;
        std::vector<uint64_t> before=serials(emulator);

        emulator.takeLineEdits(edits);
        for(int step=0; step < 120; ++step)
        {
            std::string bytes;

            for(int part=0; part < 1+pick(4); ++part)
            {
                switch(pick(12))
                {
                case 0: bytes+="x\r\n"; break;
                case 1: bytes+="\x1b[" + std::to_string(1+pick(3)) + "L"; break;
                case 2: bytes+="\x1b[" + std::to_string(1+pick(3)) + "M"; break;
                case 3: bytes+="\x1b[" + std::to_string(1+pick(3)) + "S"; break;
                case 4: bytes+="\x1b[" + std::to_string(1+pick(3)) + "T"; break;
                case 5: bytes+="\x1b[" + std::to_string(1+pick(rows)) + ";" + std::to_string(1+pick(rows)) + "r"; break;
                case 6: bytes+="\x1b[" + std::to_string(1+pick(rows)) + ";1H"; break;
                case 7: bytes+="\x1bM"; break;
                case 8: bytes+="\x1b" "D"; break;
                case 9: bytes+=pick(8) == 0?"\x1b[3J":"\x1b[2J"; break;
                case 10: bytes+=pick(2) == 0?"\x1b[?1049h":"\x1b[?1049l"; break;
                default: bytes+=std::string(1, static_cast<char>('a'+pick(26))); break;
                }
            }
            emulator.feed(bytes);

            const std::vector<uint64_t> after=serials(emulator);

            if(!emulator.takeLineEdits(edits))
            {
                before=after;
                continue;
            }

            const std::vector<uint64_t> replayed=replay(before, edits, after.size());

            std::map<uint64_t, size_t> was;

            for(size_t i=0; i < before.size(); ++i)
                was[before[i]]=i;
            for(size_t i=0; i < after.size(); ++i)
            {
                // a line that was there before: replayed to its index
                if(was.count(after[i]))
                {
                    CAPTURE(step);
                    CAPTURE(i);
                    REQUIRE(replayed[i] == after[i]);
                }
            }
            before=after;
        }
    }
}

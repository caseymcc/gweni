/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal character sets, as xterm.js 6.0.0's CharsetService and
 *  src/common/data/Charsets.ts have them: DEC Special Graphics in G0 (ESC
 *  ( 0) drawing boxes, ESC ( B back to ASCII; G1 (ESC ) 0) through SO and SI;
 *  G2 and G3 through ESC n and ESC o; the national sets (British '#', Dutch
 *  '[' as the first character of "ij", German); an unknown set leaving the
 *  set as it was; ESC % G back to G0 ASCII; DECSC/DECRC saving the set in
 *  use (not the G0..G3 assignments); and only ASCII being mapped.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;

namespace
{

std::string row0(const char *bytes)
{
    Emulator emulator(2, 20);

    emulator.feed(bytes);
    std::string text=test::rowText(emulator.line(emulator.scrollbackLines()));

    return text.substr(0, text.find_last_not_of('.')+1);
}

}//namespace

TEST_CASE("Terminal charsets: DEC Special Graphics in G0")
{
    CHECK(row0("\x1b(0lqqk\x1b(Blqqk") == "\xe2\x94\x8c\xe2\x94\x80\xe2\x94\x80\xe2\x94\x90lqqk");
    CHECK(row0("\x1b(0xmjtunvw`a~") == "\xe2\x94\x82\xe2\x94\x94\xe2\x94\x98\xe2\x94\x9c\xe2\x94\xa4\xe2\x94\xbc\xe2\x94\xb4\xe2\x94\xac\xe2\x97\x86\xe2\x96\x92\xc2\xb7");
    // capitals and digits are not in the set
    CHECK(row0("\x1b(0AZ09") == "AZ09");
    // only ASCII is looked up
    CHECK(row0("\x1b(0\xc3\xa9") == "\xc3\xa9");
}

TEST_CASE("Terminal charsets: G1 through SO and SI, G2 and G3 through ESC n and ESC o")
{
    CHECK(row0("\x1b)0q\x0eq\x0fq") == "q\xe2\x94\x80q");
    CHECK(row0("\x1b*0\x1bnq\x0fq") == "\xe2\x94\x80q");
    CHECK(row0("\x1b+0\x1boq\x0fq") == "\xe2\x94\x80q");
    CHECK(row0("\x1b+0\x1b|q") == "\xe2\x94\x80");
    CHECK(row0("\x1b-0\x1b~q") == "\xe2\x94\x80");
    CHECK(row0("\x1b.0\x1b}q") == "\xe2\x94\x80");
}

TEST_CASE("Terminal charsets: national sets and an unknown one")
{
    CHECK(row0("\x1b(A#") == "\xc2\xa3");
    CHECK(row0("\x1b(4[") == "i");
    CHECK(row0("\x1b(K[\\]{|}~@") == "\xc3\x84\xc3\x96\xc3\x9c\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f\xc2\xa7");
    // ESC ( X is no set: G0 stays DEC Special Graphics
    CHECK(row0("\x1b(0\x1b(Xq") == "\xe2\x94\x80");
}

TEST_CASE("Terminal charsets: ESC % G, and DECSC/DECRC saving the set in use")
{
    CHECK(row0("\x1b(0\x1b%Gq") == "q");
    CHECK(row0("\x1b)0\x0e\x1b%Gq") == "q");
    // saved: DEC; then G0 is ASCII; the restore puts DEC in use again (and
    // the cursor back over the q)
    CHECK(row0("\x1b(0\x1b" "7\x1b(Bq\x1b" "8q") == "\xe2\x94\x80");
    CHECK(row0("\x1b(0x\x1b" "7\x1b(Bq\x1b" "8q") == "\xe2\x94\x82\xe2\x94\x80");
    // the restore sets the set in use, not G0: SI picks G0, ASCII, again
    CHECK(row0("\x1b(0\x1b" "7\x1b(B\x1b" "8q\x0fq") == "\xe2\x94\x80q");
}

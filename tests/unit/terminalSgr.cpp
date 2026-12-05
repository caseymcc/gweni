/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal SGR, as xterm.js 6.0.0's InputHandler.charAttributes()
 *  sets the attributes of what is printed next: each flag and the code that
 *  clears it (22 clearing bold and dim); the 16 colours (30-37, 90-97,
 *  40-47, 100-107), 256 (38;5;n) and RGB (38;2;r;g;b) and the defaults 39
 *  and 49; the colon forms 38:2::r:g:b and 38:5:n, and 38:2:r:g:b read as
 *  xterm.js reads it (the first value in the colour space's slot); missing
 *  values as 0; underline styles 4:0..4:5, a style past 5 or empty as
 *  single, 21 double, 24 none; SGR 0 and an empty SGR resetting, and a
 *  reset inside a list.
 */
#include "terminalTesting.h"

using gweni::terminal::CellView;
using gweni::terminal::Color;
using gweni::terminal::Emulator;
using gweni::terminal::UnderlineStyle;
namespace flag=gweni::terminal;

namespace
{

//! The cell "x" printed after sgr
CellView printed(const std::string &sgr)
{
    Emulator emulator(1, 10);

    emulator.feed(sgr+"x");
    return test::cell(emulator, 0, 0);
}

}//namespace

TEST_CASE("Terminal SGR: each flag and the code that clears it")
{
    const std::pair<const char *, uint16_t> flags[]={
        {"1", flag::Bold}, {"2", flag::Dim}, {"3", flag::Italic}, {"4", flag::Underline}, {"5", flag::Blink},
        {"7", flag::Inverse}, {"8", flag::Hidden}, {"9", flag::Strikethrough}, {"53", flag::Overline}};
    const std::pair<const char *, const char *> clears[]={
        {"1", "22"}, {"2", "22"}, {"3", "23"}, {"4", "24"}, {"5", "25"}, {"7", "27"}, {"8", "28"}, {"9", "29"}, {"53", "55"}};

    for(const auto &f:flags)
    {
        CAPTURE(f.first);
        CHECK(printed(std::string("\x1b[")+f.first+"m").flags == f.second);
    }
    for(const auto &c:clears)
    {
        CAPTURE(c.first);
        CHECK(printed(std::string("\x1b[")+c.first+"m\x1b["+c.second+"m").flags == 0);
    }
    CHECK(printed("\x1b[1;2m").flags == (flag::Bold | flag::Dim));
    CHECK(printed("\x1b[1;3;9m\x1b[23m").flags == (flag::Bold | flag::Strikethrough));
}

TEST_CASE("Terminal SGR: 16, 256 and RGB colours and the defaults")
{
    CHECK(printed("\x1b[31m").fg == test::palette16(1));
    CHECK(printed("\x1b[37m").fg == test::palette16(7));
    CHECK(printed("\x1b[90m").fg == test::palette16(8));
    CHECK(printed("\x1b[97m").fg == test::palette16(15));
    CHECK(printed("\x1b[40m").bg == test::palette16(0));
    CHECK(printed("\x1b[107m").bg == test::palette16(15));
    CHECK(printed("\x1b[38;5;200m").fg == test::palette256(200));
    CHECK(printed("\x1b[38;5;3m").fg == test::palette256(3));
    CHECK(printed("\x1b[48;5;17m").bg == test::palette256(17));
    CHECK(printed("\x1b[38;2;1;2;3m").fg == test::rgb(0x010203));
    CHECK(printed("\x1b[48;2;250;251;252m").bg == test::rgb(0xfafbfc));
    CHECK(printed("\x1b[31;42m\x1b[39m").fg == Color());
    CHECK(printed("\x1b[31;42m\x1b[39m").bg == test::palette16(2));
    CHECK(printed("\x1b[31;42m\x1b[49m").bg == Color());
    // a later colour replaces an earlier one, whatever its form
    CHECK(printed("\x1b[38;2;9;9;9m\x1b[32m").fg == test::palette16(2));
}

TEST_CASE("Terminal SGR: the colon forms and missing values")
{
    CHECK(printed("\x1b[38:2::9:8:7m").fg == test::rgb(0x090807));
    CHECK(printed("\x1b[48:2::9:8:7m").bg == test::rgb(0x090807));
    CHECK(printed("\x1b[38:5:33m").fg == test::palette256(33));
    // no colour-space id: the first value is taken as it
    CHECK(printed("\x1b[38:2:1:2:3m").fg == test::rgb(0x020300));
    // missing values are 0
    CHECK(printed("\x1b[38;5m").fg == test::palette256(0));
    CHECK(printed("\x1b[38;2;1;2m").fg == test::rgb(0x010200));
    // the parameters after a colour go on
    CHECK(printed("\x1b[38;5;1;1m").flags == flag::Bold);
    CHECK(printed("\x1b[38;2;1;2;3;4m").flags == flag::Underline);
}

TEST_CASE("Terminal SGR: underline styles")
{
    const std::pair<const char *, UnderlineStyle> styles[]={
        {"4", UnderlineStyle::Single}, {"4:1", UnderlineStyle::Single}, {"4:2", UnderlineStyle::Double},
        {"4:3", UnderlineStyle::Curly}, {"4:4", UnderlineStyle::Dotted}, {"4:5", UnderlineStyle::Dashed},
        {"4:7", UnderlineStyle::Single}, {"4:", UnderlineStyle::Single}, {"21", UnderlineStyle::Double}};

    for(const auto &style:styles)
    {
        CAPTURE(style.first);

        const CellView cell=printed(std::string("\x1b[")+style.first+"m");

        CHECK(cell.flags == flag::Underline);
        CHECK(cell.underline == style.second);
    }
    CHECK(printed("\x1b[4:3m\x1b[4:0m").flags == 0);
    CHECK(printed("\x1b[4:3m\x1b[24m").flags == 0);
}

TEST_CASE("Terminal SGR: resets")
{
    const CellView zero=printed("\x1b[1;4:3;31;42m\x1b[0m");

    CHECK(zero.flags == 0);
    CHECK(zero.fg == Color());
    CHECK(zero.bg == Color());
    CHECK(printed("\x1b[1;31m\x1b[m").flags == 0);
    // a reset inside a list resets what came before it in the list
    CHECK(printed("\x1b[1;0;3m").flags == flag::Italic);
    CHECK(printed("\x1b[1;31m\x1b[;4m").flags == flag::Underline);
    CHECK(printed("\x1b[1;31m\x1b[;4m").fg == Color());
}

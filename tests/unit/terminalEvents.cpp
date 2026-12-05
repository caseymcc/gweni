/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal's titles, bell and links, as xterm.js 6.0.0's
 *  InputHandler and OscLinkService have them: OSC 0 and 2 set the title
 *  and tell the title handler each time, OSC 1 (the icon name) does not,
 *  RIS keeps the title; BEL counts and tells the bell handler; OSC 8 gives
 *  the cells printed under it the link's URI and id, ends with an empty
 *  URI, a second link ending the first; one opened again with the same id=
 *  and URI has the same id, one with no id= a new one each time; an OSC 8
 *  with no ';' or with parameters but no URI does nothing; SGR 0 keeps the
 *  link, and erased cells take none; and a link whose lines have all been
 *  reset by ED has no URI any more (its markers gone), as in xterm.js.
 */
#include "terminalTesting.h"

#include <vector>

using gweni::terminal::Emulator;

TEST_CASE("Terminal events: titles")
{
    Emulator emulator(2, 5);
    std::vector<std::string> titles;

    emulator.setTitleHandler([&titles](const std::string &title) {titles.push_back(title);});
    emulator.feed("\x1b]0;first\x07");
    CHECK(emulator.title() == "first");
    emulator.feed("\x1b]1;icon\x07");
    CHECK(emulator.title() == "first");
    emulator.feed("\x1b]2;second \xe4\xb8\xad\x1b\\\x1b]2;second \xe4\xb8\xad\x07");
    CHECK(emulator.title() == "second \xe4\xb8\xad");
    emulator.feed("\x1b" "c");
    CHECK(emulator.title() == "second \xe4\xb8\xad");
    CHECK(titles == std::vector<std::string>{"first", "second \xe4\xb8\xad", "second \xe4\xb8\xad"});
}

TEST_CASE("Terminal events: the bell")
{
    Emulator emulator(2, 5);
    int rung=0;

    emulator.setBellHandler([&rung]() {++rung;});
    emulator.feed("a\x07" "b\x07\x07");
    CHECK(emulator.bellCount() == 3);
    CHECK(rung == 3);
    // BEL ending an OSC is no bell
    emulator.feed("\x1b]2;t\x07");
    CHECK(emulator.bellCount() == 3);
}

TEST_CASE("Terminal events: OSC 8 links")
{
    Emulator emulator(2, 20);

    emulator.feed("a\x1b]8;;http://one\x1b\\bc\x1b]8;;\x1b\\d");
    CHECK(test::cell(emulator, 0, 0).link.empty());
    CHECK(test::cell(emulator, 0, 1).link == "http://one");
    CHECK(test::cell(emulator, 0, 2).link == "http://one");
    CHECK(test::cell(emulator, 0, 3).link.empty());

    const uint32_t one=test::cell(emulator, 0, 1).linkId;

    CHECK(one != 0);
    CHECK(test::cell(emulator, 0, 2).linkId == one);
    CHECK(emulator.linkUri(one) == "http://one");
    CHECK(emulator.linkUri(0).empty());

    // a second link ends the first; SGR 0 keeps a link
    emulator.feed("\x1b]8;;http://two\x07" "e\x1b[0mf\x1b]8;;http://three\x07g\x1b]8;;\x07");
    CHECK(test::cell(emulator, 0, 4).link == "http://two");
    CHECK(test::cell(emulator, 0, 5).link == "http://two");
    CHECK(test::cell(emulator, 0, 6).link == "http://three");
    // with no id=, each opening is a new link
    emulator.feed("\x1b]8;;http://one\x07h\x1b]8;;\x07");
    CHECK(test::cell(emulator, 0, 7).linkId != one);
    // with the same id= and URI, the same one
    emulator.feed("\x1b]8;id=x;http://four\x07i\x1b]8;;\x07j\x1b]8;id=x:k=v;http://four\x07k\x1b]8;;\x07");
    CHECK(test::cell(emulator, 0, 8).linkId == test::cell(emulator, 0, 10).linkId);
    CHECK(test::cell(emulator, 0, 9).linkId == 0);
    // no ';', or parameters with no URI: nothing (the link goes on)
    emulator.feed("\x1b]8;;http://five\x07\x1b]8\x07l\x1b]8;id=y;\x07m\x1b]8;;\x07");
    CHECK(test::cell(emulator, 0, 11).link == "http://five");
    CHECK(test::cell(emulator, 0, 12).link == "http://five");
    // erased cells take no link
    emulator.feed("\x1b]8;;http://six\x07\x1b[2;1H\x1b[K\x1b]8;;\x07");
    CHECK(test::cell(emulator, 1, 0).link.empty());
}

TEST_CASE("Terminal events: a link whose lines are all erased has no URI any more")
{
    // OscLinkService keeps a link while a marker of a line it was printed
    // on lives; ED's reset of a line disposes of that line's markers, and
    // the cells printed after under the same link id show no URI, as in
    // xterm.js
    Emulator emulator(3, 10);

    emulator.feed("\x1b]8;;http://gone\x07" "a\x1b[2J\x1b[1;1Hb");
    CHECK(test::cell(emulator, 0, 0).text == "b");
    CHECK(test::cell(emulator, 0, 0).linkId != 0);
    CHECK(test::cell(emulator, 0, 0).link.empty());

    // EL keeps the markers: the link lives
    Emulator el(3, 10);

    el.feed("\x1b]8;;http://kept\x07" "a\x1b[2K\x1b[1;1Hb");
    CHECK(test::cell(el, 0, 0).link == "http://kept");

    // a link printed on two lines lives while one of them does: ED 1 from
    // the second line resets the first (its own line it erases in place)
    Emulator two(3, 10);

    two.feed("\x1b]8;;http://two\x07" "a\r\nb\x1b[2;1H\x1b[1J\x1b[3;1Hc");
    CHECK(test::cell(two, 2, 0).link == "http://two");

    Emulator one(3, 10);

    one.feed("\x1b]8;;http://two\x07" "a\r\nb\x1b[3;1H\x1b[1J\x1b[3;1Hc");
    CHECK(test::cell(one, 2, 0).link.empty());
}

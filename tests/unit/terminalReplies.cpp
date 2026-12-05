/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal's answers to the program's queries, byte for byte as
 *  xterm.js 6.0.0 gives them (InputHandler, termName "xterm"): DA1 and DA2
 *  (none for a parameter past 0), DSR 5 and 6 and DECXCPR (?6, the pending
 *  wrap's column counted), DECRQM for ANSI and DEC modes (set, reset,
 *  permanently set or reset, not recognised), DECRQSS for m, r, " q", "q
 *  and "p and any other (P0$r), and nothing for a kitty keyboard query
 *  (crossterm then falls back on DA1's answer). The OSC 4/10/11/12 colour
 *  reports come from xterm.js's browser Terminal (CoreBrowserTerminal.
 *  _handleColorEvent over its ThemeService; headless xterm.js answers none),
 *  checked against @xterm/xterm 6.0.0 in a Playwright page (#947): rgb:
 *  with 16 bits a channel and ST, from the default palette or the one
 *  given, as OSC 4/10/11 set them (rgb: and # forms) and OSC 104/110 put
 *  them back; replies queue up in order until taken.
 */
#include "terminalTesting.h"

using gweni::terminal::Emulator;
using gweni::terminal::Palette;

namespace
{

std::string reply(const std::string &bytes, int rows=5, int cols=10)
{
    Emulator emulator(rows, cols);

    emulator.feed(bytes);
    return emulator.takeReplies();
}

}//namespace

TEST_CASE("Terminal replies: DA1, DA2, DSR and DECXCPR")
{
    CHECK(reply("\x1b[c") == "\x1b[?1;2c");
    CHECK(reply("\x1b[0c") == "\x1b[?1;2c");
    CHECK(reply("\x1b[1c") == "");
    CHECK(reply("\x1b[>c") == "\x1b[>0;276;0c");
    CHECK(reply("\x1b[>1c") == "");
    CHECK(reply("\x1b[5n") == "\x1b[0n");
    CHECK(reply("\x1b[3;4H\x1b[6n") == "\x1b[3;4R");
    CHECK(reply("\x1b[3;4H\x1b[?6n") == "\x1b[?3;4R");
    CHECK(reply("0123456789\x1b[6n") == "\x1b[1;11R");
    // kitty's keyboard query is no sequence xterm.js answers
    CHECK(reply("\x1b[?u\x1b[c") == "\x1b[?1;2c");
}

TEST_CASE("Terminal replies: DECRQM")
{
    CHECK(reply("\x1b[2$p") == "\x1b[2;4$y");
    CHECK(reply("\x1b[4$p") == "\x1b[4;2$y");
    CHECK(reply("\x1b[4h\x1b[4$p") == "\x1b[4;1$y");
    CHECK(reply("\x1b[12$p") == "\x1b[12;3$y");
    CHECK(reply("\x1b[20$p") == "\x1b[20;2$y");
    CHECK(reply("\x1b[99$p") == "\x1b[99;0$y");
    CHECK(reply("\x1b[?1$p") == "\x1b[?1;2$y");
    CHECK(reply("\x1b[?1h\x1b[?1$p") == "\x1b[?1;1$y");
    CHECK(reply("\x1b[?3$p") == "\x1b[?3;0$y");
    CHECK(reply("\x1b[?7$p") == "\x1b[?7;1$y");
    CHECK(reply("\x1b[?8$p") == "\x1b[?8;3$y");
    CHECK(reply("\x1b[?25l\x1b[?25$p") == "\x1b[?25;2$y");
    CHECK(reply("\x1b[?67$p") == "\x1b[?67;4$y");
    CHECK(reply("\x1b[?1002h\x1b[?1002$p\x1b[?1000$p") == "\x1b[?1002;1$y\x1b[?1000;2$y");
    CHECK(reply("\x1b[?1006h\x1b[?1006$p\x1b[?1016$p") == "\x1b[?1006;1$y\x1b[?1016;2$y");
    CHECK(reply("\x1b[?1005$p\x1b[?1015$p") == "\x1b[?1005;4$y\x1b[?1015;4$y");
    CHECK(reply("\x1b[?1048$p") == "\x1b[?1048;1$y");
    CHECK(reply("\x1b[?1049h\x1b[?1049$p\x1b[?47$p") == "\x1b[?1049;1$y\x1b[?47;1$y");
    CHECK(reply("\x1b[?2004h\x1b[?2004$p\x1b[?2026$p") == "\x1b[?2004;1$y\x1b[?2026;2$y");
    CHECK(reply("\x1b[?12h\x1b[?12$p") == "\x1b[?12;1$y");
    CHECK(reply("\x1b[?9999$p") == "\x1b[?9999;0$y");
}

TEST_CASE("Terminal replies: DECRQSS")
{
    CHECK(reply("\x1bP$qm\x1b\\") == "\x1bP1$r0m\x1b\\");
    CHECK(reply("\x1b[1;31m\x1bP$qm\x1b\\") == "\x1bP1$r0m\x1b\\");
    CHECK(reply("\x1b[2;4r\x1bP$qr\x1b\\") == "\x1bP1$r2;4r\x1b\\");
    // the options' cursor style, not DECSCUSR's: mode 12 sets the blink
    CHECK(reply("\x1b[5 q\x1bP$q q\x1b\\") == "\x1bP1$r2 q\x1b\\");
    CHECK(reply("\x1b[?12h\x1bP$q q\x1b\\") == "\x1bP1$r1 q\x1b\\");
    CHECK(reply("\x1bP$q\"q\x1b\\") == "\x1bP1$r0\"q\x1b\\");
    CHECK(reply("\x1b[1\"q\x1bP$q\"q\x1b\\") == "\x1bP1$r1\"q\x1b\\");
    CHECK(reply("\x1bP$q\"p\x1b\\") == "\x1bP1$r61;1\"p\x1b\\");
    CHECK(reply("\x1bP$qx\x1b\\") == "\x1bP0$r\x1b\\");
    // any other DCS is dropped
    CHECK(reply("\x1bPq#0;2;0;0;0\x1b\\\x1bP+q544e\x1b\\") == "");
}

TEST_CASE("Terminal replies: OSC 10, 11, 12 and 4 report the palette")
{
    CHECK(reply("\x1b]10;?\x07") == "\x1b]10;rgb:ffff/ffff/ffff\x1b\\");
    CHECK(reply("\x1b]11;?\x1b\\") == "\x1b]11;rgb:0000/0000/0000\x1b\\");
    CHECK(reply("\x1b]12;?\x07") == "\x1b]12;rgb:ffff/ffff/ffff\x1b\\");
    CHECK(reply("\x1b]4;1;?\x07") == "\x1b]4;1;rgb:cccc/0000/0000\x1b\\");
    CHECK(reply("\x1b]4;1;?;200;?\x07") == "\x1b]4;1;rgb:cccc/0000/0000\x1b\\\x1b]4;200;rgb:ffff/0000/d7d7\x1b\\");
    // OSC 10 with two slots goes on to 11
    CHECK(reply("\x1b]10;?;?\x07") == "\x1b]10;rgb:ffff/ffff/ffff\x1b\\\x1b]11;rgb:0000/0000/0000\x1b\\");
    // an index past 255 or not a number is skipped
    CHECK(reply("\x1b]4;256;?;x;?;7;?\x07") == "\x1b]4;7;rgb:d3d3/d7d7/cfcf\x1b\\");

    Emulator given(2, 5);
    Palette palette;

    palette.foreground=0x123456;
    palette.ansi[3]=0xa0b0c0;
    given.setPalette(palette);
    given.feed("\x1b]10;?\x07\x1b]4;3;?\x07");
    CHECK(given.takeReplies() == "\x1b]10;rgb:1212/3434/5656\x1b\\\x1b]4;3;rgb:a0a0/b0b0/c0c0\x1b\\");
}

TEST_CASE("Terminal replies: OSC 4, 10 and 11 set colours, OSC 104 and 110 restore them")
{
    CHECK(reply("\x1b]4;1;rgb:12/34/56\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:1212/3434/5656\x1b\\");
    CHECK(reply("\x1b]4;1;rgb:f/0/8\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:ffff/0000/8888\x1b\\");
    CHECK(reply("\x1b]4;1;rgb:fff/000/800\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:ffff/0000/8080\x1b\\");
    CHECK(reply("\x1b]4;1;#abc\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:a0a0/b0b0/c0c0\x1b\\");
    CHECK(reply("\x1b]4;1;#a1b2c3\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:a1a1/b2b2/c3c3\x1b\\");
    CHECK(reply("\x1b]4;1;bogus\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:cccc/0000/0000\x1b\\");
    CHECK(reply("\x1b]4;1;#123456\x07\x1b]104;1\x07\x1b]4;1;?\x07") == "\x1b]4;1;rgb:cccc/0000/0000\x1b\\");
    CHECK(reply("\x1b]4;1;#123456;2;#123456\x07\x1b]104\x07\x1b]4;2;?\x07") == "\x1b]4;2;rgb:4e4e/9a9a/0606\x1b\\");
    CHECK(reply("\x1b]10;#abcdef\x07\x1b]10;?\x07") == "\x1b]10;rgb:abab/cdcd/efef\x1b\\");
    CHECK(reply("\x1b]10;#abcdef\x07\x1b]110\x07\x1b]10;?\x07") == "\x1b]10;rgb:ffff/ffff/ffff\x1b\\");
    CHECK(reply("\x1b]11;rgb:1111/2222/3333\x07\x1b]11;?\x07") == "\x1b]11;rgb:1111/2222/3333\x1b\\");
}

TEST_CASE("Terminal replies: they queue in order until taken")
{
    Emulator emulator(2, 5);

    emulator.feed("\x1b[5n\x1b[c");
    emulator.feed("\x1b[>c");
    CHECK(emulator.takeReplies() == "\x1b[0n\x1b[?1;2c\x1b[>0;276;0c");
    CHECK(emulator.takeReplies() == "");
}

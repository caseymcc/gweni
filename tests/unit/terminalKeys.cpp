/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal::encodeKey(), the bytes xterm.js 6.0.0's Keyboard.ts
 *  (evaluateKeyboardEvent) gives each key: the arrows, Home and End in their
 *  CSI forms, their SS3 forms in application cursor mode and their CSI 1;m
 *  forms with modifiers (Meta+arrow nothing); Insert (none with Shift or
 *  Ctrl), Delete and PgUp/PgDn (Shift scrolling the view, Ctrl the only
 *  modifier sent); F1-F4 in SS3 and F5-F12 as CSI n~, with modifiers;
 *  Enter and Shift+Enter both CR, Alt+Enter ESC CR; Backspace DEL and
 *  Ctrl+Backspace BS; Tab, Shift+Tab (CSI Z), Escape; Ctrl+letter as C0
 *  (Ctrl+J LF), Ctrl+Space NUL, Ctrl+[ \ ] and the digit row's controls,
 *  Ctrl+_ and Ctrl+@ from the typed character; Alt as an ESC prefix (with
 *  the digit row's shifted characters and a dead key); printable keys as
 *  their text; the keypad as its text in DECKPAM as out of it (Keyboard.ts
 *  has no application keypad); and the Mac rules (Option typing, Cmd+A).
 *  Then paste (CR for each line break, ESC[200~ and ESC[201~ under 2004,
 *  an ESC[201~ inside the text removed) and the focus reports.
 */
#include <doctest/doctest.h>

#include <gweni/terminal/input.h>

#include <string>

using namespace gweni::terminal;

namespace
{

std::string key(Key k, uint8_t modifiers=0, const std::string &text="", bool appCursor=false)
{
    KeyEvent event;

    event.key=k;
    event.modifiers=modifiers;
    event.text=text;
    return encodeKey(event, appCursor).bytes;
}

const std::string ESC="\x1b";

}//namespace

TEST_CASE("Terminal keys: arrows, Home and End")
{
    const std::pair<Key, char> keys[]={{Key::Up, 'A'}, {Key::Down, 'B'}, {Key::Right, 'C'}, {Key::Left, 'D'},
        {Key::Home, 'H'}, {Key::End, 'F'}};

    for(const auto &k:keys)
    {
        CAPTURE(k.second);

        const std::string f(1, k.second);

        CHECK(key(k.first) == ESC+"["+f);
        CHECK(key(k.first, 0, "", true) == ESC+"O"+f);
        CHECK(key(k.first, Shift) == ESC+"[1;2"+f);
        CHECK(key(k.first, Alt) == ESC+"[1;3"+f);
        CHECK(key(k.first, Shift | Alt) == ESC+"[1;4"+f);
        CHECK(key(k.first, Ctrl) == ESC+"[1;5"+f);
        CHECK(key(k.first, Ctrl, "", true) == ESC+"[1;5"+f);
        CHECK(key(k.first, Ctrl | Shift) == ESC+"[1;6"+f);
    }
    // Meta with an arrow sends nothing; with Home it is a modifier (9)
    CHECK(key(Key::Up, Meta) == "");
    CHECK(key(Key::Home, Meta) == ESC+"[1;9H");
}

TEST_CASE("Terminal keys: Insert, Delete, PgUp and PgDn")
{
    CHECK(key(Key::Insert) == ESC+"[2~");
    CHECK(key(Key::Insert, Alt) == ESC+"[2~");
    CHECK(key(Key::Insert, Shift) == "");
    CHECK(key(Key::Insert, Ctrl) == "");
    CHECK(key(Key::Delete) == ESC+"[3~");
    CHECK(key(Key::Delete, Shift) == ESC+"[3;2~");
    CHECK(key(Key::Delete, Ctrl | Alt) == ESC+"[3;7~");
    CHECK(key(Key::PageUp) == ESC+"[5~");
    CHECK(key(Key::PageDown) == ESC+"[6~");
    CHECK(key(Key::PageUp, Ctrl) == ESC+"[5;5~");
    CHECK(key(Key::PageDown, Ctrl | Alt) == ESC+"[6;7~");
    CHECK(key(Key::PageUp, Alt) == ESC+"[5~");

    KeyEvent shiftPageUp;

    shiftPageUp.key=Key::PageUp;
    shiftPageUp.modifiers=Shift;

    const KeyResult scrolled=encodeKey(shiftPageUp, false);

    CHECK(scrolled.action == KeyAction::PageUp);
    CHECK(scrolled.bytes.empty());
    shiftPageUp.key=Key::PageDown;
    CHECK(encodeKey(shiftPageUp, false).action == KeyAction::PageDown);
}

TEST_CASE("Terminal keys: F1 to F12")
{
    CHECK(key(Key::F1) == ESC+"OP");
    CHECK(key(Key::F2) == ESC+"OQ");
    CHECK(key(Key::F3) == ESC+"OR");
    CHECK(key(Key::F4) == ESC+"OS");
    CHECK(key(Key::F1, Shift) == ESC+"[1;2P");
    CHECK(key(Key::F4, Ctrl) == ESC+"[1;5S");

    const std::pair<Key, const char *> rest[]={{Key::F5, "15"}, {Key::F6, "17"}, {Key::F7, "18"}, {Key::F8, "19"},
        {Key::F9, "20"}, {Key::F10, "21"}, {Key::F11, "23"}, {Key::F12, "24"}};

    for(const auto &f:rest)
    {
        CAPTURE(f.second);
        CHECK(key(f.first) == ESC+"["+f.second+"~");
        CHECK(key(f.first, Ctrl) == ESC+"["+f.second+";5~");
        CHECK(key(f.first, Shift | Alt) == ESC+"["+f.second+";4~");
    }
}

TEST_CASE("Terminal keys: Enter, Backspace, Tab and Escape")
{
    CHECK(key(Key::Enter) == "\r");
    CHECK(key(Key::Enter, Shift) == "\r");
    CHECK(key(Key::Enter, Ctrl) == "\r");
    CHECK(key(Key::Enter, Alt) == ESC+"\r");
    CHECK(key(Key::Backspace) == "\x7f");
    CHECK(key(Key::Backspace, Ctrl) == "\b");
    CHECK(key(Key::Backspace, Alt) == ESC+"\x7f");
    CHECK(key(Key::Backspace, Ctrl | Alt) == ESC+"\b");
    CHECK(key(Key::Tab) == "\t");
    CHECK(key(Key::Tab, Shift) == ESC+"[Z");
    CHECK(key(Key::Tab, Ctrl) == "\t");
    CHECK(key(Key::Escape) == ESC);
    CHECK(key(Key::Escape, Alt) == ESC+ESC);
}

TEST_CASE("Terminal keys: Ctrl")
{
    CHECK(key(Key::A, Ctrl, "a") == "\x01");
    CHECK(key(Key::C, Ctrl, "c") == "\x03");
    CHECK(key(Key::J, Ctrl, "j") == "\n");
    CHECK(key(Key::Z, Ctrl, "z") == "\x1a");
    CHECK(key(Key::Space, Ctrl, " ") == std::string(1, '\0'));
    CHECK(key(Key::BracketLeft, Ctrl, "[") == ESC);
    CHECK(key(Key::Backslash, Ctrl, "\\") == "\x1c");
    CHECK(key(Key::BracketRight, Ctrl, "]") == "\x1d");
    CHECK(key(Key::Digit6, Ctrl, "6") == "\x1e");
    CHECK(key(Key::Digit3, Ctrl, "3") == ESC);
    CHECK(key(Key::Digit7, Ctrl, "7") == "\x1f");
    CHECK(key(Key::Digit8, Ctrl, "8") == "\x7f");
    CHECK(key(Key::Digit2, Ctrl, "2") == "");
    CHECK(key(Key::Minus, Ctrl, "-") == "");
    // Ctrl+Shift: from the character typed
    CHECK(key(Key::Minus, Ctrl | Shift, "_") == "\x1f");
    CHECK(key(Key::Digit2, Ctrl | Shift, "@") == std::string(1, '\0'));
    CHECK(key(Key::A, Ctrl | Shift, "A") == "");
}

TEST_CASE("Terminal keys: Alt as an ESC prefix")
{
    CHECK(key(Key::X, Alt, "x") == ESC+"x");
    CHECK(key(Key::X, Alt | Shift, "X") == ESC+"X");
    CHECK(key(Key::A, Alt | Ctrl, "a") == ESC+"\x01");
    CHECK(key(Key::Digit1, Alt, "1") == ESC+"1");
    CHECK(key(Key::Digit1, Alt | Shift, "!") == ESC+"!");
    CHECK(key(Key::Slash, Alt | Shift, "?") == ESC+"?");
    CHECK(key(Key::Space, Alt, " ") == ESC+" ");
    CHECK(key(Key::Space, Alt | Ctrl, " ") == ESC+std::string(1, '\0'));

    // a dead key whose keyCode is no letter's: the letter of its physical
    // key (ev.code), and the event cancelled
    KeyEvent dead;

    dead.key=Key::Other;
    dead.modifiers=Alt;
    dead.dead=true;
    dead.physical=Key::E;

    const KeyResult result=encodeKey(dead, false);

    CHECK(result.bytes == ESC+"e");
    CHECK(result.cancel);
}

TEST_CASE("Terminal keys: printable keys and the keypad")
{
    CHECK(key(Key::A, 0, "a") == "a");
    CHECK(key(Key::A, Shift, "A") == "A");
    CHECK(key(Key::Digit1, Shift, "!") == "!");
    CHECK(key(Key::Quote, 0, "\xc3\xa4") == "\xc3\xa4");
    CHECK(key(Key::Space, 0, " ") == "");
    // the keypad types its characters, in DECKPAM too: Keyboard.ts has no
    // application keypad
    CHECK(key(Key::Keypad5, 0, "5") == "5");
    CHECK(key(Key::KeypadAdd, 0, "+") == "+");
    CHECK(key(Key::KeypadDecimal, 0, ".") == ".");
    CHECK(key(Key::Enter) == "\r");
}

TEST_CASE("Terminal keys: the Mac rules")
{
    KeyEvent option;

    option.key=Key::X;
    option.modifiers=Alt;
    option.text="\xe2\x89\x88";

    KeyOptions mac;

    mac.isMac=true;
    // Option types its character (through the input event, not here)
    CHECK(encodeKey(option, false, mac).bytes == "");
    mac.macOptionIsMeta=true;
    CHECK(encodeKey(option, false, mac).bytes == ESC+"x");

    KeyEvent commandA;

    commandA.key=Key::A;
    commandA.modifiers=Meta;
    commandA.text="a";
    mac.macOptionIsMeta=false;
    CHECK(encodeKey(commandA, false, mac).action == KeyAction::SelectAll);
}

TEST_CASE("Terminal keys: paste")
{
    CHECK(encodePaste("a\nb\r\nc\rd", false) == "a\rb\rc\rd");
    CHECK(encodePaste("a\nb", true) == "\x1b[200~a\rb\x1b[201~");
    // an end of paste inside the text is removed, so the text cannot end
    // the paste early (xterm.js 6.0.0 leaves it in)
    CHECK(encodePaste("x\x1b[201~y", true) == "\x1b[200~xy\x1b[201~");
    CHECK(encodePaste("x\x1b[20\x1b[201~1~y", true) == "\x1b[200~xy\x1b[201~");
    CHECK(encodePaste("x\x1b[201~y", false) == "x\x1b[201~y");
}

TEST_CASE("Terminal keys: focus")
{
    CHECK(encodeFocus(true, true) == "\x1b[I");
    CHECK(encodeFocus(false, true) == "\x1b[O");
    CHECK(encodeFocus(true, false) == "");
    CHECK(encodeFocus(false, false) == "");
}

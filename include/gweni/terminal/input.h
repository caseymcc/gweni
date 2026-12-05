/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Ported from xterm.js (src/common/input/Keyboard.ts, src/common/services/
 *  CoreMouseService.ts, src/browser/Clipboard.ts): Copyright (c) 2014-2019
 *  The xterm.js authors. All rights reserved. Copyright (c) 2012-2013,
 *  Christopher Jeffrey (MIT License).
 *
 *  What a terminal sends the program for the user's input, as xterm.js
 *  6.0.0 sends it: keys (encodeKey(), Keyboard.ts's evaluateKeyboardEvent),
 *  mouse reports (encodeMouse(), CoreMouseService), pastes and focus
 *  changes. Pure functions of the input and the modes (Emulator::modes());
 *  the key enum is this module's own, its values the DOM keyCodes
 *  Keyboard.ts switches on, and the control maps gweni's keys onto it.
 */

#ifndef _gweni_terminal_input_h_
#define _gweni_terminal_input_h_

#include <gweni/export.h>
#include <gweni/terminal/types.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace gweni
{
namespace terminal
{

//! A key, by the DOM keyCode xterm.js reads for it (US positions)
enum class Key : uint16_t
{
    None=0,
    Backspace=8,
    Tab=9,
    Enter=13,
    Escape=27,
    Space=32,
    PageUp=33,
    PageDown=34,
    End=35,
    Home=36,
    Left=37,
    Up=38,
    Right=39,
    Down=40,
    Insert=45,
    Delete=46,
    Digit0=48, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9,
    A=65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Keypad0=96, Keypad1, Keypad2, Keypad3, Keypad4, Keypad5, Keypad6, Keypad7, Keypad8, Keypad9,
    KeypadMultiply=106,
    KeypadAdd=107,
    KeypadSubtract=109,
    KeypadDecimal=110,
    KeypadDivide=111,
    F1=112, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Semicolon=186,
    Equal=187,
    Comma=188,
    Minus=189,
    Period=190,
    Slash=191,
    Backquote=192,
    BracketLeft=219,
    Backslash=220,
    BracketRight=221,
    Quote=222,
    //! Any key with no keyCode above (229 while an input method composes)
    Other=229
};

enum Modifier : uint8_t
{
    Shift=1,
    Alt=2,
    Ctrl=4,
    Meta=8
};

struct KeyEvent
{
    Key key=Key::None;
    //! Modifier bits
    uint8_t modifiers=0;
    //! What the key types with the layout and Shift (DOM key), UTF-8; empty
    //! for a key that types nothing
    std::string text;
    //! A dead key (DOM key "Dead"), its physical key's letter in physical
    bool dead=false;
    Key physical=Key::None;
};

enum class KeyAction : uint8_t
{
    Send,
    //! Shift+PgUp/PgDn: scroll the view a page; nothing is sent
    PageUp,
    PageDown,
    //! Cmd+A on a Mac
    SelectAll
};

struct KeyResult
{
    KeyAction action=KeyAction::Send;
    //! The bytes to send; empty when the key sends none here (a plain
    //! printable key's text and an Option character on a Mac come through
    //! the text input instead)
    std::string bytes;
    //! The key's own default action should not run
    bool cancel=false;
};

struct KeyOptions
{
    bool isMac=false;
    //! On a Mac, Option is Alt (an ESC prefix) rather than typing characters
    bool macOptionIsMeta=false;
};

//! The bytes a key sends; applicationCursorKeys is DECCKM (mode 1). The
//! keypad keys send their text whatever DECKPAM says, as in xterm.js. A key
//! whose bytes are its own text (a printable key with no Ctrl, Alt or Meta)
//! is sent once: here or as the text it types, not both (xterm.js's keydown
//! leaves an A-Z typed so to its keypress).
GWENI_EXPORT KeyResult encodeKey(const KeyEvent &event, bool applicationCursorKeys, const KeyOptions &options=KeyOptions());

//! xterm.js's CoreMouseButton
enum class MouseButton : uint8_t
{
    Left=0,
    Middle=1,
    Right=2,
    None=3,
    Wheel=4,
    Aux1=8, Aux2, Aux3, Aux4, Aux5, Aux6, Aux7, Aux8
};

//! xterm.js's CoreMouseAction: the wheel turns Up (toward the top) or Down,
//! or sideways
enum class MouseAction : uint8_t
{
    Up=0,
    Down=1,
    WheelLeft=2,
    WheelRight=3,
    Move=32
};

struct MouseEvent
{
    //! The cell, from 0
    int col=0;
    int row=0;
    //! The position in pixels, for SGR pixels (1016)
    int x=0;
    int y=0;
    MouseButton button=MouseButton::Left;
    MouseAction action=MouseAction::Down;
    bool shift=false;
    bool alt=false;
    bool ctrl=false;
};

//! The report for one mouse event (CoreMouseService.triggerMouseEvent()),
//! empty when the protocol reports no such event, it lies outside the
//! rows x cols screen or does not fit the X10 encoding's bytes. The X10
//! encoding's bytes are raw, not UTF-8.
GWENI_EXPORT std::string encodeMouse(const MouseEvent &event, MouseProtocol protocol, MouseEncoding encoding, int rows, int cols);

//! encodeMouse() keeping the last event reported, as CoreMouseService does,
//! so a move that repeats it is not reported again
class GWENI_EXPORT MouseEncoder
{
public:
    std::string encode(const MouseEvent &event, MouseProtocol protocol, MouseEncoding encoding, int rows, int cols);
    void reset() {m_hasLast=false;}

private:
    MouseEvent m_last;
    bool m_hasLast=false;
};

//! A paste: each CR LF or LF a CR, and under bracketed paste (2004)
//! between ESC [ 200 ~ and ESC [ 201 ~ with any ESC [ 201 ~ inside the text
//! removed, so the text cannot end the paste early (xterm.js 6.0.0 leaves
//! one in; gweni's one divergence here)
GWENI_EXPORT std::string encodePaste(std::string_view text, bool bracketedPaste);

//! The focus report (1004): CSI I in, CSI O out, nothing without the mode
GWENI_EXPORT std::string encodeFocus(bool focused, bool sendFocus);

}//namespace terminal
}//namespace gweni

#endif//_gweni_terminal_input_h_

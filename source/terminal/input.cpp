/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Ported from xterm.js (src/common/input/Keyboard.ts, src/common/services/
 *  CoreMouseService.ts, src/browser/Clipboard.ts and CoreBrowserTerminal's
 *  focus handlers): Copyright (c) 2014-2019 The xterm.js authors. All
 *  rights reserved. Copyright (c) 2012-2013, Christopher Jeffrey (MIT
 *  License).
 *
 *  encodeKey() is evaluateKeyboardEvent() case for case, keyed on the
 *  same keyCodes; encodeMouse() is triggerMouseEvent() with its protocols'
 *  restrict() and its encodings, less the repeated-move check MouseEncoder
 *  adds.
 */

#include <gweni/terminal/input.h>

namespace gweni
{
namespace terminal
{

namespace
{

const std::string ESC="\x1b";

//! KEYCODE_KEY_MAPPINGS: the digit row's and the punctuation keys'
//! characters, unshifted and shifted
const char *keyMapping(Key key, bool shift)
{
    switch(key)
    {
    case Key::Digit0: return shift ? ")" : "0";
    case Key::Digit1: return shift ? "!" : "1";
    case Key::Digit2: return shift ? "@" : "2";
    case Key::Digit3: return shift ? "#" : "3";
    case Key::Digit4: return shift ? "$" : "4";
    case Key::Digit5: return shift ? "%" : "5";
    case Key::Digit6: return shift ? "^" : "6";
    case Key::Digit7: return shift ? "&" : "7";
    case Key::Digit8: return shift ? "*" : "8";
    case Key::Digit9: return shift ? "(" : "9";
    case Key::Semicolon: return shift ? ":" : ";";
    case Key::Equal: return shift ? "+" : "=";
    case Key::Comma: return shift ? "<" : ",";
    case Key::Minus: return shift ? "_" : "-";
    case Key::Period: return shift ? ">" : ".";
    case Key::Slash: return shift ? "?" : "/";
    case Key::Backquote: return shift ? "~" : "`";
    case Key::BracketLeft: return shift ? "{" : "[";
    case Key::Backslash: return shift ? "|" : "\\";
    case Key::BracketRight: return shift ? "}" : "]";
    case Key::Quote: return shift ? "\"" : "'";
    default: return nullptr;
    }
}

//! Whether text is one UTF-16 unit, as ev.key.length === 1 asks: one
//! codepoint below U+10000
bool singleUnit(const std::string &text)
{
    if(text.empty())
        return false;

    const unsigned char lead=static_cast<unsigned char>(text[0]);
    const size_t length=lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;

    return text.size() == length && length < 4;
}

//! CSI 1;m <final>, the modifiers' parameter being their bits plus 1
std::string modified(int modifiers, const char *middle, char final)
{
    return ESC+"["+middle+std::to_string(modifiers+1)+final;
}

}//namespace

KeyResult encodeKey(const KeyEvent &ev, bool applicationCursorMode, const KeyOptions &options)
{
    KeyResult result;
    const bool shift=(ev.modifiers & Shift) != 0;
    const bool alt=(ev.modifiers & Alt) != 0;
    const bool ctrl=(ev.modifiers & Ctrl) != 0;
    const bool meta=(ev.modifiers & Meta) != 0;
    const int modifiers=(shift ? 1 : 0) | (alt ? 2 : 0) | (ctrl ? 4 : 0) | (meta ? 8 : 0);
    const int keyCode=static_cast<int>(ev.key);
    // the arrows, Home and End: CSI 1;m X with modifiers, SS3 X in
    // application cursor mode, else CSI X
    const auto cursorKey=[&](char final)
    {
        if(modifiers)
            result.bytes=modified(modifiers, "1;", final);
        else
            result.bytes=ESC+(applicationCursorMode ? "O" : "[")+final;
    };
    // F1-F4: CSI 1;m X with modifiers, else SS3 X
    const auto ss3Key=[&](char final)
    {
        result.bytes=modifiers ? modified(modifiers, "1;", final) : ESC+"O"+final;
    };
    // CSI n;m ~ with modifiers, else CSI n ~
    const auto tildeKey=[&](const char *number)
    {
        result.bytes=modifiers ? ESC+"["+number+";"+std::to_string(modifiers+1)+"~" : ESC+"["+number+"~";
    };

    switch(ev.key)
    {
    case Key::Backspace:
        result.bytes=ctrl ? "\b" : "\x7f";
        if(alt)
            result.bytes=ESC+result.bytes;
        break;
    case Key::Tab:
        if(shift)
        {
            result.bytes=ESC+"[Z";
            break;
        }
        result.bytes="\t";
        result.cancel=true;
        break;
    case Key::Enter:
        result.bytes=alt ? ESC+"\r" : "\r";
        result.cancel=true;
        break;
    case Key::Escape:
        result.bytes=alt ? ESC+ESC : ESC;
        result.cancel=true;
        break;
    case Key::Left:
        if(!meta)
            cursorKey('D');
        break;
    case Key::Right:
        if(!meta)
            cursorKey('C');
        break;
    case Key::Up:
        if(!meta)
            cursorKey('A');
        break;
    case Key::Down:
        if(!meta)
            cursorKey('B');
        break;
    case Key::Insert:
        if(!shift && !ctrl)
            result.bytes=ESC+"[2~";
        break;
    case Key::Delete:
        tildeKey("3");
        break;
    case Key::Home:
        cursorKey('H');
        break;
    case Key::End:
        cursorKey('F');
        break;
    case Key::PageUp:
        if(shift)
            result.action=KeyAction::PageUp;
        else if(ctrl)
            result.bytes=ESC+"[5;"+std::to_string(modifiers+1)+"~";
        else
            result.bytes=ESC+"[5~";
        break;
    case Key::PageDown:
        if(shift)
            result.action=KeyAction::PageDown;
        else if(ctrl)
            result.bytes=ESC+"[6;"+std::to_string(modifiers+1)+"~";
        else
            result.bytes=ESC+"[6~";
        break;
    case Key::F1: ss3Key('P'); break;
    case Key::F2: ss3Key('Q'); break;
    case Key::F3: ss3Key('R'); break;
    case Key::F4: ss3Key('S'); break;
    case Key::F5: tildeKey("15"); break;
    case Key::F6: tildeKey("17"); break;
    case Key::F7: tildeKey("18"); break;
    case Key::F8: tildeKey("19"); break;
    case Key::F9: tildeKey("20"); break;
    case Key::F10: tildeKey("21"); break;
    case Key::F11: tildeKey("23"); break;
    case Key::F12: tildeKey("24"); break;
    default:
        if(ctrl && !shift && !alt && !meta)
        {
            if(keyCode >= 65 && keyCode <= 90)
                result.bytes=std::string(1, static_cast<char>(keyCode-64));
            else if(keyCode == 32)
                result.bytes=std::string(1, '\0');
            else if(keyCode >= 51 && keyCode <= 55)
                result.bytes=std::string(1, static_cast<char>(keyCode-51+27));
            else if(keyCode == 56)
                result.bytes="\x7f";
            else if(keyCode == 219)
                result.bytes=ESC;
            else if(keyCode == 220)
                result.bytes="\x1c";
            else if(keyCode == 221)
                result.bytes="\x1d";
        }
        else if((!options.isMac || options.macOptionIsMeta) && alt && !meta)
        {
            const char *mapped=keyMapping(ev.key, shift);

            if(mapped)
                result.bytes=ESC+mapped;
            else if(keyCode >= 65 && keyCode <= 90)
            {
                char c=static_cast<char>(ctrl ? keyCode-64 : keyCode+32);

                if(shift && c >= 'a' && c <= 'z')
                    c=static_cast<char>(c-'a'+'A');
                result.bytes=ESC+std::string(1, c);
            }
            else if(keyCode == 32)
                result.bytes=ESC+(ctrl ? std::string(1, '\0') : std::string(" "));
            else if(ev.dead && static_cast<int>(ev.physical) >= 65 && static_cast<int>(ev.physical) <= 90)
            {
                char c=static_cast<char>(ev.physical);

                if(!shift)
                    c=static_cast<char>(c-'A'+'a');
                result.bytes=ESC+std::string(1, c);
                result.cancel=true;
            }
        }
        else if(options.isMac && !alt && !ctrl && !shift && meta)
        {
            if(keyCode == 65)
                result.action=KeyAction::SelectAll;
        }
        else if(!ev.text.empty() && !ctrl && !alt && !meta && keyCode >= 48 && singleUnit(ev.text))
            result.bytes=ev.text;
        else if(!ev.text.empty() && ctrl)
        {
            if(ev.text == "_")
                result.bytes="\x1f";
            if(ev.text == "@")
                result.bytes=std::string(1, '\0');
        }
        break;
    }
    return result;
}

namespace
{

constexpr int ActionMove=static_cast<int>(MouseAction::Move);

//! The protocol's restrict(): whether it reports the event, dropping X10's
//! modifiers
bool restrict(MouseProtocol protocol, MouseEvent &e)
{
    switch(protocol)
    {
    case MouseProtocol::X10:
        if(e.button == MouseButton::Wheel || e.action != MouseAction::Down)
            return false;
        e.ctrl=false;
        e.alt=false;
        e.shift=false;
        return true;
    case MouseProtocol::Vt200:
        return e.action != MouseAction::Move;
    case MouseProtocol::Drag:
        return !(e.action == MouseAction::Move && e.button == MouseButton::None);
    case MouseProtocol::Any:
        return true;
    default:
        return false;
    }
}

int eventCode(const MouseEvent &e, bool isSgr)
{
    int code=(e.ctrl ? 16 : 0) | (e.shift ? 4 : 0) | (e.alt ? 8 : 0);
    const int button=static_cast<int>(e.button);

    if(e.button == MouseButton::Wheel)
    {
        code|=64;
        code|=static_cast<int>(e.action);
    }
    else
    {
        code|=button & 3;
        if(button & 4)
            code|=64;
        if(button & 8)
            code|=128;
        if(e.action == MouseAction::Move)
            code|=ActionMove;
        else if(e.action == MouseAction::Up && !isSgr)
            code|=static_cast<int>(MouseButton::None);
    }
    return code;
}

std::string encodeEvent(const MouseEvent &e, MouseEncoding encoding)
{
    const bool released=e.action == MouseAction::Up && e.button != MouseButton::Wheel;

    switch(encoding)
    {
    case MouseEncoding::Sgr:
        return "\x1b[<"+std::to_string(eventCode(e, true))+";"+std::to_string(e.col)+";"+std::to_string(e.row)+(released ? "m" : "M");
    case MouseEncoding::SgrPixels:
        return "\x1b[<"+std::to_string(eventCode(e, true))+";"+std::to_string(e.x)+";"+std::to_string(e.y)+(released ? "m" : "M");
    default:
    {
        const int params[3]={eventCode(e, false)+32, e.col+32, e.row+32};

        if(params[0] > 255 || params[1] > 255 || params[2] > 255)
            return std::string();

        std::string report="\x1b[M";

        for(int param:params)
            report+=static_cast<char>(param);
        return report;
    }
    }
}

bool equalEvents(const MouseEvent &a, const MouseEvent &b, bool pixels)
{
    if(pixels ? (a.x != b.x || a.y != b.y) : (a.col != b.col || a.row != b.row))
        return false;
    return a.button == b.button && a.action == b.action && a.ctrl == b.ctrl && a.alt == b.alt && a.shift == b.shift;
}

//! triggerMouseEvent() up to the report: the event made 1-based and
//! restricted, or false for one not reported
bool prepare(MouseEvent &e, int rows, int cols)
{
    if(e.col < 0 || e.col >= cols || e.row < 0 || e.row >= rows)
        return false;
    if(e.button == MouseButton::Wheel && e.action == MouseAction::Move)
        return false;
    if(e.button == MouseButton::None && e.action != MouseAction::Move)
        return false;
    if(e.button != MouseButton::Wheel && (e.action == MouseAction::WheelLeft || e.action == MouseAction::WheelRight))
        return false;
    e.col++;
    e.row++;
    return true;
}

}//namespace

std::string encodeMouse(const MouseEvent &event, MouseProtocol protocol, MouseEncoding encoding, int rows, int cols)
{
    MouseEvent e=event;

    if(!prepare(e, rows, cols) || !restrict(protocol, e))
        return std::string();
    return encodeEvent(e, encoding);
}

std::string MouseEncoder::encode(const MouseEvent &event, MouseProtocol protocol, MouseEncoding encoding, int rows, int cols)
{
    MouseEvent e=event;

    if(!prepare(e, rows, cols))
        return std::string();
    if(e.action == MouseAction::Move && m_hasLast && equalEvents(m_last, e, encoding == MouseEncoding::SgrPixels))
        return std::string();
    if(!restrict(protocol, e))
        return std::string();

    const std::string report=encodeEvent(e, encoding);

    m_last=e;
    m_hasLast=true;
    return report;
}

std::string encodePaste(std::string_view text, bool bracketedPaste)
{
    // prepareTextForTerminal(): \r?\n to \r
    std::string out;

    out.reserve(text.size());
    for(size_t i=0; i < text.size(); ++i)
    {
        if(text[i] == '\r' && i+1 < text.size() && text[i+1] == '\n')
            continue;
        out+=text[i] == '\n' ? '\r' : text[i];
    }
    if(!bracketedPaste)
        return out;

    // no end of paste inside the paste, however it is built up
    static const std::string end="\x1b[201~";

    for(size_t at; (at=out.find(end)) != std::string::npos;)
        out.erase(at, end.size());
    return "\x1b[200~"+out+end;
}

std::string encodeFocus(bool focused, bool sendFocus)
{
    if(!sendFocus)
        return std::string();
    return focused ? "\x1b[I" : "\x1b[O";
}

}//namespace terminal
}//namespace gweni

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal::encodeMouse() and MouseEncoder, the reports xterm.js
 *  6.0.0's CoreMouseService gives: the X10 encoding (ESC [ M and three
 *  bytes of 32 plus the code, column and row, none past 255) and SGR
 *  (ESC [ < code;col;row M or m) and SGR pixels; the left, middle and right
 *  buttons, their release (3 in X10, the button and m in SGR), the wheel
 *  (64 up, 65 down, 66 and 67 sideways, M either way), the aux buttons
 *  (128); Shift, Alt and Ctrl (4, 8, 16); which events each protocol
 *  reports (9 presses alone with no modifiers, 1000 no moves, 1002 moves
 *  with a button held, 1003 every move), none outside the screen or with
 *  no protocol; and a move repeating the last report dropped.
 */
#include <doctest/doctest.h>

#include <gweni/terminal/input.h>

#include <string>

using namespace gweni::terminal;

namespace
{

MouseEvent event(MouseButton button, MouseAction action, int col=0, int row=0, bool shift=false, bool alt=false, bool ctrl=false)
{
    MouseEvent e;

    e.col=col;
    e.row=row;
    e.button=button;
    e.action=action;
    e.shift=shift;
    e.alt=alt;
    e.ctrl=ctrl;
    return e;
}

std::string x10(const MouseEvent &e, MouseProtocol protocol=MouseProtocol::Vt200)
{
    return encodeMouse(e, protocol, MouseEncoding::Default, 24, 300);
}

std::string sgr(const MouseEvent &e, MouseProtocol protocol=MouseProtocol::Vt200)
{
    return encodeMouse(e, protocol, MouseEncoding::Sgr, 24, 80);
}

}//namespace

TEST_CASE("Terminal mouse: the X10 encoding")
{
    CHECK(x10(event(MouseButton::Left, MouseAction::Down)) == "\x1b[M !!");
    CHECK(x10(event(MouseButton::Middle, MouseAction::Down)) == "\x1b[M!!!");
    CHECK(x10(event(MouseButton::Right, MouseAction::Down)) == "\x1b[M\"!!");
    CHECK(x10(event(MouseButton::Left, MouseAction::Up)) == "\x1b[M#!!");
    CHECK(x10(event(MouseButton::Right, MouseAction::Up)) == "\x1b[M#!!");
    CHECK(x10(event(MouseButton::Wheel, MouseAction::Up, 2, 3)) == "\x1b[M`#$");
    CHECK(x10(event(MouseButton::Wheel, MouseAction::Down, 2, 3)) == "\x1b[Ma#$");
    CHECK(x10(event(MouseButton::Left, MouseAction::Down, 0, 0, true)) == "\x1b[M$!!");
    CHECK(x10(event(MouseButton::Left, MouseAction::Down, 0, 0, false, true)) == "\x1b[M(!!");
    CHECK(x10(event(MouseButton::Left, MouseAction::Down, 0, 0, false, false, true)) == "\x1b[M0!!");
    // column 223 is the last that fits a byte; past it nothing is sent
    CHECK(x10(event(MouseButton::Left, MouseAction::Down, 222, 0)) == std::string("\x1b[M \xff!", 6));
    CHECK(x10(event(MouseButton::Left, MouseAction::Down, 223, 0)) == "");
}

TEST_CASE("Terminal mouse: the SGR encodings")
{
    CHECK(sgr(event(MouseButton::Left, MouseAction::Down)) == "\x1b[<0;1;1M");
    CHECK(sgr(event(MouseButton::Left, MouseAction::Up)) == "\x1b[<0;1;1m");
    CHECK(sgr(event(MouseButton::Middle, MouseAction::Down, 9, 4)) == "\x1b[<1;10;5M");
    CHECK(sgr(event(MouseButton::Right, MouseAction::Up, 9, 4)) == "\x1b[<2;10;5m");
    CHECK(sgr(event(MouseButton::Wheel, MouseAction::Up)) == "\x1b[<64;1;1M");
    CHECK(sgr(event(MouseButton::Wheel, MouseAction::Down)) == "\x1b[<65;1;1M");
    CHECK(sgr(event(MouseButton::Wheel, MouseAction::WheelLeft)) == "\x1b[<66;1;1M");
    CHECK(sgr(event(MouseButton::Wheel, MouseAction::WheelRight)) == "\x1b[<67;1;1M");
    CHECK(sgr(event(MouseButton::Right, MouseAction::Down, 0, 0, true, false, true)) == "\x1b[<22;1;1M");
    CHECK(sgr(event(MouseButton::Wheel, MouseAction::Up, 0, 0, false, true)) == "\x1b[<72;1;1M");
    CHECK(sgr(event(MouseButton::Aux1, MouseAction::Down)) == "\x1b[<128;1;1M");

    MouseEvent pixels=event(MouseButton::Left, MouseAction::Down, 3, 2);

    pixels.x=37;
    pixels.y=41;
    CHECK(encodeMouse(pixels, MouseProtocol::Vt200, MouseEncoding::SgrPixels, 24, 80) == "\x1b[<0;37;41M");
}

TEST_CASE("Terminal mouse: what each protocol reports")
{
    const MouseEvent down=event(MouseButton::Left, MouseAction::Down, 1, 1, true);
    const MouseEvent up=event(MouseButton::Left, MouseAction::Up, 1, 1);
    const MouseEvent wheel=event(MouseButton::Wheel, MouseAction::Up, 1, 1);
    const MouseEvent drag=event(MouseButton::Left, MouseAction::Move, 1, 1);
    const MouseEvent move=event(MouseButton::None, MouseAction::Move, 1, 1);

    // 9: presses alone, the modifiers dropped
    CHECK(sgr(down, MouseProtocol::X10) == "\x1b[<0;2;2M");
    CHECK(sgr(up, MouseProtocol::X10) == "");
    CHECK(sgr(wheel, MouseProtocol::X10) == "");
    // 1000: no moves
    CHECK(sgr(down) == "\x1b[<4;2;2M");
    CHECK(sgr(up) == "\x1b[<0;2;2m");
    CHECK(sgr(wheel) == "\x1b[<64;2;2M");
    CHECK(sgr(drag) == "");
    // 1002: moves with a button held
    CHECK(sgr(drag, MouseProtocol::Drag) == "\x1b[<32;2;2M");
    CHECK(sgr(move, MouseProtocol::Drag) == "");
    CHECK(x10(drag, MouseProtocol::Drag) == "\x1b[M@\"\"");
    // 1003: every move
    CHECK(sgr(move, MouseProtocol::Any) == "\x1b[<35;2;2M");
    CHECK(x10(move, MouseProtocol::Any) == "\x1b[MC\"\"");
    // none
    CHECK(sgr(down, MouseProtocol::None) == "");
    // outside the screen, and events no protocol reports
    CHECK(sgr(event(MouseButton::Left, MouseAction::Down, 80, 0)) == "");
    CHECK(sgr(event(MouseButton::Left, MouseAction::Down, 0, 24)) == "");
    CHECK(sgr(event(MouseButton::None, MouseAction::Down)) == "");
    CHECK(sgr(event(MouseButton::Wheel, MouseAction::Move), MouseProtocol::Any) == "");
}

TEST_CASE("Terminal mouse: a move repeating the last report is dropped")
{
    MouseEncoder encoder;
    const MouseEvent move=event(MouseButton::None, MouseAction::Move, 4, 4);

    CHECK(encoder.encode(move, MouseProtocol::Any, MouseEncoding::Sgr, 24, 80) == "\x1b[<35;5;5M");
    CHECK(encoder.encode(move, MouseProtocol::Any, MouseEncoding::Sgr, 24, 80) == "");
    CHECK(encoder.encode(event(MouseButton::None, MouseAction::Move, 5, 4), MouseProtocol::Any, MouseEncoding::Sgr, 24, 80) == "\x1b[<35;6;5M");
    // a press is never dropped
    const MouseEvent down=event(MouseButton::Left, MouseAction::Down, 5, 4);

    CHECK(encoder.encode(down, MouseProtocol::Any, MouseEncoding::Sgr, 24, 80) == "\x1b[<0;6;5M");
    CHECK(encoder.encode(down, MouseProtocol::Any, MouseEncoding::Sgr, 24, 80) == "\x1b[<0;6;5M");
    encoder.reset();
    CHECK(encoder.encode(move, MouseProtocol::Any, MouseEncoding::Sgr, 24, 80) == "\x1b[<35;5;5M");
}

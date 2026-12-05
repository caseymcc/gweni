/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal's public value types: a cell's colours, flags and
 *  underline, the views of cells and lines the Emulator reads out, the
 *  cursor, the modes and the colours the emulator answers OSC 4/10/11/12
 *  queries from.
 */

#ifndef _gweni_terminal_types_h_
#define _gweni_terminal_types_h_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gweni
{
namespace terminal
{

//! A cell's foreground or background colour, kept in the form the program
//! gave it (xterm.js's colour modes): the default, one of the 16 SGR 30-37,
//! 90-97 colours, a 38;5;n palette index or a 38;2 RGB value
struct Color
{
    enum class Mode : uint8_t
    {
        Default,
        Palette16,
        Palette256,
        Rgb
    };

    Mode mode=Mode::Default;
    //! The palette index, or 0xRRGGBB
    uint32_t value=0;

    bool operator==(const Color &other) const {return mode == other.mode && value == other.value;}
    bool operator!=(const Color &other) const {return !(*this == other);}
};

//! SGR flags of a cell
enum CellFlag : uint16_t
{
    Bold=1<<0,
    Dim=1<<1,
    Italic=1<<2,
    Underline=1<<3,
    Inverse=1<<4,
    Strikethrough=1<<5,
    Hidden=1<<6,
    Blink=1<<7,
    Overline=1<<8
};

//! The underline's style (SGR 4:n), when CellFlag::Underline is set
enum class UnderlineStyle : uint8_t
{
    None,
    Single,
    Double,
    Curly,
    Dotted,
    Dashed
};

//! What a cell shows, as the dump and the control read it
struct CellView
{
    //! The codepoint and its combining marks, UTF-8; empty for a cell nothing
    //! was printed in (or erased) and for the second column of a wide one
    std::string text;
    //! 1, 2 for a wide character's first column, 0 for its second
    int width=1;
    Color fg;
    Color bg;
    uint16_t flags=0;
    UnderlineStyle underline=UnderlineStyle::None;
    //! The OSC 8 link's URI, empty for none
    std::string link;
    //! The link's id (Emulator::linkUri()), 0 for none: cells of one link
    //! share it, a link opened again with the same id= and URI included
    uint32_t linkId=0;
};

//! One line of the scrollback or the screen
struct LineView
{
    std::vector<CellView> cells;
    //! The line continues the one above it (a wrap at the last column)
    bool wrapped=false;
};

enum class CursorShape : uint8_t
{
    Block,
    Underline,
    Bar
};

struct Cursor
{
    int row=0;
    //! May be cols() while a wrap is pending at the last column, as in xterm.js
    int col=0;
    bool visible=true;
    CursorShape shape=CursorShape::Block;
    bool blink=false;
    //! The program chose the shape (DECSCUSR 1-6), and the blink (DECSCUSR,
    //! or mode 12 set): a viewer's own cursor style yields to what is set
    bool shapeSet=false;
    bool blinkSet=false;
};

enum class MouseProtocol : uint8_t
{
    None,
    X10,    //!< 9
    Vt200,  //!< 1000
    Drag,   //!< 1002
    Any     //!< 1003
};

enum class MouseEncoding : uint8_t
{
    Default,
    Sgr,        //!< 1006
    SgrPixels   //!< 1016
};

struct Modes
{
    bool applicationCursorKeys=false;   //!< DECCKM, ?1
    bool applicationKeypad=false;       //!< DECKPAM/DECKPNM, ?66
    bool bracketedPaste=false;          //!< ?2004
    bool insert=false;                  //!< IRM, 4
    bool origin=false;                  //!< DECOM, ?6
    bool wraparound=true;               //!< DECAWM, ?7
    bool reverseWraparound=false;       //!< ?45
    bool sendFocus=false;               //!< ?1004
    bool synchronizedOutput=false;      //!< ?2026
    MouseProtocol mouseProtocol=MouseProtocol::None;
    MouseEncoding mouseEncoding=MouseEncoding::Default;
};

//! One change of the active buffer's list of lines (the scrollback, oldest
//! first, then the screen: Emulator::line()'s indexes), as xterm.js's
//! CircularList reports it to its markers: the first amount lines trimmed
//! off the top (the scrollback's cap, ED 3, a list full on a scroll), or
//! amount lines inserted or deleted at index (IL, DL, SU, SD, a scroll of a
//! region). A line that only moved keeps its serial, so a viewer replaying
//! the edits shifts its rows and binds again only those whose serial moved.
//! A full-screen scroll that adds a line to a scrollback not full yet moves
//! no index and reports nothing: the list is one longer at its end.
struct LineEdit
{
    enum class Kind : uint8_t
    {
        Trim,
        Insert,
        Delete
    };

    Kind kind=Kind::Trim;
    long long index=0;
    long long amount=0;

    bool operator==(const LineEdit &other) const
    {
        return kind == other.kind && index == other.index && amount == other.amount;
    }
};

//! The colours OSC 4, 10, 11 and 12 report and set: xterm.js's browser
//! Terminal answers them from its ThemeService (headless xterm.js does not
//! answer them at all), so these are its defaults, 0xRRGGBB
struct Palette
{
    uint32_t foreground=0xffffff;
    uint32_t background=0x000000;
    uint32_t cursor=0xffffff;
    uint32_t ansi[256];

    //! ThemeService's DEFAULT_ANSI_COLORS (src/browser/Types.ts): the tango
    //! 16, the 6x6x6 cube and 24 greys
    Palette()
    {
        static const uint32_t base[16]={
            0x2e3436, 0xcc0000, 0x4e9a06, 0xc4a000, 0x3465a4, 0x75507b, 0x06989a, 0xd3d7cf,
            0x555753, 0xef2929, 0x8ae234, 0xfce94f, 0x729fcf, 0xad7fa8, 0x34e2e2, 0xeeeeec};
        static const uint32_t steps[6]={0x00, 0x5f, 0x87, 0xaf, 0xd7, 0xff};

        for(int i=0; i < 16; ++i)
            ansi[i]=base[i];
        for(int i=0; i < 216; ++i)
            ansi[16+i]=steps[(i/36)%6] << 16 | steps[(i/6)%6] << 8 | steps[i%6];
        for(int i=0; i < 24; ++i)
        {
            const uint32_t c=static_cast<uint32_t>(8+i*10);

            ansi[232+i]=c << 16 | c << 8 | c;
        }
    }
};

}//namespace terminal
}//namespace gweni

#endif//_gweni_terminal_types_h_

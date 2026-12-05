/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni::terminal, a headless VT/xterm emulator that behaves as xterm.js
 *  does (#947): bytes in, a grid of cells, a cursor, modes and the replies a
 *  program's queries get out. No controls and no renderer; controls::Terminal
 *  (#948) draws it. Held cell by cell to a pinned @xterm/headless by
 *  tests/terminal/xtermParity.mjs (docs/architecture.md -> "The terminal
 *  emulator").
 */

#ifndef _gweni_terminal_emulator_h_
#define _gweni_terminal_emulator_h_

#include <gweni/export.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gweni
{
namespace terminal
{

class Screen;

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
    Sgr     //!< 1006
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

class GWENI_EXPORT Emulator
{
public:
    static constexpr size_t DefaultScrollback=10000;

    Emulator(int rows=24, int cols=80, size_t scrollback=DefaultScrollback);
    ~Emulator();

    Emulator(const Emulator &)=delete;
    Emulator &operator=(const Emulator &)=delete;

    //! Parses bytes; a sequence or a UTF-8 character may be split anywhere
    //! between two calls
    void feed(const char *bytes, size_t size);
    void feed(std::string_view bytes) {feed(bytes.data(), bytes.size());}

    //! A fresh emulator at the same size
    void reset();
    //! A fresh emulator at rows x cols, for a stream that starts with "the
    //! screen so far"
    void reset(int rows, int cols);
    //! A new size; rows shrinking push the lines above the cursor into the
    //! scrollback, as xterm does. No reflow.
    void resize(int rows, int cols);

    int rows() const;
    int cols() const;

    //! Lines in the active buffer's scrollback (none on the alternate screen)
    size_t scrollbackLines() const;
    //! Line index over the scrollback, oldest first, then the screen
    LineView line(size_t index) const;
    //! The change serial of that line: new whenever its cells or wrapped flag
    //! change, never the same for two lines that differ (Line::serial())
    uint64_t lineSerial(size_t index) const;
    //! The screen itself, its lines and cells as xterm.js encodes them
    const Screen &screen() const;

    Cursor cursor() const;
    bool alternateScreen() const;
    const Modes &modes() const;
    const std::string &title() const;
    size_t bellCount() const;

    //! The bytes the emulator answered the program's queries with since the
    //! last call, in order
    std::string takeReplies();

private:
    struct Impl;
    Impl *m_impl;
};

}//namespace terminal
}//namespace gweni

#endif//_gweni_terminal_emulator_h_

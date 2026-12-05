/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Ported from xterm.js (src/common/InputHandler.ts, src/common/buffer/
 *  Buffer.ts, BufferLine.ts, AttributeData.ts, Constants.ts and
 *  src/common/services/CharsetService.ts, BufferService.ts):
 *  Copyright (c) 2014-2018 The xterm.js authors. All rights reserved.
 *  Copyright (c) 2012-2013, Christopher Jeffrey (MIT License).
 *
 *  gweni::terminal's screen: what the parser's sequences do to the lines of
 *  a terminal, as xterm.js 6.0.0's InputHandler does it to its Buffer. A cell
 *  keeps xterm.js's encoding (content: codepoint, combined flag and width;
 *  fg and bg: colour mode, colour and flags; the extended underline style,
 *  underline colour and OSC 8 link), so an edge case decided by xterm.js's
 *  arithmetic is decided the same here. Each line carries a change serial: a
 *  stamp from one counter, new whenever the line's cells or wrapped flag
 *  change, so a row whose serial is the one it had shows what it showed.
 */

#ifndef _gweni_terminal_screen_h_
#define _gweni_terminal_screen_h_

#include <gweni/export.h>
#include <gweni/terminal/parser.h>
#include <gweni/terminal/types.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace gweni
{
namespace terminal
{

//! xterm.js's attribute bits (src/common/buffer/Constants.ts)
namespace attr
{
constexpr uint32_t CodepointMask=0x1fffff;
constexpr uint32_t IsCombined=0x200000;
constexpr uint32_t HasContentMask=0x3fffff;
constexpr uint32_t WidthMask=0xc00000;
constexpr int WidthShift=22;

constexpr uint32_t PaletteMask=0xff;
constexpr uint32_t RgbMask=0xffffff;
constexpr uint32_t ColorModeMask=0x3000000;
constexpr uint32_t ColorDefault=0;
constexpr uint32_t ColorP16=0x1000000;
constexpr uint32_t ColorP256=0x2000000;
constexpr uint32_t ColorRgb=0x3000000;

// fg flags
constexpr uint32_t Inverse=0x4000000;
constexpr uint32_t Bold=0x8000000;
constexpr uint32_t Underline=0x10000000;
constexpr uint32_t Blink=0x20000000;
constexpr uint32_t Invisible=0x40000000;
constexpr uint32_t Strikethrough=0x80000000;

// bg flags
constexpr uint32_t Italic=0x4000000;
constexpr uint32_t Dim=0x8000000;
constexpr uint32_t HasExtended=0x10000000;
constexpr uint32_t Protected=0x20000000;
constexpr uint32_t Overline=0x40000000;

// ext
constexpr uint32_t UnderlineStyleMask=0x1c000000;
constexpr int UnderlineStyleShift=26;
}//namespace attr

//! A cell's or the cursor's attributes (AttributeData with its
//! ExtendedAttrs): ext and urlId count only while bg has HasExtended
struct Attributes
{
    uint32_t fg=0;
    uint32_t bg=0;
    //! ExtendedAttrs._ext: the underline style and colour
    uint32_t ext=0;
    //! The OSC 8 link, an Emulator link id; 0 for none
    uint32_t urlId=0;

    uint32_t underlineStyle() const {return (ext & attr::UnderlineStyleMask) >> attr::UnderlineStyleShift;}
    void setUnderlineStyle(uint32_t style)
    {
        ext=(ext & ~attr::UnderlineStyleMask) | ((style << attr::UnderlineStyleShift) & attr::UnderlineStyleMask);
    }
    void setUnderlineColor(uint32_t color)
    {
        ext=(ext & ~(attr::ColorModeMask | attr::RgbMask)) | (color & (attr::ColorModeMask | attr::RgbMask));
    }
    uint32_t underlineColor() const {return ext & (attr::ColorModeMask | attr::RgbMask);}
    //! ExtendedAttrs.isEmpty(): a link reads as a dashed underline there
    bool extendedEmpty() const {return underlineStyle() == 0 && urlId == 0;}
    //! AttributeData.updateExtended()
    void updateExtended()
    {
        if(extendedEmpty())
            bg&=~attr::HasExtended;
        else
            bg|=attr::HasExtended;
    }
};

struct Cell
{
    //! codepoint | IsCombined | width << WidthShift; the null cell is width 1
    uint32_t content=1u << attr::WidthShift;
    uint32_t fg=0;
    uint32_t bg=0;
    //! The extended attributes, 0 unless bg has HasExtended
    uint32_t ext=0;
    uint32_t urlId=0;

    int width() const {return static_cast<int>(content >> attr::WidthShift);}
    bool hasContent() const {return (content & attr::HasContentMask) != 0;}
    bool combined() const {return (content & attr::IsCombined) != 0;}
    uint32_t codepoint() const {return content & attr::CodepointMask;}

    bool operator==(const Cell &other) const
    {
        return content == other.content && fg == other.fg && bg == other.bg && ext == other.ext && urlId == other.urlId;
    }
    bool operator!=(const Cell &other) const {return !(*this == other);}

    static Cell fromAttributes(uint32_t content, const Attributes &attrs)
    {
        Cell cell;

        cell.content=content;
        cell.fg=attrs.fg;
        cell.bg=attrs.bg;
        if(attrs.bg & attr::HasExtended)
        {
            cell.ext=attrs.ext;
            cell.urlId=attrs.urlId;
        }
        return cell;
    }
};

//! One line (BufferLine): its cells, the text of its combined cells (a base
//! codepoint and its marks, UTF-8) and its wrapped flag. Every change goes
//! through it, so its serial is new exactly when something in it changed.
class GWENI_EXPORT Line
{
public:
    Line()=default;
    Line(int cols, const Cell &fill, bool wrapped=false);

    int length() const {return static_cast<int>(m_cells.size());}
    //! A cell; past either end the empty content 0 (width 0), as xterm.js
    //! reads its typed array there, and a write there does nothing: its
    //! cursor can pass cols (a zero-width codepoint at the pending wrap)
    const Cell &cell(int index) const
    {
        return index >= 0 && index < length() ? m_cells[static_cast<size_t>(index)] : outside();
    }
    //! The cell's text: its combined text, its codepoint or "" (getChars())
    std::string text(int index) const;
    bool wrapped() const {return m_wrapped;}
    uint64_t serial() const {return m_serial;}

    void setWrapped(bool wrapped);
    void setCell(int index, const Cell &cell, const std::string *combined=nullptr);
    void setCellFromCodepoint(int index, uint32_t codepoint, int width, const Attributes &attrs);
    void addCodepointToCell(int index, uint32_t codepoint, int width);
    void insertCells(int pos, int n, const Cell &fill);
    void deleteCells(int pos, int n, const Cell &fill);
    void replaceCells(int start, int end, const Cell &fill, bool respectProtect=false);
    void fill(const Cell &cell, bool respectProtect=false);
    void copyCellsFrom(const Line &src, int srcCol, int destCol, int length);
    //! BufferLine.resize(): grows with fill, shrinks dropping the cells past cols
    void resize(int cols, const Cell &fill);
    //! The text up to the last cell with content (translateToString(true))
    std::string toString() const;

    //! The combined text of cell index, or nullptr when it is not combined
    const std::string *combinedText(int index) const;

private:
    friend class CompressedLine;

    void touch();
    static const Cell &outside();

    std::vector<Cell> m_cells;
    //! (column, text) of each combined cell, sorted by column
    std::vector<std::pair<int, std::string>> m_combined;
    bool m_wrapped=false;
    uint64_t m_serial=0;
};

//! A line kept in the scrollback: its cells' UTF-8 text and runs of cells
//! with equal attributes, a small part of a Line's size for text; it reads
//! back (expand()) cell for cell, with its wrapped flag and serial
class GWENI_EXPORT CompressedLine
{
public:
    CompressedLine()=default;
    explicit CompressedLine(const Line &line);

    Line expand() const;
    int length() const {return m_length;}
    bool wrapped() const {return m_wrapped;}
    void setWrapped(bool wrapped);
    uint64_t serial() const {return m_serial;}
    //! BufferLine.resize(): blank cells added past the end, or the cells past
    //! cols dropped
    void resize(int cols);
    //! The memory the line holds, its own size included
    size_t bytes() const;

private:
    //! How a run's cells are kept: Null cells (nothing printed, width 1)
    //! take no text; Plain ones a codepoint of width 1 each; Wide ones a
    //! codepoint of width 2 for each pair with its second half; Raw ones
    //! their content word and text length each in m_raw
    enum class Kind : uint8_t
    {
        Null,
        Plain,
        Wide,
        Raw
    };

    struct Run
    {
        uint32_t cells;
        Kind kind;
        Attributes attrs;
    };

    void append(Kind kind, const Attributes &attrs, uint32_t cells);

    std::string m_text;
    std::vector<Run> m_runs;
    std::vector<uint32_t> m_raw;
    int m_length=0;
    bool m_wrapped=false;
    uint64_t m_serial=0;
};

//! The G0..G3 character sets and the one in use (CharsetService): each a
//! map from a printable ASCII character to a codepoint, null for US ASCII
using Charset=const uint32_t *;

//! One of the two buffers (Buffer): the scrollback, oldest first, and the
//! screen's rows, xterm.js's one list of lines cut at ybase; the cursor (x
//! may be cols while a wrap is pending), the scroll region, the tab stops and
//! what DECSC saved
struct Buffer
{
    std::deque<CompressedLine> scrollback;
    //! Empty for the alternate buffer while it is not in use
    std::vector<Line> rows;
    //! The most lines the buffer holds, scrollback and screen (xterm.js's
    //! lines.maxLength): the rows and the scrollback option for the normal
    //! buffer; for the alternate one the rows when it was last cleared, or
    //! more after a resize to more, but never fewer while it is not in use
    //! (xterm.js lowers it only for a buffer with lines), so an alternate
    //! screen entered after the rows shrank keeps that many lines above it
    size_t maxLength=0;

    //! The lines the scrollback may keep now
    size_t scrollbackLimit(int rows) const
    {
        return maxLength > static_cast<size_t>(rows) ? maxLength-static_cast<size_t>(rows) : 0;
    }
    int x=0;
    int y=0;
    int scrollTop=0;
    int scrollBottom=0;
    std::vector<bool> tabs;
    int savedX=0;
    //! ybase + y at the save, as xterm.js keeps it
    long long savedY=0;
    Attributes savedAttributes;
    Charset savedCharset=nullptr;

    //! The link markers on this buffer's lines (Screen's, by index)
    std::vector<size_t> markers;

    long long ybase() const {return static_cast<long long>(scrollback.size());}
    //! The wrapped flag of the line at xterm.js's absolute index
    //! (scrollback, then rows)
    void setWrappedAt(long long index, bool wrapped);
};

class GWENI_EXPORT Screen: public ParserHandler
{
public:
    //! xterm.js's MINIMUM_COLS and MINIMUM_ROWS (BufferService.ts)
    static constexpr int MinimumCols=2;
    static constexpr int MinimumRows=1;

    Screen(int rows, int cols, size_t scrollback);

    int rows() const {return m_rows;}
    int cols() const {return m_cols;}
    const Buffer &buffer() const {return *m_active;}
    bool alternate() const {return m_active == &m_alternate;}
    const Attributes &attributes() const {return m_attributes;}

    //! The parser's join state, which print() reads and keeps
    void setParser(Parser *parser) {m_parser=parser;}

    //! Terminal.resize() with no reflow (Buffer.resize()'s path for a buffer
    //! that does not reflow): see Emulator::resize()
    void resize(int rows, int cols);

    //! The most edits kept between two takeLineEdits(); past it the list
    //! counts as replaced
    static constexpr size_t MaxLineEdits=4096;
    //! Moves the active list's edits since the last call into \p edits, in
    //! order (Emulator::takeLineEdits()); false, \p edits empty, when the
    //! list was replaced since: another buffer made active, a resize, RIS,
    //! or more than MaxLineEdits edits
    bool takeLineEdits(std::vector<LineEdit> &edits);
    //! The list counts as replaced (a new Screen starts so)
    void lineListReplaced();

    // ParserHandler
    void print(const uint32_t *codepoints, size_t start, size_t end) override;
    void execute(uint32_t code) override;
    void csiDispatch(uint32_t ident, const Params &params) override;
    void escDispatch(uint32_t ident) override;
    void oscDispatch(int id, const std::string &data) override;
    void dcsDispatch(uint32_t ident, const Params &params, const std::string &data) override;

    //! The width rule of the unicode provider the parity harness gives
    //! xterm.js: text::cellCount, a zero-width codepoint joining the cell
    //! before it (UnicodeV6.charProperties()), as (width << 1) | join
    static uint32_t charProperties(uint32_t codepoint, uint32_t preceding);

    const Modes &modes() const {return m_modes;}
    //! The cursor's visibility, shape and blink (Emulator::cursor())
    bool cursorHidden() const {return m_cursorHidden;}
    CursorShape cursorShape() const;
    bool cursorBlink() const;
    //! DECSCUSR set the shape; DECSCUSR set the blink or mode 12 is set
    bool cursorShapeSet() const {return m_cursorStyle >= 0;}
    bool cursorBlinkSet() const {return m_cursorBlink >= 0 || m_optionCursorBlink;}
    const std::string &title() const {return m_title;}
    size_t bellCount() const {return m_bells;}
    //! A link's URI by its id (OscLinkService.getLinkData()), empty for none
    const std::string &linkUri(uint32_t id) const;
    //! The replies queued since the last call
    std::string takeReplies();

    //! The colours queries report and restore to; the ones in use too
    void setPalette(const Palette &palette);
    const Palette &palette() const {return m_basePalette;}
    const Palette &colors() const {return m_colors;}

    std::function<void(const std::string &)> titleHandler;
    std::function<void()> bellHandler;

private:
    Line blankLine(const Attributes &attrs, bool wrapped=false) const;
    static Cell nullCell(const Attributes &attrs);
    const Attributes &eraseAttributes();
    void restrictCursor(int maxCol=-1);
    //! In long long: a parameter of 2^31 - 1 added to the cursor does not
    //! overflow (xterm.js adds doubles), and restrictCursor() clamps it
    void setCursor(long long x, long long y);
    void moveCursor(long long x, long long y);
    void scroll(const Attributes &eraseAttrs, bool wrapped=false);
    int nextStop() const;
    int prevStop() const;
    void eraseInBufferLine(int y, int start, int end, bool clearWrap, bool respectProtect);
    void resetBufferLine(int y, bool respectProtect);

    void lineFeed();
    void backspace();
    void tab();
    void cursorUp(const Params &params);
    void cursorDown(const Params &params);
    void cursorPosition(const Params &params);
    void tabClear(const Params &params);
    void eraseInDisplay(const Params &params, bool respectProtect);
    void eraseInLine(const Params &params, bool respectProtect);
    void charAttributes(const Params &params);
    int extractColor(const Params &params, int pos, Attributes &attrs);
    void processUnderline(int32_t style, Attributes &attrs);
    void processSgr0(Attributes &attrs);
    void saveCursor();
    void restoreCursor();
    void index();
    void reverseIndex();
    void insertLines(const Params &params);
    void deleteLines(const Params &params);
    void scrollUp(const Params &params);
    void scrollDown(const Params &params);
    void repeatPrecedingCharacter(const Params &params);
    void setScrollRegion(const Params &params);
    void setModePrivate(const Params &params, bool set);
    void activateAltBuffer(const Attributes &fill);
    void activateNormalBuffer();
    void clearBuffer(Buffer &buffer);
    void resizeBuffer(Buffer &buffer, int rows, int cols);
    void setupTabStops(Buffer &buffer, int from);
    int prevStopFrom(const Buffer &buffer, int x) const;
    void softReset();
    void fullReset();
    void resetModes();
    void setMode(const Params &params, bool set);
    void requestMode(const Params &params, bool ansi);
    void setCursorStyle(const Params &params);
    void reply(const std::string &bytes);
    void setTitle(const std::string &title);
    void setHyperlink(const std::string &data);
    void finishHyperlink();
    void setOrReportIndexedColor(const std::string &data);
    void setOrReportSpecialColor(const std::string &data, int offset);
    void restoreIndexedColor(const std::string &data);
    void reportColor(int index);
    void requestStatusString(const std::string &data);
    void addMarker(uint32_t link, long long line);
    void disposeMarker(size_t marker, bool clearing=false);
    void addLineToLink(uint32_t link, long long line);
    // CircularList's events, as Buffer's markers hear them
    void linesTrimmed(Buffer &buffer, long long amount);
    void linesInserted(Buffer &buffer, long long index, long long amount);
    void linesDeleted(Buffer &buffer, long long index, long long amount);
    void noteLineEdit(const Buffer &buffer, LineEdit::Kind kind, long long index, long long amount);
    void clearMarkers(Buffer &buffer, long long line);
    void clearAllMarkers(Buffer &buffer);
    void setgLevel(int level);
    void setgCharset(int level, Charset charset);
    void selectDefaultCharset();
    void screenAlignmentPattern();

    int m_rows;
    int m_cols;
    size_t m_scrollbackLimit;
    Buffer m_normal;
    Buffer m_alternate;
    Buffer *m_active;
    Parser *m_parser=nullptr;

    Attributes m_attributes;
    Attributes m_eraseAttributes;

    Modes m_modes;
    bool m_cursorHidden=false;
    //! DECSCUSR's shape (-1: none set) and blink (-1: none set)
    int m_cursorStyle=-1;
    int m_cursorBlink=-1;
    //! xterm.js options the modes set, which RIS keeps: mode 12's blink of
    //! the default cursor, mode 20's LF as a new line
    bool m_optionCursorBlink=false;
    bool m_convertEol=false;
    std::string m_title;
    std::string m_iconName;
    size_t m_bells=0;
    std::string m_replies;
    Palette m_basePalette;
    Palette m_colors;
    //! OscLinkService: each link by id (id 1 first) with its markers, the
    //! lines it was printed on; a link whose markers have all gone (its
    //! lines erased, deleted or trimmed) has no URI any more, as in xterm.js,
    //! though its cells keep its id. The ids of the links opened with an id=
    //! parameter, by "id;;uri", while they live.
    struct LinkEntry
    {
        std::string uri;
        std::string key;
        std::vector<size_t> markers;
        bool alive=true;
    };

    //! Buffer.addMarker()'s Marker: an absolute line, which the line list's
    //! insert, delete and trim events move or dispose of; buffer is null once
    //! RIS replaced the buffers, after which nothing disposes of it
    struct Marker
    {
        long long line;
        Buffer *buffer;
        uint32_t link;
        bool disposed=false;
    };

    std::vector<LinkEntry> m_links;
    std::map<std::string, uint32_t> m_linkIds;
    std::vector<Marker> m_markers;

    Charset m_charset=nullptr;
    int m_glevel=0;
    Charset m_charsets[4]={nullptr, nullptr, nullptr, nullptr};

    //! The active list's edits since takeLineEdits(), consecutive trims
    //! merged; m_linesReplaced once that list is not the one they are of
    std::vector<LineEdit> m_lineEdits;
    bool m_linesReplaced=true;
};

}//namespace terminal
}//namespace gweni

#endif//_gweni_terminal_screen_h_

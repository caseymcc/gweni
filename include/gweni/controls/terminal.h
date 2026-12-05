/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * See license in gweni.h
 */

#ifndef _gweni_controls_terminal_h_
#define _gweni_controls_terminal_h_

#include <gweni/controls/virtualList.h>
#include <gweni/platforms/baseRender.h>
#include <gweni/terminal/emulator.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gweni
{
namespace controls
{

class Terminal;

//! The faces a terminal draws its cells in: the mono font with SGR's bold and
//! italic (Terminal::faceFont())
enum class TerminalFace : uint8_t
{
    Regular,
    Bold,
    Italic,
    BoldItalic
};

//! One text run of a terminal row: the cells from `column` drawn in one face,
//! each glyph in its cell (the mono face lays every codepoint in whole cells),
//! a cell of another face or with nothing printed in it a space. Its
//! foreground colours are colour spans over `text` (the run's own colour, the
//! terminal's default foreground, outside them).
struct GWENI_EXPORT TerminalTextRun
{
    TerminalFace face=TerminalFace::Regular;
    int column=0;
    String text;
    std::vector<renderer::ColorSpan> spans;

    bool operator==(const TerminalTextRun &o) const
    {
        return face == o.face && column == o.column && text == o.text && spans == o.spans;
    }
    bool operator!=(const TerminalTextRun &o) const { return !(*this == o); }
};

//! A run of cells of one background colour other than the default, which
//! the terminal's own background shows
struct GWENI_EXPORT TerminalBackground
{
    int column=0;
    int columns=0;
    Color color;

    bool operator==(const TerminalBackground &o) const
    {
        return column == o.column && columns == o.columns && color.r == o.color.r && color.g == o.color.g
            && color.b == o.color.b && color.a == o.color.a;
    }
    bool operator!=(const TerminalBackground &o) const { return !(*this == o); }
};

namespace internal
{

//! A pooled Terminal row: one line of the emulator's scrollback or screen,
//! kept as the runs its renderer draws (the textured skin's TerminalRow).
//! The terminal binds it to a line index; it marks itself only when its runs
//! change: StateChange_Text for the text runs, StateChange_Background for
//! the backgrounds. An app does not construct rows.
class GWENI_EXPORT TerminalRow: public Base
{
public:
    GWENI_CONTROL(TerminalRow, Base);

public:
    static constexpr uint64_t NoSerial=static_cast<uint64_t>(-1);

    Terminal *getTerminal() const { return m_terminal; }
    //! The line index it shows (Emulator::line()), VirtualList::NoItem for none
    size_t getLine() const { return m_line; }
    //! The serial of the line as it was bound (Emulator::lineSerial())
    uint64_t getSerial() const { return m_serial; }
    const std::vector<TerminalTextRun> &getTextRuns() const { return m_runs; }
    const std::vector<TerminalBackground> &getBackgrounds() const { return m_backgrounds; }
    //! The line's text, a space for a cell with nothing printed in it and
    //! nothing for a wide character's second column, its trailing blanks kept
    const String &getText() const { return m_text; }

private:
    friend class controls::Terminal;

    void bind(size_t line, uint64_t serial, const terminal::LineView &view);

    Terminal *m_terminal=nullptr;
    size_t m_line=VirtualList::NoItem;
    uint64_t m_serial=NoSerial;
    String m_text;
    std::vector<TerminalTextRun> m_runs;
    std::vector<TerminalBackground> m_backgrounds;
};

}//namespace internal

//! An xterm-compatible terminal (feature #945): a gweni::terminal::Emulator's
//! scrollback and screen drawn as a fixed-height VirtualList of pooled rows,
//! one item a line (Emulator::line()'s indexes: the scrollback, oldest
//! first, then the screen). The grid is the viewport in mono cells: cols =
//! floor((w - 2*TextInset) / cell), rows = floor(h / lineHeight), the cell
//! read once per font, text layout and scale, as a CodeEditor reads it.
//!
//! feed() parses at once: the emulator's line edits (LineEdit: lines
//! trimmed off the top by the scrollback's cap, inserted or deleted by IL,
//! DL and region scrolls) become the list's removeItems()/insertItems(), so
//! a row whose line only moved keeps it unbound, and a row is bound again
//! only when its line's serial moved since. So 1 000 feed() calls between two
//! frames are one frame, and output that changes one row binds that row. It
//! follows the end (VirtualList::setStickToEnd) by default; a view scrolled up
//! stays on its lines as output arrives and the cap drops lines.
//!
//! The vertical bar always shows (disabled while the lines fit), so the
//! scrollback filling never changes the columns. The control draws its
//! default background (the textured skin's Terminal); the rows draw their
//! runs over it.
class GWENI_EXPORT Terminal: public VirtualList
{
public:
    GWENI_CONTROL(Terminal, VirtualList);

public:
    //! Units between the viewport's sides and the first and last columns
    static constexpr int TextInset=2;
    //! The grid an emulator starts at before the first layout gives one
    static constexpr int DefaultRows=24;
    static constexpr int DefaultCols=80;

    //! Parses \p bytes at once (a sequence or a UTF-8 character may be split
    //! anywhere between two calls); what it changed is drawn by the next
    //! frame. The replies to the program's queries go out through onInput.
    void feed(const char *bytes, size_t size);
    void feed(std::string_view bytes) { feed(bytes.data(), bytes.size()); }

    //! A fresh emulator at the grid's size (the default one before a layout)
    void reset();
    //! A fresh emulator at rows x cols, for a stream that starts with the
    //! pty's screen so far. If the grid is known and another size, the
    //! emulator takes the grid's at once and onResize fires.
    void reset(int rows, int cols);

    terminal::Emulator &getEmulator() { return *m_emulator; }
    const terminal::Emulator &getEmulator() const { return *m_emulator; }

    //! The grid the last layout gave, 0 x 0 before one
    int getGridRows() const { return m_gridRows; }
    int getGridCols() const { return m_gridCols; }

    //! The font every cell is drawn in (its size and face; the faces add SGR's
    //! bold and italic). Default: the skin's mono face
    //! (skin::Base::getDefaultMonoFont()).
    void setFont(const Font &font);
    const Font &getFont() const;
    //! getFont() with face's bold and italic
    Font faceFont(TerminalFace face) const;

    //! The lines the scrollback keeps (Emulator's scrollback). Takes effect
    //! with the next reset(), which the call makes. Default 10 000.
    void setScrollbackLines(size_t lines);
    size_t getScrollbackLines() const { return m_scrollback; }

    //! The cell's width and the line's height, in units, as the last layout
    //! read them (0 before one)
    float getCellWidth() const { return m_cellWidth; }
    int getLineHeight() const { return m_lineHeight; }
    //! A column's left edge in a row's units: TextInset+floor(column*cell)
    int columnX(int column) const;

    //! A cell's colour as drawn: the default foreground or background, one of
    //! the emulator's palette (Emulator::colors(), OSC 4 included), or RGB
    Color resolveColor(const terminal::Color &color, bool foreground) const;
    Color getDefaultForeground() const;
    Color getDefaultBackground() const;

    //! The bytes for the program (info.string): the replies to its queries,
    //! and (#948's keys) what the user typed
    gweni::event::Caller onInput;
    //! The grid differs from the emulator's size (a layout that changed it,
    //! or a reset(rows, cols) to another size): the emulator has taken the
    //! grid's size, info.point (cols, rows). Fired from the next update phase
    //! after a layout, at once from reset(). Never for a new size in units
    //! that keeps the grid.
    gweni::event::Caller onResize;
    //! OSC 0 and 2's title (info.string), the same one again too
    gweni::event::Caller onTitle;
    gweni::event::Caller onBell;
    //! An OSC 8 link clicked (info.string the URI); gweni opens nothing
    gweni::event::Caller onLinkClicked;

    //! Following, the last line stays at the viewport's bottom as output
    //! arrives (VirtualList::setStickToEnd); a scroll up (the wheel, the bar,
    //! a finger) stops it and one back to the end starts it again. A view
    //! scrolled up stays on its lines while output arrives and the
    //! scrollback's cap drops lines.
    bool isFollowing() const { return isStuckToEnd(); }
    void setFollowing(bool follow);

    bool onMouseWheeled(int delta) override;
    PointF touchPan(const PointF &delta) override;

    //! How often a row was bound since the terminal was made (for tests)
    size_t getBindCount() const { return m_binds; }

    void calculateSize(skin::Base *skin, Dim dim) override;

protected:
    void contentsPlaced(skin::Base *skin) override;
    void barScrollTaken(float amount) override;

private:
    friend class internal::TerminalRow;

    void installHandlers();
    //! The emulator's line edits as the list's, its line count, and the
    //! rows on screen whose line's serial moved bound again
    void syncLines();
    void sendReplies();
    //! The emulator takes the grid's size if it has another; whether it did
    bool fitEmulatorToGrid();
    void postResized();
    void fireResized();
    void followIfAtEnd();
    bool metricsCurrent(skin::Base *skin) const;
    void readMetrics(skin::Base *skin);

    std::unique_ptr<terminal::Emulator> m_emulator;
    size_t m_scrollback=terminal::Emulator::DefaultScrollback;
    bool m_fontSet=false;
    Font m_font;
    Font m_metricsFont;
    const renderer::Base *m_metricsRenderer=nullptr;
    unsigned m_metricsSerial=0;
    float m_metricsScale=0.0f;
    float m_cellWidth=0.0f;
    int m_lineHeight=0;
    int m_gridRows=0;
    int m_gridCols=0;
    //! an onResize waiting for the next update phase
    bool m_resizePosted=false;
    size_t m_binds=0;
    std::vector<terminal::LineEdit> m_edits;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_terminal_h_

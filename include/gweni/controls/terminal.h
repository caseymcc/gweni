/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * See license in gweni.h
 */

#ifndef _gweni_controls_terminal_h_
#define _gweni_controls_terminal_h_

#include <gweni/controls/canvas.h>
#include <gweni/controls/caretBlink.h>
#include <gweni/controls/virtualList.h>
#include <gweni/platforms/baseRender.h>
#include <gweni/terminal/emulator.h>
#include <gweni/terminal/input.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gweni
{
namespace controls
{

class Terminal;
class MenuItem;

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

//! A run of cells with a line through, under or over it, in the cells'
//! foreground colour: SGR 4 (single; its curly, dotted and dashed styles drawn
//! single), 21 or 4:2 (double), 9 and 53
struct GWENI_EXPORT TerminalRule
{
    enum class Kind : uint8_t
    {
        Underline,
        DoubleUnderline,
        Strikethrough,
        Overline
    };

    Kind kind=Kind::Underline;
    int column=0;
    int columns=0;
    Color color;

    bool operator==(const TerminalRule &o) const
    {
        return kind == o.kind && column == o.column && columns == o.columns && color.r == o.color.r
            && color.g == o.color.g && color.b == o.color.b && color.a == o.color.a;
    }
    bool operator!=(const TerminalRule &o) const { return !(*this == o); }
};

//! A terminal's colours (Terminal::setPalette()): the default foreground and
//! background, the cursor's fill and the glyph under a block cursor, the
//! selection, and the 16 ANSI colours, the palette's first 16 (the 6x6x6
//! cube and the 24 greys after them are computed, as xterm.js computes them).
//! By default the skin's (skin::Base Colors.Terminal: the theme's Terminal*
//! text colours).
struct GWENI_EXPORT TerminalPalette
{
    Color foreground;
    Color background;
    Color cursor;
    Color cursorText;
    Color selection;
    Color ansi[16];

    bool operator==(const TerminalPalette &o) const;
    bool operator!=(const TerminalPalette &o) const { return !(*this == o); }
};

//! What the cursor draws (Terminal::getCursorLook()), in the terminal's own
//! units: nothing while it is not shown (DECTCEM hid it, its line is not
//! wholly in the viewport, or a blink has it dark); focused, a block filled
//! in the cursor colour with the cell's glyph over it in the cursor text
//! colour, a bar at the cell's left or an underline at its bottom, each one
//! unit thick; unfocused, a hollow block: the cell's own background inside a
//! one-unit border of the cursor colour, with its glyph in its own colour.
struct GWENI_EXPORT TerminalCursorLook
{
    bool shown=false;
    bool outline=false;
    terminal::CursorShape shape=terminal::CursorShape::Block;
    //! The cell, one or two columns wide, in the terminal's units
    Rect rect;
    //! The block's or the outline's fill, the bar or the underline
    Color fill;
    //! The outline's border (the cursor colour)
    Color border;
    //! The glyph a block or an outline draws over its fill; empty for none
    String glyph;
    TerminalFace face=TerminalFace::Regular;
    Color glyphColor;
    //! An input method's composition (Terminal::onCompositionUpdate()):
    //! the rect its cells from the cursor's, filled in the default
    //! background, the glyph its text in the default foreground, and an
    //! underline along the rect's bottom in that colour
    bool composing=false;

    bool operator==(const TerminalCursorLook &o) const;
    bool operator!=(const TerminalCursorLook &o) const { return !(*this == o); }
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
    const std::vector<TerminalRule> &getRules() const { return m_rules; }
    //! The line's text, a space for a cell with nothing printed in it and
    //! nothing for a wide character's second column, its trailing blanks kept
    const String &getText() const { return m_text; }
    //! The columns of the line the selection covers, [begin, end); begin ==
    //! end for none. The textured renderer draws them as one rect at z+1,
    //! behind the glyphs.
    int getSelectionBegin() const { return m_selectionBegin; }
    int getSelectionEnd() const { return m_selectionEnd; }
    //! The OSC 8 links (Emulator::linkUri()'s ids) the line's cells hold
    const std::vector<uint32_t> &getLinks() const { return m_links; }

private:
    friend class controls::Terminal;

    void bind(size_t line, uint64_t serial, const terminal::LineView &view);
    //! Marks the row (Background) only when the columns change
    void setSelection(int begin, int end);

    Terminal *m_terminal=nullptr;
    size_t m_line=VirtualList::NoItem;
    uint64_t m_serial=NoSerial;
    String m_text;
    std::vector<TerminalTextRun> m_runs;
    std::vector<TerminalBackground> m_backgrounds;
    std::vector<TerminalRule> m_rules;
    int m_selectionBegin=0;
    int m_selectionEnd=0;
    std::vector<uint32_t> m_links;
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
//! default background and the cursor (the textured skin's Terminal); the
//! rows draw their cells over the background.
//!
//! A cell's colours (cellColors()): its foreground and background resolved
//! (the default, the 256 colours of the emulator's palette, which OSC 4, 10
//! and 11 change, or RGB), bold making the eight normal ANSI colours their
//! bright ones as xterm.js's drawBoldTextInBrightColors does, inverse
//! swapping them, dim mixing the foreground halfway to the background
//! (opaque, so a dim run stays out of the sorted pass: a glyph's colour
//! spans take no alpha), and hidden drawing no glyph.
class GWENI_EXPORT Terminal: public VirtualList
{
public:
    GWENI_CONTROL(Terminal, VirtualList);

public:
    ~Terminal() override;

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

    //! A colour as drawn: the default foreground or background, one of the
    //! emulator's palette (Emulator::colors(), OSC 4, 10 and 11 included), or RGB
    Color resolveColor(const terminal::Color &color, bool foreground) const;
    Color getDefaultForeground() const;
    Color getDefaultBackground() const;
    //! A cell's foreground and background as drawn, its bold, inverse and
    //! dim applied (the class comment)
    void cellColors(const terminal::CellView &cell, Color &foreground, Color &background) const;

    //! The colours, its own (setPalette()) or the skin's (Colors.Terminal),
    //! which a theme edit reaches through updateColors(). The emulator
    //! answers the program's colour queries from them (Emulator::setPalette:
    //! what OSC 4, 10, 11 and 12 had set is dropped).
    void setPalette(const TerminalPalette &palette);
    //! Back to the skin's colours
    void clearPalette();
    bool hasOwnPalette() const { return m_ownPalette; }
    const TerminalPalette &getPalette() const { return m_palette; }
    //! The skin's colours as a palette
    static TerminalPalette skinPalette(const skin::Base *skin);

    //! The cursor's shape and blink while the program sets none (DECSCUSR
    //! sets them, mode 12 the blink; DECTCEM hides the cursor). Default: a
    //! block that does not blink, as xterm.js's options default to.
    void setCursorStyle(terminal::CursorShape shape, bool blink);
    terminal::CursorShape getCursorShape() const { return m_cursorShape; }
    bool getCursorBlink() const { return m_cursorBlinkDefault; }
    //! The cursor as it draws now (the renderer reads it)
    const TerminalCursorLook &getCursorLook() const { return m_cursorLook; }
    //! The cursor's blink is registered (focused, shown and blinking)
    bool isCursorBlinking() const { return m_blink.running(); }

    void updateColors() override;
    void onKeyboardFocus() override;
    void onLostKeyboardFocus() override;
    void updateCaretBlink() override;
    double nextCaretBlinkTime() override;

    //! The keys (docs/architecture.md -> "The terminal", its keys): the
    //! terminal asks for raw keys and sends each as xterm.js does
    //! (terminal::encodeKey(), DECCKM from the emulator), so Ctrl+C is always
    //! ^C and Shift+Enter a CR. A plain key's text comes as the characters it
    //! types (onChar(): UTF-8, the layout's). Ctrl+Shift+V and Shift+Insert
    //! paste the clipboard (paste()), Shift+PageUp and Shift+PageDown scroll
    //! the view a page. A chord that sends nothing (Ctrl+Shift+P, a Super
    //! chord) is given back, so a canvas accelerator gets it, and so is every
    //! key the filter refuses (setKeyFilter()). What the user sends scrolls
    //! the view back to the end. The app's tool keys (ControlTest's and
    //! OpenGLCore's F9..F12) are taken before the canvas and never reach it.
    bool wantsRawKeys() const override { return true; }
    bool onRawKey(const RawKeyEvent &event) override;
    bool onChar(gweni::UnicodeChar c) override;

    //! Asked for each key before the terminal takes it: false gives the key
    //! up (it goes on as if the terminal had not asked for it: a canvas
    //! accelerator, a Ctrl+Shift+P palette). None (the default) keeps every key.
    using KeyFilter=std::function<bool(const RawKeyEvent &event)>;
    void setKeyFilter(KeyFilter filter) { m_keyFilter=std::move(filter); }

    //! \p text sent as a paste (terminal::encodePaste(): line ends as CR,
    //! between the bracketed paste marks under mode 2004), the view back at
    //! the end
    void paste(const String &text);

    //! The selection (docs/architecture.md -> "The terminal", its
    //! selection), as a Linux terminal's: a left press and drag selects
    //! characters between cell edges, a double-click a word (a run of cells
    //! that are not blank or one of WordSeparators), a triple-click the line
    //! (with the lines it wraps into), a drag after either going on by words
    //! or lines; a press with no drag clears it. A Shift+press extends it.
    //! Its ends are line indexes (Emulator::line()'s) and columns, which the
    //! emulator's line edits move with their lines; a line under it deleted,
    //! a buffer switch, a resize or a reset clears it.
    static constexpr const char *WordSeparators=" ()[]{}',\"`";
    bool hasSelection() const;
    //! The selected text: each line's cells, a line's trailing blanks dropped
    //! unless it wraps into the next, lines joined by '\n' but where one wraps
    String getSelectedText() const;
    void clearSelection();
    void selectAll();
    //! Selects from (line0, column0) to (line1, column1), cell edges, in
    //! either order
    void select(size_t line0, int column0, size_t line1, int column1);
    //! The selection to the clipboard (platform::setClipboardText), as
    //! Ctrl+Shift+C and the context menu's Copy do; false with none
    bool copySelection();
    //! The selection's text as it was when last made, the terminal's own
    //! "primary": a middle press pastes it (pastePrimary()), reading no
    //! clipboard. Kept after the selection is cleared.
    const String &getPrimary() const { return m_primary; }
    void pastePrimary();
    //! Whether a selection made by the mouse goes to the clipboard as it is
    //! let go too. Off by default.
    void setCopyOnSelect(bool copy) { m_copyOnSelect=copy; }
    bool getCopyOnSelect() const { return m_copyOnSelect; }
    //! The columns of \p line the selection covers, [begin, end)
    void selectionColumns(size_t line, int &begin, int &end) const;

    //! Mouse reporting (docs/architecture.md -> "The terminal", its mouse):
    //! while the program asks for it (modes 9, 1000, 1002, 1003, encoded
    //! as 1006 and 1016 say) and Shift is not held, the three buttons, the
    //! moves the protocol wants and the wheel (a report a notch) go to the
    //! program as terminal::MouseEncoder encodes them, the viewport's cell
    //! from 0 and the modifiers held; nothing selects, and a right press
    //! opens no menu (takesRightPress()). Shift held, the mouse is the
    //! terminal's own as without reporting.
    bool isMouseReporting() const;
    bool takesRightPress() const override;

    //! The OSC 8 link the mouse is over, 0 for none (Emulator::linkUri()):
    //! its cells drawn underlined, the cursor cursor::Finger; a press and
    //! release on it with no drag fire onLinkClicked with its URI
    uint32_t getHoveredLink() const { return m_hoveredLink; }

    //! An input method's composition, shown inline at the cursor
    //! (getCursorLook()'s composing) and sent to the program only as it is
    //! committed, as UTF-8 (onInput); platform::setTextInputRect() is told
    //! the cursor's cell while the terminal has the focus.
    bool onCompositionUpdate(const String &text, int caret) override;
    bool onCompositionCommit(const String &text) override;
    bool onCompositionCancel() override;
    const String &getComposition() const { return m_composition; }

    void onMouseLeave() override;
    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;
    void onMouseClickMiddle(int x, int y, bool down) override;
    void onMouseClickRight(int x, int y, bool down) override;

    //! Lines the wheel moves in the alternate screen with no mouse reporting,
    //! a notch (60 units) sent as that many Up or Down keys, as xterm.js
    //! sends a wheel there for a program with no scrollback (less, vim)
    static constexpr int WheelLines=3;
    //! How long output under synchronized output (mode 2026) is held
    //! undrawn at most: past it what came is drawn, and output draws as it
    //! comes until the program resets the mode
    static constexpr double SyncHoldSeconds=1.0;
    //! Output is being held undrawn under mode 2026 (isOutputHeld())
    bool isOutputHeld() const { return m_holding; }

    //! The bytes for the program (info.string): the replies to its queries,
    //! what the user typed and pasted, and the focus reports (mode 1004)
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
    //! User input for the program: sent, the view back at the end and the
    //! cursor kept lit
    void sendInput(std::string bytes);
    //! What output changed drawn, unless mode 2026 holds it
    void outputChanged();
    void releaseHold();
    void sendFocus(bool focused);

    //! A selection end: a line index and a cell edge
    struct SelectionPoint
    {
        long long line=0;
        int column=0;

        bool operator<(const SelectionPoint &o) const
        {
            return line < o.line || (line == o.line && column < o.column);
        }
        bool operator==(const SelectionPoint &o) const { return line == o.line && column == o.column; }
    };
    enum class SelectUnit : uint8_t
    {
        Character,
        Word,
        Line
    };
    //! The line and the nearest cell edge under a canvas point (\p cell: the
    //! cell under it instead), the line clamped to lineCount(), the lines
    //! both the list and the emulator have
    SelectionPoint pointAt(int x, int y, bool cell);
    //! The unit at \p at (a cell for Word and Line), [begin, end)
    void unitAt(SelectionPoint at, SelectUnit unit, SelectionPoint &begin, SelectionPoint &end) const;
    //! The selection from the anchor's unit to the one under the mouse
    void dragTo(int x, int y);
    void setSelection(bool has, SelectionPoint begin, SelectionPoint end);
    //! The pooled rows' columns made the selection's
    void selectionToRows();
    //! An emulator line edit applied to the selection's ends
    void shiftSelection(const terminal::LineEdit &edit);
    void onCopyItem(event::Info info);
    void onPasteItem(event::Info info);
    void pasteClipboard();
    //! A button's report to the program; whether reporting took it
    bool reportButton(int x, int y, terminal::MouseButton button, bool down);
    void reportMove(int x, int y);
    //! The cell of the viewport under a canvas point, from 0, and its point
    //! in device px for SGR pixels
    terminal::MouseEvent mouseEventAt(int x, int y);
    //! Bytes to the program that are no user input: the view stays put
    void emitToProgram(std::string bytes);
    //! The link under a canvas point, 0 for none
    uint32_t linkAt(int x, int y);
    void setHoveredLink(uint32_t link);
    //! platform::setTextInputRect() told the cursor's cell (in the
    //! terminal's units), when it moved; nothing off screen
    void tellTextInput(bool onScreen, const Rect &cell);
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
    void applyPalette(const TerminalPalette &palette);
    void drawnColorsChanged();
    size_t lineCount() const;
    //! The cursor's look from the emulator, the layout and the focus (\p
    //! focused: whether it counts as focused; a lost focus is still the
    //! control's while onLostKeyboardFocus() runs), marked when it changed,
    //! and the blink registered while it can blink
    void updateCursorLook(bool focused);
    void updateCursorLook() { updateCursorLook(m_focused); }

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
    TerminalPalette m_palette;
    bool m_ownPalette=false;
    bool m_paletteApplied=false;
    terminal::CursorShape m_cursorShape=terminal::CursorShape::Block;
    bool m_cursorBlinkDefault=false;
    TerminalCursorLook m_cursorLook;
    //! where the cursor last was, which a move holds lit
    int m_cursorRow=-1;
    int m_cursorCol=-1;
    bool m_focused=false;
    internal::CaretBlink m_blink;
    KeyFilter m_keyFilter;
    //! the wheel's lines in the alternate screen, in 60ths of a line
    int m_wheelRemainder=0;
    //! output held undrawn under mode 2026, its timer, and a hold that ran out
    bool m_holding=false;
    bool m_holdExpired=false;
    TimerHandle m_holdTimer;
    //! the selection [begin, end) and the unit the drag goes on by, from the
    //! anchor's unit [anchorBegin, anchorEnd)
    bool m_hasSelection=false;
    SelectionPoint m_selectionBegin;
    SelectionPoint m_selectionEnd;
    SelectionPoint m_anchorBegin;
    SelectionPoint m_anchorEnd;
    SelectUnit m_selectUnit=SelectUnit::Character;
    bool m_selecting=false;
    bool m_copyOnSelect=false;
    String m_primary;
    MenuItem *m_copyItem=nullptr;
    terminal::MouseEncoder m_mouseEncoder;
    //! the button a report pressed, None for none
    terminal::MouseButton m_reportedButton=terminal::MouseButton::None;
    int m_wheelReportRemainder=0;
    uint32_t m_hoveredLink=0;
    //! the link a press landed on, and whether the mouse left it since
    uint32_t m_pressedLink=0;
    String m_composition;
    //! the cell last given to platform::setTextInputRect(), empty for none
    Rect m_textInputRect;
    bool m_textInputActive=false;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_terminal_h_

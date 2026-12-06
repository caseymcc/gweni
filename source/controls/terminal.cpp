/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * See license in gweni.h
 */

#include <gweni/controls/canvas.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/terminal.h>
#include <gweni/skin.h>
#include <gweni/platforms/platform.h>
#include <gweni/terminal/input.h>
#include <gweni/inputHandler.h>
#include <gweni/terminal/screen.h>
#include <gweni/text/cells.h>
#include <gweni/utility.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gweni
{
namespace controls
{

namespace
{

constexpr size_t CellSample=256;

TerminalFace faceOf(uint16_t flags)
{
    const bool bold=(flags & terminal::Bold) != 0;
    const bool italic=(flags & terminal::Italic) != 0;

    if(bold)
        return italic?TerminalFace::BoldItalic:TerminalFace::Bold;
    return italic?TerminalFace::Italic:TerminalFace::Regular;
}

Color rgb(uint32_t value)
{
    return Color(static_cast<unsigned char>((value >> 16) & 0xff), static_cast<unsigned char>((value >> 8) & 0xff),
        static_cast<unsigned char>(value & 0xff), 255);
}

//! A raw key as the terminal's encoder names it (its DOM keyCode), None
//! for a key the terminal sends nothing for (a modifier, Caps Lock)
terminal::Key terminalKey(int key)
{
    using terminal::Key;

    if(key >= rawkeys::A && key <= rawkeys::Z)
        return static_cast<Key>(static_cast<int>(Key::A)+(key-rawkeys::A));
    if(key >= rawkeys::Digit0 && key <= rawkeys::Digit9)
        return static_cast<Key>(static_cast<int>(Key::Digit0)+(key-rawkeys::Digit0));
    if(key >= rawkeys::F1 && key <= rawkeys::F12)
        return static_cast<Key>(static_cast<int>(Key::F1)+(key-rawkeys::F1));
    if(key >= rawkeys::Kp0 && key <= rawkeys::Kp9)
        return static_cast<Key>(static_cast<int>(Key::Keypad0)+(key-rawkeys::Kp0));

    switch(key)
    {
    case rawkeys::Space: return Key::Space;
    case rawkeys::Apostrophe: return Key::Quote;
    case rawkeys::Comma: return Key::Comma;
    case rawkeys::Minus: return Key::Minus;
    case rawkeys::Period: return Key::Period;
    case rawkeys::Slash: return Key::Slash;
    case rawkeys::Semicolon: return Key::Semicolon;
    case rawkeys::Equal: return Key::Equal;
    case rawkeys::LeftBracket: return Key::BracketLeft;
    case rawkeys::Backslash: return Key::Backslash;
    case rawkeys::RightBracket: return Key::BracketRight;
    case rawkeys::GraveAccent: return Key::Backquote;
    case rawkeys::Escape: return Key::Escape;
    case rawkeys::Enter: return Key::Enter;
    case rawkeys::KpEnter: return Key::Enter;
    case rawkeys::Tab: return Key::Tab;
    case rawkeys::Backspace: return Key::Backspace;
    case rawkeys::Insert: return Key::Insert;
    case rawkeys::Delete: return Key::Delete;
    case rawkeys::Right: return Key::Right;
    case rawkeys::Left: return Key::Left;
    case rawkeys::Down: return Key::Down;
    case rawkeys::Up: return Key::Up;
    case rawkeys::PageUp: return Key::PageUp;
    case rawkeys::PageDown: return Key::PageDown;
    case rawkeys::Home: return Key::Home;
    case rawkeys::End: return Key::End;
    case rawkeys::KpDecimal: return Key::KeypadDecimal;
    case rawkeys::KpDivide: return Key::KeypadDivide;
    case rawkeys::KpMultiply: return Key::KeypadMultiply;
    case rawkeys::KpSubtract: return Key::KeypadSubtract;
    case rawkeys::KpAdd: return Key::KeypadAdd;
    case rawkeys::KpEqual: return Key::Equal;
    default: return Key::None;
    }
}

//! What a key types on a US layout with or without Shift, for a chord the
//! encoder reads the text of (Ctrl+Shift+- is ^_, Ctrl+Shift+2 NUL); empty
//! for a key that types nothing
std::string usText(int key, bool shift)
{
    if(key >= rawkeys::A && key <= rawkeys::Z)
        return std::string(1, static_cast<char>((shift?'A':'a')+(key-rawkeys::A)));
    if(key >= rawkeys::Digit0 && key <= rawkeys::Digit9)
        return std::string(1, shift?")!@#$%^&*("[key-rawkeys::Digit0]:static_cast<char>('0'+(key-rawkeys::Digit0)));

    switch(key)
    {
    case rawkeys::Space: return " ";
    case rawkeys::Apostrophe: return shift?"\"":"'";
    case rawkeys::Comma: return shift?"<":",";
    case rawkeys::Minus: return shift?"_":"-";
    case rawkeys::Period: return shift?">":".";
    case rawkeys::Slash: return shift?"?":"/";
    case rawkeys::Semicolon: return shift?":":";";
    case rawkeys::Equal: return shift?"+":"=";
    case rawkeys::LeftBracket: return shift?"{":"[";
    case rawkeys::Backslash: return shift?"|":"\\";
    case rawkeys::RightBracket: return shift?"}":"]";
    case rawkeys::GraveAccent: return shift?"~":"`";
    default: return std::string();
    }
}

uint8_t terminalModifiers(int mods)
{
    return static_cast<uint8_t>(((mods & rawkeys::ModShift)?terminal::Shift:0)
        | ((mods & rawkeys::ModAlt)?terminal::Alt:0)
        | ((mods & rawkeys::ModControl)?terminal::Ctrl:0)
        | ((mods & rawkeys::ModSuper)?terminal::Meta:0));
}

bool sameColor(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

//! A cell that draws no glyph: nothing printed in it, or a space
bool blank(const terminal::CellView &cell)
{
    return cell.text.empty() || cell.text == " ";
}

Color mix(const Color &a, const Color &b)
{
    const auto half=[](unsigned char x, unsigned char y)
        {
            return static_cast<unsigned char>((static_cast<unsigned>(x)+y+1)/2);
        };

    return Color(half(a.r, b.r), half(a.g, b.g), half(a.b, b.b), 255);
}

uint32_t packed(const Color &color)
{
    return static_cast<uint32_t>(color.r) << 16 | static_cast<uint32_t>(color.g) << 8 | color.b;
}

}//namespace

bool TerminalPalette::operator==(const TerminalPalette &o) const
{
    if(!sameColor(foreground, o.foreground) || !sameColor(background, o.background) || !sameColor(cursor, o.cursor)
        || !sameColor(cursorText, o.cursorText) || !sameColor(selection, o.selection))
        return false;
    for(size_t i=0; i < 16; ++i)
    {
        if(!sameColor(ansi[i], o.ansi[i]))
            return false;
    }
    return true;
}

bool TerminalCursorLook::operator==(const TerminalCursorLook &o) const
{
    if(shown != o.shown)
        return false;
    // a cursor not shown draws nothing, whatever else it holds
    if(!shown)
        return true;
    return outline == o.outline && shape == o.shape && rect == o.rect && sameColor(fill, o.fill)
        && sameColor(border, o.border) && glyph == o.glyph && face == o.face && sameColor(glyphColor, o.glyphColor)
        && composing == o.composing;
}

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(TerminalRow)
{
    setMouseInputEnabled(false);
}

// The line as runs, each cell in the colours cellColors() gives it: per face,
// from its first cell with a glyph to its last, the cells between of another
// face (or blank, or hidden) spaces, each foreground colour other than the
// default a span; the backgrounds other than the default as runs of cells;
// the underlines, double underlines, strikethroughs and overlines as runs of
// cells of one colour, in that order. A wide character's second column
// (width 0) adds no text: its first column's codepoint takes both cells.
void TerminalRow::bind(size_t line, uint64_t serial, const terminal::LineView &view)
{
    m_line=line;
    m_serial=serial;

    const Terminal &terminal=*m_terminal;
    const Color defaultFg=terminal.getDefaultForeground();
    const Color defaultBg=terminal.getDefaultBackground();
    const size_t count=view.cells.size();
    std::vector<Color> foregrounds(count);
    String text;
    std::vector<TerminalTextRun> runs;
    std::vector<TerminalBackground> backgrounds;
    std::vector<TerminalRule> kinds[4];
    std::vector<uint32_t> links;

    for(size_t c=0; c < count; ++c)
    {
        const terminal::CellView &cell=view.cells[c];
        const int column=static_cast<int>(c);
        Color background;

        terminal.cellColors(cell, foregrounds[c], background);
        if(cell.width != 0)
            text+=cell.text.empty()?String(" "):cell.text;

        if(!sameColor(background, defaultBg))
        {
            if(!backgrounds.empty() && backgrounds.back().column+backgrounds.back().columns == column
                && sameColor(backgrounds.back().color, background))
                ++backgrounds.back().columns;
            else
                backgrounds.push_back({column, 1, background});
        }

        if(cell.linkId != 0 && std::find(links.begin(), links.end(), cell.linkId) == links.end())
            links.push_back(cell.linkId);
        if(cell.flags & terminal::Hidden)
            continue;

        const auto addRule=[&](TerminalRule::Kind kind)
            {
                std::vector<TerminalRule> &rules=kinds[static_cast<size_t>(kind)];

                if(!rules.empty() && rules.back().column+rules.back().columns == column
                    && sameColor(rules.back().color, foregrounds[c]))
                    ++rules.back().columns;
                else
                    rules.push_back({kind, column, 1, foregrounds[c]});
            };

        if(cell.flags & terminal::Underline)
            addRule(cell.underline == terminal::UnderlineStyle::Double?TerminalRule::Kind::DoubleUnderline
                :TerminalRule::Kind::Underline);
        // the hovered link, underlined while the mouse is over it
        else if(cell.linkId != 0 && cell.linkId == terminal.getHoveredLink())
            addRule(TerminalRule::Kind::Underline);
        if(cell.flags & terminal::Strikethrough)
            addRule(TerminalRule::Kind::Strikethrough);
        if(cell.flags & terminal::Overline)
            addRule(TerminalRule::Kind::Overline);
    }

    const auto glyph=[&view](size_t c, TerminalFace face)
        {
            const terminal::CellView &cell=view.cells[c];

            return cell.width != 0 && !blank(cell) && (cell.flags & terminal::Hidden) == 0
                && faceOf(cell.flags) == face;
        };

    for(int f=0; f < 4; ++f)
    {
        const TerminalFace face=static_cast<TerminalFace>(f);
        size_t first=count;
        size_t last=0;

        for(size_t c=0; c < count; ++c)
        {
            if(!glyph(c, face))
                continue;
            first=std::min(first, c);
            last=c;
        }
        if(first == count)
            continue;

        TerminalTextRun run;

        run.face=face;
        run.column=static_cast<int>(first);
        for(size_t c=first; c <= last; ++c)
        {
            const terminal::CellView &cell=view.cells[c];

            if(cell.width == 0)
                continue;
            if(!glyph(c, face))
            {
                // a cell of another face, a wide one two
                run.text.append(static_cast<size_t>(std::max(1, cell.width)), ' ');
                continue;
            }

            const size_t begin=run.text.size();
            const Color &color=foregrounds[c];

            run.text+=cell.text;
            if(sameColor(color, defaultFg))
                continue;
            if(!run.spans.empty() && run.spans.back().end == begin && sameColor(run.spans.back().color, color))
                run.spans.back().end=run.text.size();
            else
                run.spans.push_back({begin, run.text.size(), color});
        }
        runs.push_back(std::move(run));
    }

    std::vector<TerminalRule> rules;

    for(std::vector<TerminalRule> &kind : kinds)
        rules.insert(rules.end(), kind.begin(), kind.end());

    m_text.swap(text);
    m_links.swap(links);
    if(runs != m_runs)
    {
        m_runs.swap(runs);
        addStateChange(StateChange_Text);
    }
    if(backgrounds != m_backgrounds || rules != m_rules)
    {
        m_backgrounds.swap(backgrounds);
        m_rules.swap(rules);
        addStateChange(StateChange_Background);
    }

    int begin=0;
    int end=0;

    terminal.selectionColumns(line, begin, end);
    setSelection(begin, end);
}

void TerminalRow::setSelection(int begin, int end)
{
    if(begin == m_selectionBegin && end == m_selectionEnd)
        return;

    m_selectionBegin=begin;
    m_selectionEnd=end;
    addStateChange(StateChange_Background);
}

}//namespace internal

GWENI_CONTROL_CONSTRUCTOR(Terminal)
{
    m_emulator=std::make_unique<terminal::Emulator>(DefaultRows, DefaultCols, m_scrollback);
    installHandlers();

    setScroll(false, true);
    setAutoHideBars(false);
    m_innerPanel->setMouseInputEnabled(false);
    setStickToEnd(true);
    setRowFactory([this](Base *parent) -> Base *
        {
            auto *row=parent->newChild<internal::TerminalRow>();

            row->m_terminal=this;
            // the terminal takes the mouse over its rows (selection)
            row->setMouseInputEnabled(false);
            return row;
        });
    setRowBinder([this](Base *row, size_t item)
        {
            auto *terminalRow=static_cast<internal::TerminalRow *>(row);

            ++m_binds;
            // a line output held under mode 2026 has not given the list yet
            if(item >= m_emulator->scrollbackLines()+static_cast<size_t>(m_emulator->rows()))
            {
                terminalRow->bind(item, internal::TerminalRow::NoSerial, terminal::LineView());
                return;
            }
            terminalRow->bind(item, m_emulator->lineSerial(item), m_emulator->line(item));
        });
    setItemCount(m_emulator->scrollbackLines()+static_cast<size_t>(m_emulator->rows()));
    setMouseInputEnabled(true);
    setCursor(cursor::Beam);
    setKeyboardInputEnabled(true);
    setTabable(true);
}

void Terminal::installHandlers()
{
    m_emulator->setTitleHandler([this](const std::string &title)
        {
            event::Info info(this);

            info.string=title;
            onTitle.call(this, info);
        });
    m_emulator->setBellHandler([this]()
        {
            onBell.call(this);
        });
}

void Terminal::feed(const char *bytes, size_t size)
{
    if(size == 0)
        return;

    const terminal::Palette before=m_emulator->colors();

    m_emulator->feed(bytes, size);
    // OSC 4, 10, 11 and their resets: the text already there takes them
    if(std::memcmp(&before, &m_emulator->colors(), sizeof(before)) != 0)
        drawnColorsChanged();
    outputChanged();
    sendReplies();
}

// The colours rows are drawn in changed (the palette, the program's OSC
// colours): the default foreground and the selection's colour are no part
// of a row's runs, so every pooled row is marked to draw again, besides
// being bound again for the colours its runs hold, and the terminal for its
// background and the cursor.
void Terminal::drawnColorsChanged()
{
    refresh();
    for(size_t i=0; i < poolSize(); ++i)
        poolRow(i)->addStateChange(StateChange_Text|StateChange_Background);
    addStateChange(StateChange_Background);
    updateCursorLook();
}

// Under synchronized output (mode 2026) the program draws a frame and then
// resets the mode: until then, or for SyncHoldSeconds at most, nothing it
// sent is drawn (its lines and the cursor wait in the emulator). A hold that
// runs out draws what came, and output draws as it comes until the program
// resets the mode, so a program that never does is not frozen.
void Terminal::outputChanged()
{
    const bool synchronized=m_emulator->modes().synchronizedOutput;

    if(!synchronized)
        m_holdExpired=false;
    if(synchronized && !m_holdExpired)
    {
        Canvas *canvas=getCanvas();

        if(canvas && !m_holding)
        {
            m_holding=true;
            m_holdTimer=canvas->after(SyncHoldSeconds, [this]()
                {
                    m_holdTimer=TimerHandle();
                    m_holdExpired=true;
                    releaseHold();
                    syncLines();
                    updateCursorLook();
                }, this);
        }
        if(m_holding)
            return;
    }
    releaseHold();
    syncLines();
    updateCursorLook();
}

void Terminal::releaseHold()
{
    if(m_holdTimer)
    {
        if(Canvas *canvas=getCanvas())
            canvas->cancel(m_holdTimer);
        m_holdTimer=TimerHandle();
    }
    m_holding=false;
}

void Terminal::sendInput(std::string bytes)
{
    if(bytes.empty())
        return;

    setFollowing(true);
    m_blink.keepLit(this);
    updateCursorLook();

    event::Info info(this);

    info.string=std::move(bytes);
    onInput.call(this, info);
}

void Terminal::paste(const String &text)
{
    sendInput(terminal::encodePaste(text, m_emulator->modes().bracketedPaste));
}

bool Terminal::onRawKey(const RawKeyEvent &event)
{
    if(event.action == RawKeyAction::Release)
        return false;
    if(m_keyFilter && !m_keyFilter(event))
        return false;

    const terminal::Key key=terminalKey(event.key);

    if(key == terminal::Key::None)
        return false;

    const int mods=event.mods & (rawkeys::ModShift | rawkeys::ModControl | rawkeys::ModAlt | rawkeys::ModSuper);
    const bool shift=(mods & rawkeys::ModShift) != 0;

    // the clipboard's copy and paste, as a Linux terminal's (Ctrl+C is ^C)
    if(mods == (rawkeys::ModControl | rawkeys::ModShift) && event.key == rawkeys::C)
    {
        copySelection();
        return true;
    }
    if((mods == (rawkeys::ModControl | rawkeys::ModShift) && event.key == rawkeys::V)
        || (mods == rawkeys::ModShift && event.key == rawkeys::Insert))
    {
        pasteClipboard();
        return true;
    }

    terminal::KeyEvent keyEvent;

    keyEvent.key=key;
    keyEvent.modifiers=terminalModifiers(mods);
    // a plain key's text comes as the characters it types (onChar()); a
    // chord's, which the raw path drops, is read off a US layout
    if(mods & (rawkeys::ModControl | rawkeys::ModAlt | rawkeys::ModSuper))
        keyEvent.text=usText(event.key, shift);

    const terminal::KeyResult result=terminal::encodeKey(keyEvent, m_emulator->modes().applicationCursorKeys);

    switch(result.action)
    {
    case terminal::KeyAction::PageUp:
    case terminal::KeyAction::PageDown:
    {
        const int page=std::max(1, m_gridRows-1)*getRowHeight();

        if(result.action == terminal::KeyAction::PageUp)
        {
            setStickToEnd(false);
            setVerticalScrollOffset(std::max(0, getVerticalScrollOffset()-page));
        }
        else
        {
            setVerticalScrollOffset(getVerticalScrollOffset()+page);
            followIfAtEnd();
        }
        return true;
    }
    case terminal::KeyAction::SelectAll:
        return false;
    case terminal::KeyAction::Send:
        break;
    }
    if(!result.bytes.empty())
    {
        sendInput(result.bytes);
        return true;
    }
    // a key that types (its text comes to onChar()); a chord that sends
    // nothing goes on, for a canvas accelerator
    return (mods & (rawkeys::ModControl | rawkeys::ModAlt | rawkeys::ModSuper)) == 0;
}

void Terminal::pasteClipboard()
{
    const size_t id=getControlId();

    // looked up again: the answer may come after the terminal is gone
    platform::requestClipboardText([id](const String &text)
        {
            if(auto *terminal=gweni_cast<Terminal>(Base::getControlById(id)))
                terminal->paste(text);
        });
}

bool Terminal::onChar(gweni::UnicodeChar c)
{
    // the control characters a key sends come from onRawKey()
    if(c < 0x20 || c == 0x7f)
        return false;

    sendInput(utf8Encode(static_cast<char32_t>(c)));
    return true;
}

void Terminal::reset()
{
    reset(m_gridRows > 0?m_gridRows:m_emulator->rows(), m_gridCols > 0?m_gridCols:m_emulator->cols());
}

void Terminal::reset(int rows, int cols)
{
    releaseHold();
    m_holdExpired=false;
    m_emulator->reset(rows, cols);
    // a size the grid is not: the grid's, told
    if(fitEmulatorToGrid())
        fireResized();
    syncLines();
    updateCursorLook();
}

void Terminal::setScrollbackLines(size_t lines)
{
    if(lines == m_scrollback)
        return;

    const terminal::Palette palette=m_emulator->screen().palette();
    const int rows=m_emulator->rows();
    const int cols=m_emulator->cols();

    m_scrollback=lines;
    m_emulator=std::make_unique<terminal::Emulator>(rows, cols, m_scrollback);
    m_emulator->setPalette(palette);
    installHandlers();
    syncLines();
    updateCursorLook();
}

void Terminal::sendReplies()
{
    std::string replies=m_emulator->takeReplies();

    if(replies.empty())
        return;

    event::Info info(this);

    info.string=std::move(replies);
    onInput.call(this, info);
}

void Terminal::syncLines()
{
    const size_t count=m_emulator->scrollbackLines()+static_cast<size_t>(m_emulator->rows());

    const bool hadSelection=m_hasSelection || m_selecting;

    if(!m_emulator->takeLineEdits(m_edits))
    {
        // every index is another line's
        setSelection(false, SelectionPoint(), SelectionPoint());
        m_selecting=false;
        setItemCount(count);
        refresh();
        return;
    }

    for(const terminal::LineEdit &edit : m_edits)
    {
        const size_t index=static_cast<size_t>(std::max<long long>(edit.index, 0));
        const size_t amount=static_cast<size_t>(std::max<long long>(edit.amount, 0));

        shiftSelection(edit);
        switch(edit.kind)
        {
        case terminal::LineEdit::Kind::Trim:
            removeItems(0, amount);
            break;
        case terminal::LineEdit::Kind::Insert:
            insertItems(index, amount);
            break;
        case terminal::LineEdit::Kind::Delete:
            removeItems(index, amount);
            break;
        }
    }
    // a scroll into a scrollback not full yet adds its line at the end,
    // reporting nothing
    if(getItemCount() < count)
        insertItems(getItemCount(), count-getItemCount());
    else if(getItemCount() > count)
        removeItems(count, getItemCount()-count);
    // the selection's columns, once the pool shows the items it moved to
    if(hadSelection && !m_edits.empty())
        selectionToRows();

    // the rows whose line changed since they were bound, and those alone
    for(size_t i=0; i < poolSize(); ++i)
    {
        const size_t item=poolItem(i);
        auto *row=static_cast<internal::TerminalRow *>(poolRow(i));

        if(item != NoItem && item < count && row->m_serial != m_emulator->lineSerial(item))
            refreshItem(item);
    }
}

bool Terminal::fitEmulatorToGrid()
{
    if(m_gridRows <= 0 || m_gridCols <= 0)
        return false;
    if(m_emulator->rows() == m_gridRows && m_emulator->cols() == m_gridCols)
        return false;

    m_emulator->resize(m_gridRows, m_gridCols);
    return true;
}

void Terminal::fireResized()
{
    event::Info info(this);

    info.point=Point(m_emulator->cols(), m_emulator->rows());
    onResize.call(this, info);
}

// From the layout pass that found the new grid, told in the next update
// phase, where the app may change controls.
void Terminal::postResized()
{
    Canvas *canvas=getCanvas();

    if(!canvas)
    {
        fireResized();
        return;
    }
    if(m_resizePosted)
        return;

    m_resizePosted=true;

    const size_t id=getControlId();

    canvas->post([id]()
        {
            if(auto *terminal=gweni_cast<Terminal>(Base::getControlById(id)))
            {
                terminal->m_resizePosted=false;
                terminal->fireResized();
            }
        });
}

void Terminal::setFollowing(bool follow)
{
    // a bar the user moved and nothing took yet is the user's say first
    takeBarScroll();
    setStickToEnd(follow);
}

void Terminal::followIfAtEnd()
{
    if(!isStuckToEnd() && getVerticalScrollOffset() >= getMaxVerticalScrollOffset())
        setStickToEnd(true);
}

// Wherever the list took the user's move of the bar: at the end the view
// follows, above it it stays where it was put.
void Terminal::barScrollTaken(float amount)
{
    setStickToEnd(amount >= 1.0f);
}

// A notch up stops following before the list scrolls (stuck, it would go
// back to the end); a notch down that reaches the end follows again.
bool Terminal::onMouseWheeled(int delta)
{
    // reported: a wheel button a notch, a part notch kept for the next
    if(isMouseReporting() && (input::heldRawModifiers() & rawkeys::ModShift) == 0)
    {
        m_wheelReportRemainder+=delta;

        const int notches=m_wheelReportRemainder/60;

        m_wheelReportRemainder-=notches*60;

        const Point mouse=input::getMousePosition();
        std::string bytes;

        for(int i=0; i < std::abs(notches); ++i)
        {
            terminal::MouseEvent event=mouseEventAt(mouse.x, mouse.y);

            event.button=terminal::MouseButton::Wheel;
            event.action=notches > 0?terminal::MouseAction::Up:terminal::MouseAction::Down;
            bytes+=m_mouseEncoder.encode(event, m_emulator->modes().mouseProtocol, m_emulator->modes().mouseEncoding,
                m_emulator->rows(), m_emulator->cols());
        }
        emitToProgram(bytes);
        return true;
    }
    // the alternate screen has no scrollback: a program there with no
    // mouse reporting gets the wheel as the cursor keys
    if(m_emulator->alternateScreen() && m_emulator->modes().mouseProtocol == terminal::MouseProtocol::None)
    {
        m_wheelRemainder+=delta*WheelLines;

        const int lines=m_wheelRemainder/60;

        m_wheelRemainder-=lines*60;
        if(lines != 0)
        {
            const bool application=m_emulator->modes().applicationCursorKeys;
            const std::string key=std::string("\x1b")+(application?"O":"[")+(lines > 0?"A":"B");
            std::string bytes;

            for(int i=0; i < std::abs(lines); ++i)
                bytes+=key;
            sendInput(bytes);
        }
        return true;
    }
    if(delta > 0 && getVerticalScrollOffset() > 0)
        setStickToEnd(false);

    const bool used=ParentClass::onMouseWheeled(delta);

    if(delta < 0)
        followIfAtEnd();
    return used;
}

PointF Terminal::touchPan(const PointF &delta)
{
    // a finger moved down shows lines above
    if(delta.y >= 1.0f && getVerticalScrollOffset() > 0)
        setStickToEnd(false);

    const PointF moved=ParentClass::touchPan(delta);

    if(moved.y < 0.0f)
        followIfAtEnd();
    return moved;
}

void Terminal::setFont(const Font &font)
{
    if(m_fontSet && font == m_font)
        return;

    m_font=font;
    m_fontSet=true;
    invalidate();
}

const Font &Terminal::getFont() const
{
    if(m_fontSet)
        return m_font;
    return const_cast<Terminal *>(this)->getSkin()->getDefaultMonoFont();
}

Font Terminal::faceFont(TerminalFace face) const
{
    Font font=getFont();

    font.bold=(face == TerminalFace::Bold || face == TerminalFace::BoldItalic);
    font.italic=(face == TerminalFace::Italic || face == TerminalFace::BoldItalic);
    return font;
}

int Terminal::columnX(int column) const
{
    return TextInset+static_cast<int>(std::floor(static_cast<double>(column)*m_cellWidth));
}

Color Terminal::resolveColor(const terminal::Color &color, bool foreground) const
{
    const terminal::Palette &palette=m_emulator->colors();

    switch(color.mode)
    {
    case terminal::Color::Mode::Default:
        return foreground?getDefaultForeground():getDefaultBackground();
    case terminal::Color::Mode::Palette16:
    case terminal::Color::Mode::Palette256:
        return rgb(palette.ansi[color.value & 0xff]);
    case terminal::Color::Mode::Rgb:
        return rgb(color.value);
    }
    return getDefaultForeground();
}

void Terminal::cellColors(const terminal::CellView &cell, Color &foreground, Color &background) const
{
    terminal::Color fg=cell.fg;

    // xterm.js's drawBoldTextInBrightColors
    if((cell.flags & terminal::Bold) && fg.mode == terminal::Color::Mode::Palette16 && fg.value < 8)
        fg.value+=8;
    foreground=resolveColor(fg, true);
    background=resolveColor(cell.bg, false);
    if(cell.flags & terminal::Inverse)
        std::swap(foreground, background);
    if(cell.flags & terminal::Dim)
        foreground=mix(foreground, background);
}

TerminalPalette Terminal::skinPalette(const skin::Base *skin)
{
    TerminalPalette palette;

    if(!skin)
        return palette;

    const auto &colors=skin->Colors.Terminal;

    palette.foreground=colors.Foreground;
    palette.background=colors.Background;
    palette.cursor=colors.Cursor;
    palette.cursorText=colors.CursorText;
    palette.selection=colors.Selection;
    for(size_t i=0; i < 16; ++i)
        palette.ansi[i]=colors.Ansi[i];
    return palette;
}

void Terminal::setPalette(const TerminalPalette &palette)
{
    m_ownPalette=true;
    if(m_paletteApplied && palette == m_palette)
        return;
    applyPalette(palette);
}

void Terminal::clearPalette()
{
    m_ownPalette=false;
    if(skin::Base *skin=getSkin())
    {
        const TerminalPalette palette=skinPalette(skin);

        if(!m_paletteApplied || palette != m_palette)
            applyPalette(palette);
    }
}

// The emulator answers from it, its cube and greys its own; every row is
// bound again, its colours being in its runs.
void Terminal::applyPalette(const TerminalPalette &palette)
{
    terminal::Palette colors;

    colors.foreground=packed(palette.foreground);
    colors.background=packed(palette.background);
    colors.cursor=packed(palette.cursor);
    for(size_t i=0; i < 16; ++i)
        colors.ansi[i]=packed(palette.ansi[i]);
    m_palette=palette;
    m_paletteApplied=true;
    m_emulator->setPalette(colors);
    drawnColorsChanged();
}

// The skin's colours, as a theme edit changes them, unless it has its own.
void Terminal::updateColors()
{
    ParentClass::updateColors();

    skin::Base *skin=getSkin();

    if(!skin)
        return;
    if(m_ownPalette)
    {
        if(!m_paletteApplied)
            applyPalette(m_palette);
        return;
    }

    const TerminalPalette palette=skinPalette(skin);

    if(!m_paletteApplied || palette != m_palette)
        applyPalette(palette);
}

void Terminal::setCursorStyle(terminal::CursorShape shape, bool blink)
{
    m_cursorShape=shape;
    m_cursorBlinkDefault=blink;
    updateCursorLook();
}

void Terminal::onKeyboardFocus()
{
    ParentClass::onKeyboardFocus();
    m_focused=true;
    m_blink.keepLit(this);
    updateCursorLook();
    sendFocus(true);
}

void Terminal::onLostKeyboardFocus()
{
    ParentClass::onLostKeyboardFocus();
    m_focused=false;
    m_composition.clear();
    updateCursorLook();
    if(m_textInputActive)
        platform::setTextInputRect(false, Rect());
    m_textInputActive=false;
    sendFocus(false);
}

Terminal::~Terminal()
{
    // deleted with the focus: the platform's text input is handed back
    if(m_textInputActive)
        platform::setTextInputRect(false, Rect());
}

void Terminal::tellTextInput(bool onScreen, const Rect &cell)
{
    if(!onScreen)
        return;

    const Rect device=localRectToDevice(cell);

    if(m_textInputActive && device == m_textInputRect)
        return;
    m_textInputActive=true;
    m_textInputRect=device;
    platform::setTextInputRect(true, device);
}

// An input method's composition is drawn over the cursor and sent only as
// it is committed, as typing is.
bool Terminal::onCompositionUpdate(const String &text, int)
{
    m_composition=text;
    updateCursorLook();
    return true;
}

bool Terminal::onCompositionCommit(const String &text)
{
    m_composition.clear();
    updateCursorLook();
    sendInput(text);
    return true;
}

bool Terminal::onCompositionCancel()
{
    m_composition.clear();
    updateCursorLook();
    return true;
}

// Mode 1004's report, which is no user input: the view stays where it is
void Terminal::sendFocus(bool focused)
{
    std::string bytes=terminal::encodeFocus(focused, m_emulator->modes().sendFocus);

    if(bytes.empty())
        return;

    event::Info info(this);

    info.string=std::move(bytes);
    onInput.call(this, info);
}

void Terminal::updateCaretBlink()
{
    m_blink.step(this);
    updateCursorLook();
}

double Terminal::nextCaretBlinkTime()
{
    return m_blink.nextEdge(this);
}

void Terminal::updateCursorLook(bool focused)
{
    // the cursor waits with the lines while mode 2026 holds them
    if(m_holding)
        return;

    TerminalCursorLook look;
    const terminal::Cursor cursor=m_emulator->cursor();
    const terminal::CursorShape shape=cursor.shapeSet?cursor.shape:m_cursorShape;
    const bool blinks=cursor.blinkSet?cursor.blink:m_cursorBlinkDefault;
    const int cols=m_emulator->cols();
    bool onScreen=false;
    //! the cursor's cell, in the terminal's units, and its column
    Rect cellRect;
    int cellColumn=0;

    if(cursor.row != m_cursorRow || cursor.col != m_cursorCol)
    {
        // a cursor that moved is lit, and held lit a while
        m_cursorRow=cursor.row;
        m_cursorCol=cursor.col;
        m_blink.keepLit(this);
    }

    if(cursor.visible && m_lineHeight > 0 && m_cellWidth > 0.0f && cols > 0)
    {
        const Rect &viewport=getViewport();
        const size_t line=m_emulator->scrollbackLines()+static_cast<size_t>(std::max(cursor.row, 0));
        const int64_t y=viewport.y+static_cast<int64_t>(line)*m_lineHeight-getVerticalScrollOffset();

        if(line < getItemCount() && y >= viewport.y && y+m_lineHeight <= viewport.y+viewport.h)
        {
            const terminal::LineView view=m_emulator->line(line);
            int col=std::min(std::max(cursor.col, 0), cols-1);

            // on a wide character's second column: the character
            if(col > 0 && view.cells[static_cast<size_t>(col)].width == 0)
                --col;

            const terminal::CellView &cell=view.cells[static_cast<size_t>(col)];
            const int width=cell.width == 2?2:1;
            const int x=viewport.x+columnX(col);
            Color foreground;
            Color background;

            onScreen=true;
            cellColors(cell, foreground, background);
            look.rect=Rect(x, static_cast<int>(y), viewport.x+columnX(col+width)-x, m_lineHeight);
            cellRect=look.rect;
            cellColumn=col;
            look.face=faceOf(cell.flags);
            if(!blank(cell) && (cell.flags & terminal::Hidden) == 0)
                look.glyph=cell.text;

            const Color cursorColor=rgb(m_emulator->colors().cursor);

            if(!focused)
            {
                look.outline=true;
                look.fill=background;
                look.border=cursorColor;
                look.glyphColor=foreground;
            }
            else
            {
                look.shape=shape;
                look.fill=cursorColor;
                switch(shape)
                {
                case terminal::CursorShape::Block:
                    look.glyphColor=m_palette.cursorText;
                    break;
                case terminal::CursorShape::Bar:
                    look.rect.w=1;
                    look.glyph.clear();
                    break;
                case terminal::CursorShape::Underline:
                    look.rect.y+=look.rect.h-1;
                    look.rect.h=1;
                    look.glyph.clear();
                    break;
                }
            }
        }
    }

    // an input method's text over the cursor's cell and the cells after it,
    // steady while it is composed
    const bool composing=onScreen && !m_composition.empty();

    if(composing)
    {
        const int cells=std::max(1, static_cast<int>(text::stringCells(m_composition)));
        const Rect &viewport=getViewport();

        look=TerminalCursorLook();
        look.composing=true;
        look.rect=Rect(cellRect.x, cellRect.y, viewport.x+columnX(cellColumn+cells)-cellRect.x, cellRect.h);
        look.fill=getDefaultBackground();
        look.border=look.fill;
        look.glyph=m_composition;
        look.glyphColor=getDefaultForeground();
    }
    if(focused)
        tellTextInput(onScreen, cellRect);

    // the blink runs only while it can show: focused, on screen, blinking
    const bool blinking=focused && onScreen && blinks && !composing;

    if(blinking)
        m_blink.start(this);
    else
    {
        m_blink.stop(this);
        m_blink.keepLit(this);
    }
    look.shown=onScreen && (composing || m_blink.visible());

    if(look != m_cursorLook)
    {
        m_cursorLook=look;
        addStateChange(StateChange_Caret);
    }
}

Color Terminal::getDefaultForeground() const
{
    return rgb(m_emulator->colors().foreground);
}

Color Terminal::getDefaultBackground() const
{
    return rgb(m_emulator->colors().background);
}

bool Terminal::metricsCurrent(skin::Base *skin) const
{
    const renderer::Base *renderer=skin?skin->getRenderer():nullptr;
    const Canvas *canvas=const_cast<Terminal *>(this)->getCanvas();
    const float scale=canvas?canvas->scale():1.0f;

    return m_lineHeight > 0 && renderer && m_metricsFont == getFont() && m_metricsRenderer == renderer
        && m_metricsSerial == renderer->textLayoutSerial() && m_metricsScale == scale;
}

// The cell is the advance of '0' averaged over CellSample of them, the line
// the font's line box: CodeEditor's metrics.
void Terminal::readMetrics(skin::Base *skin)
{
    const renderer::Base *renderer=skin?skin->getRenderer():nullptr;
    Canvas *canvas=getCanvas();
    const float cellWidth=m_cellWidth;

    m_metricsFont=getFont();
    m_metricsRenderer=renderer;
    m_metricsSerial=renderer?renderer->textLayoutSerial():0;
    m_metricsScale=canvas?canvas->scale():1.0f;
    m_lineHeight=std::max(1, measureLineHeight(m_metricsFont));
    m_cellWidth=std::max(1, measureText(m_metricsFont, String(CellSample, '0')).x)/static_cast<float>(CellSample);

    // the runs are placed in cells: a new width moves them in rows that keep
    // their bounds
    if(cellWidth > 0.0f && m_cellWidth != cellWidth)
    {
        for(size_t i=0; i < poolSize(); ++i)
            poolRow(i)->addStateChange(StateChange_Text|StateChange_Background);
    }
}

void Terminal::calculateSize(skin::Base *skin, Dim dim)
{
    if(dim == Dim::X && !m_paletteApplied)
        updateColors();
    if(dim == Dim::X && !metricsCurrent(skin))
    {
        PlacementScope placement;

        readMetrics(skin);
        setRowHeight(m_lineHeight);
    }
    ParentClass::calculateSize(skin, dim);
}

// The viewport is final here: the grid it holds, and the emulator at that
// grid before the rows are placed, the list's count and bar with it.
void Terminal::contentsPlaced(skin::Base *skin)
{
    const Rect &viewport=getViewport();

    if(m_lineHeight > 0 && m_cellWidth > 0.0f && viewport.w > 0 && viewport.h > 0)
    {
        const int cols=std::max(terminal::Screen::MinimumCols,
            static_cast<int>(std::floor((viewport.w-2*TextInset)/static_cast<double>(m_cellWidth))));
        const int rows=std::max(terminal::Screen::MinimumRows, viewport.h/m_lineHeight);

        m_gridRows=rows;
        m_gridCols=cols;
        if(fitEmulatorToGrid())
        {
            syncLines();
            // the bar's range at the new line count
            placeContents();
            postResized();
        }
    }
    ParentClass::contentsPlaced(skin);
    // the cursor's place in the viewport, at the offset placed
    updateCursorLook();
}

// The selection. Its ends are cell edges on Emulator::line()'s indexes, so
// it lives with the lines, not the rows: the rows are told the columns it
// covers of their line as they are bound and when it changes.

// The lines both the list and the emulator have: under a mode 2026 hold the
// list keeps its count while held output may have shrunk the emulator's
// lines (ED 3, a clear), and no index past them is read.
size_t Terminal::lineCount() const
{
    return std::min(getItemCount(), m_emulator->scrollbackLines()+static_cast<size_t>(m_emulator->rows()));
}

bool Terminal::hasSelection() const
{
    return m_hasSelection;
}

void Terminal::selectionColumns(size_t line, int &begin, int &end) const
{
    begin=0;
    end=0;
    if(!m_hasSelection)
        return;

    const long long at=static_cast<long long>(line);

    if(at < m_selectionBegin.line || at > m_selectionEnd.line)
        return;

    begin=at == m_selectionBegin.line?m_selectionBegin.column:0;
    end=at == m_selectionEnd.line?m_selectionEnd.column:m_emulator->cols();
    if(end <= begin)
        begin=end=0;
}

void Terminal::setSelection(bool has, SelectionPoint begin, SelectionPoint end)
{
    if(!(begin < end))
        has=false;
    if(!has)
        begin=end=SelectionPoint();
    if(has == m_hasSelection && begin == m_selectionBegin && end == m_selectionEnd)
        return;

    m_hasSelection=has;
    m_selectionBegin=begin;
    m_selectionEnd=end;
    selectionToRows();
}

void Terminal::selectionToRows()
{
    for(size_t i=0; i < poolSize(); ++i)
    {
        auto *row=static_cast<internal::TerminalRow *>(poolRow(i));
        const size_t item=poolItem(i);
        int begin=0;
        int end=0;

        if(item != NoItem)
            selectionColumns(item, begin, end);
        row->setSelection(begin, end);
    }
}

void Terminal::clearSelection()
{
    setSelection(false, SelectionPoint(), SelectionPoint());
}

void Terminal::selectAll()
{
    const size_t count=lineCount();

    if(count == 0)
        return;
    setSelection(true, SelectionPoint{0, 0}, SelectionPoint{static_cast<long long>(count)-1, m_emulator->cols()});
}

void Terminal::select(size_t line0, int column0, size_t line1, int column1)
{
    const int cols=m_emulator->cols();
    SelectionPoint a{static_cast<long long>(line0), std::min(std::max(column0, 0), cols)};
    SelectionPoint b{static_cast<long long>(line1), std::min(std::max(column1, 0), cols)};

    if(b < a)
        std::swap(a, b);
    setSelection(true, a, b);
}

// A line edit moves the lines under the selection: a trim and an insert
// above them shift its ends, a delete of one of its lines ends it.
void Terminal::shiftSelection(const terminal::LineEdit &edit)
{
    if(!m_hasSelection && !m_selecting)
        return;

    SelectionPoint *points[]={&m_selectionBegin, &m_selectionEnd, &m_anchorBegin, &m_anchorEnd};

    switch(edit.kind)
    {
    case terminal::LineEdit::Kind::Trim:
        for(SelectionPoint *point : points)
        {
            point->line-=edit.amount;
            if(point->line < 0)
                *point=SelectionPoint();
        }
        break;
    case terminal::LineEdit::Kind::Insert:
        for(SelectionPoint *point : points)
        {
            if(point->line >= edit.index)
                point->line+=edit.amount;
        }
        break;
    case terminal::LineEdit::Kind::Delete:
        if(m_hasSelection && m_selectionBegin.line < edit.index+edit.amount && m_selectionEnd.line >= edit.index)
        {
            m_hasSelection=false;
            m_selectionBegin=m_selectionEnd=SelectionPoint();
            m_selecting=false;
        }
        for(SelectionPoint *point : points)
        {
            if(point->line >= edit.index+edit.amount)
                point->line-=edit.amount;
        }
        break;
    }
    if(m_hasSelection && !(m_selectionBegin < m_selectionEnd))
    {
        m_hasSelection=false;
        m_selectionBegin=m_selectionEnd=SelectionPoint();
    }
}

String Terminal::getSelectedText() const
{
    String text;

    if(!m_hasSelection)
        return text;

    const long long count=static_cast<long long>(lineCount());

    for(long long line=m_selectionBegin.line; line <= m_selectionEnd.line && line < count; ++line)
    {
        const terminal::LineView view=m_emulator->line(static_cast<size_t>(line));
        int begin=0;
        int end=0;

        selectionColumns(static_cast<size_t>(line), begin, end);

        String part;

        for(int column=begin; column < end && column < static_cast<int>(view.cells.size()); ++column)
        {
            const terminal::CellView &cell=view.cells[static_cast<size_t>(column)];

            if(cell.width == 0)
                continue;
            part+=cell.text.empty()?String(" "):cell.text;
        }

        const bool wraps=line < m_selectionEnd.line && line+1 < count
            && m_emulator->line(static_cast<size_t>(line+1)).wrapped;

        if(!wraps)
        {
            const size_t last=part.find_last_not_of(' ');

            part.erase(last == String::npos?0:last+1);
        }
        text+=part;
        if(line < m_selectionEnd.line && !wraps)
            text+='\n';
    }
    return text;
}

bool Terminal::copySelection()
{
    if(!m_hasSelection)
        return false;

    m_primary=getSelectedText();
    platform::setClipboardText(m_primary);
    return true;
}

void Terminal::pastePrimary()
{
    if(!m_primary.empty())
        paste(m_primary);
}

Terminal::SelectionPoint Terminal::pointAt(int x, int y, bool cell)
{
    SelectionPoint point;
    const size_t count=lineCount();

    if(count == 0 || m_lineHeight <= 0 || m_cellWidth <= 0.0f)
        return point;

    const Point local=canvasPosToLocal(Point(x, y));
    const Rect &viewport=getViewport();
    const long long fromTop=static_cast<long long>(local.y-viewport.y)+getVerticalScrollOffset();
    const int cols=m_emulator->cols();
    const double across=(local.x-viewport.x-TextInset)/static_cast<double>(m_cellWidth);

    point.line=std::min(std::max(fromTop < 0?-1:fromTop/m_lineHeight, 0LL), static_cast<long long>(count)-1);
    point.column=static_cast<int>(cell?std::floor(across):std::floor(across+0.5));
    point.column=std::min(std::max(point.column, 0), cell?cols-1:cols);
    return point;
}

void Terminal::unitAt(SelectionPoint at, SelectUnit unit, SelectionPoint &begin, SelectionPoint &end) const
{
    const int cols=m_emulator->cols();
    const size_t count=lineCount();

    begin=end=at;
    if(unit == SelectUnit::Character || count == 0 || at.line < 0 || at.line >= static_cast<long long>(count))
        return;

    if(unit == SelectUnit::Line)
    {
        // the logical line: the rows it wraps over
        long long first=at.line;
        long long last=at.line;

        while(first > 0 && m_emulator->line(static_cast<size_t>(first)).wrapped)
            --first;
        while(last+1 < static_cast<long long>(count) && m_emulator->line(static_cast<size_t>(last+1)).wrapped)
            ++last;
        begin=SelectionPoint{first, 0};
        end=SelectionPoint{last, cols};
        return;
    }

    const terminal::LineView view=m_emulator->line(static_cast<size_t>(at.line));
    const int size=static_cast<int>(view.cells.size());
    const auto separator=[](const terminal::CellView &cell)
    {
        return blank(cell) || (cell.text.size() == 1 && std::strchr(WordSeparators, cell.text[0]) != nullptr);
    };
    int column=std::min(at.column, size-1);

    // a wide character's second column is the character
    while(column > 0 && view.cells[static_cast<size_t>(column)].width == 0)
        --column;
    if(column < 0)
        return;

    const terminal::CellView &cell=view.cells[static_cast<size_t>(column)];
    int first=column;
    int last=column+std::max(1, static_cast<int>(cell.width));

    if(!separator(cell))
    {
        while(first > 0)
        {
            const terminal::CellView &before=view.cells[static_cast<size_t>(first-1)];

            if(before.width != 0 && separator(before))
                break;
            --first;
        }
        while(last < size)
        {
            const terminal::CellView &after=view.cells[static_cast<size_t>(last)];

            if(after.width != 0 && separator(after))
                break;
            ++last;
        }
    }
    begin=SelectionPoint{at.line, first};
    end=SelectionPoint{at.line, std::min(last, cols)};
}

void Terminal::dragTo(int x, int y)
{
    const SelectionPoint at=pointAt(x, y, m_selectUnit != SelectUnit::Character);
    SelectionPoint begin;
    SelectionPoint end;

    unitAt(at, m_selectUnit, begin, end);
    if(m_selectUnit == SelectUnit::Character)
    {
        if(at < m_anchorBegin)
            setSelection(true, at, m_anchorBegin);
        else
            setSelection(true, m_anchorBegin, at);
        return;
    }
    setSelection(true, std::min(begin, m_anchorBegin), std::max(end, m_anchorEnd));
}

// A press starts a selection by the unit its place in a run of clicks says
// (a character, a word, a line); a Shift+press goes on from the selection's
// start. The release makes it the primary, and with copy-on-select the
// clipboard's too.
void Terminal::onMouseClickLeft(int x, int y, bool down)
{
    // a press the program had is its release too
    if(!down && m_reportedButton == terminal::MouseButton::Left)
    {
        reportButton(x, y, terminal::MouseButton::Left, false);
        return;
    }
    if(down && reportButton(x, y, terminal::MouseButton::Left, true))
        return;

    if(!down)
    {
        // a press and release on one link with nothing selected between
        const uint32_t pressed=m_pressedLink;

        m_pressedLink=0;
        if(pressed != 0 && !m_hasSelection && linkAt(x, y) == pressed)
        {
            event::Info info(this);

            info.string=m_emulator->linkUri(pressed);
            onLinkClicked.call(this, info);
        }
        // a drag a buffer switch, a resize or a deleted line ended still
        // lets go of the mouse
        if(MouseFocus == this && m_reportedButton == terminal::MouseButton::None)
            MouseFocus=nullptr;
        if(!m_selecting)
            return;

        m_selecting=false;
        if(m_hasSelection)
        {
            m_primary=getSelectedText();
            if(m_copyOnSelect)
                platform::setClipboardText(m_primary);
        }
        return;
    }

    const int clicks=std::max(1, input::mouseClickCount());

    m_selectUnit=clicks%3 == 0?SelectUnit::Line:clicks%3 == 2?SelectUnit::Word:SelectUnit::Character;
    if((input::heldRawModifiers() & rawkeys::ModShift) != 0 && m_hasSelection
        && m_selectUnit == SelectUnit::Character)
    {
        m_anchorBegin=m_anchorEnd=m_selectionBegin;
        dragTo(x, y);
    }
    else
    {
        const SelectionPoint at=pointAt(x, y, m_selectUnit != SelectUnit::Character);

        unitAt(at, m_selectUnit, m_anchorBegin, m_anchorEnd);
        setSelection(m_selectUnit != SelectUnit::Character, m_anchorBegin, m_anchorEnd);
    }
    m_pressedLink=clicks == 1?linkAt(x, y):0;
    m_selecting=true;
    MouseFocus=this;
}

void Terminal::onMouseMoved(int x, int y, int deltaX, int deltaY)
{
    ParentClass::onMouseMoved(x, y, deltaX, deltaY);

    if(m_reportedButton != terminal::MouseButton::None || (isMouseReporting()
        && (input::heldRawModifiers() & rawkeys::ModShift) == 0))
    {
        reportMove(x, y);
        setHoveredLink(0);
        return;
    }
    if(m_selecting && MouseFocus == this)
        dragTo(x, y);
    setHoveredLink(linkAt(x, y));
}

void Terminal::onMouseLeave()
{
    ParentClass::onMouseLeave();
    setHoveredLink(0);
}

bool Terminal::isMouseReporting() const
{
    return m_emulator->modes().mouseProtocol != terminal::MouseProtocol::None;
}

bool Terminal::takesRightPress() const
{
    return isMouseReporting() && (input::heldRawModifiers() & rawkeys::ModShift) == 0;
}

terminal::MouseEvent Terminal::mouseEventAt(int x, int y)
{
    terminal::MouseEvent event;
    const Point local=canvasPosToLocal(Point(x, y));
    const Rect &viewport=getViewport();
    const int mods=input::heldRawModifiers();

    event.x=local.x-viewport.x-TextInset;
    event.y=local.y-viewport.y;
    if(m_cellWidth > 0.0f)
        event.col=static_cast<int>(std::floor(event.x/static_cast<double>(m_cellWidth)));
    if(m_lineHeight > 0)
        event.row=static_cast<int>(std::floor(event.y/static_cast<double>(m_lineHeight)));
    // on the grid, as xterm.js's getCoords clamps it: a drag let go past an
    // edge, or a press in the inset, is its edge cell's
    event.col=std::min(std::max(event.col, 0), std::max(m_emulator->cols()-1, 0));
    event.row=std::min(std::max(event.row, 0), std::max(m_emulator->rows()-1, 0));
    if(m_cellWidth > 0.0f)
        event.x=std::min(std::max(event.x, 0), std::max(static_cast<int>(m_cellWidth*m_emulator->cols())-1, 0));
    event.y=std::min(std::max(event.y, 0), std::max(m_lineHeight*m_emulator->rows()-1, 0));
    event.shift=(mods & rawkeys::ModShift) != 0;
    event.alt=(mods & rawkeys::ModAlt) != 0;
    event.ctrl=(mods & rawkeys::ModControl) != 0;
    return event;
}

void Terminal::emitToProgram(std::string bytes)
{
    if(bytes.empty())
        return;

    event::Info info(this);

    info.string=std::move(bytes);
    onInput.call(this, info);
}

bool Terminal::reportButton(int x, int y, terminal::MouseButton button, bool down)
{
    if(down && !takesRightPress())
        return false;
    if(!isMouseReporting())
    {
        // a release whose press was reported, reporting off since: the
        // capture goes with it
        if(!down && m_reportedButton != terminal::MouseButton::None && MouseFocus == this)
            MouseFocus=nullptr;
        m_reportedButton=terminal::MouseButton::None;
        return false;
    }

    terminal::MouseEvent event=mouseEventAt(x, y);

    event.button=button;
    event.action=down?terminal::MouseAction::Down:terminal::MouseAction::Up;
    emitToProgram(m_mouseEncoder.encode(event, m_emulator->modes().mouseProtocol, m_emulator->modes().mouseEncoding,
        m_emulator->rows(), m_emulator->cols()));
    if(down)
    {
        m_reportedButton=button;
        MouseFocus=this;
    }
    else
    {
        m_reportedButton=terminal::MouseButton::None;
        if(MouseFocus == this)
            MouseFocus=nullptr;
    }
    return true;
}

void Terminal::reportMove(int x, int y)
{
    if(!isMouseReporting())
        return;

    terminal::MouseEvent event=mouseEventAt(x, y);

    event.button=m_reportedButton;
    event.action=terminal::MouseAction::Move;
    emitToProgram(m_mouseEncoder.encode(event, m_emulator->modes().mouseProtocol, m_emulator->modes().mouseEncoding,
        m_emulator->rows(), m_emulator->cols()));
}

uint32_t Terminal::linkAt(int x, int y)
{
    if(lineCount() == 0 || m_lineHeight <= 0 || m_cellWidth <= 0.0f)
        return 0;

    const Point local=canvasPosToLocal(Point(x, y));
    const Rect &viewport=getViewport();

    if(local.x < viewport.x || local.y < viewport.y || local.x >= viewport.x+viewport.w || local.y >= viewport.y+viewport.h)
        return 0;

    const SelectionPoint at=pointAt(x, y, true);
    const terminal::LineView view=m_emulator->line(static_cast<size_t>(at.line));
    int column=std::min(at.column, static_cast<int>(view.cells.size())-1);

    while(column > 0 && view.cells[static_cast<size_t>(column)].width == 0)
        --column;
    if(column < 0)
        return 0;

    const uint32_t link=view.cells[static_cast<size_t>(column)].linkId;

    return (link != 0 && !m_emulator->linkUri(link).empty())?link:0;
}

// The rows holding the link that was hovered or now is are bound again, so
// their underline comes or goes; nothing else is.
void Terminal::setHoveredLink(uint32_t link)
{
    if(link == m_hoveredLink)
        return;

    const uint32_t old=m_hoveredLink;

    m_hoveredLink=link;
    setCursor(link != 0?cursor::Finger:cursor::Beam);
    for(size_t i=0; i < poolSize(); ++i)
    {
        const size_t item=poolItem(i);
        const auto *row=static_cast<internal::TerminalRow *>(poolRow(i));

        if(item == NoItem)
            continue;

        const std::vector<uint32_t> &links=row->getLinks();

        if((old != 0 && std::find(links.begin(), links.end(), old) != links.end())
            || (link != 0 && std::find(links.begin(), links.end(), link) != links.end()))
            refreshItem(item);
    }
}

// The middle press pastes the primary, the terminal's own selection: no
// clipboard is read.
void Terminal::onMouseClickMiddle(int x, int y, bool down)
{
    ParentClass::onMouseClickMiddle(x, y, down);

    if(!down && m_reportedButton == terminal::MouseButton::Middle)
    {
        reportButton(x, y, terminal::MouseButton::Middle, false);
        return;
    }
    if(down && reportButton(x, y, terminal::MouseButton::Middle, true))
        return;
    if(down)
        pastePrimary();
}

// The context menu, made once: Copy (while there is a selection) and Paste,
// the way to the clipboard where a browser keeps Ctrl+Shift+C.
void Terminal::onMouseClickRight(int x, int y, bool down)
{
    ParentClass::onMouseClickRight(x, y, down);

    if(!down && m_reportedButton == terminal::MouseButton::Right)
    {
        reportButton(x, y, terminal::MouseButton::Right, false);
        return;
    }
    if(down && reportButton(x, y, terminal::MouseButton::Right, true))
        return;
    if(!down)
        return;
    if(!getContextMenu())
    {
        if(Menu *menu=createContextMenu())
        {
            m_copyItem=menu->addItem("Copy");
            m_copyItem->setAction(this, &Terminal::onCopyItem);
            menu->addItem("Paste")->setAction(this, &Terminal::onPasteItem);
        }
    }
    if(m_copyItem)
        m_copyItem->setDisabled(!m_hasSelection);
}

void Terminal::onCopyItem(event::Info)
{
    copySelection();
}

void Terminal::onPasteItem(event::Info)
{
    pasteClipboard();
}

}//namespace controls
}//namespace gweni

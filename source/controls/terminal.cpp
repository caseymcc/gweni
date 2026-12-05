/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * See license in gweni.h
 */

#include <gweni/controls/canvas.h>
#include <gweni/controls/terminal.h>
#include <gweni/skin.h>
#include <gweni/terminal/screen.h>

#include <algorithm>
#include <cmath>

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

bool sameColor(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

//! A cell that draws no glyph: nothing printed in it, or a space
bool blank(const terminal::CellView &cell)
{
    return cell.text.empty() || cell.text == " ";
}

}//namespace

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(TerminalRow)
{
    setMouseInputEnabled(false);
}

// The line as runs: per face, from its first cell with a glyph to its last,
// the cells between of another face (or blank) spaces, each foreground colour
// other than the default a span; the backgrounds other than the default as
// runs of cells. A wide character's second column (width 0) adds nothing:
// its first column's codepoint takes both cells.
void TerminalRow::bind(size_t line, uint64_t serial, const terminal::LineView &view)
{
    m_line=line;
    m_serial=serial;

    const Terminal &terminal=*m_terminal;
    const Color defaultFg=terminal.getDefaultForeground();
    const size_t count=view.cells.size();
    String text;
    std::vector<TerminalTextRun> runs;
    std::vector<TerminalBackground> backgrounds;

    for(size_t c=0; c < count; ++c)
    {
        const terminal::CellView &cell=view.cells[c];

        if(cell.width != 0)
            text+=cell.text.empty()?String(" "):cell.text;

        if(cell.bg.mode != terminal::Color::Mode::Default)
        {
            const Color color=terminal.resolveColor(cell.bg, false);
            const int column=static_cast<int>(c);

            if(!backgrounds.empty() && backgrounds.back().column+backgrounds.back().columns == column
                && sameColor(backgrounds.back().color, color))
                ++backgrounds.back().columns;
            else
                backgrounds.push_back({column, 1, color});
        }
    }

    for(int f=0; f < 4; ++f)
    {
        const TerminalFace face=static_cast<TerminalFace>(f);
        size_t first=count;
        size_t last=0;

        for(size_t c=0; c < count; ++c)
        {
            const terminal::CellView &cell=view.cells[c];

            if(cell.width == 0 || blank(cell) || faceOf(cell.flags) != face)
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

            const bool mine=!blank(cell) && faceOf(cell.flags) == face;

            if(!mine)
            {
                // a cell of another face, a wide one two
                run.text.append(static_cast<size_t>(std::max(1, cell.width)), ' ');
                continue;
            }

            const size_t begin=run.text.size();

            run.text+=cell.text;

            const Color color=terminal.resolveColor(cell.fg, true);

            if(sameColor(color, defaultFg))
                continue;
            if(!run.spans.empty() && run.spans.back().end == begin && run.spans.back().color.r == color.r
                && run.spans.back().color.g == color.g && run.spans.back().color.b == color.b)
                run.spans.back().end=run.text.size();
            else
                run.spans.push_back({begin, run.text.size(), color});
        }
        runs.push_back(std::move(run));
    }

    m_text.swap(text);
    if(runs != m_runs)
    {
        m_runs.swap(runs);
        addStateChange(StateChange_Text);
    }
    if(backgrounds != m_backgrounds)
    {
        m_backgrounds.swap(backgrounds);
        addStateChange(StateChange_Background);
    }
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
            return row;
        });
    setRowBinder([this](Base *row, size_t item)
        {
            auto *terminalRow=static_cast<internal::TerminalRow *>(row);

            ++m_binds;
            terminalRow->bind(item, m_emulator->lineSerial(item), m_emulator->line(item));
        });
    setItemCount(m_emulator->scrollbackLines()+static_cast<size_t>(m_emulator->rows()));
    setMouseInputEnabled(true);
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

    m_emulator->feed(bytes, size);
    syncLines();
    sendReplies();
}

void Terminal::reset()
{
    reset(m_gridRows > 0?m_gridRows:m_emulator->rows(), m_gridCols > 0?m_gridCols:m_emulator->cols());
}

void Terminal::reset(int rows, int cols)
{
    m_emulator->reset(rows, cols);
    // a size the grid is not: the grid's, told
    if(fitEmulatorToGrid())
        fireResized();
    syncLines();
}

void Terminal::setScrollbackLines(size_t lines)
{
    if(lines == m_scrollback)
        return;

    const terminal::Palette palette=m_emulator->colors();
    const int rows=m_emulator->rows();
    const int cols=m_emulator->cols();

    m_scrollback=lines;
    m_emulator=std::make_unique<terminal::Emulator>(rows, cols, m_scrollback);
    m_emulator->setPalette(palette);
    installHandlers();
    syncLines();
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

    if(!m_emulator->takeLineEdits(m_edits))
    {
        // every index is another line's
        setItemCount(count);
        refresh();
        return;
    }

    for(const terminal::LineEdit &edit : m_edits)
    {
        const size_t index=static_cast<size_t>(std::max<long long>(edit.index, 0));
        const size_t amount=static_cast<size_t>(std::max<long long>(edit.amount, 0));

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
}

}//namespace controls
}//namespace gweni

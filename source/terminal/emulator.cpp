/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The emulator: the parser feeding the screen, and the screen's lines read
 *  out as CellViews in the form the parity harness compares with xterm.js.
 */

#include <gweni/terminal/emulator.h>

#include <gweni/terminal/parser.h>
#include <gweni/terminal/screen.h>

#include <algorithm>
#include <memory>

namespace gweni
{
namespace terminal
{

namespace
{

Color colorOf(uint32_t bits)
{
    Color color;

    switch(bits & attr::ColorModeMask)
    {
    case attr::ColorP16: color.mode=Color::Mode::Palette16; color.value=bits & attr::PaletteMask; break;
    case attr::ColorP256: color.mode=Color::Mode::Palette256; color.value=bits & attr::PaletteMask; break;
    case attr::ColorRgb: color.mode=Color::Mode::Rgb; color.value=bits & attr::RgbMask; break;
    default: break;
    }
    return color;
}

//! The line's first cols cells: past them are the ones a narrower resize
//! hid, which a wider one shows again
LineView viewOf(const Screen &screen, const Line &line, int cols)
{
    LineView view;
    const int shown=std::min(line.length(), cols);

    view.wrapped=line.wrapped();
    view.cells.resize(static_cast<size_t>(shown));
    for(int i=0; i < shown; ++i)
    {
        const Cell &cell=line.cell(i);
        CellView &out=view.cells[static_cast<size_t>(i)];
        const uint32_t style=(cell.bg & attr::HasExtended) ? (cell.ext & attr::UnderlineStyleMask) >> attr::UnderlineStyleShift : 0;

        out.text=line.text(i);
        out.width=cell.width();
        out.fg=colorOf(cell.fg);
        out.bg=colorOf(cell.bg);
        out.flags=0;
        if(cell.fg & attr::Bold) out.flags|=Bold;
        if(cell.bg & attr::Dim) out.flags|=Dim;
        if(cell.bg & attr::Italic) out.flags|=Italic;
        if(cell.fg & attr::Inverse) out.flags|=Inverse;
        if(cell.fg & attr::Strikethrough) out.flags|=Strikethrough;
        if(cell.fg & attr::Invisible) out.flags|=Hidden;
        if(cell.fg & attr::Blink) out.flags|=Blink;
        if(cell.bg & attr::Overline) out.flags|=Overline;
        if((cell.fg & attr::Underline) || style)
        {
            out.flags|=Underline;
            out.underline=static_cast<UnderlineStyle>(style ? style : 1);
        }
        if(cell.bg & attr::HasExtended)
        {
            out.linkId=cell.urlId;
            out.link=screen.linkUri(cell.urlId);
        }
    }
    return view;
}

}//namespace

struct Emulator::Impl
{
    Impl(int rows, int cols, size_t scrollback)
        : scrollback(scrollback), screen(new Screen(rows, cols, scrollback)), parser(new Parser(*screen))
    {
        screen->setParser(parser.get());
    }

    size_t scrollback;
    std::unique_ptr<Screen> screen;
    std::unique_ptr<Parser> parser;
};

Emulator::Emulator(int rows, int cols, size_t scrollback)
    : m_impl(new Impl(rows, cols, scrollback))
{
}

Emulator::~Emulator()
{
    delete m_impl;
}

void Emulator::feed(const char *bytes, size_t size)
{
    m_impl->parser->feed(bytes, size);
}

void Emulator::reset()
{
    reset(rows(), cols());
}

void Emulator::reset(int rows, int cols)
{
    const size_t scrollback=m_impl->scrollback;
    const Palette palette=m_impl->screen->palette();
    auto titleHandler=std::move(m_impl->screen->titleHandler);
    auto bellHandler=std::move(m_impl->screen->bellHandler);

    delete m_impl;
    m_impl=new Impl(rows, cols, scrollback);
    m_impl->screen->setPalette(palette);
    m_impl->screen->titleHandler=std::move(titleHandler);
    m_impl->screen->bellHandler=std::move(bellHandler);
}

void Emulator::resize(int rows, int cols)
{
    m_impl->screen->resize(rows, cols);
}

int Emulator::rows() const
{
    return m_impl->screen->rows();
}

int Emulator::cols() const
{
    return m_impl->screen->cols();
}

size_t Emulator::scrollbackLines() const
{
    return m_impl->screen->buffer().scrollback.size();
}

LineView Emulator::line(size_t index) const
{
    const Buffer &buffer=m_impl->screen->buffer();

    if(index < buffer.scrollback.size())
        return viewOf(*m_impl->screen, buffer.scrollback[index].expand(), cols());
    return viewOf(*m_impl->screen, buffer.rows[index-buffer.scrollback.size()], cols());
}

uint64_t Emulator::lineSerial(size_t index) const
{
    const Buffer &buffer=m_impl->screen->buffer();

    if(index < buffer.scrollback.size())
        return buffer.scrollback[index].serial();
    return buffer.rows[index-buffer.scrollback.size()].serial();
}

bool Emulator::takeLineEdits(std::vector<LineEdit> &edits)
{
    return m_impl->screen->takeLineEdits(edits);
}

const Screen &Emulator::screen() const
{
    return *m_impl->screen;
}

Cursor Emulator::cursor() const
{
    const Buffer &buffer=m_impl->screen->buffer();
    Cursor cursor;

    cursor.row=buffer.y;
    cursor.col=buffer.x;
    cursor.visible=!m_impl->screen->cursorHidden();
    cursor.shape=m_impl->screen->cursorShape();
    cursor.blink=m_impl->screen->cursorBlink();
    cursor.shapeSet=m_impl->screen->cursorShapeSet();
    cursor.blinkSet=m_impl->screen->cursorBlinkSet();
    return cursor;
}

bool Emulator::alternateScreen() const
{
    return m_impl->screen->alternate();
}

const Modes &Emulator::modes() const
{
    return m_impl->screen->modes();
}

const std::string &Emulator::title() const
{
    return m_impl->screen->title();
}

size_t Emulator::bellCount() const
{
    return m_impl->screen->bellCount();
}

const std::string &Emulator::linkUri(uint32_t linkId) const
{
    return m_impl->screen->linkUri(linkId);
}

void Emulator::setPalette(const Palette &palette)
{
    m_impl->screen->setPalette(palette);
}

const Palette &Emulator::colors() const
{
    return m_impl->screen->colors();
}

void Emulator::setTitleHandler(std::function<void(const std::string &)> handler)
{
    m_impl->screen->titleHandler=std::move(handler);
}

void Emulator::setBellHandler(std::function<void()> handler)
{
    m_impl->screen->bellHandler=std::move(handler);
}

std::string Emulator::takeReplies()
{
    return m_impl->screen->takeReplies();
}

}//namespace terminal
}//namespace gweni

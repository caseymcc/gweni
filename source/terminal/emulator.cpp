/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The emulator's skeleton: a blank screen of the size it is given, which the
 *  parity harness (tests/terminal/) runs against @xterm/headless while the
 *  parser and the screen are written test-first, family by family.
 */

#include <gweni/terminal/emulator.h>

#include <algorithm>

namespace gweni
{
namespace terminal
{

struct Emulator::Impl
{
    int rows;
    int cols;
    size_t scrollback;
    Modes modes;
    std::string title;
    std::string replies;
};

Emulator::Emulator(int rows, int cols, size_t scrollback)
    : m_impl(new Impl{std::max(rows, 1), std::max(cols, 1), scrollback, {}, {}, {}})
{
}

Emulator::~Emulator()
{
    delete m_impl;
}

void Emulator::feed(const char *, size_t)
{
}

void Emulator::reset()
{
    reset(m_impl->rows, m_impl->cols);
}

void Emulator::reset(int rows, int cols)
{
    size_t scrollback=m_impl->scrollback;

    *m_impl=Impl{std::max(rows, 1), std::max(cols, 1), scrollback, {}, {}, {}};
}

void Emulator::resize(int rows, int cols)
{
    m_impl->rows=std::max(rows, 1);
    m_impl->cols=std::max(cols, 1);
}

int Emulator::rows() const
{
    return m_impl->rows;
}

int Emulator::cols() const
{
    return m_impl->cols;
}

size_t Emulator::scrollbackLines() const
{
    return 0;
}

LineView Emulator::line(size_t) const
{
    LineView line;

    line.cells.resize(static_cast<size_t>(m_impl->cols));
    return line;
}

Cursor Emulator::cursor() const
{
    return Cursor();
}

bool Emulator::alternateScreen() const
{
    return false;
}

const Modes &Emulator::modes() const
{
    return m_impl->modes;
}

const std::string &Emulator::title() const
{
    return m_impl->title;
}

size_t Emulator::bellCount() const
{
    return 0;
}

std::string Emulator::takeReplies()
{
    std::string replies;

    replies.swap(m_impl->replies);
    return replies;
}

}//namespace terminal
}//namespace gweni

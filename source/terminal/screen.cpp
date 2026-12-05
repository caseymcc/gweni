/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Ported from xterm.js (src/common/InputHandler.ts, src/common/buffer/
 *  Buffer.ts, BufferLine.ts, AttributeData.ts, src/common/data/Charsets.ts
 *  and src/common/services/CharsetService.ts, BufferService.ts):
 *  Copyright (c) 2014-2018 The xterm.js authors. All rights reserved.
 *  Copyright (c) 2012-2013, Christopher Jeffrey (MIT License).
 *
 *  Each handler is the xterm.js 6.0.0 one it is named after, step by step;
 *  a comment says where gweni does otherwise and why. xterm.js keeps one
 *  list of lines, the scrollback then the screen, cut at ybase; here the two
 *  halves are Buffer::scrollback and Buffer::rows, and an absolute index
 *  (DECSC's saved row) is ybase + y as there.
 */

#include <gweni/terminal/screen.h>

#include <gweni/text/cells.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <atomic>

namespace gweni
{
namespace terminal
{

namespace
{

std::atomic<uint64_t> g_lineSerial{0};

void appendUtf8(std::string &out, uint32_t cp)
{
    if(cp < 0x80)
        out+=static_cast<char>(cp);
    else if(cp < 0x800)
    {
        out+=static_cast<char>(0xc0 | cp >> 6);
        out+=static_cast<char>(0x80 | (cp & 0x3f));
    }
    else if(cp < 0x10000)
    {
        out+=static_cast<char>(0xe0 | cp >> 12);
        out+=static_cast<char>(0x80 | (cp >> 6 & 0x3f));
        out+=static_cast<char>(0x80 | (cp & 0x3f));
    }
    else
    {
        out+=static_cast<char>(0xf0 | cp >> 18);
        out+=static_cast<char>(0x80 | (cp >> 12 & 0x3f));
        out+=static_cast<char>(0x80 | (cp >> 6 & 0x3f));
        out+=static_cast<char>(0x80 | (cp & 0x3f));
    }
}

Attributes attributesOf(const Cell &cell)
{
    return Attributes{cell.fg, cell.bg, cell.ext, cell.urlId};
}

//! A charset of src/common/data/Charsets.ts: each printable ASCII character
//! the set replaces, with its replacement's first UTF-16 unit (InputHandler
//! takes charCodeAt(0), so Dutch '[' -> "ij" prints 'i')
struct CharsetTable
{
    uint32_t map[128];

    CharsetTable(std::initializer_list<std::pair<char, uint32_t>> entries)
    {
        std::fill(std::begin(map), std::end(map), 0u);
        for(const auto &entry:entries)
            map[static_cast<unsigned char>(entry.first)]=entry.second;
    }
};

const CharsetTable decSpecialGraphics={
    {'`', 0x25c6}, {'a', 0x2592}, {'b', 0x2409}, {'c', 0x240c}, {'d', 0x240d}, {'e', 0x240a},
    {'f', 0x00b0}, {'g', 0x00b1}, {'h', 0x2424}, {'i', 0x240b}, {'j', 0x2518}, {'k', 0x2510},
    {'l', 0x250c}, {'m', 0x2514}, {'n', 0x253c}, {'o', 0x23ba}, {'p', 0x23bb}, {'q', 0x2500},
    {'r', 0x23bc}, {'s', 0x23bd}, {'t', 0x251c}, {'u', 0x2524}, {'v', 0x2534}, {'w', 0x252c},
    {'x', 0x2502}, {'y', 0x2264}, {'z', 0x2265}, {'{', 0x03c0}, {'|', 0x2260}, {'}', 0x00a3},
    {'~', 0x00b7}};
const CharsetTable british={{'#', 0x00a3}};
const CharsetTable dutch={
    {'#', 0x00a3}, {'@', 0x00be}, {'[', 'i'}, {'\\', 0x00bd}, {']', '|'}, {'{', 0x00a8},
    {'|', 'f'}, {'}', 0x00bc}, {'~', 0x00b4}};
const CharsetTable finnish={
    {'[', 0x00c4}, {'\\', 0x00d6}, {']', 0x00c5}, {'^', 0x00dc}, {'`', 0x00e9}, {'{', 0x00e4},
    {'|', 0x00f6}, {'}', 0x00e5}, {'~', 0x00fc}};
const CharsetTable french={
    {'#', 0x00a3}, {'@', 0x00e0}, {'[', 0x00b0}, {'\\', 0x00e7}, {']', 0x00a7}, {'{', 0x00e9},
    {'|', 0x00f9}, {'}', 0x00e8}, {'~', 0x00a8}};
const CharsetTable frenchCanadian={
    {'@', 0x00e0}, {'[', 0x00e2}, {'\\', 0x00e7}, {']', 0x00ea}, {'^', 0x00ee}, {'`', 0x00f4},
    {'{', 0x00e9}, {'|', 0x00f9}, {'}', 0x00e8}, {'~', 0x00fb}};
const CharsetTable german={
    {'@', 0x00a7}, {'[', 0x00c4}, {'\\', 0x00d6}, {']', 0x00dc}, {'{', 0x00e4}, {'|', 0x00f6},
    {'}', 0x00fc}, {'~', 0x00df}};
const CharsetTable italian={
    {'#', 0x00a3}, {'@', 0x00a7}, {'[', 0x00b0}, {'\\', 0x00e7}, {']', 0x00e9}, {'`', 0x00f9},
    {'{', 0x00e0}, {'|', 0x00f2}, {'}', 0x00e8}, {'~', 0x00ec}};
const CharsetTable norwegianDanish={
    {'@', 0x00c4}, {'[', 0x00c6}, {'\\', 0x00d8}, {']', 0x00c5}, {'^', 0x00dc}, {'`', 0x00e4},
    {'{', 0x00e6}, {'|', 0x00f8}, {'}', 0x00e5}, {'~', 0x00fc}};
const CharsetTable spanish={
    {'#', 0x00a3}, {'@', 0x00a7}, {'[', 0x00a1}, {'\\', 0x00d1}, {']', 0x00bf}, {'{', 0x00b0},
    {'|', 0x00f1}, {'}', 0x00e7}};
const CharsetTable swedish={
    {'@', 0x00c9}, {'[', 0x00c4}, {'\\', 0x00d6}, {']', 0x00c5}, {'^', 0x00dc}, {'`', 0x00e9},
    {'{', 0x00e4}, {'|', 0x00f6}, {'}', 0x00e5}, {'~', 0x00fc}};
const CharsetTable swiss={
    {'#', 0x00f9}, {'@', 0x00e0}, {'[', 0x00e9}, {'\\', 0x00e7}, {']', 0x00ea}, {'^', 0x00ee},
    {'_', 0x00e8}, {'`', 0x00f4}, {'{', 0x00e4}, {'|', 0x00f6}, {'}', 0x00fc}, {'~', 0x00fb}};

//! CHARSETS[flag]; found reports whether xterm.js registers the flag at all
//! (ESC ( with any other final is no handler's, so it does nothing)
Charset charsetFor(char flag, bool &found)
{
    found=true;
    switch(flag)
    {
    case '0': return decSpecialGraphics.map;
    case 'A': return british.map;
    case 'B': return nullptr;
    case '4': return dutch.map;
    case 'C': case '5': return finnish.map;
    case 'R': return french.map;
    case 'Q': return frenchCanadian.map;
    case 'K': return german.map;
    case 'Y': return italian.map;
    case 'E': case '6': return norwegianDanish.map;
    case 'Z': return spanish.map;
    case 'H': case '7': return swedish.map;
    case '=': return swiss.map;
    default:
        found=false;
        return nullptr;
    }
}

constexpr int TabStopWidth=8;

}//namespace

// Line

Line::Line(int cols, const Cell &fill, bool wrapped)
    : m_cells(static_cast<size_t>(std::max(cols, 0)), fill), m_wrapped(wrapped)
{
    touch();
}

const Cell &Line::outside()
{
    static const Cell cell{0, 0, 0, 0, 0};

    return cell;
}

void Line::touch()
{
    m_serial=++g_lineSerial;
}

const std::string *Line::combinedText(int index) const
{
    auto it=std::lower_bound(m_combined.begin(), m_combined.end(), index,
        [](const std::pair<int, std::string> &entry, int col) {return entry.first < col;});

    return it != m_combined.end() && it->first == index ? &it->second : nullptr;
}

std::string Line::text(int index) const
{
    const Cell &c=cell(index);
    std::string out;

    if(c.combined())
    {
        const std::string *combined=combinedText(index);

        return combined ? *combined : std::string();
    }
    if(c.codepoint())
        appendUtf8(out, c.codepoint());
    return out;
}

void Line::setWrapped(bool wrapped)
{
    if(m_wrapped == wrapped)
        return;
    m_wrapped=wrapped;
    touch();
}

void Line::setCell(int index, const Cell &cell, const std::string *combined)
{
    if(index < 0 || index >= length())
        return;

    Cell &target=m_cells[static_cast<size_t>(index)];
    auto it=std::lower_bound(m_combined.begin(), m_combined.end(), index,
        [](const std::pair<int, std::string> &entry, int col) {return entry.first < col;});
    const bool had=it != m_combined.end() && it->first == index;

    if(cell.combined())
    {
        const std::string &text=combined ? *combined : std::string();

        if(target == cell && had && it->second == text)
            return;
        if(had)
            it->second=text;
        else
            m_combined.insert(it, {index, text});
    }
    else
    {
        if(target == cell && !had)
            return;
        if(had)
            m_combined.erase(it);
    }
    target=cell;
    touch();
}

void Line::setCellFromCodepoint(int index, uint32_t codepoint, int width, const Attributes &attrs)
{
    setCell(index, Cell::fromAttributes(codepoint | static_cast<uint32_t>(width) << attr::WidthShift, attrs));
}

void Line::addCodepointToCell(int index, uint32_t codepoint, int width)
{
    if(index < 0 || index >= length())
        return;

    Cell next=cell(index);
    std::string combined;
    uint32_t content=next.content;

    if(content & attr::IsCombined)
    {
        const std::string *text=combinedText(index);

        if(text)
            combined=*text;
        appendUtf8(combined, codepoint);
    }
    else if(content & attr::CodepointMask)
    {
        appendUtf8(combined, content & attr::CodepointMask);
        appendUtf8(combined, codepoint);
        content&=~attr::CodepointMask;
        content|=attr::IsCombined;
    }
    else
        content=codepoint | 1u << attr::WidthShift;
    if(width)
    {
        content&=~attr::WidthMask;
        content|=static_cast<uint32_t>(width) << attr::WidthShift;
    }
    next.content=content;
    setCell(index, next, &combined);
}

void Line::insertCells(int pos, int n, const Cell &fill)
{
    const int len=length();
    const Attributes fillAttrs=attributesOf(fill);

    pos%=len;
    if(pos && cell(pos-1).width() == 2)
        setCellFromCodepoint(pos-1, 0, 1, fillAttrs);
    if(n < len-pos)
    {
        for(int i=len-pos-n-1; i >= 0; --i)
        {
            const Cell moved=cell(pos+i);
            const std::string *text=combinedText(pos+i);
            const std::string copy=text ? *text : std::string();

            setCell(pos+n+i, moved, &copy);
        }
        for(int i=0; i < n; ++i)
            setCell(pos+i, fill);
    }
    else
    {
        for(int i=pos; i < len; ++i)
            setCell(i, fill);
    }
    if(cell(len-1).width() == 2)
        setCellFromCodepoint(len-1, 0, 1, fillAttrs);
}

void Line::deleteCells(int pos, int n, const Cell &fill)
{
    const int len=length();
    const Attributes fillAttrs=attributesOf(fill);

    pos%=len;
    if(n < len-pos)
    {
        for(int i=0; i < len-pos-n; ++i)
        {
            const Cell moved=cell(pos+n+i);
            const std::string *text=combinedText(pos+n+i);
            const std::string copy=text ? *text : std::string();

            setCell(pos+i, moved, &copy);
        }
        for(int i=len-n; i < len; ++i)
            setCell(i, fill);
    }
    else
    {
        for(int i=pos; i < len; ++i)
            setCell(i, fill);
    }
    if(pos && cell(pos-1).width() == 2)
        setCellFromCodepoint(pos-1, 0, 1, fillAttrs);
    if(cell(pos).width() == 0 && !cell(pos).hasContent())
        setCellFromCodepoint(pos, 0, 1, fillAttrs);
}

void Line::replaceCells(int start, int end, const Cell &fill, bool respectProtect)
{
    const int len=length();
    const Attributes fillAttrs=attributesOf(fill);
    const auto isProtected=[this](int i) {return (cell(i).bg & attr::Protected) != 0;};

    if(respectProtect)
    {
        if(start && cell(start-1).width() == 2 && !isProtected(start-1))
            setCellFromCodepoint(start-1, 0, 1, fillAttrs);
        if(end < len && cell(end-1).width() == 2 && !isProtected(end))
            setCellFromCodepoint(end, 0, 1, fillAttrs);
        while(start < end && start < len)
        {
            if(!isProtected(start))
                setCell(start, fill);
            start++;
        }
        return;
    }
    if(start && cell(start-1).width() == 2)
        setCellFromCodepoint(start-1, 0, 1, fillAttrs);
    if(end < len && cell(end-1).width() == 2)
        setCellFromCodepoint(end, 0, 1, fillAttrs);
    while(start < end && start < len)
        setCell(start++, fill);
}

void Line::fill(const Cell &cell, bool respectProtect)
{
    for(int i=0; i < length(); ++i)
        if(!respectProtect || !(this->cell(i).bg & attr::Protected))
            setCell(i, cell);
}

void Line::copyCellsFrom(const Line &src, int srcCol, int destCol, int length)
{
    for(int i=0; i < length; ++i)
    {
        const std::string *text=src.combinedText(srcCol+i);
        const std::string copy=text ? *text : std::string();

        setCell(destCol+i, src.cell(srcCol+i), &copy);
    }
}

void Line::resize(int cols, const Cell &fill)
{
    if(cols == length())
        return;
    if(cols > length())
        m_cells.resize(static_cast<size_t>(cols), fill);
    else
    {
        m_cells.resize(static_cast<size_t>(std::max(cols, 0)));
        m_combined.erase(std::remove_if(m_combined.begin(), m_combined.end(),
            [cols](const std::pair<int, std::string> &entry) {return entry.first >= cols;}), m_combined.end());
    }
    touch();
}

std::string Line::toString() const
{
    int end=0;
    std::string out;

    for(int i=length()-1; i >= 0; --i)
        if(cell(i).hasContent())
        {
            end=i+cell(i).width();
            break;
        }
    end=std::min(end, length());
    for(int i=0; i < end;)
    {
        const std::string chars=text(i);

        out+=chars.empty() ? std::string(" ") : chars;
        i+=std::max(cell(i).width(), 1);
    }
    return out;
}

// CompressedLine

namespace
{

bool sameAttributes(const Cell &a, const Cell &b)
{
    return a.fg == b.fg && a.bg == b.bg && a.ext == b.ext && a.urlId == b.urlId;
}

//! The codepoint starting at text[pos] (UTF-8 the line wrote), and past it
uint32_t readUtf8(const std::string &text, size_t &pos)
{
    const unsigned char lead=static_cast<unsigned char>(text[pos++]);
    int more=lead < 0x80 ? 0 : lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    uint32_t cp=more == 0 ? lead : more == 1 ? lead & 0x1f : more == 2 ? lead & 0x0f : lead & 0x07;

    while(more--)
        cp=cp << 6 | (static_cast<unsigned char>(text[pos++]) & 0x3f);
    return cp;
}

constexpr uint32_t NullContent=1u << attr::WidthShift;

}//namespace

void CompressedLine::append(Kind kind, const Attributes &attrs, uint32_t cells)
{
    if(!m_runs.empty())
    {
        Run &last=m_runs.back();

        if(last.kind == kind && last.attrs.fg == attrs.fg && last.attrs.bg == attrs.bg
            && last.attrs.ext == attrs.ext && last.attrs.urlId == attrs.urlId)
        {
            last.cells+=cells;
            return;
        }
    }
    m_runs.push_back(Run{cells, kind, attrs});
}

CompressedLine::CompressedLine(const Line &line)
    : m_length(line.length()), m_wrapped(line.wrapped()), m_serial(line.serial())
{
    for(int i=0; i < m_length; ++i)
    {
        const Cell &cell=line.cell(i);
        const Attributes attrs=attributesOf(cell);

        if(cell.content == NullContent)
            append(Kind::Null, attrs, 1);
        else if(!cell.combined() && cell.codepoint() && cell.width() == 1)
        {
            appendUtf8(m_text, cell.codepoint());
            append(Kind::Plain, attrs, 1);
        }
        else if(!cell.combined() && cell.codepoint() && cell.width() == 2 && i+1 < m_length
            && line.cell(i+1).content == 0 && sameAttributes(cell, line.cell(i+1)))
        {
            appendUtf8(m_text, cell.codepoint());
            append(Kind::Wide, attrs, 2);
            ++i;
        }
        else
        {
            const std::string text=line.text(i);

            m_text+=text;
            m_raw.push_back(cell.content);
            m_raw.push_back(static_cast<uint32_t>(text.size()));
            append(Kind::Raw, attrs, 1);
        }
    }
    m_text.shrink_to_fit();
    m_runs.shrink_to_fit();
    m_raw.shrink_to_fit();
}

Line CompressedLine::expand() const
{
    Line line;
    size_t textPos=0;
    size_t rawPos=0;

    line.m_cells.reserve(static_cast<size_t>(m_length));
    for(const Run &run:m_runs)
    {
        Cell cell=Cell::fromAttributes(0, run.attrs);

        // the attributes as the cells had them (ext kept even without
        // HasExtended, as Cell::fromAttributes would not)
        cell.ext=run.attrs.ext;
        cell.urlId=run.attrs.urlId;
        for(uint32_t i=0; i < run.cells; ++i)
        {
            switch(run.kind)
            {
            case Kind::Null:
                cell.content=NullContent;
                line.m_cells.push_back(cell);
                break;
            case Kind::Plain:
                cell.content=readUtf8(m_text, textPos) | NullContent;
                line.m_cells.push_back(cell);
                break;
            case Kind::Wide:
                cell.content=readUtf8(m_text, textPos) | 2u << attr::WidthShift;
                line.m_cells.push_back(cell);
                cell.content=0;
                line.m_cells.push_back(cell);
                ++i;
                break;
            case Kind::Raw:
            {
                const uint32_t content=m_raw[rawPos++];
                const size_t length=m_raw[rawPos++];

                cell.content=content;
                if(content & attr::IsCombined)
                    line.m_combined.emplace_back(static_cast<int>(line.m_cells.size()), m_text.substr(textPos, length));
                textPos+=length;
                line.m_cells.push_back(cell);
                break;
            }
            }
        }
    }
    line.m_wrapped=m_wrapped;
    line.m_serial=m_serial;
    return line;
}

void CompressedLine::setWrapped(bool wrapped)
{
    if(m_wrapped == wrapped)
        return;
    m_wrapped=wrapped;
    m_serial=++g_lineSerial;
}

void CompressedLine::resize(int cols)
{
    if(cols == m_length)
        return;
    if(cols > m_length)
    {
        append(Kind::Null, Attributes(), static_cast<uint32_t>(cols-m_length));
        m_length=cols;
        m_serial=++g_lineSerial;
        return;
    }

    Line line=expand();

    line.resize(cols, Cell());
    *this=CompressedLine(line);
}

size_t CompressedLine::bytes() const
{
    return sizeof(*this)+m_text.capacity()+m_runs.capacity()*sizeof(Run)+m_raw.capacity()*sizeof(uint32_t);
}

void Buffer::setWrappedAt(long long index, bool wrapped)
{
    if(index < ybase())
        scrollback[static_cast<size_t>(index)].setWrapped(wrapped);
    else
        rows[static_cast<size_t>(index-ybase())].setWrapped(wrapped);
}

// Screen

Screen::Screen(int rows, int cols, size_t scrollback)
    : m_rows(std::max(rows, MinimumRows)), m_cols(std::max(cols, MinimumCols)), m_active(&m_normal)
{
    m_scrollbackLimit=scrollback;
    clearBuffer(m_normal);
    clearBuffer(m_alternate);
    for(int i=0; i < m_rows; ++i)
        m_normal.rows.push_back(blankLine(Attributes()));
}

uint32_t Screen::charProperties(uint32_t codepoint, uint32_t preceding)
{
    int width=text::cellCount(codepoint);
    bool join=width == 0 && preceding != 0;

    if(join)
    {
        const int old=static_cast<int>(preceding >> 1 & 3);

        if(old == 0)
            join=false;
        else if(old > width)
            width=old;
    }
    return static_cast<uint32_t>(width & 3) << 1 | (join ? 1u : 0u);
}

Cell Screen::nullCell(const Attributes &attrs)
{
    return Cell::fromAttributes(1u << attr::WidthShift, attrs);
}

Line Screen::blankLine(const Attributes &attrs, bool wrapped) const
{
    return Line(m_cols, nullCell(attrs), wrapped);
}

//! InputHandler._eraseAttrData(): the current background colour, no flags
const Attributes &Screen::eraseAttributes()
{
    m_eraseAttributes.bg&=~(attr::ColorModeMask | 0xffffffu);
    m_eraseAttributes.bg|=m_attributes.bg & ~0xfc000000u;
    return m_eraseAttributes;
}

//! Buffer.setupTabStops(): every stop from scratch (from < 0), or the
//! stops every 8 columns on from the last one before from
void Screen::setupTabStops(Buffer &b, int from)
{
    int i=0;

    if(b.tabs.size() < static_cast<size_t>(m_cols)+1)
        b.tabs.resize(static_cast<size_t>(m_cols)+1, false);
    if(from >= 0)
    {
        i=from;
        if(!(i < static_cast<int>(b.tabs.size()) && b.tabs[static_cast<size_t>(i)]))
            i=prevStopFrom(b, i);
    }
    else
        std::fill(b.tabs.begin(), b.tabs.end(), false);
    for(; i < m_cols; i+=TabStopWidth)
        b.tabs[static_cast<size_t>(i)]=true;
}

//! Buffer.clear(): no lines, the cursor home, the whole screen the region,
//! the default tab stops (what DECSC saved stays)
void Screen::clearBuffer(Buffer &b)
{
    b.maxLength=static_cast<size_t>(m_rows)+(&b == &m_normal ? m_scrollbackLimit : 0);
    b.scrollback.clear();
    b.rows.clear();
    b.x=0;
    b.y=0;
    b.scrollTop=0;
    b.scrollBottom=m_rows-1;
    setupTabStops(b, -1);
}

int Screen::nextStop() const
{
    const Buffer &b=*m_active;
    int x=b.x;

    while(true)
    {
        ++x;
        if(x >= 0 && x < static_cast<int>(b.tabs.size()) && b.tabs[static_cast<size_t>(x)])
            break;
        if(!(x < m_cols))
            break;
    }
    return x >= m_cols ? m_cols-1 : x < 0 ? 0 : x;
}

int Screen::prevStop() const
{
    return prevStopFrom(*m_active, m_active->x);
}

int Screen::prevStopFrom(const Buffer &b, int x) const
{
    while(true)
    {
        --x;
        if(x >= 0 && x < static_cast<int>(b.tabs.size()) && b.tabs[static_cast<size_t>(x)])
            break;
        if(!(x > 0))
            break;
    }
    return x >= m_cols ? m_cols-1 : x < 0 ? 0 : x;
}

void Screen::restrictCursor(int maxCol)
{
    Buffer &b=*m_active;

    if(maxCol < 0)
        maxCol=m_cols-1;
    b.x=std::min(maxCol, std::max(0, b.x));
    b.y=m_modes.origin ? std::min(b.scrollBottom, std::max(b.scrollTop, b.y)) : std::min(m_rows-1, std::max(0, b.y));
}

void Screen::setCursor(long long x, long long y)
{
    Buffer &b=*m_active;
    // past the screen either way, restrictCursor() puts it at the edge
    const auto narrow=[](long long v) {return static_cast<int>(std::max(-(1ll << 30), std::min(1ll << 30, v)));};

    b.x=narrow(x);
    b.y=narrow(m_modes.origin ? b.scrollTop+y : y);
    restrictCursor();
}

void Screen::moveCursor(long long x, long long y)
{
    restrictCursor();
    setCursor(static_cast<long long>(m_active->x)+x, static_cast<long long>(m_active->y)+y);
}

//! BufferService.scroll(): a blank line in at the region's bottom; with the
//! region at the top of the screen the top line goes into the scrollback
//! (the oldest one dropped past the limit, or the line itself with none)
void Screen::scroll(const Attributes &eraseAttrs, bool wrapped)
{
    Buffer &b=*m_active;
    const size_t top=static_cast<size_t>(b.scrollTop);
    const size_t bottom=static_cast<size_t>(b.scrollBottom);
    Line fresh=blankLine(eraseAttrs, wrapped);

    if(b.scrollTop == 0)
    {
        // xterm.js's list is full when the scrollback is: the oldest line
        // is trimmed, and a region short of the bottom splices its new line
        // in at the region's end, which the markers below it hear
        const bool full=b.scrollback.size() >= b.scrollbackLimit(m_rows);

        if(b.scrollBottom != m_rows-1)
            linesInserted(b, b.ybase()+b.scrollBottom+1, 1);
        if(b.scrollbackLimit(m_rows))
        {
            b.scrollback.emplace_back(b.rows[0]);
            if(b.scrollback.size() > b.scrollbackLimit(m_rows))
                b.scrollback.pop_front();
        }
        if(full)
            linesTrimmed(b, 1);
    }
    else
    {
        // a region below the top: xterm.js shifts the list's elements, which
        // its markers do not hear; a viewer is told
        noteLineEdit(b, LineEdit::Kind::Delete, b.ybase()+b.scrollTop, 1);
        noteLineEdit(b, LineEdit::Kind::Insert, b.ybase()+b.scrollBottom, 1);
    }
    for(size_t i=top; i < bottom; ++i)
        b.rows[i]=std::move(b.rows[i+1]);
    b.rows[bottom]=std::move(fresh);
}

void Screen::print(const uint32_t *data, size_t start, size_t end)
{
    Buffer &b=*m_active;
    const int cols=m_cols;
    const Attributes curAttr=m_attributes;
    Line *bufferRow=&b.rows[static_cast<size_t>(b.y)];
    uint32_t precedingJoinState=m_parser ? m_parser->precedingJoinState : 0;

    // a wide character's second cell overwritten: reset its first
    if(b.x && end > start && bufferRow->cell(b.x-1).width() == 2)
        bufferRow->setCellFromCodepoint(b.x-1, 0, 1, curAttr);

    for(size_t pos=start; pos < end; ++pos)
    {
        uint32_t code=data[pos];

        if(code < 127 && m_charset && m_charset[code])
            code=m_charset[code];

        const uint32_t currentInfo=charProperties(code, precedingJoinState);
        int chWidth=static_cast<int>(currentInfo >> 1 & 3);
        const bool shouldJoin=(currentInfo & 1) != 0;
        const int oldWidth=shouldJoin ? static_cast<int>(precedingJoinState >> 1 & 3) : 0;

        precedingJoinState=currentInfo;
        if(curAttr.urlId)
            addLineToLink(curAttr.urlId, b.ybase()+b.y);

        if(b.x+chWidth-oldWidth > cols)
        {
            if(m_modes.wraparound)
            {
                const int oldY=b.y;
                int oldCol=b.x-oldWidth;
                bool scrolled=false;

                b.x=oldWidth;
                b.y++;
                if(b.y == b.scrollBottom+1)
                {
                    b.y--;
                    scroll(eraseAttributes(), true);
                    scrolled=true;
                }
                else
                {
                    if(b.y >= m_rows)
                        b.y=m_rows-1;
                    b.rows[static_cast<size_t>(b.y)].setWrapped(true);
                }
                bufferRow=&b.rows[static_cast<size_t>(b.y)];

                // where the line the cursor left went: up a row with the
                // scroll, or into the scrollback from the top row (gone with
                // none, the new line being xterm.js's recycled old one)
                Line *oldRow=&b.rows[static_cast<size_t>(oldY)];
                Line scrolledOut;
                const bool intoScrollback=scrolled && oldY == b.scrollTop && b.scrollTop == 0
                    && !b.scrollback.empty() && b.scrollbackLimit(m_rows);

                if(scrolled)
                {
                    if(oldY > b.scrollTop)
                        oldRow=&b.rows[static_cast<size_t>(oldY-1)];
                    else if(intoScrollback)
                    {
                        // a one-row region at the top: the line is in the
                        // scrollback, which keeps it compressed
                        scrolledOut=b.scrollback.back().expand();
                        oldRow=&scrolledOut;
                    }
                    else
                        oldRow=bufferRow;
                }
                if(oldWidth > 0)
                    bufferRow->copyCellsFrom(*oldRow, oldCol, 0, oldWidth);
                while(oldCol < cols)
                    oldRow->setCellFromCodepoint(oldCol++, 0, 1, curAttr);
                if(intoScrollback)
                    b.scrollback.back()=CompressedLine(scrolledOut);
            }
            else
            {
                b.x=cols-1;
                if(chWidth == 2)
                    continue;
            }
        }

        // a combining character joins the cell before the cursor
        if(shouldJoin && b.x)
        {
            const int offset=bufferRow->cell(b.x-1).width() ? 1 : 2;

            bufferRow->addCodepointToCell(b.x-offset, code, chWidth);
            for(int delta=chWidth-oldWidth; --delta >= 0;)
                bufferRow->setCellFromCodepoint(b.x++, 0, 0, curAttr);
            continue;
        }

        if(m_modes.insert)
        {
            bufferRow->insertCells(b.x, chWidth-oldWidth, nullCell(curAttr));
            if(bufferRow->cell(cols-1).width() == 2)
                bufferRow->setCellFromCodepoint(cols-1, 0, 1, curAttr);
        }

        bufferRow->setCellFromCodepoint(b.x++, code, chWidth, curAttr);
        if(chWidth > 0)
            while(--chWidth)
                bufferRow->setCellFromCodepoint(b.x++, 0, 0, curAttr);
    }

    if(m_parser)
        m_parser->precedingJoinState=precedingJoinState;

    // the first cell of a wide character overwritten: reset its second
    if(b.x < cols && end > start && bufferRow->cell(b.x).width() == 0 && !bufferRow->cell(b.x).hasContent())
        bufferRow->setCellFromCodepoint(b.x, 0, 1, curAttr);
}

void Screen::lineFeed()
{
    Buffer &b=*m_active;

    if(m_convertEol)
        b.x=0;
    b.y++;
    if(b.y == b.scrollBottom+1)
    {
        b.y--;
        scroll(eraseAttributes());
    }
    else if(b.y >= m_rows)
        b.y=m_rows-1;
    else
        b.rows[static_cast<size_t>(b.y)].setWrapped(false);
    if(b.x >= m_cols)
        b.x--;
}

void Screen::backspace()
{
    Buffer &b=*m_active;

    if(!m_modes.reverseWraparound)
    {
        restrictCursor();
        if(b.x > 0)
            b.x--;
        return;
    }
    restrictCursor(m_cols);
    if(b.x > 0)
        b.x--;
    else if(b.x == 0 && b.y > b.scrollTop && b.y <= b.scrollBottom && b.rows[static_cast<size_t>(b.y)].wrapped())
    {
        b.rows[static_cast<size_t>(b.y)].setWrapped(false);
        b.y--;
        b.x=m_cols-1;

        const Cell &last=b.rows[static_cast<size_t>(b.y)].cell(b.x);

        if((last.content & attr::WidthMask) && !last.hasContent())
            b.x--;
    }
    restrictCursor();
}

void Screen::tab()
{
    if(m_active->x >= m_cols)
        return;
    m_active->x=nextStop();
}

void Screen::cursorUp(const Params &params)
{
    const Buffer &b=*m_active;
    const int diffToTop=b.y-b.scrollTop;
    const int n=params.param(0) ? params.param(0) : 1;

    moveCursor(0, diffToTop >= 0 ? -std::min(diffToTop, n) : -n);
}

void Screen::cursorDown(const Params &params)
{
    const Buffer &b=*m_active;
    const int diffToBottom=b.scrollBottom-b.y;
    const int n=params.param(0) ? params.param(0) : 1;

    moveCursor(0, diffToBottom >= 0 ? std::min(diffToBottom, n) : n);
}

void Screen::cursorPosition(const Params &params)
{
    setCursor(params.length() >= 2 ? (params.param(1) ? params.param(1) : 1)-1 : 0,
        (params.param(0) ? params.param(0) : 1)-1);
}

void Screen::tabClear(const Params &params)
{
    Buffer &b=*m_active;
    const int32_t param=params.param(0);

    if(param == 0)
    {
        if(b.x >= 0 && b.x < static_cast<int>(b.tabs.size()))
            b.tabs[static_cast<size_t>(b.x)]=false;
    }
    else if(param == 3)
        std::fill(b.tabs.begin(), b.tabs.end(), false);
}

void Screen::eraseInBufferLine(int y, int start, int end, bool clearWrap, bool respectProtect)
{
    Line &line=m_active->rows[static_cast<size_t>(y)];

    line.replaceCells(start, end, nullCell(eraseAttributes()), respectProtect);
    if(clearWrap)
        line.setWrapped(false);
}

void Screen::resetBufferLine(int y, bool respectProtect)
{
    Line &line=m_active->rows[static_cast<size_t>(y)];

    line.fill(nullCell(eraseAttributes()), respectProtect);
    clearMarkers(*m_active, m_active->ybase()+y);
    line.setWrapped(false);
}

void Screen::eraseInDisplay(const Params &params, bool respectProtect)
{
    Buffer &b=*m_active;
    int j;

    restrictCursor(m_cols);
    switch(params.param(0))
    {
    case 0:
        j=b.y;
        eraseInBufferLine(j++, b.x, m_cols, b.x == 0, respectProtect);
        for(; j < m_rows; j++)
            resetBufferLine(j, respectProtect);
        break;
    case 1:
        j=b.y;
        eraseInBufferLine(j, 0, b.x+1, true, respectProtect);
        if(b.x+1 >= m_cols)
        {
            // xterm.js clears the wrapped flag of lines.get(j + 1), an index
            // into its whole list with no ybase: the scrollback's line j + 1
            // while there is a scrollback that long, and past its end (the
            // bottom row with no scrollback) a TypeError that ends the write;
            // gweni carries on (tests/terminal/xtermParity.mjs's divergences)
            const long long index=j+1;

            if(index < b.ybase()+m_rows)
                b.setWrappedAt(index, false);
        }
        while(j--)
            resetBufferLine(j, respectProtect);
        break;
    case 2:
        j=m_rows;
        while(j--)
            resetBufferLine(j, respectProtect);
        break;
    case 3:
        // the scrollback, all of it (the saved row is left as it was)
        if(!b.scrollback.empty())
        {
            const long long amount=b.ybase();

            b.scrollback.clear();
            linesTrimmed(b, amount);
        }
        break;
    default:
        break;
    }
}

void Screen::eraseInLine(const Params &params, bool respectProtect)
{
    Buffer &b=*m_active;

    restrictCursor(m_cols);
    switch(params.param(0))
    {
    case 0:
        eraseInBufferLine(b.y, b.x, m_cols, b.x == 0, respectProtect);
        break;
    case 1:
        eraseInBufferLine(b.y, 0, b.x+1, false, respectProtect);
        break;
    case 2:
        eraseInBufferLine(b.y, 0, m_cols, true, respectProtect);
        break;
    default:
        break;
    }
}

namespace
{

uint32_t updateAttrColor(uint32_t color, int32_t mode, int32_t c1, int32_t c2, int32_t c3)
{
    if(mode == 2)
    {
        color|=attr::ColorRgb;
        color&=~attr::RgbMask;
        color|=(static_cast<uint32_t>(c1) & 255) << 16 | (static_cast<uint32_t>(c2) & 255) << 8 | (static_cast<uint32_t>(c3) & 255);
    }
    else if(mode == 5)
    {
        color&=~(attr::ColorModeMask | attr::PaletteMask);
        color|=attr::ColorP256 | (static_cast<uint32_t>(c1) & 0xff);
    }
    return color;
}

}//namespace

//! InputHandler._extractColor(): a 38, 48 or 58 with its colour space and
//! values in sub-parameters (38:2::r:g:b, 38:5:n) or parameters
//! (38;2;r;g;b, 38;5;n); returns how many parameters it took past the first
int Screen::extractColor(const Params &params, int pos, Attributes &attrs)
{
    constexpr int AccuLength=6;
    int32_t accu[AccuLength+2]={0, 0, -1, 0, 0, 0, 0, 0};
    int cSpace=0;
    int advance=0;

    do
    {
        accu[advance+cSpace]=params.param(pos+advance);
        if(params.hasSubParams(pos+advance))
        {
            const int32_t *subparams=params.subParams(pos+advance);
            const int count=params.subParamCount(pos+advance);
            int i=0;

            do
            {
                if(accu[1] == 5)
                    cSpace=1;
                accu[advance+i+1+cSpace]=subparams[i];
            } while(++i < count && i+advance+1+cSpace < AccuLength);
            break;
        }
        if((accu[1] == 5 && advance+cSpace >= 2) || (accu[1] == 2 && advance+cSpace >= 5))
            break;
        if(accu[1])
            cSpace=1;
    } while(++advance+pos < params.length() && advance+cSpace < AccuLength);

    for(int i=2; i < AccuLength; ++i)
        if(accu[i] == -1)
            accu[i]=0;

    switch(accu[0])
    {
    case 38:
        attrs.fg=updateAttrColor(attrs.fg, accu[1], accu[3], accu[4], accu[5]);
        break;
    case 48:
        attrs.bg=updateAttrColor(attrs.bg, accu[1], accu[3], accu[4], accu[5]);
        break;
    case 58:
        attrs.setUnderlineColor(updateAttrColor(attrs.underlineColor(), accu[1], accu[3], accu[4], accu[5]));
        break;
    default:
        break;
    }
    return advance;
}

void Screen::processUnderline(int32_t style, Attributes &attrs)
{
    if(style == -1 || style > 5)
        style=1;
    attrs.setUnderlineStyle(static_cast<uint32_t>(style));
    attrs.fg|=attr::Underline;
    if(style == 0)
        attrs.fg&=~attr::Underline;
    attrs.updateExtended();
}

void Screen::processSgr0(Attributes &attrs)
{
    attrs.fg=0;
    attrs.bg=0;
    attrs.setUnderlineStyle(0);
    attrs.setUnderlineColor(0);
    attrs.updateExtended();
}

void Screen::charAttributes(const Params &params)
{
    Attributes &a=m_attributes;
    const int l=params.length();

    if(l == 1 && params.param(0) == 0)
    {
        processSgr0(a);
        return;
    }
    for(int i=0; i < l; i++)
    {
        const int32_t p=params.param(i);

        if(p >= 30 && p <= 37)
        {
            a.fg&=~(attr::ColorModeMask | attr::PaletteMask);
            a.fg|=attr::ColorP16 | static_cast<uint32_t>(p-30);
        }
        else if(p >= 40 && p <= 47)
        {
            a.bg&=~(attr::ColorModeMask | attr::PaletteMask);
            a.bg|=attr::ColorP16 | static_cast<uint32_t>(p-40);
        }
        else if(p >= 90 && p <= 97)
        {
            a.fg&=~(attr::ColorModeMask | attr::PaletteMask);
            a.fg|=attr::ColorP16 | static_cast<uint32_t>(p-90) | 8;
        }
        else if(p >= 100 && p <= 107)
        {
            a.bg&=~(attr::ColorModeMask | attr::PaletteMask);
            a.bg|=attr::ColorP16 | static_cast<uint32_t>(p-100) | 8;
        }
        else if(p == 0)
            processSgr0(a);
        else if(p == 1)
            a.fg|=attr::Bold;
        else if(p == 3)
            a.bg|=attr::Italic;
        else if(p == 4)
        {
            a.fg|=attr::Underline;
            processUnderline(params.hasSubParams(i) ? params.subParams(i)[0] : 1, a);
        }
        else if(p == 5)
            a.fg|=attr::Blink;
        else if(p == 7)
            a.fg|=attr::Inverse;
        else if(p == 8)
            a.fg|=attr::Invisible;
        else if(p == 9)
            a.fg|=attr::Strikethrough;
        else if(p == 2)
            a.bg|=attr::Dim;
        else if(p == 21)
            processUnderline(2, a);
        else if(p == 22)
        {
            a.fg&=~attr::Bold;
            a.bg&=~attr::Dim;
        }
        else if(p == 23)
            a.bg&=~attr::Italic;
        else if(p == 24)
        {
            a.fg&=~attr::Underline;
            processUnderline(0, a);
        }
        else if(p == 25)
            a.fg&=~attr::Blink;
        else if(p == 27)
            a.fg&=~attr::Inverse;
        else if(p == 28)
            a.fg&=~attr::Invisible;
        else if(p == 29)
            a.fg&=~attr::Strikethrough;
        else if(p == 39)
            a.fg&=~(attr::ColorModeMask | attr::RgbMask);
        else if(p == 49)
            a.bg&=~(attr::ColorModeMask | attr::RgbMask);
        else if(p == 38 || p == 48 || p == 58)
            i+=extractColor(params, i, a);
        else if(p == 53)
            a.bg|=attr::Overline;
        else if(p == 55)
            a.bg&=~attr::Overline;
        else if(p == 59)
        {
            a.setUnderlineColor(0xffffffffu);
            a.updateExtended();
        }
    }
}

void Screen::saveCursor()
{
    Buffer &b=*m_active;

    b.savedX=b.x;
    b.savedY=b.ybase()+b.y;
    b.savedAttributes.fg=m_attributes.fg;
    b.savedAttributes.bg=m_attributes.bg;
    b.savedCharset=m_charset;
}

void Screen::restoreCursor()
{
    Buffer &b=*m_active;

    b.x=b.savedX;
    b.y=static_cast<int>(std::max<long long>(b.savedY-b.ybase(), 0));
    m_attributes.fg=b.savedAttributes.fg;
    m_attributes.bg=b.savedAttributes.bg;
    // xterm.js sets the charset in use to the one saved, or to none: the
    // G0..G3 sets and the level are left as they are
    m_charset=b.savedCharset;
    restrictCursor();
}

void Screen::setgLevel(int level)
{
    m_glevel=level;
    m_charset=m_charsets[level];
}

void Screen::setgCharset(int level, Charset charset)
{
    m_charsets[level]=charset;
    if(m_glevel == level)
        m_charset=charset;
}

void Screen::selectDefaultCharset()
{
    setgLevel(0);
    setgCharset(0, nullptr);
}

void Screen::screenAlignmentPattern()
{
    Cell cell;

    cell.content=1u << attr::WidthShift | 'E';
    cell.fg=m_attributes.fg;
    cell.bg=m_attributes.bg;
    setCursor(0, 0);

    // xterm.js fills lines.get(ybase + y + t): past the list's end that is
    // nothing, unless the list is full (at its maxLength), where
    // CircularList's index wraps round to its first lines (the origin mode's
    // cursor at the region's top, the rows below it the scrollback's oldest
    // or the screen's top)
    Buffer &b=*m_active;
    const size_t scrollback=b.scrollback.size();
    const size_t length=scrollback+static_cast<size_t>(m_rows);

    for(int yOffset=0; yOffset < m_rows; ++yOffset)
    {
        size_t line=scrollback+static_cast<size_t>(b.y+yOffset);

        if(line >= length)
        {
            if(length != b.maxLength)
                continue;
            line-=length;
        }
        if(line < scrollback)
        {
            Line expanded=b.scrollback[line].expand();

            expanded.fill(cell);
            expanded.setWrapped(false);
            b.scrollback[line]=CompressedLine(expanded);
            continue;
        }
        b.rows[line-scrollback].fill(cell);
        b.rows[line-scrollback].setWrapped(false);
    }
    setCursor(0, 0);
}

void Screen::index()
{
    Buffer &b=*m_active;

    restrictCursor();
    b.y++;
    if(b.y == b.scrollBottom+1)
    {
        b.y--;
        scroll(eraseAttributes());
    }
    else if(b.y >= m_rows)
        b.y=m_rows-1;
    restrictCursor();
}

//! RI at the region's top: its lines down one, the bottom one dropped, a
//! blank line in the background colour at the top
void Screen::reverseIndex()
{
    Buffer &b=*m_active;

    restrictCursor();
    if(b.y == b.scrollTop)
    {
        // xterm.js shifts the list's elements here, which its markers do not
        // hear: a viewer is told, the links are not moved
        noteLineEdit(b, LineEdit::Kind::Delete, b.ybase()+b.scrollBottom, 1);
        b.rows.erase(b.rows.begin()+b.scrollBottom);
        noteLineEdit(b, LineEdit::Kind::Insert, b.ybase()+b.scrollTop, 1);
        b.rows.insert(b.rows.begin()+b.scrollTop, blankLine(eraseAttributes()));
    }
    else
    {
        b.y--;
        restrictCursor();
    }
}

// IL, DL, SU and SD repeat a one-line splice count times; past the region's
// height every line of it is blank, so the count is cut there

void Screen::insertLines(const Params &params)
{
    Buffer &b=*m_active;

    restrictCursor();
    if(b.y > b.scrollBottom || b.y < b.scrollTop)
        return;

    int count=std::min(params.param(0) ? params.param(0) : 1, b.scrollBottom-b.y+1);

    while(count--)
    {
        linesDeleted(b, b.ybase()+b.scrollBottom, 1);
        b.rows.erase(b.rows.begin()+b.scrollBottom);
        linesInserted(b, b.ybase()+b.y, 1);
        b.rows.insert(b.rows.begin()+b.y, blankLine(eraseAttributes()));
    }
    b.x=0;
}

void Screen::deleteLines(const Params &params)
{
    Buffer &b=*m_active;

    restrictCursor();
    if(b.y > b.scrollBottom || b.y < b.scrollTop)
        return;

    int count=std::min(params.param(0) ? params.param(0) : 1, b.scrollBottom-b.y+1);

    while(count--)
    {
        linesDeleted(b, b.ybase()+b.y, 1);
        b.rows.erase(b.rows.begin()+b.y);
        linesInserted(b, b.ybase()+b.scrollBottom, 1);
        b.rows.insert(b.rows.begin()+b.scrollBottom, blankLine(eraseAttributes()));
    }
    b.x=0;
}

void Screen::scrollUp(const Params &params)
{
    Buffer &b=*m_active;
    int count=std::min(params.param(0) ? params.param(0) : 1, b.scrollBottom-b.scrollTop+1);

    while(count--)
    {
        linesDeleted(b, b.ybase()+b.scrollTop, 1);
        b.rows.erase(b.rows.begin()+b.scrollTop);
        linesInserted(b, b.ybase()+b.scrollBottom, 1);
        b.rows.insert(b.rows.begin()+b.scrollBottom, blankLine(eraseAttributes()));
    }
}

//! SD: its new lines in the default attributes, not the background colour
void Screen::scrollDown(const Params &params)
{
    Buffer &b=*m_active;
    int count=std::min(params.param(0) ? params.param(0) : 1, b.scrollBottom-b.scrollTop+1);

    while(count--)
    {
        linesDeleted(b, b.ybase()+b.scrollBottom, 1);
        b.rows.erase(b.rows.begin()+b.scrollBottom);
        linesInserted(b, b.ybase()+b.scrollTop, 1);
        b.rows.insert(b.rows.begin()+b.scrollTop, blankLine(Attributes()));
    }
}

//! REP: the last printed cell's text (its codepoint and marks) printed
//! count times. A count so large that the screen and the scrollback fill
//! with it is cut by whole lines of it (each repetition takes the cell's
//! width), which leaves what xterm.js's print would leave; xterm.js itself
//! cannot allocate the codepoints of a count near 2^31.
void Screen::repeatPrecedingCharacter(const Params &params)
{
    if(!m_parser || !m_parser->precedingJoinState)
        return;

    const Buffer &b=*m_active;
    const int chWidth=static_cast<int>(m_parser->precedingJoinState >> 1 & 3);
    const std::string text=b.rows[static_cast<size_t>(b.y)].text(b.x-chWidth);
    std::vector<uint32_t> codepoints;
    long long count=params.param(0) ? params.param(0) : 1;

    for(size_t pos=0; pos < text.size();)
        codepoints.push_back(readUtf8(text, pos));
    if(codepoints.empty())
        return;

    const long long perLine=std::max(1, m_cols/std::max(chWidth, 1));
    const long long cap=(static_cast<long long>(b.maxLength)+2)*perLine;

    if(count > cap)
        count=cap+(count-cap)%perLine;

    std::vector<uint32_t> data;

    data.reserve(codepoints.size()*static_cast<size_t>(count));
    for(long long i=0; i < count; ++i)
        data.insert(data.end(), codepoints.begin(), codepoints.end());
    print(data.data(), 0, data.size());
}

void Screen::setScrollRegion(const Params &params)
{
    const int top=params.param(0) ? params.param(0) : 1;
    int bottom=m_rows;

    if(params.length() >= 2 && params.param(1) <= m_rows && params.param(1) != 0)
        bottom=params.param(1);
    if(bottom > top)
    {
        m_active->scrollTop=top-1;
        m_active->scrollBottom=bottom-1;
        setCursor(0, 0);
    }
}

//! BufferSet.activateAltBuffer(): blank rows in the fill attributes the
//! first time after a clear, the normal screen's cursor
void Screen::activateAltBuffer(const Attributes &fill)
{
    if(m_active == &m_alternate)
        return;
    if(m_alternate.rows.empty())
        for(int i=0; i < m_rows; ++i)
            m_alternate.rows.push_back(blankLine(fill));
    m_alternate.x=m_normal.x;
    m_alternate.y=m_normal.y;
    m_active=&m_alternate;
    lineListReplaced();
}

//! BufferSet.activateNormalBuffer(): the alternate screen's cursor back on
//! the normal screen, the alternate screen cleared
void Screen::activateNormalBuffer()
{
    if(m_active == &m_normal)
        return;
    m_normal.x=m_alternate.x;
    m_normal.y=m_alternate.y;
    clearAllMarkers(m_alternate);
    clearBuffer(m_alternate);
    m_active=&m_normal;
    lineListReplaced();
}

//! setModePrivate()/resetModePrivate()
void Screen::setModePrivate(const Params &params, bool set)
{
    for(int i=0; i < params.length(); ++i)
    {
        const int32_t mode=params.param(i);

        switch(mode)
        {
        case 1: m_modes.applicationCursorKeys=set; break;
        case 2:
            // DECANM set: the four G sets to ASCII (no reset case)
            if(set)
                for(int g=0; g < 4; ++g)
                    setgCharset(g, nullptr);
            break;
        case 6:
            m_modes.origin=set;
            setCursor(0, 0);
            break;
        case 7: m_modes.wraparound=set; break;
        case 12: m_optionCursorBlink=set; break;
        case 45: m_modes.reverseWraparound=set; break;
        case 66: m_modes.applicationKeypad=set; break;
        case 9: m_modes.mouseProtocol=set ? MouseProtocol::X10 : MouseProtocol::None; break;
        case 1000: m_modes.mouseProtocol=set ? MouseProtocol::Vt200 : MouseProtocol::None; break;
        case 1002: m_modes.mouseProtocol=set ? MouseProtocol::Drag : MouseProtocol::None; break;
        case 1003: m_modes.mouseProtocol=set ? MouseProtocol::Any : MouseProtocol::None; break;
        case 1004: m_modes.sendFocus=set; break;
        case 1006: m_modes.mouseEncoding=set ? MouseEncoding::Sgr : MouseEncoding::Default; break;
        case 1016: m_modes.mouseEncoding=set ? MouseEncoding::SgrPixels : MouseEncoding::Default; break;
        case 25: m_cursorHidden=!set; break;
        case 1048:
            if(set)
                saveCursor();
            else
                restoreCursor();
            break;
        case 1049:
        case 47:
        case 1047:
            if(set)
            {
                if(mode == 1049)
                    saveCursor();
                activateAltBuffer(eraseAttributes());
            }
            else
            {
                activateNormalBuffer();
                if(mode == 1049)
                    restoreCursor();
            }
            break;
        case 2004: m_modes.bracketedPaste=set; break;
        case 2026: m_modes.synchronizedOutput=set; break;
        default: break;
        }
    }
}

//! setMode()/resetMode(): IRM and LNM (an xterm.js option, which RIS keeps)
void Screen::setMode(const Params &params, bool set)
{
    for(int i=0; i < params.length(); ++i)
    {
        if(params.param(i) == 4)
            m_modes.insert=set;
        else if(params.param(i) == 20)
            m_convertEol=set;
    }
}

void Screen::reply(const std::string &bytes)
{
    m_replies+=bytes;
}

std::string Screen::takeReplies()
{
    std::string replies;

    replies.swap(m_replies);
    return replies;
}

//! requestMode(): DECRQM, CSI Ps $ p and CSI ? Ps $ p
void Screen::requestMode(const Params &params, bool ansi)
{
    enum {NotRecognized, Set, Reset, PermanentlySet, PermanentlyReset};
    const int32_t p=params.param(0);
    const auto b2v=[](bool value) {return value ? Set : Reset;};
    int v=NotRecognized;

    if(ansi)
    {
        if(p == 2) v=PermanentlyReset;
        else if(p == 4) v=b2v(m_modes.insert);
        else if(p == 12) v=PermanentlySet;
        else if(p == 20) v=b2v(m_convertEol);
    }
    else
    {
        const MouseProtocol protocol=m_modes.mouseProtocol;
        const MouseEncoding encoding=m_modes.mouseEncoding;

        switch(p)
        {
        case 1: v=b2v(m_modes.applicationCursorKeys); break;
        case 3: v=NotRecognized; break;
        case 6: v=b2v(m_modes.origin); break;
        case 7: v=b2v(m_modes.wraparound); break;
        case 8: v=PermanentlySet; break;
        case 9: v=b2v(protocol == MouseProtocol::X10); break;
        case 12: v=b2v(m_optionCursorBlink); break;
        case 25: v=b2v(!m_cursorHidden); break;
        case 45: v=b2v(m_modes.reverseWraparound); break;
        case 66: v=b2v(m_modes.applicationKeypad); break;
        case 67: v=PermanentlyReset; break;
        case 1000: v=b2v(protocol == MouseProtocol::Vt200); break;
        case 1002: v=b2v(protocol == MouseProtocol::Drag); break;
        case 1003: v=b2v(protocol == MouseProtocol::Any); break;
        case 1004: v=b2v(m_modes.sendFocus); break;
        case 1005: v=PermanentlyReset; break;
        case 1006: v=b2v(encoding == MouseEncoding::Sgr); break;
        case 1015: v=PermanentlyReset; break;
        case 1016: v=b2v(encoding == MouseEncoding::SgrPixels); break;
        case 1048: v=Set; break;
        case 47: case 1047: case 1049: v=b2v(m_active == &m_alternate); break;
        case 2004: v=b2v(m_modes.bracketedPaste); break;
        case 2026: v=b2v(m_modes.synchronizedOutput); break;
        default: break;
        }
    }
    reply("\x1b["+std::string(ansi ? "" : "?")+std::to_string(p)+";"+std::to_string(v)+"$y");
}

//! DECSCUSR: 0 back to the default, 1..6 a shape (odd blinking), past 6 the
//! blink alone
void Screen::setCursorStyle(const Params &params)
{
    const int32_t param=params.param(0);

    if(param == 0)
    {
        m_cursorStyle=-1;
        m_cursorBlink=-1;
        return;
    }
    if(param == 1 || param == 2)
        m_cursorStyle=static_cast<int>(CursorShape::Block);
    else if(param == 3 || param == 4)
        m_cursorStyle=static_cast<int>(CursorShape::Underline);
    else if(param == 5 || param == 6)
        m_cursorStyle=static_cast<int>(CursorShape::Bar);
    m_cursorBlink=param%2 == 1 ? 1 : 0;
}

CursorShape Screen::cursorShape() const
{
    return m_cursorStyle < 0 ? CursorShape::Block : static_cast<CursorShape>(m_cursorStyle);
}

bool Screen::cursorBlink() const
{
    return m_cursorBlink < 0 ? m_optionCursorBlink : m_cursorBlink == 1;
}

void Screen::setTitle(const std::string &title)
{
    m_title=title;
    if(titleHandler)
        titleHandler(m_title);
}

namespace
{

std::vector<std::string> split(const std::string &text, char separator)
{
    std::vector<std::string> parts;
    size_t start=0;

    while(true)
    {
        const size_t end=text.find(separator, start);

        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end-start));
        if(end == std::string::npos)
            return parts;
        start=end+1;
    }
}

bool isJsSpace(uint32_t cp)
{
    switch(cp)
    {
    case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x20: case 0xa0: case 0x1680:
    case 0x2028: case 0x2029: case 0x202f: case 0x205f: case 0x3000: case 0xfeff:
        return true;
    default:
        return cp >= 0x2000 && cp <= 0x200a;
    }
}

//! String.prototype.trim() over UTF-8: JavaScript's white space and line
//! terminators off both ends
std::string jsTrim(const std::string &text)
{
    size_t start=0;
    size_t end=text.size();

    while(start < end)
    {
        size_t next=start;

        if(!isJsSpace(readUtf8(text, next)))
            break;
        start=next;
    }
    while(end > start)
    {
        size_t lead=end-1;

        while(lead > start && (static_cast<unsigned char>(text[lead]) & 0xc0) == 0x80)
            --lead;

        size_t next=lead;

        if(!isJsSpace(readUtf8(text, next)))
            break;
        end=lead;
    }
    return text.substr(start, end-start);
}

bool allDigits(const std::string &text)
{
    if(text.empty())
        return false;
    for(char c:text)
        if(c < '0' || c > '9')
            return false;
    return true;
}

//! A /^\d+$/ index, or -1 when it is past 255 (isValidColorIndex())
int colorIndex(const std::string &text)
{
    if(!allDigits(text))
        return -1;

    long long value=0;

    for(char c:text)
    {
        value=value*10+(c-'0');
        if(value > 255)
            return -1;
    }
    return static_cast<int>(value);
}

bool isHex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

//! XParseColor.ts's parseColor(): rgb:h/h/h (1 to 4 digits each, the same
//! count) scaled to 8 bits rounding half up, or #rgb, #rrggbb, #rrrgggbbb,
//! #rrrrggggbbbb taking each channel's top 8 bits; -1 for anything else
long long parseColor(const std::string &data)
{
    std::string low=data;

    for(char &c:low)
        if(c >= 'A' && c <= 'Z')
            c=static_cast<char>(c-'A'+'a');
    if(low.compare(0, 4, "rgb:") == 0)
    {
        const std::vector<std::string> parts=split(low.substr(4), '/');

        if(parts.size() != 3 || parts[0].empty() || parts[0].size() > 4)
            return -1;
        for(const std::string &part:parts)
        {
            if(part.size() != parts[0].size())
                return -1;
            for(char c:part)
                if(!isHex(c))
                    return -1;
        }

        const double base=parts[0].size() == 1 ? 15 : parts[0].size() == 2 ? 255 : parts[0].size() == 3 ? 4095 : 65535;
        long long color=0;

        for(const std::string &part:parts)
            color=color << 8 | static_cast<long long>(std::floor(static_cast<double>(std::stoul(part, nullptr, 16))/base*255+0.5));
        return color;
    }
    if(!low.empty() && low[0] == '#')
    {
        const std::string digits=low.substr(1);

        if(digits.empty() || (digits.size() != 3 && digits.size() != 6 && digits.size() != 9 && digits.size() != 12))
            return -1;
        for(char c:digits)
            if(!isHex(c))
                return -1;

        const size_t adv=digits.size()/3;
        long long color=0;

        for(size_t i=0; i < 3; ++i)
        {
            const unsigned long c=std::stoul(digits.substr(adv*i, adv), nullptr, 16);
            const unsigned long v=adv == 1 ? c << 4 : adv == 2 ? c : adv == 3 ? c >> 4 : c >> 8;

            color=color << 8 | static_cast<long long>(v);
        }
        return color;
    }
    return -1;
}

//! toRgbString(): 16 bits a channel, each 8-bit value written twice
std::string rgbString(uint32_t color)
{
    char text[32];
    const unsigned r=color >> 16 & 0xff, g=color >> 8 & 0xff, b=color & 0xff;

    std::snprintf(text, sizeof(text), "rgb:%02x%02x/%02x%02x/%02x%02x", r, r, g, g, b, b);
    return text;
}

//! The special colours' indexes (SpecialColorIndex)
constexpr int Foreground=256;
constexpr int Background=257;
constexpr int CursorColor=258;

}//namespace

void Screen::addMarker(uint32_t link, long long line)
{
    const size_t index=m_markers.size();

    m_markers.push_back(Marker{line, m_active, link, false});
    m_active->markers.push_back(index);
    m_links[link-1].markers.push_back(index);
}

//! Marker.dispose() and OscLinkService._removeMarkerFromLink(): the link
//! goes once its last marker has
void Screen::disposeMarker(size_t index, bool clearing)
{
    Marker &marker=m_markers[index];

    if(marker.disposed)
        return;
    marker.disposed=true;
    marker.line=-1;
    if(marker.buffer && !clearing)
    {
        std::vector<size_t> &list=marker.buffer->markers;

        list.erase(std::find(list.begin(), list.end(), index));
    }

    LinkEntry &entry=m_links[marker.link-1];
    const auto it=std::find(entry.markers.begin(), entry.markers.end(), index);

    if(it == entry.markers.end())
        return;
    entry.markers.erase(it);
    if(entry.markers.empty())
    {
        entry.alive=false;
        if(!entry.key.empty())
            m_linkIds.erase(entry.key);
    }
}

//! OscLinkService.addLineToLink(): a marker on the line, unless the link
//! has one there or has gone
void Screen::addLineToLink(uint32_t link, long long line)
{
    if(link < 1 || link > m_links.size() || !m_links[link-1].alive)
        return;
    for(size_t marker:m_links[link-1].markers)
        if(m_markers[marker].line == line)
            return;
    addMarker(link, line);
}

void Screen::noteLineEdit(const Buffer &b, LineEdit::Kind kind, long long index, long long amount)
{
    if(&b != m_active || m_linesReplaced || amount <= 0)
        return;
    if(kind == LineEdit::Kind::Trim && !m_lineEdits.empty() && m_lineEdits.back().kind == LineEdit::Kind::Trim)
    {
        m_lineEdits.back().amount+=amount;
        return;
    }
    if(m_lineEdits.size() >= MaxLineEdits)
    {
        lineListReplaced();
        return;
    }
    m_lineEdits.push_back({kind, index, amount});
}

void Screen::lineListReplaced()
{
    m_linesReplaced=true;
    m_lineEdits.clear();
}

bool Screen::takeLineEdits(std::vector<LineEdit> &edits)
{
    edits.clear();
    if(m_linesReplaced)
    {
        m_linesReplaced=false;
        m_lineEdits.clear();
        return false;
    }
    edits.swap(m_lineEdits);
    return true;
}

void Screen::linesTrimmed(Buffer &b, long long amount)
{
    noteLineEdit(b, LineEdit::Kind::Trim, 0, amount);

    const std::vector<size_t> markers=b.markers;

    for(size_t index:markers)
    {
        if(m_markers[index].disposed)
            continue;
        m_markers[index].line-=amount;
        if(m_markers[index].line < 0)
            disposeMarker(index);
    }
}

void Screen::linesInserted(Buffer &b, long long index, long long amount)
{
    noteLineEdit(b, LineEdit::Kind::Insert, index, amount);
    for(size_t marker:b.markers)
        if(!m_markers[marker].disposed && m_markers[marker].line >= index)
            m_markers[marker].line+=amount;
}

void Screen::linesDeleted(Buffer &b, long long index, long long amount)
{
    noteLineEdit(b, LineEdit::Kind::Delete, index, amount);
    const std::vector<size_t> markers=b.markers;

    for(size_t marker:markers)
    {
        if(m_markers[marker].disposed)
            continue;
        if(m_markers[marker].line >= index && m_markers[marker].line < index+amount)
            disposeMarker(marker);
        else if(m_markers[marker].line > index)
            m_markers[marker].line-=amount;
    }
}

//! Buffer.clearMarkers(y)
void Screen::clearMarkers(Buffer &b, long long line)
{
    std::vector<size_t> kept;

    for(size_t marker:b.markers)
    {
        if(!m_markers[marker].disposed && m_markers[marker].line == line)
            disposeMarker(marker, true);
        else
            kept.push_back(marker);
    }
    b.markers.swap(kept);
}

void Screen::clearAllMarkers(Buffer &b)
{
    const std::vector<size_t> markers=b.markers;

    for(size_t marker:markers)
        disposeMarker(marker, true);
    b.markers.clear();
}

const std::string &Screen::linkUri(uint32_t id) const
{
    static const std::string none;

    return id >= 1 && id <= m_links.size() && m_links[id-1].alive ? m_links[id-1].uri : none;
}

void Screen::finishHyperlink()
{
    m_attributes.urlId=0;
    m_attributes.updateExtended();
}

//! setHyperlink(): OSC 8 ; params ; uri
void Screen::setHyperlink(const std::string &data)
{
    const size_t separator=data.find(';');

    if(separator == std::string::npos)
        return;

    const std::string params=jsTrim(data.substr(0, separator));
    const std::string uri=data.substr(separator+1);

    if(uri.empty())
    {
        if(jsTrim(params).empty())
            finishHyperlink();
        return;
    }
    if(m_attributes.urlId)
        finishHyperlink();

    std::string id;
    bool hasId=false;

    for(const std::string &param:split(params, ':'))
        if(param.compare(0, 3, "id=") == 0)
        {
            id=param.substr(3);
            hasId=!id.empty();
            break;
        }

    // OscLinkService.registerLink(): a link with this id= and URI that
    // lives is the same one, with a marker on this line too; any other is a
    // new one with a marker on this line
    const long long line=m_active->ybase()+m_active->y;
    uint32_t linkId=0;
    const std::string key=hasId ? id+";;"+uri : std::string();
    const auto it=hasId ? m_linkIds.find(key) : m_linkIds.end();

    if(it != m_linkIds.end())
    {
        linkId=it->second;
        addLineToLink(linkId, line);
    }
    else
    {
        m_links.push_back(LinkEntry{uri, key, {}, true});
        linkId=static_cast<uint32_t>(m_links.size());
        if(hasId)
            m_linkIds.emplace(key, linkId);
        addMarker(linkId, line);
    }
    m_attributes.urlId=linkId;
    m_attributes.updateExtended();
}

void Screen::setPalette(const Palette &palette)
{
    m_basePalette=palette;
    m_colors=palette;
}

//! A REPORT of CoreBrowserTerminal._handleColorEvent()
void Screen::reportColor(int index)
{
    if(index == Foreground)
        reply("\x1b]10;"+rgbString(m_colors.foreground)+"\x1b\\");
    else if(index == Background)
        reply("\x1b]11;"+rgbString(m_colors.background)+"\x1b\\");
    else if(index == CursorColor)
        reply("\x1b]12;"+rgbString(m_colors.cursor)+"\x1b\\");
    else
        reply("\x1b]4;"+std::to_string(index)+";"+rgbString(m_colors.ansi[index])+"\x1b\\");
}

//! OSC 4 ; index ; spec ... : each pair a report ('?') or a set
void Screen::setOrReportIndexedColor(const std::string &data)
{
    const std::vector<std::string> slots=split(data, ';');

    for(size_t i=0; i+1 < slots.size(); i+=2)
    {
        const int index=colorIndex(slots[i]);

        if(index < 0)
            continue;
        if(slots[i+1] == "?")
            reportColor(index);
        else
        {
            const long long color=parseColor(slots[i+1]);

            if(color >= 0)
                m_colors.ansi[index]=static_cast<uint32_t>(color);
        }
    }
}

//! OSC 10, 11, 12: each slot the next of foreground, background, cursor
void Screen::setOrReportSpecialColor(const std::string &data, int offset)
{
    const std::vector<std::string> slots=split(data, ';');

    for(size_t i=0; i < slots.size() && offset < 3; ++i, ++offset)
    {
        if(slots[i] == "?")
            reportColor(Foreground+offset);
        else
        {
            const long long color=parseColor(slots[i]);

            if(color < 0)
                continue;
            if(offset == 0)
                m_colors.foreground=static_cast<uint32_t>(color);
            else if(offset == 1)
                m_colors.background=static_cast<uint32_t>(color);
            else
                m_colors.cursor=static_cast<uint32_t>(color);
        }
    }
}

//! OSC 104: the indexes given back to the palette's, or every one
void Screen::restoreIndexedColor(const std::string &data)
{
    if(data.empty())
    {
        std::copy(std::begin(m_basePalette.ansi), std::end(m_basePalette.ansi), std::begin(m_colors.ansi));
        return;
    }
    for(const std::string &slot:split(data, ';'))
    {
        const int index=colorIndex(slot);

        if(index >= 0)
            m_colors.ansi[index]=m_basePalette.ansi[index];
    }
}

//! DECRQSS (DCS $ q Pt ST)
void Screen::requestStatusString(const std::string &data)
{
    std::string answer;

    if(data == "\"q")
        answer=std::string("P1$r")+((m_attributes.bg & attr::Protected) ? "1" : "0")+"\"q";
    else if(data == "\"p")
        answer="P1$r61;1\"p";
    else if(data == "r")
        answer="P1$r"+std::to_string(m_active->scrollTop+1)+";"+std::to_string(m_active->scrollBottom+1)+"r";
    else if(data == "m")
        answer="P1$r0m";
    else if(data == " q")
        // the options' style (a block), not DECSCUSR's
        answer="P1$r"+std::to_string(2-(m_optionCursorBlink ? 1 : 0))+" q";
    else
        answer="P0$r";
    reply("\x1b"+answer+"\x1b\\");
}

//! Buffer.resize() with reflow off (gweni's accepted divergence; the parity
//! harness turns xterm.js's off): columns growing widen every line, shrinking
//! leaves the lines as they are; rows growing take lines back from the
//! scrollback while the cursor is on the last row, else add blank ones;
//! rows shrinking drop the rows below the cursor, then push the top ones
//! into the scrollback, which is cut to its cap
void Screen::resizeBuffer(Buffer &b, int newRows, int newCols)
{
    const Cell fill=nullCell(Attributes());
    const size_t newMaxLength=static_cast<size_t>(newRows)+(&b == &m_normal ? m_scrollbackLimit : 0);

    if(newMaxLength > b.maxLength)
        b.maxLength=newMaxLength;
    if(!b.rows.empty())
    {
        if(m_cols < newCols)
        {
            for(CompressedLine &line:b.scrollback)
                line.resize(newCols);
            for(Line &line:b.rows)
                line.resize(newCols, fill);
        }

        int addToY=0;

        if(m_rows < newRows)
        {
            for(int y=m_rows; y < newRows; y++)
            {
                const long long length=b.ybase()+static_cast<long long>(b.rows.size());

                if(length < newRows+b.ybase())
                {
                    if(b.ybase() > 0 && length <= b.ybase()+b.y+addToY+1)
                    {
                        b.rows.insert(b.rows.begin(), b.scrollback.back().expand());
                        b.scrollback.pop_back();
                        addToY++;
                    }
                    else
                        b.rows.emplace_back(newCols, fill);
                }
            }
        }
        else
        {
            for(int y=m_rows; y > newRows; y--)
            {
                if(static_cast<int>(b.rows.size()) > newRows)
                {
                    if(static_cast<int>(b.rows.size()) > b.y+1)
                        b.rows.pop_back();
                    else
                    {
                        b.scrollback.emplace_back(b.rows.front());
                        b.rows.erase(b.rows.begin());
                    }
                }
            }
        }
        if(newMaxLength < b.maxLength)
        {
            const long long length=b.ybase()+static_cast<long long>(b.rows.size());
            const long long trim=length-static_cast<long long>(newMaxLength);

            if(trim > 0)
            {
                b.scrollback.erase(b.scrollback.begin(), b.scrollback.begin()+static_cast<long>(trim));
                b.savedY=std::max<long long>(b.savedY-trim, 0);
                linesTrimmed(b, trim);
            }
            b.maxLength=newMaxLength;
        }
        b.x=std::min(b.x, newCols-1);
        b.y=std::min(b.y, newRows-1);
        b.y+=addToY;
        b.savedX=std::min(b.savedX, newCols-1);
        b.scrollTop=0;
    }
    b.scrollBottom=newRows-1;
}

void Screen::resize(int rows, int cols)
{
    if(rows == m_rows && cols == m_cols)
        return;
    lineListReplaced();
    cols=std::max(cols, MinimumCols);
    rows=std::max(rows, MinimumRows);
    resizeBuffer(m_normal, rows, cols);
    resizeBuffer(m_alternate, rows, cols);
    m_rows=rows;
    m_cols=cols;
    setupTabStops(m_normal, cols);
    setupTabStops(m_alternate, cols);
}

void Screen::softReset()
{
    Buffer &b=*m_active;

    b.scrollTop=0;
    b.scrollBottom=m_rows-1;
    m_attributes=Attributes();
    m_cursorHidden=false;
    resetModes();
    m_charset=nullptr;
    m_glevel=0;
    std::fill(std::begin(m_charsets), std::end(m_charsets), nullptr);
    b.savedX=0;
    b.savedY=b.ybase();
    b.savedAttributes=Attributes();
    b.savedCharset=m_charset;
}

//! RIS: InputHandler.fullReset(), the parser reset, then Terminal.reset():
//! new buffers, the default attributes, charsets and modes
void Screen::fullReset()
{
    lineListReplaced();
    if(m_parser)
        m_parser->reset();
    m_attributes=Attributes();
    m_eraseAttributes=Attributes();
    // the old buffers' markers stay, with nothing to dispose of them
    for(Marker &marker:m_markers)
        marker.buffer=nullptr;
    m_normal=Buffer();
    m_alternate=Buffer();
    clearBuffer(m_normal);
    clearBuffer(m_alternate);
    for(int i=0; i < m_rows; ++i)
        m_normal.rows.push_back(blankLine(Attributes()));
    m_active=&m_normal;
    m_charset=nullptr;
    m_glevel=0;
    std::fill(std::begin(m_charsets), std::end(m_charsets), nullptr);
    // CoreService.reset() and CoreMouseService.reset(); isCursorHidden,
    // the options, the title and the links stay, as in xterm.js
    resetModes();
    m_modes.mouseProtocol=MouseProtocol::None;
    m_modes.mouseEncoding=MouseEncoding::Default;
}

//! CoreService.reset(): the modes and DECSCUSR's style, not the mouse's
void Screen::resetModes()
{
    const MouseProtocol protocol=m_modes.mouseProtocol;
    const MouseEncoding encoding=m_modes.mouseEncoding;

    m_modes=Modes();
    m_modes.mouseProtocol=protocol;
    m_modes.mouseEncoding=encoding;
    m_cursorStyle=-1;
    m_cursorBlink=-1;
}

void Screen::execute(uint32_t code)
{
    switch(code)
    {
    case 0x07:
        ++m_bells;
        if(bellHandler)
            bellHandler();
        break;
    case 0x0a: case 0x0b: case 0x0c: lineFeed(); break;
    case 0x0d: m_active->x=0; break;
    case 0x08: backspace(); break;
    case 0x09: tab(); break;
    case 0x0e: setgLevel(1); break;
    case 0x0f: setgLevel(0); break;
    case 0x84: index(); break; // IND
    case 0x85: m_active->x=0; index(); break; // NEL
    case 0x88: // HTS
        if(m_active->x >= 0 && m_active->x < static_cast<int>(m_active->tabs.size()))
            m_active->tabs[static_cast<size_t>(m_active->x)]=true;
        break;
    default:
        break;
    }
}

void Screen::csiDispatch(uint32_t ident, const Params &params)
{
    const auto n=[&params](int fallback=1) {return params.param(0) ? params.param(0) : fallback;};

    switch(ident)
    {
    case Parser::ident('@'):
        restrictCursor();
        m_active->rows[static_cast<size_t>(m_active->y)].insertCells(m_active->x, n(), nullCell(eraseAttributes()));
        break;
    case Parser::ident('P'):
        restrictCursor();
        m_active->rows[static_cast<size_t>(m_active->y)].deleteCells(m_active->x, n(), nullCell(eraseAttributes()));
        break;
    case Parser::ident('X'):
    {
        restrictCursor();

        const long long end=static_cast<long long>(m_active->x)+n();

        m_active->rows[static_cast<size_t>(m_active->y)].replaceCells(m_active->x,
            static_cast<int>(std::min<long long>(end, Params::MaxValue)), nullCell(eraseAttributes()));
        break;
    }
    case Parser::ident('L'): insertLines(params); break;
    case Parser::ident('M'): deleteLines(params); break;
    case Parser::ident('S'): scrollUp(params); break;
    case Parser::ident('T'): scrollDown(params); break;
    case Parser::ident('b'): repeatPrecedingCharacter(params); break;
    case Parser::ident('r'): setScrollRegion(params); break;
    case Parser::ident('h'): setMode(params, true); break;
    case Parser::ident('l'): setMode(params, false); break;
    case Parser::ident('p', 0, '$'): requestMode(params, true); break;
    case Parser::ident('p', '?', '$'): requestMode(params, false); break;
    case Parser::ident('q', 0, ' '): setCursorStyle(params); break;
    case Parser::ident('c'):
        if(params.param(0) <= 0)
            reply("\x1b[?1;2c");
        break;
    case Parser::ident('c', '>'):
        if(params.param(0) <= 0)
            reply("\x1b[>0;276;0c");
        break;
    case Parser::ident('n'):
        if(params.param(0) == 5)
            reply("\x1b[0n");
        else if(params.param(0) == 6)
            reply("\x1b["+std::to_string(m_active->y+1)+";"+std::to_string(m_active->x+1)+"R");
        break;
    case Parser::ident('n', '?'):
        if(params.param(0) == 6)
            reply("\x1b[?"+std::to_string(m_active->y+1)+";"+std::to_string(m_active->x+1)+"R");
        break;
    case Parser::ident('h', '?'): setModePrivate(params, true); break;
    case Parser::ident('l', '?'): setModePrivate(params, false); break;
    case Parser::ident('p', 0, '!'): softReset(); break;
    case Parser::ident('A'): cursorUp(params); break;
    case Parser::ident('B'): cursorDown(params); break;
    case Parser::ident('C'): case Parser::ident('a'): moveCursor(n(), 0); break;
    case Parser::ident('D'): moveCursor(-n(), 0); break;
    case Parser::ident('E'): cursorDown(params); m_active->x=0; break;
    case Parser::ident('F'): cursorUp(params); m_active->x=0; break;
    case Parser::ident('G'): case Parser::ident('`'): setCursor(n()-1, m_active->y); break;
    case Parser::ident('H'): case Parser::ident('f'): cursorPosition(params); break;
    // CHT and CBT step count stops, as xterm.js does, stopping once a step
    // no longer moves the cursor (so a count of 2^31 costs the columns)
    case Parser::ident('I'):
        if(m_active->x < m_cols)
            for(int count=n(); count--;)
            {
                const int x=nextStop();

                if(x == m_active->x)
                    break;
                m_active->x=x;
            }
        break;
    case Parser::ident('J'): eraseInDisplay(params, false); break;
    case Parser::ident('J', '?'): eraseInDisplay(params, true); break;
    case Parser::ident('K'): eraseInLine(params, false); break;
    case Parser::ident('K', '?'): eraseInLine(params, true); break;
    case Parser::ident('Z'):
        if(m_active->x < m_cols)
            for(int count=n(); count--;)
            {
                const int x=prevStop();

                if(x == m_active->x)
                    break;
                m_active->x=x;
            }
        break;
    case Parser::ident('d'): setCursor(m_active->x, n()-1); break;
    case Parser::ident('e'): moveCursor(0, n()); break;
    case Parser::ident('g'): tabClear(params); break;
    case Parser::ident('m'): charAttributes(params); break;
    case Parser::ident('q', 0, '"'):
        // DECSCA
        if(params.param(0) == 1)
            m_attributes.bg|=attr::Protected;
        if(params.param(0) == 2 || params.param(0) == 0)
            m_attributes.bg&=~attr::Protected;
        break;
    case Parser::ident('s'): saveCursor(); break;
    case Parser::ident('u'): restoreCursor(); break;
    default:
        break;
    }
}

void Screen::escDispatch(uint32_t ident)
{
    switch(ident)
    {
    case Parser::ident('7'): saveCursor(); return;
    case Parser::ident('D'): index(); return;
    case Parser::ident('E'): m_active->x=0; index(); return;
    case Parser::ident('M'): reverseIndex(); return;
    case Parser::ident('c'): fullReset(); return;
    case Parser::ident('='): m_modes.applicationKeypad=true; return;
    case Parser::ident('>'): m_modes.applicationKeypad=false; return;
    case Parser::ident('8'): restoreCursor(); return;
    case Parser::ident('H'):
        if(m_active->x >= 0 && m_active->x < static_cast<int>(m_active->tabs.size()))
            m_active->tabs[static_cast<size_t>(m_active->x)]=true;
        return;
    case Parser::ident('n'): setgLevel(2); return;
    case Parser::ident('o'): case Parser::ident('|'): setgLevel(3); return;
    case Parser::ident('}'): setgLevel(2); return;
    case Parser::ident('~'): setgLevel(1); return;
    case Parser::ident('@', 0, '%'): case Parser::ident('G', 0, '%'): selectDefaultCharset(); return;
    case Parser::ident('8', 0, '#'): screenAlignmentPattern(); return;
    default:
        break;
    }
    // ESC ( ) * + - . / with a charset's final (selectCharset())
    const uint32_t intermediate=ident >> 8;
    bool found=false;

    if(intermediate > 0xff)
        return;

    const Charset charset=charsetFor(static_cast<char>(ident & 0xff), found);

    if(!found)
        return;
    switch(intermediate)
    {
    case '(': setgCharset(0, charset); break;
    case ')': case '-': setgCharset(1, charset); break;
    case '*': case '.': setgCharset(2, charset); break;
    case '+': setgCharset(3, charset); break;
    default: break;
    }
}

void Screen::oscDispatch(int id, const std::string &data)
{
    switch(id)
    {
    case 0: setTitle(data); m_iconName=data; break;
    case 1: m_iconName=data; break;
    case 2: setTitle(data); break;
    case 4: setOrReportIndexedColor(data); break;
    case 8: setHyperlink(data); break;
    case 10: setOrReportSpecialColor(data, 0); break;
    case 11: setOrReportSpecialColor(data, 1); break;
    case 12: setOrReportSpecialColor(data, 2); break;
    case 104: restoreIndexedColor(data); break;
    case 110: m_colors.foreground=m_basePalette.foreground; break;
    case 111: m_colors.background=m_basePalette.background; break;
    case 112: m_colors.cursor=m_basePalette.cursor; break;
    default: break;
    }
}

void Screen::dcsDispatch(uint32_t ident, const Params &, const std::string &data)
{
    // DECRQSS alone; any other DCS is dropped
    if(ident == Parser::ident('q', 0, '$'))
        requestStatusString(data);
}

}//namespace terminal
}//namespace gweni

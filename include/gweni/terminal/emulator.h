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
#include <gweni/terminal/types.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace gweni
{
namespace terminal
{

class Screen;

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
    //! The active list's edits since the last call (LineEdit), in order, for
    //! a viewer that keeps rows by line index: false, \p edits empty, when
    //! the list was replaced since and every index is another line's (a new
    //! or reset emulator, a resize, the other buffer made active)
    bool takeLineEdits(std::vector<LineEdit> &edits);
    //! The screen itself, its lines and cells as xterm.js encodes them
    const Screen &screen() const;

    //! The cursor: visible unless DECTCEM hid it (RIS keeps it hidden, as
    //! xterm.js does), DECSCUSR's shape and blink, else a block that blinks
    //! once mode 12 set it (an option in xterm.js, which RIS keeps)
    Cursor cursor() const;
    bool alternateScreen() const;
    const Modes &modes() const;
    //! The window title, OSC 0 or 2's (RIS keeps it, as xterm.js does)
    const std::string &title() const;
    size_t bellCount() const;
    //! The URI of the link a cell's linkId names, empty for none and for a
    //! link xterm.js has forgotten: one whose lines (those it was printed
    //! on) have all been reset by ED, deleted or trimmed, though cells keep
    //! its id (OscLinkService's markers)
    const std::string &linkUri(uint32_t linkId) const;

    //! The colours OSC 4/10/11/12 report, and OSC 104/110/111/112 restore
    //! to; setting them sets the ones in use too. Kept across reset().
    void setPalette(const Palette &palette);
    //! The colours in use: the palette as OSC 4/10/11/12 have set them since
    const Palette &colors() const;

    //! Called on each OSC 0 and 2, with the new title (the same one again
    //! too), and on each BEL
    void setTitleHandler(std::function<void(const std::string &title)> handler);
    void setBellHandler(std::function<void()> handler);

    //! The bytes the emulator answered the program's queries with since the
    //! last call, in order: DA1, DA2, DSR, DECRQM, DECRQSS and the colour
    //! reports, as xterm.js's browser Terminal gives them
    std::string takeReplies();

private:
    struct Impl;
    Impl *m_impl;
};

}//namespace terminal
}//namespace gweni

#endif//_gweni_terminal_emulator_h_

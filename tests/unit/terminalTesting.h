/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Helpers for the gweni::terminal unit tests (tests/unit/terminal*.cpp):
 *  an emulator fed a stream, and its screen written out as one string a row,
 *  a cell at a time, so a test can hold it to a grid written by hand. A cell
 *  shows its text, '.' when nothing was printed in it (or it was erased) and
 *  '~' for the second column of a wide character.
 */
#ifndef _gweni_tests_unit_terminalTesting_h_
#define _gweni_tests_unit_terminalTesting_h_

#include <doctest/doctest.h>

#include <gweni/terminal/emulator.h>

#include <string>
#include <vector>

namespace test
{

using Grid=std::vector<std::string>;

inline std::string rowText(const gweni::terminal::LineView &line)
{
    std::string text;

    for(const gweni::terminal::CellView &cell:line.cells)
    {
        if(!cell.text.empty())
            text+=cell.text;
        else
            text+=cell.width == 0 ? "~" : ".";
    }
    return text;
}

//! The screen's rows (not the scrollback)
inline Grid screen(const gweni::terminal::Emulator &emulator)
{
    Grid grid;

    for(int row=0; row < emulator.rows(); ++row)
        grid.push_back(rowText(emulator.line(emulator.scrollbackLines()+static_cast<size_t>(row))));
    return grid;
}

//! The scrollback's lines, oldest first
inline Grid scrollback(const gweni::terminal::Emulator &emulator)
{
    Grid grid;

    for(size_t i=0; i < emulator.scrollbackLines(); ++i)
        grid.push_back(rowText(emulator.line(i)));
    return grid;
}

//! The cell at a screen position
inline gweni::terminal::CellView cell(const gweni::terminal::Emulator &emulator, int row, int col)
{
    return emulator.line(emulator.scrollbackLines()+static_cast<size_t>(row)).cells[static_cast<size_t>(col)];
}

inline bool wrapped(const gweni::terminal::Emulator &emulator, int row)
{
    return emulator.line(emulator.scrollbackLines()+static_cast<size_t>(row)).wrapped;
}

//! (row, col) of the cursor
inline std::pair<int, int> cursor(const gweni::terminal::Emulator &emulator)
{
    return {emulator.cursor().row, emulator.cursor().col};
}

inline gweni::terminal::Color palette16(uint32_t index)
{
    return {gweni::terminal::Color::Mode::Palette16, index};
}

inline gweni::terminal::Color palette256(uint32_t index)
{
    return {gweni::terminal::Color::Mode::Palette256, index};
}

inline gweni::terminal::Color rgb(uint32_t value)
{
    return {gweni::terminal::Color::Mode::Rgb, value};
}

}//namespace test

namespace doctest
{

template<>
struct StringMaker<gweni::terminal::Color>
{
    static String convert(const gweni::terminal::Color &color)
    {
        const char *modes[]={"default", "16", "256", "rgb"};

        return (std::string(modes[static_cast<int>(color.mode)])+":"+std::to_string(color.value)).c_str();
    }
};

}//namespace doctest

#endif//_gweni_tests_unit_terminalTesting_h_

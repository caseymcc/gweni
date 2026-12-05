/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * controls::Terminal's core (#948) under the textured skin's TerminalRow and
 * Terminal renderers: the grid is the viewport in mono cells, the emulator
 * takes it, and onResize fires (from the next update phase) when it changes
 * and never for a new size in units that keeps it; reset(rows, cols) to
 * another size takes the grid's at once and fires it, to the grid's does
 * not. Output that changes one row binds that row alone and writes only its
 * slots and runs; a repaint of the screen with what it already shows binds
 * and writes nothing; 1 000 feed() calls between two frames lay out in one
 * pass and bind each changed row once; a one-line scroll binds the new line
 * alone; a view scrolled up keeps its lines on screen while output arrives
 * and the scrollback's cap drops lines; the rows hold the line's runs (a
 * face run per bold or italic word, foreground spans, background runs);
 * the title, the bell and the replies to a query come out as events; and a
 * deleted terminal gives back every id it took.
 */
#include "headlessFixture.h"

#include <gweni/controls/terminal.h>
#include <gweni/primitiveIds.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <set>
#include <string>
#include <vector>

using namespace gweni;
using controls::Terminal;
using controls::internal::TerminalRow;

namespace
{

//! Whole-unit mono metrics: a 7-unit cell, a 14-unit line
struct MonoRenderer: test::StubRenderer
{
    Point measureText(const Font &, const String &text) override
    {
        ++measures;
        return Point(static_cast<int>(7*text.size()), 14);
    }

    int lineHeight(const Font &) override
    {
        ++lineHeights;
        return 14;
    }
};

struct Scene: event::Handler
{
    MonoRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    Terminal *terminal=nullptr;
    std::vector<Point> resizes;
    std::vector<std::string> inputs;
    std::vector<std::string> titles;
    int bells=0;
    int maxPasses=0;

    explicit Scene(int width=600, int height=300)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(1000, 700);
        terminal=canvas->newChild<Terminal>();
        terminal->setBounds(10, 10, width, height);
        terminal->onResize.add(this, &Scene::onResize);
        terminal->onInput.add(this, &Scene::onInput);
        terminal->onTitle.add(this, &Scene::onTitle);
        terminal->onBell.add(this, &Scene::onBell);
        frame();
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
    }

    void onResize(event::Info info) { resizes.push_back(info.point); }
    void onInput(event::Info info) { inputs.push_back(info.string); }
    void onTitle(event::Info info) { titles.push_back(info.string); }
    void onBell(event::Info) { ++bells; }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
        maxPasses=std::max(maxPasses, canvas->getLayoutStats().passes);
    }

    int rows() const { return terminal->getGridRows(); }
    int cols() const { return terminal->getGridCols(); }

    //! The row on screen at a screen row, its line the scrollback's plus it
    TerminalRow *screenRow(int row) const
    {
        const size_t line=terminal->getEmulator().scrollbackLines()+static_cast<size_t>(row);
        auto *shown=gweni_cast<TerminalRow>(terminal->rowForItem(line));

        REQUIRE(shown != nullptr);
        return shown;
    }

    void ids(const controls::Base *control, std::set<size_t> &primitives, std::set<size_t> &texts) const
    {
        std::vector<size_t> p;
        std::vector<size_t> t;

        if(control->getSkinControl())
            control->getSkinControl()->appendIds(p, t);
        primitives.insert(p.begin(), p.end());
        texts.insert(t.begin(), t.end());
    }

    //! Each screen row "row <i>" in its row, a frame after
    void fill()
    {
        std::string bytes="\x1b[H";

        for(int row=0; row < rows(); ++row)
            bytes+="\x1b["+std::to_string(row+1)+";1Hrow "+std::to_string(row);
        terminal->feed(bytes);
        frame();
        frame();
    }
};

size_t livePrimitives() { return primitiveIdCount()-releasedPrimitiveIdCount(); }
size_t liveTexts() { return textIdCount()-releasedTextIdCount(); }

//! The line's text, its trailing blanks cut
std::string trimmed(const String &text)
{
    const size_t end=text.find_last_not_of(' ');

    return end == String::npos?std::string():text.substr(0, end+1);
}

}//namespace

TEST_CASE("Terminal control: the grid is the viewport in cells, and onResize fires only when it changes")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    const Rect viewport=terminal->getViewport();

    CHECK(terminal->getCellWidth() == doctest::Approx(7.0));
    CHECK(terminal->getLineHeight() == 14);
    CHECK(scene.cols() == (viewport.w-2*Terminal::TextInset)/7);
    CHECK(scene.rows() == viewport.h/14);
    CHECK(terminal->getEmulator().rows() == scene.rows());
    CHECK(terminal->getEmulator().cols() == scene.cols());
    // the default 24 x 80 became the grid, told once
    REQUIRE(scene.resizes.size() == 1);
    CHECK(scene.resizes[0].x == scene.cols());
    CHECK(scene.resizes[0].y == scene.rows());

    // a size in units that keeps the grid: nothing told
    const int spareX=(viewport.w-2*Terminal::TextInset)%7;
    const int spareY=viewport.h%14;

    terminal->setBounds(10, 10, terminal->getWidth()+(6-spareX), terminal->getHeight()+(13-spareY));
    scene.frame();
    scene.frame();
    CHECK(scene.resizes.size() == 1);

    // two cells wider and a line taller: told, the emulator at the new grid
    const int cols=scene.cols();
    const int rows=scene.rows();

    terminal->setBounds(10, 10, terminal->getWidth()+14, terminal->getHeight()+14);
    scene.frame();
    CHECK(terminal->getEmulator().cols() == cols+2);
    CHECK(terminal->getEmulator().rows() == rows+1);
    scene.frame();
    REQUIRE(scene.resizes.size() == 2);
    CHECK(scene.resizes[1].x == cols+2);
    CHECK(scene.resizes[1].y == rows+1);
    CHECK(scene.maxPasses <= 1);
}

TEST_CASE("Terminal control: reset(rows, cols) to another size takes the grid's at once")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    const size_t told=scene.resizes.size();

    terminal->reset(scene.rows(), scene.cols());
    CHECK(scene.resizes.size() == told);

    terminal->reset(5, 20);
    REQUIRE(scene.resizes.size() == told+1);
    CHECK(scene.resizes.back().x == scene.cols());
    CHECK(scene.resizes.back().y == scene.rows());
    CHECK(terminal->getEmulator().rows() == scene.rows());
    CHECK(terminal->getEmulator().cols() == scene.cols());
    scene.frame();
    scene.frame();
    CHECK(scene.resizes.size() == told+1);
}

TEST_CASE("Terminal control: output that changes one row binds and writes that row alone")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    TerminalRow *row=scene.screenRow(3);
    std::set<size_t> primitives;
    std::set<size_t> texts;
    const size_t binds=terminal->getBindCount();

    terminal->feed("\x1b[4;1Hchanged");
    scene.ids(row, primitives, texts);
    scene.frame();

    CHECK(terminal->getBindCount() == binds+1);
    CHECK(trimmed(row->getText()) == "changed");
    REQUIRE_FALSE(scene.renderer.writtenTextIds().empty());
    for(const renderer::WrittenText &written : scene.renderer.writtenTextIds())
        CHECK(texts.count(written.textId) == 1);
    for(size_t id : scene.renderer.writtenPrimitiveIds())
        CHECK(primitives.count(id) == 1);

    // settled: nothing bound or written
    scene.frame();
    CHECK(terminal->getBindCount() == binds+1);
    CHECK(scene.renderer.writtenTextIds().empty());
    CHECK(scene.renderer.writtenPrimitiveIds().empty());
}

TEST_CASE("Terminal control: a repaint of what the screen shows binds and writes nothing")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    const size_t binds=terminal->getBindCount();
    std::string bytes;

    for(int row=0; row < scene.rows(); ++row)
        bytes+="\x1b["+std::to_string(row+1)+";1Hrow "+std::to_string(row);
    terminal->feed(bytes);
    scene.frame();
    CHECK(terminal->getBindCount() == binds);
    CHECK(scene.renderer.writtenTextIds().empty());
    CHECK(scene.renderer.writtenPrimitiveIds().empty());
}

TEST_CASE("Terminal control: 1000 feed() calls between two frames lay out in one pass")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();

    const size_t binds=terminal->getBindCount();

    scene.maxPasses=0;
    for(int i=0; i < 1000; ++i)
    {
        const int row=i%4;

        terminal->feed("\x1b["+std::to_string(row+1)+";1Hfeed "+std::to_string(i));
    }
    scene.frame();
    CHECK(scene.maxPasses == 1);
    // the four rows, each bound once
    CHECK(terminal->getBindCount() == binds+4);
    CHECK(trimmed(scene.screenRow(3)->getText()) == "feed 999");
}

TEST_CASE("Terminal control: a one-line scroll binds the new line alone")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    scene.fill();
    // the cursor on the last row, a line feed scrolls the screen by one
    terminal->feed("\x1b["+std::to_string(scene.rows())+";1H");
    scene.frame();

    const size_t binds=terminal->getBindCount();
    const size_t scrollback=terminal->getEmulator().scrollbackLines();

    terminal->feed("\r\nnew line");
    scene.frame();
    CHECK(terminal->getEmulator().scrollbackLines() == scrollback+1);
    CHECK(terminal->isFollowing());
    CHECK(terminal->getBindCount() == binds+1);
    CHECK(trimmed(scene.screenRow(scene.rows()-1)->getText()) == "new line");
    CHECK(trimmed(scene.screenRow(0)->getText()) == "row 1");
    CHECK(scene.maxPasses <= 1);
}

TEST_CASE("Terminal control: a view scrolled up stays put while output arrives and the cap drops lines")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->setScrollbackLines(50);
    for(int i=0; i < 80; ++i)
        terminal->feed("line "+std::to_string(i)+"\r\n");
    scene.frame();
    scene.frame();
    REQUIRE(terminal->getEmulator().scrollbackLines() == 50);

    // a notch up: no longer following
    terminal->onMouseWheeled(60);
    scene.frame();
    REQUIRE_FALSE(terminal->isFollowing());

    const size_t top=terminal->firstVisibleItem();
    const std::string shown=trimmed(gweni_cast<TerminalRow>(terminal->rowForItem(top))->getText());

    // 20 more lines: the cap drops 20 off the top, the view keeps its lines
    for(int i=80; i < 100; ++i)
        terminal->feed("line "+std::to_string(i)+"\r\n");
    scene.frame();
    CHECK(terminal->getEmulator().scrollbackLines() == 50);
    CHECK_FALSE(terminal->isFollowing());
    CHECK(terminal->firstVisibleItem() == top-20);
    CHECK(trimmed(gweni_cast<TerminalRow>(terminal->rowForItem(terminal->firstVisibleItem()))->getText()) == shown);

    // back down to the end: following again
    for(int i=0; i < 40; ++i)
        terminal->onMouseWheeled(-60);
    scene.frame();
    CHECK(terminal->isFollowing());
}

TEST_CASE("Terminal control: a row holds the line's face runs, spans and backgrounds")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    // "ab" plain, "CD" bold red, a space, "ef" italic on a blue background
    terminal->feed("\x1b[Hab\x1b[1;31mCD\x1b[0m \x1b[3;44mef\x1b[0m");
    scene.frame();

    TerminalRow *row=scene.screenRow(0);
    const auto &runs=row->getTextRuns();

    REQUIRE(runs.size() == 3);
    CHECK(runs[0].face == controls::TerminalFace::Regular);
    CHECK(runs[0].column == 0);
    CHECK(runs[0].text == "ab");
    CHECK(runs[0].spans.empty());
    CHECK(runs[1].face == controls::TerminalFace::Bold);
    CHECK(runs[1].column == 2);
    CHECK(runs[1].text == "CD");
    REQUIRE(runs[1].spans.size() == 1);
    CHECK(runs[1].spans[0].begin == 0);
    CHECK(runs[1].spans[0].end == 2);
    CHECK(runs[2].face == controls::TerminalFace::Italic);
    CHECK(runs[2].column == 5);
    CHECK(runs[2].text == "ef");

    const auto &backgrounds=row->getBackgrounds();

    REQUIRE(backgrounds.size() == 1);
    CHECK(backgrounds[0].column == 5);
    CHECK(backgrounds[0].columns == 2);
    CHECK(trimmed(row->getText()) == "abCD ef");
}

TEST_CASE("Terminal control: the title, the bell and the replies come out as events")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->feed("\x1b]2;hello\x07\x07");
    REQUIRE(scene.titles.size() == 1);
    CHECK(scene.titles[0] == "hello");
    CHECK(scene.bells == 1);

    // DA1
    terminal->feed("\x1b[c");
    REQUIRE(scene.inputs.size() == 1);
    CHECK(scene.inputs[0].rfind("\x1b[?", 0) == 0);
}

TEST_CASE("Terminal control: a deleted terminal gives back its ids")
{
    Scene scene;
    // the canvas's own, and those the scene's first frames took for good
    controls::Canvas *canvas=scene.canvas;
    const size_t primitives=livePrimitives();
    const size_t texts=liveTexts();
    Terminal *terminal=canvas->newChild<Terminal>();

    terminal->setBounds(10, 320, 500, 200);
    scene.frame();
    terminal->feed("row 0\r\n\x1b[41mred\x1b[0m\r\n\x1b[1mbold\x1b[0m \x1b[3mitalic\x1b[0m");
    scene.frame();
    CHECK(livePrimitives() > primitives);
    CHECK(liveTexts() > texts+2);

    delete terminal;
    scene.frame();
    CHECK(livePrimitives() == primitives);
    CHECK(liveTexts() == texts);
}

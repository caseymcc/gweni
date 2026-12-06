/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * The fixture of the controls::Terminal unit tests (tests/unit/terminal
 * Control.cpp, terminalLook.cpp, terminalInput.cpp, terminalSelection.cpp,
 * terminalReporting.cpp, terminalEdges.cpp): a Terminal on a canvas under
 * the textured skin, on a stub renderer with whole-unit mono metrics (a
 * 7-unit cell, a 14-unit line) that records each slot's last rounded rect
 * and rule and each text id's draw colour, with the terminal's events
 * collected and helpers for its rows and ids.
 */
#ifndef _gweni_tests_unit_terminalFixture_h_
#define _gweni_tests_unit_terminalFixture_h_

#include "headlessFixture.h"

#include <gweni/controls/terminal.h>
#include <gweni/platforms/platform.h>
#include <gweni/primitiveIds.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

using namespace gweni;
using controls::Terminal;
using controls::internal::TerminalRow;

namespace test_terminal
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

    renderer::FontMetrics fontMetrics(const Font &) override
    {
        renderer::FontMetrics metrics;

        metrics.ascender=11;
        metrics.descender=3;
        metrics.lineHeight=14;
        return metrics;
    }

    struct Drawn
    {
        Rect rect;
        Color top;
        Color border;
        float borderWidth=0.0f;
        int z=0;
    };

    using test::StubRenderer::drawRoundedRect;
    void drawRoundedRect(size_t primitiveId, Rect rect, float radius, float border, Color top,
        Color bottom, Color borderColor, int zIndex) override
    {
        rects[primitiveId]={rect, top, borderColor, border, zIndex};
        test::StubRenderer::drawRoundedRect(primitiveId, rect, radius, border, top, bottom, borderColor, zIndex);
    }

    void drawIcon(size_t primitiveId, Rect rect, int kind, int direction, Color color, int zIndex) override
    {
        icons[primitiveId]={rect, color, color, static_cast<float>(kind), zIndex};
        test::StubRenderer::drawIcon(primitiveId, rect, kind, direction, color, zIndex);
    }

    //! Records the draw colour each text id was last written in (textColors)
    using test::StubRenderer::renderText;
    void renderText(size_t textId, const Font &font, Point pos, int zIndex, const String &text,
        const std::vector<renderer::ColorSpan> &spans) override
    {
        textColors[textId]=drawColor;
        test::StubRenderer::renderText(textId, font, pos, zIndex, text, spans);
    }

    //! each text id's draw colour at its last renderText with spans
    std::map<size_t, Color> textColors;
    //! each primitive id's last rounded rect, and its last icon (the
    //! kind in borderWidth)
    std::map<size_t, Drawn> rects;
    std::map<size_t, Drawn> icons;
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
    //! the platform clock the blink reads
    double clock=10.0;

    explicit Scene(int width=600, int height=300)
    {
        platform::setTimeSource([this]() { return clock; });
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
        platform::setTimeSource(nullptr);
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

inline size_t livePrimitives() { return primitiveIdCount()-releasedPrimitiveIdCount(); }
inline size_t liveTexts() { return textIdCount()-releasedTextIdCount(); }

//! The line's text, its trailing blanks cut
inline std::string trimmed(const String &text)
{
    const size_t end=text.find_last_not_of(' ');

    return end == String::npos?std::string():text.substr(0, end+1);
}

}//namespace test_terminal

#endif//_gweni_tests_unit_terminalFixture_h_

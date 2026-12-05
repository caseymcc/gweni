/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 *
 * controls::Terminal's look (#948) under the textured skin: a cell's colours
 * (bold making the eight normal ANSI colours bright, inverse swapping
 * foreground and background, dim mixing the foreground halfway to the
 * background, hidden drawing no glyph; the 256-colour cube, the greys, RGB
 * and OSC 4's palette entries resolved); underlines, double underlines,
 * strikethroughs and overlines as rule slots over the glyphs; the palette
 * from the skin's Terminal colours, which a theme edit and setPalette()
 * change, the rows recoloured and the emulator answering from it; and the
 * cursor: a hollow block round the cell unfocused, a block with the glyph
 * over it in the cursor text colour, a bar or an underline focused, DECSCUSR
 * overriding setCursorStyle() until reset, DECTCEM hiding it, a cursor off
 * screen not drawn, the blink registered only while focused, shown and
 * blinking, and a blink edge writing the cursor's slot and glyph alone.
 */
#include "terminalFixture.h"

#include <gweni/skin.h>

using namespace test_terminal;

namespace
{

bool same(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

Color mixed(const Color &a, const Color &b)
{
    return Color(static_cast<unsigned char>((a.r+b.r+1)/2), static_cast<unsigned char>((a.g+b.g+1)/2),
        static_cast<unsigned char>((a.b+b.b+1)/2), 255);
}

//! The colour of the span covering byte \p at of a run, the default
//! foreground outside every span
Color spanColor(const controls::TerminalTextRun &run, size_t at, const Color &defaultColor)
{
    for(const renderer::ColorSpan &span : run.spans)
    {
        if(at >= span.begin && at < span.end)
            return span.color;
    }
    return defaultColor;
}

const controls::TerminalTextRun *runOf(TerminalRow *row, controls::TerminalFace face)
{
    for(const controls::TerminalTextRun &run : row->getTextRuns())
    {
        if(run.face == face)
            return &run;
    }
    return nullptr;
}

size_t cursorPrimitive(const Terminal *terminal)
{
    std::vector<size_t> primitives;
    std::vector<size_t> texts;

    terminal->getSkinControl()->appendIds(primitives, texts);
    REQUIRE(primitives.size() == 2);
    return primitives[1];
}

}//namespace

TEST_CASE("Terminal look: bold brightens, inverse swaps, dim mixes and hidden draws no glyph")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    const controls::TerminalPalette &palette=terminal->getPalette();

    // the textured skin's colours: Tokyo Night's, not the base skin's
    CHECK(same(palette.background, scene.skin.Colors.Terminal.Background));
    CHECK(same(palette.ansi[1], scene.skin.Colors.Terminal.Ansi[1]));

    // A red, B bold red, C inverse, D dim red, E hidden, F plain
    terminal->feed("\x1b[H\x1b[31mA\x1b[1mB\x1b[0m\x1b[7mC\x1b[0m\x1b[2;31mD\x1b[0m\x1b[8mE\x1b[0mF");
    scene.frame();

    TerminalRow *row=scene.screenRow(0);
    const controls::TerminalTextRun *regular=runOf(row, controls::TerminalFace::Regular);
    const controls::TerminalTextRun *bold=runOf(row, controls::TerminalFace::Bold);

    REQUIRE(regular != nullptr);
    REQUIRE(bold != nullptr);
    // the hidden cell is a space in the run: no glyph drawn there
    CHECK(regular->text == "A CD F");
    CHECK(bold->text == "B");
    CHECK(bold->column == 1);
    CHECK(same(spanColor(*regular, 0, palette.foreground), palette.ansi[1]));
    CHECK(same(spanColor(*bold, 0, palette.foreground), palette.ansi[9]));
    // inverse: the default background on the default foreground
    CHECK(same(spanColor(*regular, 2, palette.foreground), palette.background));
    // dim: red halfway to the background, opaque
    CHECK(same(spanColor(*regular, 3, palette.foreground), mixed(palette.ansi[1], palette.background)));
    CHECK(same(spanColor(*regular, 5, palette.foreground), palette.foreground));

    const auto &backgrounds=row->getBackgrounds();

    REQUIRE(backgrounds.size() == 1);
    CHECK(backgrounds[0].column == 2);
    CHECK(backgrounds[0].columns == 1);
    CHECK(same(backgrounds[0].color, palette.foreground));
}

TEST_CASE("Terminal look: the 256 colours, RGB and OSC 4 resolve")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    using TColor=terminal::Color;

    // the cube's 196 is 0xff0000, 244 a grey of 8+12*10
    CHECK(same(terminal->resolveColor({TColor::Mode::Palette256, 196}, true), Color(0xff, 0, 0)));
    CHECK(same(terminal->resolveColor({TColor::Mode::Palette256, 244}, true), Color(128, 128, 128)));
    CHECK(same(terminal->resolveColor({TColor::Mode::Rgb, 0x010203}, false), Color(1, 2, 3)));
    CHECK(same(terminal->resolveColor({TColor::Mode::Palette16, 4}, true), terminal->getPalette().ansi[4]));

    terminal->feed("\x1b]4;4;rgb:12/34/56\x07");
    CHECK(same(terminal->resolveColor({TColor::Mode::Palette16, 4}, true), Color(0x12, 0x34, 0x56)));
}

TEST_CASE("Terminal look: underlines, strikethroughs and overlines are rule slots over the glyphs")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    // "ab" underlined, "cd" double underlined, "ef" struck, "gh" overlined
    terminal->feed("\x1b[H\x1b[4mab\x1b[24m\x1b[4:2mcd\x1b[24m\x1b[9mef\x1b[29m\x1b[53mgh\x1b[55mi");
    scene.frame();

    TerminalRow *row=scene.screenRow(0);
    const auto &rules=row->getRules();

    REQUIRE(rules.size() == 4);
    CHECK(rules[0].kind == controls::TerminalRule::Kind::Underline);
    CHECK(rules[0].column == 0);
    CHECK(rules[0].columns == 2);
    CHECK(rules[1].kind == controls::TerminalRule::Kind::DoubleUnderline);
    CHECK(rules[1].column == 2);
    CHECK(rules[2].kind == controls::TerminalRule::Kind::Strikethrough);
    CHECK(rules[2].column == 4);
    CHECK(rules[3].kind == controls::TerminalRule::Kind::Overline);
    CHECK(rules[3].column == 6);

    // five lines (the double underline two), icon kind 6, at the row's z+3
    std::vector<size_t> primitives;
    std::vector<size_t> texts;
    std::vector<Rect> lines;

    row->getSkinControl()->appendIds(primitives, texts);
    for(size_t id : primitives)
    {
        auto found=scene.renderer.icons.find(id);

        if(found == scene.renderer.icons.end())
            continue;
        CHECK(found->second.borderWidth == 6.0f);
        CHECK(found->second.z == row->getZIndex()+3);
        lines.push_back(found->second.rect);
    }
    REQUIRE(lines.size() == 5);

    const Rect bounds=row->getRenderBounds();
    const int baseline=bounds.y+11;

    CHECK((lines[0] == Rect(bounds.x+terminal->columnX(0), baseline, terminal->columnX(2)-terminal->columnX(0), 2)));
    CHECK(lines[1].y == baseline);
    CHECK(lines[2].y == baseline+2);
    CHECK(lines[3].y == baseline-std::max(1, (11+1)/3)-1);
    CHECK(lines[4].y == bounds.y-1);
}

TEST_CASE("Terminal look: a theme edit and setPalette() recolour the grid")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->feed("\x1b[H\x1b[31mred\x1b[0m");
    scene.frame();

    const Color themed=scene.skin.Colors.Terminal.Ansi[1];
    const controls::TerminalTextRun *run=runOf(scene.screenRow(0), controls::TerminalFace::Regular);

    REQUIRE(run != nullptr);
    CHECK(same(spanColor(*run, 0, terminal->getDefaultForeground()), themed));

    // a theme edit: the skin's colour, then updateColors() as the theme editor
    // calls it on every control
    const Color edited(0x10, 0x20, 0x30);

    scene.skin.Colors.Terminal.Ansi[1]=edited;
    terminal->updateColors();
    scene.frame();
    run=runOf(scene.screenRow(0), controls::TerminalFace::Regular);
    REQUIRE(run != nullptr);
    CHECK(same(spanColor(*run, 0, terminal->getDefaultForeground()), edited));

    // its own palette, which a theme edit does not reach
    controls::TerminalPalette own=terminal->getPalette();

    own.ansi[1]=Color(0xaa, 0xbb, 0xcc);
    own.background=Color(1, 2, 3);
    terminal->setPalette(own);
    scene.skin.Colors.Terminal.Ansi[1]=themed;
    terminal->updateColors();
    scene.frame();
    run=runOf(scene.screenRow(0), controls::TerminalFace::Regular);
    REQUIRE(run != nullptr);
    CHECK(same(spanColor(*run, 0, terminal->getDefaultForeground()), Color(0xaa, 0xbb, 0xcc)));
    CHECK(same(terminal->getDefaultBackground(), Color(1, 2, 3)));

    // OSC 11's query is answered from it
    scene.inputs.clear();
    terminal->feed("\x1b]11;?\x07");
    REQUIRE(scene.inputs.size() == 1);
    CHECK(scene.inputs[0].find("rgb:0101/0202/0303") != std::string::npos);

    // and back to the skin's
    terminal->clearPalette();
    scene.frame();
    run=runOf(scene.screenRow(0), controls::TerminalFace::Regular);
    REQUIRE(run != nullptr);
    CHECK(same(spanColor(*run, 0, terminal->getDefaultForeground()), themed));
}

TEST_CASE("Terminal look: the cursor's shapes, the program's style and DECTCEM")
{
    Scene scene;
    Terminal *terminal=scene.terminal;
    const controls::TerminalPalette &palette=terminal->getPalette();

    terminal->feed("\x1b[2;4H\x1b[41mx\x1b[0m\x1b[2;4H");
    scene.frame();

    const Rect viewport=terminal->getViewport();
    const Rect cell(viewport.x+terminal->columnX(3), viewport.y+14, terminal->columnX(4)-terminal->columnX(3), 14);

    // unfocused: a hollow block, the cell's own background and glyph
    const controls::TerminalCursorLook *look=&terminal->getCursorLook();

    REQUIRE(look->shown);
    CHECK(look->outline);
    CHECK((look->rect == cell));
    CHECK(same(look->fill, palette.ansi[1]));
    CHECK(same(look->border, palette.cursor));
    CHECK(look->glyph == "x");
    CHECK(same(look->glyphColor, palette.foreground));

    // focused: a block in the cursor colour, the glyph in the cursor text's
    terminal->focus();
    scene.frame();
    CHECK_FALSE(look->outline);
    CHECK(look->shape == terminal::CursorShape::Block);
    CHECK(same(look->fill, palette.cursor));
    CHECK(look->glyph == "x");
    CHECK(same(look->glyphColor, palette.cursorText));

    // drawn at the overlay z, in front of every row
    const size_t id=cursorPrimitive(terminal);

    scene.frame();
    REQUIRE(scene.renderer.rects.count(id) == 1);
    CHECK(scene.renderer.rects[id].z == terminal->getOverlayZIndex());
    CHECK((scene.renderer.rects[id].rect
        == Rect(terminal->getRenderBounds().x+cell.x, terminal->getRenderBounds().y+cell.y, cell.w, cell.h)));

    // the control's style, then the program's over it, then the control's again
    terminal->setCursorStyle(terminal::CursorShape::Bar, false);
    CHECK(look->shape == terminal::CursorShape::Bar);
    CHECK(look->rect.w == 1);
    CHECK(look->glyph.empty());
    terminal->feed("\x1b[4 q");
    CHECK(look->shape == terminal::CursorShape::Underline);
    CHECK(look->rect.h == 1);
    CHECK(look->rect.y == cell.y+13);
    terminal->setCursorStyle(terminal::CursorShape::Block, false);
    CHECK(look->shape == terminal::CursorShape::Underline);
    terminal->feed("\x1b[0 q");
    CHECK(look->shape == terminal::CursorShape::Block);

    // DECTCEM hides it, and the renderer with it
    terminal->feed("\x1b[?25l");
    CHECK_FALSE(look->shown);
    scene.frame();
    CHECK(std::find(scene.renderer.writtenPrimitiveIds().begin(), scene.renderer.writtenPrimitiveIds().end(), id)
        != scene.renderer.writtenPrimitiveIds().end());
    terminal->feed("\x1b[?25h");
    CHECK(look->shown);
}

TEST_CASE("Terminal look: the blink runs only while focused, shown and blinking, and writes the cursor alone")
{
    Scene scene;
    Terminal *terminal=scene.terminal;

    terminal->feed("\x1b[Hab");
    terminal->setCursorStyle(terminal::CursorShape::Block, true);
    scene.frame();
    // unfocused: a hollow block, which does not blink
    CHECK_FALSE(terminal->isCursorBlinking());

    terminal->focus();
    scene.frame();
    REQUIRE(terminal->isCursorBlinking());
    CHECK(terminal->getCursorLook().shown);

    // settled while lit: nothing written
    scene.frame();
    CHECK(scene.renderer.writtenPrimitiveIds().empty());
    CHECK(scene.renderer.writtenTextIds().empty());

    // past the lit hold, a blink edge: dark, the cursor's slot and glyph alone
    std::set<size_t> primitives;
    std::set<size_t> texts;

    scene.ids(terminal, primitives, texts);
    scene.clock+=controls::internal::CaretBlink::SolidTime+0.01;
    scene.frame();
    CHECK_FALSE(terminal->getCursorLook().shown);
    REQUIRE(scene.renderer.writtenPrimitiveIds().size() == 1);
    CHECK(scene.renderer.writtenPrimitiveIds()[0] == cursorPrimitive(terminal));
    for(const renderer::WrittenText &written : scene.renderer.writtenTextIds())
        CHECK(texts.count(written.textId) == 1);

    // the next edge lights it again
    scene.clock+=controls::internal::CaretBlink::Period+0.01;
    scene.frame();
    CHECK(terminal->getCursorLook().shown);

    // hidden by the program: no blink
    terminal->feed("\x1b[?25l");
    CHECK_FALSE(terminal->isCursorBlinking());
    terminal->feed("\x1b[?25h");
    CHECK(terminal->isCursorBlinking());

    // the program's steady block (DECSCUSR 2) stops it
    terminal->feed("\x1b[2 q");
    CHECK_FALSE(terminal->isCursorBlinking());
    terminal->feed("\x1b[0 q");
    CHECK(terminal->isCursorBlinking());

    // off screen (scrolled up past the cursor's line): not drawn, no blink
    for(int i=0; i < 60; ++i)
        terminal->feed("line\r\n");
    scene.frame();
    terminal->onMouseWheeled(60*10);
    scene.frame();
    CHECK_FALSE(terminal->getCursorLook().shown);
    CHECK_FALSE(terminal->isCursorBlinking());

    // the focus gone: no blink
    terminal->setFollowing(true);
    scene.frame();
    CHECK(terminal->isCursorBlinking());
    terminal->unfocus();
    scene.frame();
    CHECK_FALSE(terminal->isCursorBlinking());
    CHECK(terminal->getCursorLook().outline);
}

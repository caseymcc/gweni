/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Text colour ownership on a real Canvas: application RGBA and skin roles
 *  survive a Selectable's hover, selection, edits and theme refresh, including
 *  a colour numerically equal to the skin's current normal colour. Disabled
 *  text temporarily uses the disabled colour without losing the latest source.
 *  Source resets, constructor defaults, wrapped lines and unchanged-colour
 *  invalidation are pinned here alongside the shared Text/Label plumbing.
 */
#include "headlessFixture.h"

#include <gweni/controls/label.h>
#include <gweni/controls/selectable.h>
#include <gweni/controls/textBox.h>
#include <gweni/tools/themeEditor.h>

#include <doctest/doctest.h>

using namespace gweni;
using Role=controls::internal::SkinTextColor;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;

    Scene()
    {
        skin.Colors.Label.Default=Color(141, 142, 143);
        skin.Colors.Label.Bright=Color(151, 152, 153);
        skin.Colors.Label.Dark=Color(81, 82, 83);
        skin.Colors.Label.Highlight=Color(161, 162, 163);
        skin.Colors.Selectable.Normal=Color(191, 192, 193);
        skin.Colors.Selectable.Hover=Color(201, 202, 203);
        skin.Colors.Selectable.Selected=Color(211, 212, 213);
        skin.Colors.Selectable.Disabled=Color(101, 102, 103);
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
    }

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    controls::Selectable *row()
    {
        auto *row=canvas->newChild<controls::Selectable>();

        row->setText("Application status");
        frame();
        frame();
        return row;
    }

    void hover(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        canvas->inputMouseMoved(at.x+control->getWidth()/2, at.y+control->getHeight()/2, 0, 0);
        frame();
        REQUIRE(control->isHovered());
    }

    void leave()
    {
        canvas->inputMouseMoved(399, 299, 0, 0);
        frame();
    }

    void theme()
    {
        tools::ThemeEditor::applyToCanvas(canvas);
        frame();
    }
};

void checkColor(const Color &actual, const Color &expected)
{
    CHECK(int(actual.r) == int(expected.r));
    CHECK(int(actual.g) == int(expected.g));
    CHECK(int(actual.b) == int(expected.b));
    CHECK(int(actual.a) == int(expected.a));
}

}//namespace

TEST_CASE("Selectable text sources: RGBA survives interaction and live edits")
{
    Scene scene;
    auto *row=scene.row();
    Color chosen(227, 91, 103, 197);

    SUBCASE("distinct RGBA") {}
    SUBCASE("RGBA equal to the current normal colour") { chosen=scene.skin.Colors.Selectable.Normal; }

    row->setTextColor(chosen);
    scene.frame();
    scene.hover(row);
    checkColor(row->getTextColor(), chosen);
    row->setSelected(true, false);
    scene.frame();
    checkColor(row->getTextColor(), chosen);

    const Color latest(71, 182, 93, 213);
    row->setTextColor(latest);
    scene.skin.Colors.Selectable.Selected=Color(42, 43, 44);
    scene.skin.Colors.Label.Default=Color(52, 53, 54);
    scene.theme();
    checkColor(row->getTextColor(), latest);
    scene.leave();
    row->setSelected(false, false);
    scene.frame();
    checkColor(row->getTextColor(), latest);
}

TEST_CASE("Selectable text sources: roles and disabled treatment preserve the latest source")
{
    Scene scene;
    auto *row=scene.row();

    row->setSkinTextColor(Role::LabelHighlight);
    scene.hover(row);
    CHECK(row->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
    checkColor(row->getTextColor(), scene.skin.Colors.Label.Highlight);
    scene.skin.Colors.Label.Highlight=Color(71, 82, 193, 205);
    scene.skin.Colors.Selectable.Hover=Color(21, 22, 23);
    scene.theme();
    checkColor(row->getTextColor(), scene.skin.Colors.Label.Highlight);

    row->setSelected(true, false);
    row->setSkinTextColor(Role::LabelDark);
    scene.frame();
    scene.leave();
    checkColor(row->getTextColor(), scene.skin.Colors.Label.Dark);
    row->setDisabled(true);
    scene.frame();
    checkColor(row->getTextColor(), scene.skin.Colors.Selectable.Disabled);
    CHECK(row->getTextControl()->getSkinTextColor() == Role::LabelDark);

    row->setSkinTextColor(Role::LabelBright);
    scene.skin.Colors.Label.Bright=Color(231, 172, 113, 217);
    scene.theme();
    checkColor(row->getTextColor(), scene.skin.Colors.Selectable.Disabled);
    CHECK(row->getTextControl()->getSkinTextColor() == Role::LabelBright);
    row->setDisabled(false);
    scene.frame();
    checkColor(row->getTextColor(), scene.skin.Colors.Label.Bright);
    row->setSelected(false, false);
    scene.frame();
    checkColor(row->getTextColor(), scene.skin.Colors.Label.Bright);
}

TEST_CASE("Text sources: clearing restores current state while None freezes the colour")
{
    Scene scene;
    auto *row=scene.row();

    row->setTextColor(Color(229, 91, 103, 197));
    scene.hover(row);
    row->clearTextColor();
    CHECK(row->getTextColorSource() == controls::internal::TextColorSource::Inherited);
    checkColor(row->getTextColor(), scene.skin.Colors.Selectable.Hover);
    row->setSelected(true, false);
    row->setSkinTextColor(Role::LabelDark);
    row->setSkinTextColor(Role::None);
    const Color frozen=scene.skin.Colors.Label.Dark;

    scene.skin.Colors.Label.Dark=Color(51, 62, 73);
    scene.skin.Colors.Selectable.Selected=Color(31, 42, 53);
    scene.theme();
    CHECK(row->getTextColorSource() == controls::internal::TextColorSource::Rgba);
    checkColor(row->getTextColor(), frozen);
    row->clearTextColor();
    checkColor(row->getTextColor(), scene.skin.Colors.Selectable.Selected);
    scene.leave();
    row->setSelected(false, false);
    checkColor(row->getTextColor(), scene.skin.Colors.Selectable.Normal);
}

TEST_CASE("Text sources: defaults follow themes and equal RGBA remains explicit")
{
    Scene scene;
    auto *label=scene.canvas->newChild<controls::Label>();
    auto *box=scene.canvas->newChild<controls::TextBox>();
    auto *explicitLabel=scene.canvas->newChild<controls::Label>();

    explicitLabel->setTextColor(scene.skin.Colors.Label.Default);
    const Color chosen=scene.skin.Colors.Label.Default;
    scene.frame();
    CHECK(label->getTextColorSource() == controls::internal::TextColorSource::Inherited);
    CHECK(box->getTextColorSource() == controls::internal::TextColorSource::Inherited);
    CHECK(explicitLabel->getTextColorSource() == controls::internal::TextColorSource::Rgba);
    scene.skin.Colors.Label.Default=Color(41, 52, 63, 174);
    scene.theme();
    checkColor(label->getTextColor(), scene.skin.Colors.Label.Default);
    checkColor(box->getTextColor(), scene.skin.Colors.Label.Default);
    checkColor(explicitLabel->getTextColor(), chosen);
    explicitLabel->setSkinTextColor(Role::LabelHighlight);
    scene.skin.Colors.Label.Highlight=Color(91, 172, 203, 216);
    scene.theme();
    checkColor(explicitLabel->getTextColor(), scene.skin.Colors.Label.Highlight);
    explicitLabel->clearTextColor();
    checkColor(explicitLabel->getTextColor(), scene.skin.Colors.Label.Default);
}

TEST_CASE("Text sources: wrapped lines inherit resolved colours through temporary treatments")
{
    Scene scene;
    auto *container=scene.canvas->newChild<controls::Base>();

    container->setBounds(0, 0, 140, 250);
    auto *text=container->newChild<controls::internal::Text>();

    text->setWrap(true);
    text->setText("first line\nsecond line");
    text->setSkinTextColor(Role::LabelHighlight);
    scene.frame();

    auto checkLines=[&](const Color &expected)
    {
        REQUIRE(text->numLines() >= 2);
        for(unsigned i=0; i<text->numLines(); ++i)
        {
            auto *line=text->getLine(i);

            CHECK(line->getTextColorSource() == controls::internal::TextColorSource::Inherited);
            checkColor(line->getTextColor(), expected);
        }
    };

    checkLines(scene.skin.Colors.Label.Highlight);
    text->setTextColorFromState(scene.skin.Colors.Selectable.Disabled, true);
    scene.skin.Colors.Label.Highlight=Color(81, 172, 203, 216);
    scene.theme();
    CHECK(text->getSkinTextColor() == Role::LabelHighlight);
    checkLines(scene.skin.Colors.Selectable.Disabled);
    text->setText("first line\nsecond line\nthird line");
    scene.frame();
    checkLines(scene.skin.Colors.Selectable.Disabled);
    const Color latest(231, 82, 93, 204);

    text->setTextColor(latest);
    checkColor(text->resolveTextColor(scene.skin.Colors.Label.Default), latest);
    checkLines(scene.skin.Colors.Selectable.Disabled);
    text->setTextColorFromState(scene.skin.Colors.Label.Default);
    checkLines(latest);
    text->setSkinTextColor(Role::LabelHighlight);
    scene.theme();
    checkLines(scene.skin.Colors.Label.Highlight);
    text->clearTextColor();
    checkLines(scene.skin.Colors.Label.Default);
}

TEST_CASE("Text sources: unchanged resolution leaves text and layout clean")
{
    Scene scene;
    auto *row=scene.row();
    auto *text=const_cast<controls::internal::Text *>(row->getTextControl());
    const Color chosen(231, 82, 93, 204);

    row->setTextColor(chosen);
    scene.frame();
    REQUIRE(text->getStateChange() == controls::StateChange_Nothing);
    row->setTextColor(chosen);
    row->setTextColorFromState(scene.skin.Colors.Selectable.Hover);
    text->refreshSkinTextColor();
    CHECK(text->getStateChange() == controls::StateChange_Nothing);
    scene.hover(row);
    CHECK(scene.canvas->getLayoutStats().visited == 0);
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    row->setSelected(true, false);
    CHECK(text->getStateChange() == controls::StateChange_Nothing);
    row->setTextColor(Color(92, 183, 74, 215));
    CHECK(text->getStateChange() == controls::StateChange_Text);
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().visited == 0);
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    scene.frame();
    CHECK(text->getStateChange() == controls::StateChange_Nothing);
    CHECK(scene.canvas->getLayoutStats().visited == 0);
}

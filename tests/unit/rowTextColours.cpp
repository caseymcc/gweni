/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Existing-API regression for #1037: a DataTable row must keep independently
 *  chosen cell RGBA colours and explicit skin-role bindings through repeated
 *  hover/leave and select/deselect transitions. The normal frame first proves
 *  the application's setters took effect; real canvas input then drives the
 *  hover, and setSelected drives each selection transition. Neither transition
 *  is allowed to turn a cell's application choice into the row's state colour.
 *  The ControlTest row-text-colours fixture captures the same failure in glyphs;
 *  pixel assertions and retained-work bounds accompany the subsequent fix.
 */
#include "headlessFixture.h"

#include <gweni/controls/dataTable.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::DataTableRow *row=nullptr;

    Scene()
    {
        // Deliberately distinct state and role values make an overwrite visible.
        skin.Colors.Selectable.Normal=Color(191, 192, 193);
        skin.Colors.Selectable.Hover=Color(201, 202, 203);
        skin.Colors.Selectable.Selected=Color(211, 212, 213);
        skin.Colors.Label.Bright=Color(151, 152, 153);
        skin.Colors.Label.Highlight=Color(161, 162, 163);

        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 240);
        auto *table=canvas->newChild<controls::DataTable>();
        table->setBounds(10, 10, 560, 180);
        table->setColumnCount(3);
        row=table->addRow();
        for(int column=0; column < 3; ++column)
            row->setCellText(column, "cell "+std::to_string(column));
        frame();
        frame();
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

    void hover()
    {
        const Point at=row->localPosToCanvas();

        canvas->inputMouseMoved(at.x+row->getWidth()/2, at.y+row->getHeight()/2, 0, 0);
        frame();
        REQUIRE(row->isHovered());
    }

    void leave()
    {
        canvas->inputMouseMoved(599, 239, 0, 0);
        frame();
        REQUIRE_FALSE(row->isHovered());
    }

    template<typename Check>
    void cycles(Check check)
    {
        check("normal");
        SUBCASE("hover and leave")
        {
            for(int cycle=0; cycle < 2; ++cycle)
            {
                CAPTURE(cycle);
                hover();
                check("hovered");
                leave();
                check("left");
            }
        }
        SUBCASE("selection before hovering")
        {
            for(int cycle=0; cycle < 2; ++cycle)
            {
                CAPTURE(cycle);
                row->setSelected(true, false);
                frame();
                REQUIRE(row->isSelected());
                check("selected");
                hover();
                check("selected and hovered");
                leave();
                check("selected and left");
                row->setSelected(false, false);
                frame();
                REQUIRE_FALSE(row->isSelected());
                check("deselected");
            }
        }
    }
};

void checkColor(const Color &actual, const Color &expected, const char *state, int column)
{
    INFO("state=", std::string(state), ", cell=", column);
    CHECK(int(actual.r) == int(expected.r));
    CHECK(int(actual.g) == int(expected.g));
    CHECK(int(actual.b) == int(expected.b));
    CHECK(int(actual.a) == int(expected.a));
}

}//namespace

TEST_CASE("DataTable text colours: explicit RGBA cells survive hover and selection")
{
    Scene scene;
    const Color first(227, 91, 103, 197);
    const Color second(121, 202, 87, 233);

    scene.row->getCell(0)->setTextColor(first);
    scene.row->getCell(1)->setTextColor(second);
    scene.frame();
    scene.cycles([&](const char *state)
    {
        checkColor(scene.row->getCell(0)->getTextColor(), first, state, 0);
        checkColor(scene.row->getCell(1)->getTextColor(), second, state, 1);
    });
}

TEST_CASE("DataTable text colours: explicit skin roles survive hover and selection")
{
    using Role=controls::internal::SkinTextColor;
    Scene scene;

    scene.row->getCell(0)->setSkinTextColor(Role::LabelBright);
    scene.row->getCell(1)->setSkinTextColor(Role::LabelHighlight);
    scene.frame();
    scene.cycles([&](const char *state)
    {
        INFO("state=", std::string(state));
        CHECK(scene.row->getCell(0)->getTextControl()->getSkinTextColor() == Role::LabelBright);
        CHECK(scene.row->getCell(1)->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
        checkColor(scene.row->getCell(0)->getTextColor(), scene.skin.Colors.Label.Bright, state, 0);
        checkColor(scene.row->getCell(1)->getTextColor(), scene.skin.Colors.Label.Highlight, state, 1);
    });
}

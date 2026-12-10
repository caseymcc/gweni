/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE.
 *
 * Remaining row views use persistent application sources on the text they
 * actually draw: ThumbnailCell's caption, TreeControl titles and ListBox
 * cells. Default VirtualList rows reuse their physical controls with explicit
 * binder resets, without binder/layout work on hover. This pins RGBA, role,
 * inheritance, theme and temporary disabled transitions; ControlTest's
 * shared-backend scene supplies the rendered-glyph/counter evidence.
 */
#include "headlessFixture.h"

#include <gweni/controls/listBox.h>
#include <gweni/controls/thumbnailGrid.h>
#include <gweni/controls/treeControl.h>
#include <gweni/controls/virtualList.h>
#include <gweni/tools/themeEditor.h>

#include <doctest/doctest.h>

using namespace gweni;
using Role=controls::internal::SkinTextColor;
using Source=controls::internal::TextColorSource;

namespace
{

const Color red(227, 91, 103, 197);
const Color green(121, 202, 87, 233);

void color(const Color &actual, const Color &expected)
{
    CHECK(int(actual.r) == int(expected.r));
    CHECK(int(actual.g) == int(expected.g));
    CHECK(int(actual.b) == int(expected.b));
    CHECK(int(actual.a) == int(expected.a));
}

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas canvas{&skin};

    Scene()
    {
        canvas.setSize(600, 300);
        skin.Colors.Label.Default=Color(141, 142, 143);
        skin.Colors.Label.Highlight=Color(161, 162, 163, 214);
        skin.Colors.Selectable.Normal=Color(191, 192, 193);
        skin.Colors.Selectable.Hover=Color(201, 202, 203);
        skin.Colors.Selectable.Selected=Color(211, 212, 213);
        skin.Colors.Selectable.Disabled=Color(101, 102, 103);
        skin.Colors.Tree.Normal=Color(71, 72, 73);
        skin.Colors.Tree.Hover=Color(81, 82, 83);
        skin.Colors.Tree.Selected=Color(91, 92, 93);
        skin.Colors.Button.Disabled=Color(111, 112, 113);
    }

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
    }

    void frame()
    {
        canvas.updateCanvas();
        canvas.renderCanvas();
    }

    void settle() { frame(); frame(); }

    void hover(controls::Base *row)
    {
        const Point at=row->localPosToCanvas();
        canvas.inputMouseMoved(at.x+row->getWidth()/2, at.y+row->getHeight()/2, 0, 0);
        frame();
        REQUIRE(row->isHovered());
    }

    void leave()
    {
        canvas.inputMouseMoved(599, 299, 0, 0);
        frame();
    }

    void theme()
    {
        tools::ThemeEditor::applyToCanvas(&canvas);
        frame();
    }

    controls::ThumbnailCell *thumbnail()
    {
        auto *grid=canvas.newChild<controls::ThumbnailGrid>();
        grid->setBounds(10, 10, 300, 150);
        grid->setCellSize(120, 100);
        grid->setItemCount(1);
        settle();
        auto *cell=gweni_cast<controls::ThumbnailCell>(grid->cellForItem(0));
        REQUIRE(cell != nullptr);
        cell->setText("status");
        settle();
        return cell;
    }
};

}//namespace

TEST_CASE("Thumbnail text sources: cell RGBA roles and clearing reach the actual caption")
{
    Scene scene;
    auto *cell=scene.thumbnail();
    auto *caption=cell->getLabel();

    cell->setTextColor(red);
    color(caption->getTextColor(), red);
    CHECK(caption->getTextColorSource() == Source::Inherited);
    for(int cycle=0; cycle<2; ++cycle)
    {
        scene.hover(cell);
        cell->setSelected(true, false);
        color(caption->getTextColor(), red);
        cell->setSkinTextColor(Role::LabelHighlight);
        color(caption->getTextColor(), scene.skin.Colors.Label.Highlight);
        cell->setDisabled(true);
        cell->setTextColor(green);
        color(caption->getTextColor(), scene.skin.Colors.Selectable.Disabled);
        cell->setSkinTextColor(Role::LabelHighlight);
        scene.skin.Colors.Label.Highlight=Color(61+cycle, 172, 203, 211);
        scene.theme();
        color(caption->getTextColor(), scene.skin.Colors.Selectable.Disabled);
        cell->setDisabled(false);
        color(caption->getTextColor(), scene.skin.Colors.Label.Highlight);
        CHECK(cell->getTextColorSource() == Source::SkinRole);
        cell->setSkinTextColor(Role::None);
        CHECK(cell->getTextColorSource() == Source::Rgba);
        cell->clearTextColor();
        color(caption->getTextColor(), scene.skin.Colors.Selectable.Selected);
        cell->setSelected(false, false);
        scene.leave();
        color(caption->getTextColor(), scene.skin.Colors.Selectable.Normal);
        cell->setTextColor(red);
    }
}

TEST_CASE("Thumbnail text sources: direct caption sources override the cell until cleared")
{
    Scene scene;
    auto *cell=scene.thumbnail();
    auto *caption=cell->getLabel();

    caption->setSkinTextColor(Role::LabelHighlight);
    cell->setTextColor(red);
    color(caption->getTextColor(), scene.skin.Colors.Label.Highlight);
    scene.hover(cell);
    cell->setSelected(true, false);
    cell->setTextColor(green);
    CHECK(caption->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
    color(caption->getTextColor(), scene.skin.Colors.Label.Highlight);
    scene.skin.Colors.Label.Highlight=Color(51, 62, 73, 184);
    scene.theme();
    color(caption->getTextColor(), scene.skin.Colors.Label.Highlight);
    caption->clearTextColor();
    color(caption->getTextColor(), green);
    caption->setTextColor(red);
    cell->setDisabled(true);
    caption->setTextColor(green);
    color(caption->getTextColor(), scene.skin.Colors.Selectable.Disabled);
    cell->setDisabled(false);
    color(caption->getTextColor(), green);
    cell->clearTextColor();
    color(caption->getTextColor(), green);
    caption->clearTextColor();
    color(caption->getTextColor(), scene.skin.Colors.Selectable.Selected);
    cell->setSelected(false, false);
    scene.leave();
    color(caption->getTextColor(), scene.skin.Colors.Selectable.Normal);
}

TEST_CASE("Tree title text sources: RGBA roles and resets survive interaction and disabled styling")
{
    Scene scene;
    auto *tree=scene.canvas.newChild<controls::TreeControl>();
    tree->setBounds(10, 10, 300, 180);
    auto *node=tree->addNode("status");
    auto *title=node->GetButton();
    scene.settle();
    color(title->getTextColor(), scene.skin.Colors.Tree.Normal);
    title->setTextColor(red);
    for(int cycle=0; cycle<2; ++cycle)
    {
        scene.hover(title);
        node->setSelected(true, false);
        color(title->getTextColor(), red);
        title->setSkinTextColor(Role::LabelHighlight);
        scene.skin.Colors.Label.Highlight=Color(51+cycle, 162, 203, 174);
        scene.theme();
        color(title->getTextColor(), scene.skin.Colors.Label.Highlight);
        CHECK(title->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
        title->setDisabled(true);
        title->setTextColor(green);
        color(title->getTextColor(), scene.skin.Colors.Button.Disabled);
        title->setDisabled(false);
        color(title->getTextColor(), green);
        title->clearTextColor();
        color(title->getTextColor(), scene.skin.Colors.Tree.Selected);
        node->setSelected(false, false);
        scene.hover(title);
        color(title->getTextColor(), scene.skin.Colors.Tree.Hover);
        scene.leave();
        color(title->getTextColor(), scene.skin.Colors.Tree.Normal);
        title->setTextColor(red);
    }
}

TEST_CASE("ListBox text sources: selection preserves cell RGBA and roles with legacy defaults")
{
    Scene scene;
    auto *list=scene.canvas.newChild<controls::ListBox>();
    list->setBounds(10, 10, 400, 180);
    list->setColumnCount(3);
    auto *row=list->addItem("status");
    row->setCellText(1, "role");
    row->setCellText(2, "default");
    auto *rgba=row->getCellContents(0);
    auto *role=row->getCellContents(1);
    auto *plain=row->getCellContents(2);
    scene.settle();
    color(plain->getTextColor(), scene.skin.Colors.Label.Default);
    rgba->setTextColor(red);
    role->setSkinTextColor(Role::LabelHighlight);
    for(int cycle=0; cycle<2; ++cycle)
    {
        scene.hover(row);
        list->setSelectedRow(row);
        color(rgba->getTextColor(), red);
        color(role->getTextColor(), scene.skin.Colors.Label.Highlight);
        color(plain->getTextColor(), colors::White);
        scene.skin.Colors.Label.Highlight=Color(41+cycle, 152, 193, 174);
        scene.theme();
        CHECK(role->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
        color(role->getTextColor(), scene.skin.Colors.Label.Highlight);
        list->unselectAll();
        color(rgba->getTextColor(), red);
        color(role->getTextColor(), scene.skin.Colors.Label.Highlight);
        color(plain->getTextColor(), colors::Black);
        scene.leave();
    }
    list->setSelectedRow(row);
    rgba->setTextColor(green);
    rgba->clearTextColor();
    color(rgba->getTextColor(), colors::White);
    role->clearTextColor();
    color(role->getTextColor(), colors::White);
    row->setTextColor(red); // the legacy API broadcasts an application choice
    list->unselectAll();
    color(rgba->getTextColor(), red);
    color(role->getTextColor(), red);
    color(plain->getTextColor(), red);
}

TEST_CASE("VirtualList text sources: default pooled rows reset item colours without hover binding")
{
    Scene scene;
    auto *list=scene.canvas.newChild<controls::VirtualList>();
    list->setBounds(10, 10, 300, 140);
    list->setRowHeight(20);
    list->setSelectable(true);
    int style=0;
    size_t binds=0;
    list->setRowBinder([&](controls::Base *control, size_t item)
    {
        auto *row=gweni_cast<controls::Selectable>(control);
        REQUIRE(row != nullptr);
        ++binds;
        row->clearTextColor();
        row->setText("item "+std::to_string(item));
        if(style == 0)
            row->setTextColor(red);
        else if(style == 2)
            row->setSkinTextColor(Role::LabelHighlight);
    });
    list->setItemCount(200);
    scene.settle();
    auto *row=gweni_cast<controls::Selectable>(list->rowForItem(0));
    REQUIRE(row != nullptr);
    const auto pool=list->getRows();
    for(int next=0; next<3; ++next)
    {
        CAPTURE(next);
        style=next;
        if(next != 0)
        {
            const size_t old=list->itemForRow(row);
            list->scrollToItem(next*60);
            scene.frame();
            CHECK(list->itemForRow(row) != old);
            CHECK(list->getRows() == pool);
        }
        const size_t item=list->itemForRow(row);
        REQUIRE(item != controls::VirtualList::NoItem);
        list->setSelectedKeys({item});
        scene.hover(row);
        color(row->getTextColor(), next == 0?red:next == 1?
            scene.skin.Colors.Selectable.Selected:scene.skin.Colors.Label.Highlight);
        CHECK(row->getTextColorSource() == (next == 0?Source::Rgba:
            next == 1?Source::Inherited:Source::SkinRole));
        scene.skin.Colors.Label.Highlight=Color(51+next, 152, 193, 174);
        scene.theme();
        color(row->getTextColor(), next == 0?red:next == 1?
            scene.skin.Colors.Selectable.Selected:scene.skin.Colors.Label.Highlight);
        const size_t before=binds;
        scene.leave();
        scene.hover(row);
        CHECK(binds == before);
        CHECK(scene.canvas.getLayoutStats().visited == 0);
    }
}

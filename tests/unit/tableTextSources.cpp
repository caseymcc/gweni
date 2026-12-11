/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DataTable/TreeTable colour sources on a real headless Canvas: explicit
 *  cells outrank rows, rows outrank current skin state, new cells inherit,
 *  source edits/clears are immediate, and disabled/placeholder treatments
 *  preserve the source below. Source binders explicitly reset item-owned
 *  styles on actual pooled-row reuse; hover never binds or lays out rows.
 *  The shared-backend ControlTest scene supplies rendered glyph evidence.
 */
#include "headlessFixture.h"

#include <gweni/controls/thumbnailGrid.h>
#include <gweni/controls/treeTable.h>
#include <gweni/tools/themeEditor.h>

#include <doctest/doctest.h>

#include <string>

using namespace gweni;
using Role=controls::internal::SkinTextColor;
using Source=controls::internal::TextColorSource;
using Row=controls::DataTableRow;
using Table=controls::DataTable;
using Tree=controls::TreeTable;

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
        skin.Colors.Label.Default=Color(141, 142, 143);
        skin.Colors.Label.Bright=Color(151, 152, 153);
        skin.Colors.Label.Dark=Color(81, 82, 83);
        skin.Colors.Label.Highlight=Color(161, 162, 163);
        skin.Colors.Selectable.Normal=Color(191, 192, 193);
        skin.Colors.Selectable.Hover=Color(201, 202, 203);
        skin.Colors.Selectable.Selected=Color(211, 212, 213);
        skin.Colors.Selectable.Disabled=Color(101, 102, 103);
        skin.Colors.TreeTable.Placeholder=Color(71, 72, 73, 181);
        canvas.setSize(600, 300);
    }

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
    }

    template<class T=Table> T *table()
    {
        auto *table=canvas.newChild<T>();

        table->setBounds(10, 10, 420, 150);
        table->setColumnCount(3);
        table->setRowHeight(20);
        return table;
    }

    void frame()
    {
        canvas.updateCanvas();
        canvas.renderCanvas();
    }

    Row *row(Table *table)
    {
        auto *row=table->addRow();

        for(int c=0; c<3; ++c)
            row->setCellText(c, "status "+std::to_string(c));
        frame();
        frame();
        return row;
    }

    void hover(Row *row)
    {
        const Point at=row->getCell(2)->localPosToCanvas();

        canvas.inputMouseMoved(at.x+20, at.y+row->getHeight()/2, 0, 0);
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
};

Row *pooled(Table *table, size_t item)
{
    return gweni_cast<Row>(table->getVirtualBody()->rowForItem(item));
}

// A binder owns the item's styles as well as its strings. The persistent
// sources stay on a pooled control until that binder sets or clears them.
void bindStyle(Row *row, int style)
{
    row->clearTextColor();
    for(int c=0; c<row->getCellCount(); ++c)
    {
        row->getCell(c)->clearTextColor();
        row->setCellText(c, "bound status "+std::to_string(c));
    }
    if(style == 0)
    {
        row->setTextColor(red);
        row->getCell(1)->setSkinTextColor(Role::LabelBright);
    }
    else if(style == 2)
    {
        row->setSkinTextColor(Role::LabelDark);
        row->getCell(1)->setTextColor(green);
    }
}

void checkReuse(Scene &scene, Table *table, int &style, size_t &binds)
{
    scene.frame();
    scene.frame();
    auto *row=pooled(table, 0);

    REQUIRE(row != nullptr);
    const auto pool=table->getVirtualBody()->getRows();
    table->setSelectedItem(0);
    scene.hover(row);
    color(row->getCell(0)->getTextColor(), red);
    color(row->getCell(1)->getTextColor(), scene.skin.Colors.Label.Bright);
    const size_t before=binds;
    scene.leave();
    scene.hover(row);
    CHECK(binds == before);
    CHECK(scene.canvas.getLayoutStats().visited == 0);

    for(int next=1; next<=2; ++next)
    {
        CAPTURE(next);
        style=next;
        const size_t old=table->getVirtualBody()->itemForRow(row);

        table->getVirtualBody()->scrollToItem(next*60);
        scene.frame();
        const size_t item=table->getVirtualBody()->itemForRow(row);

        REQUIRE(item != Table::NoItem);
        CHECK(item != old); // the same physical row now holds another item
        CHECK(table->getVirtualBody()->getRows() == pool);
        table->setSelectedItem(item);
        scene.hover(row);
        color(row->getCell(0)->getTextColor(), next == 1?
            scene.skin.Colors.Selectable.Selected:scene.skin.Colors.Label.Dark);
        color(row->getCell(1)->getTextColor(), next == 1?
            scene.skin.Colors.Selectable.Selected:green);
        CHECK(row->getTextColorSource() == (next == 1?Source::Inherited:Source::SkinRole));
        CHECK(row->getCell(1)->getTextColorSource() == (next == 1?Source::Inherited:Source::Rgba));
        const size_t count=binds;

        scene.leave();
        scene.hover(row);
        CHECK(binds == count);
        CHECK(scene.canvas.getLayoutStats().visited == 0);
    }
}

}//namespace

TEST_CASE("DataTable text sources: cell precedence and new cells survive state and theme changes")
{
    Scene scene;
    auto *table=scene.table();
    auto *row=scene.row(table);

    row->setTextColor(red);
    row->getCell(0)->setTextColor(green);
    row->getCell(1)->setSkinTextColor(Role::LabelHighlight);
    table->setColumnCount(4);
    row->setCellText(3, "new inherited cell");
    scene.frame();
    CHECK(row->getCell(2)->getTextColorSource() == Source::Inherited);
    CHECK(row->getCell(3)->getTextColorSource() == Source::Inherited);
    for(int cycle=0; cycle<2; ++cycle)
    {
        scene.hover(row);
        row->setSelected(true, false);
        scene.skin.Colors.Label.Highlight=Color(61+cycle, 172, 203, 211);
        scene.skin.Colors.Selectable.Selected=Color(41+cycle, 52, 63);
        scene.theme();
        color(row->getCell(0)->getTextColor(), green);
        color(row->getCell(1)->getTextColor(), scene.skin.Colors.Label.Highlight);
        color(row->getCell(2)->getTextColor(), red);
        color(row->getCell(3)->getTextColor(), red);
        CHECK(row->getCell(1)->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
        scene.leave();
        row->setSelected(false, false);
        color(row->getCell(0)->getTextColor(), green);
        color(row->getCell(2)->getTextColor(), red);
    }
}

TEST_CASE("DataTable text sources: live row and cell edits and clears reveal current inheritance")
{
    Scene scene;
    auto *row=scene.row(scene.table());
    auto *cell=row->getCell(0);

    scene.hover(row);
    row->setSkinTextColor(Role::LabelBright);
    color(cell->getTextColor(), scene.skin.Colors.Label.Bright);
    cell->setTextColor(green);
    row->setTextColor(red);
    color(cell->getTextColor(), green);
    color(row->getCell(2)->getTextColor(), red);
    cell->clearTextColor();
    color(cell->getTextColor(), red);
    row->setSelected(true, false);
    cell->setSkinTextColor(Role::LabelHighlight);
    row->clearTextColor();
    color(cell->getTextColor(), scene.skin.Colors.Label.Highlight);
    color(row->getCell(2)->getTextColor(), scene.skin.Colors.Selectable.Selected);
    scene.skin.Colors.Selectable.Selected=Color(31, 42, 53, 194);
    scene.theme();
    color(row->getCell(2)->getTextColor(), scene.skin.Colors.Selectable.Selected);
    cell->clearTextColor();
    color(cell->getTextColor(), scene.skin.Colors.Selectable.Selected);
    row->setSelected(false, false);
    color(cell->getTextColor(), scene.skin.Colors.Selectable.Hover);
    scene.leave();
    color(cell->getTextColor(), scene.skin.Colors.Selectable.Normal);
}

TEST_CASE("DataTable text sources: disabled treatment retains latest row and cell sources")
{
    Scene scene;
    auto *row=scene.row(scene.table());

    row->setTextColor(red);
    row->getCell(0)->setSkinTextColor(Role::LabelHighlight);
    row->setDisabled(true);
    scene.frame();
    for(int c=0; c<3; ++c)
        color(row->getCell(c)->getTextColor(), scene.skin.Colors.Selectable.Disabled);
    row->setSkinTextColor(Role::LabelDark);
    row->getCell(0)->setTextColor(green);
    row->getCell(1)->setSkinTextColor(Role::LabelBright);
    scene.skin.Colors.Label.Dark=Color(61, 72, 83, 194);
    scene.skin.Colors.Label.Bright=Color(151, 162, 173, 204);
    scene.theme();
    CHECK(row->getCell(0)->getTextColorSource() == Source::Rgba);
    CHECK(row->getCell(1)->getTextControl()->getSkinTextColor() == Role::LabelBright);
    color(row->getCell(0)->resolveTextColor(red), green);
    for(int c=0; c<3; ++c)
        color(row->getCell(c)->getTextColor(), scene.skin.Colors.Selectable.Disabled);
    row->setDisabled(false);
    scene.frame();
    color(row->getCell(0)->getTextColor(), green);
    color(row->getCell(1)->getTextColor(), scene.skin.Colors.Label.Bright);
    color(row->getCell(2)->getTextColor(), scene.skin.Colors.Label.Dark);
}

TEST_CASE("DataTable text sources: pooled binders reset coloured items without hover rebinding")
{
    Scene scene;
    auto *table=scene.table();
    int style=0;
    size_t binds=0;

    table->setRowBinder([&](Row *row, size_t)
    {
        ++binds;
        bindStyle(row, style);
    });
    table->setItemCount(200);
    checkReuse(scene, table, style, binds);
}

TEST_CASE("TreeTable text sources: pooled node binders reset coloured items without hover rebinding")
{
    Scene scene;
    auto *table=scene.table<Tree>();
    int style=0;
    size_t binds=0;

    table->setNodeBinder([&](Row *row, Tree::NodeId, size_t)
    {
        ++binds;
        bindStyle(row, style);
    });
    for(size_t id=1; id<=200; ++id)
        table->addNode(Tree::Root, id);
    checkReuse(scene, table, style, binds);
}

TEST_CASE("TreeTable text sources: placeholder treatments preserve sources through node reuse")
{
    Scene scene;
    auto *tree=scene.table<Tree>();
    size_t binds=0;

    // This binder owns strings only; the application styles below are shared
    // by the physical row, so rebinding deliberately leaves their sources.
    tree->setNodeBinder([&](Row *row, Tree::NodeId id, size_t)
    {
        ++binds;
        row->setCellText(0, "node "+std::to_string(id));
    });
    tree->addNode(Tree::Root, 1, true);
    tree->setExpanded(1, true);
    scene.frame();
    scene.frame();
    auto *row=gweni_cast<controls::TreeTableRow>(pooled(tree, 1));

    REQUIRE(row != nullptr);
    REQUIRE(row->isPlaceholder());
    row->setTextColor(red);
    row->getCell(0)->setSkinTextColor(Role::LabelHighlight);
    row->getCell(1)->setTextColor(green);
    color(row->getCell(0)->getTextColor(), scene.skin.Colors.TreeTable.Placeholder);
    color(row->getCell(1)->getTextColor(), green);
    scene.skin.Colors.Label.Highlight=Color(61, 172, 203, 211);
    scene.skin.Colors.TreeTable.Placeholder=Color(41, 52, 63, 194);
    const size_t before=binds;
    scene.theme();
    CHECK(binds == before);
    CHECK(row->getCell(0)->getTextControl()->getSkinTextColor() == Role::LabelHighlight);
    color(row->getCell(0)->getTextColor(), scene.skin.Colors.TreeTable.Placeholder);
    tree->addNode(1, 20);
    scene.frame();
    REQUIRE(pooled(tree, 1) == row);
    CHECK_FALSE(row->isPlaceholder());
    color(row->getCell(0)->getTextColor(), scene.skin.Colors.Label.Highlight);
    color(row->getCell(1)->getTextColor(), green);
    tree->resetChildren(1);
    scene.frame();
    tree->setExpanded(1, true);
    scene.frame();
    REQUIRE(pooled(tree, 1) == row);
    REQUIRE(row->isPlaceholder());
    const size_t placeholderBinds=binds;

    scene.hover(row);
    CHECK(binds == placeholderBinds);
    CHECK(scene.canvas.getLayoutStats().visited == 0);
    row->getCell(0)->setTextColor(green);
    color(row->getCell(0)->getTextColor(), scene.skin.Colors.TreeTable.Placeholder);
    tree->addNode(1, 21);
    scene.frame();
    REQUIRE(pooled(tree, 1) == row);
    color(row->getCell(0)->getTextColor(), green);
    color(row->getCell(2)->getTextColor(), red);
}

TEST_CASE("TreeTable text sources: item styles reset after pooled placeholders")
{
    Scene scene;
    auto *tree=scene.table<Tree>();
    size_t childBinds=0;

    tree->setNodeBinder([&](Row *row, Tree::NodeId id, size_t)
    {
        if(id != 1)
            ++childBinds;
        bindStyle(row, id == 21?1:id == 22?2:0);
    });
    tree->addNode(Tree::Root, 1, true);
    tree->setExpanded(1, true);
    scene.frame();
    scene.frame();
    auto *row=gweni_cast<controls::TreeTableRow>(pooled(tree, 1));

    REQUIRE(row != nullptr);
    for(int style=0; style<3; ++style)
    {
        CAPTURE(style);
        if(style != 0)
        {
            tree->resetChildren(1);
            scene.frame();
            tree->setExpanded(1, true);
            scene.frame();
        }
        REQUIRE(pooled(tree, 1) == row);
        REQUIRE(row->isPlaceholder());
        color(row->getCell(0)->getTextColor(), scene.skin.Colors.TreeTable.Placeholder);
        if(style == 1)
        {
            // The old item's source survives temporary dimming; the next
            // node's binder owns the reset, including its cell override.
            CHECK(row->getTextColorSource() == Source::Rgba);
            CHECK(row->getCell(1)->getTextColorSource() == Source::SkinRole);
        }
        const size_t before=childBinds;

        scene.hover(row);
        CHECK(childBinds == before);
        CHECK(scene.canvas.getLayoutStats().visited == 0);
        tree->addNode(1, 20+style);
        scene.frame();
        REQUIRE(pooled(tree, 1) == row);
        CHECK_FALSE(row->isPlaceholder());
        CHECK(childBinds == before+1);
        tree->setSelectedItem(1);
        scene.hover(row);
        color(row->getCell(0)->getTextColor(), style == 0?red:style == 1?
            scene.skin.Colors.Selectable.Selected:scene.skin.Colors.Label.Dark);
        color(row->getCell(1)->getTextColor(), style == 0?scene.skin.Colors.Label.Bright:
            style == 1?scene.skin.Colors.Selectable.Selected:green);
        CHECK(row->getTextColorSource() == (style == 0?Source::Rgba:
            style == 1?Source::Inherited:Source::SkinRole));
        CHECK(row->getCell(0)->getTextColorSource() == Source::Inherited);
        CHECK(row->getCell(1)->getTextColorSource() == (style == 0?Source::SkinRole:
            style == 1?Source::Inherited:Source::Rgba));
        scene.leave();
    }
}

// Skin replacement visits each owner before its Text: inherited dependent
// colours must follow once that Text receives the new skin.
TEST_CASE("Text sources: inherited row roles follow a replacement skin")
{
    test::StubRenderer renderer;
    test::StubSkin first{&renderer}, second{&renderer};
    first.Colors.Label.Highlight=Color(31, 42, 53, 194);
    second.Colors.Label.Highlight=Color(211, 172, 93, 224);
    controls::Canvas canvas{&first};
    canvas.setSize(600, 300);
    auto frame=[&] { canvas.updateCanvas(); canvas.renderCanvas(); };

    SUBCASE("DataTable cell inherits the row's role")
    {
        auto *table=canvas.newChild<controls::DataTable>();
        table->setBounds(10, 10, 420, 150);
        table->setColumnCount(2);
        auto *row=table->addRow();
        row->setCellText(0, "inherits row role");
        row->setSkinTextColor(Role::LabelHighlight);
        row->setSelected(true, false);
        frame(); frame();
        color(row->getCell(0)->getTextColor(), first.Colors.Label.Highlight);
        canvas.setSkin(&second);
        frame(); frame();
        CHECK(row->getTextColorSource() == Source::SkinRole);
        color(row->getTextColor(), second.Colors.Label.Highlight);
        color(row->getCell(0)->getTextColor(), second.Colors.Label.Highlight);
    }
    SUBCASE("Thumbnail caption inherits the cell's role")
    {
        auto *grid=canvas.newChild<controls::ThumbnailGrid>();
        grid->setBounds(10, 10, 300, 150);
        grid->setCellSize(120, 100);
        grid->setItemCount(1);
        frame(); frame();
        auto *cell=gweni_cast<controls::ThumbnailCell>(grid->cellForItem(0));
        REQUIRE(cell != nullptr);
        cell->setText("inherits cell role");
        cell->setSkinTextColor(Role::LabelHighlight);
        cell->setSelected(true, false);
        frame(); frame();
        color(cell->getLabel()->getTextColor(), first.Colors.Label.Highlight);
        canvas.setSkin(&second);
        frame(); frame();
        CHECK(cell->getTextColorSource() == Source::SkinRole);
        color(cell->getTextColor(), second.Colors.Label.Highlight);
        color(cell->getLabel()->getTextColor(), second.Colors.Label.Highlight);
    }
    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
}

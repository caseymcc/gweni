/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DataTable's display order, a mapping over its model columns. The order
 *  starts as the model's; setColumnOrder takes only a permutation, moveColumn
 *  takes a column from one display position to another, getColumnAt and
 *  getColumnPosition are inverses, and setColumnCount keeps the order of the
 *  columns it keeps with new ones at the right; no setter fires an event. The
 *  header's and every row's cells are placed left to right in that order, each
 *  model column's cell under its header cell, with the last displayed column
 *  the one that stretches. A move lays out in one update-phase pass in which
 *  only the moved columns' cells (header and body) change bounds, and the
 *  app's text stays in its model column. In source mode a move binds no row.
 *  A TreeTable's tree column is a model column: its indent and expander go
 *  with its cell. The textured DataTableRow draws its column rules at the
 *  right edges of the displayed columns but the last one. No GL context or
 *  resources are needed.
 */
#include "headlessFixture.h"

#include <gweni/controls/dataTable.h>
#include <gweni/controls/treeTable.h>
#include <gweni/inputHandler.h>
#include <gweni/skins/textured/texturedControls.h>

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace gweni;

namespace
{

//! The column rules the textured DataTableRow draws: icon kind 6, direction 1.
class RuleRecorder: public test::StubRenderer
{
public:
    void drawIcon(size_t, Rect rect, int kind, int direction, Color, int) override
    {
        if(kind == 6 && direction == 1)
            rules.push_back(rect);
    }

    std::vector<Rect> rules;
};

class TableSkin: public test::StubSkin
{
public:
    explicit TableSkin(test::StubRenderer *renderer): StubSkin(renderer), m_texturedSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        if(typeName == "DataTableRow")
            return m_texturedSkin.getControlRenderer(typeName);
        return StubSkin::getControlRenderer(typeName);
    }

private:
    skin::textured::TexturedSkin m_texturedSkin;
};

template<typename Table=controls::DataTable>
struct Scene
{
    RuleRecorder renderer;
    TableSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    Table *table=nullptr;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 400);
        table=canvas->newChild<Table>();
        table->setBounds(10, 10, 400, 200);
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

    void frame()
    {
        renderer.rules.clear();
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    controls::internal::DataTableHeaderCell *header(int column) const
    {
        return table->getHeader()->getCells().at(static_cast<size_t>(column));
    }

    static Rect canvasBounds(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        return Rect(at.x, at.y, control->getWidth(), control->getHeight());
    }
};

//! Every row's model-column cell sits under its header cell, and the header
//! cells run left to right in the display order from the body's left edge.
template<typename S>
void checkPlaced(S &scene, const std::vector<controls::DataTableRow *> &rows)
{
    controls::DataTable *table=scene.table;
    int x=S::canvasBounds(scene.header(table->getColumnAt(0))).x;

    for(int position=0; position < table->getColumnCount(); ++position)
    {
        CAPTURE(position);
        const int column=table->getColumnAt(position);
        const Rect header=S::canvasBounds(scene.header(column));

        CHECK(header.x == x);
        x+=header.w;

        for(controls::DataTableRow *row : rows)
        {
            const Rect cell=S::canvasBounds(row->getCell(column));

            CHECK(cell.x == header.x);
            CHECK(cell.w == header.w);
        }
    }
}

std::vector<int> identity(int count)
{
    std::vector<int> order;

    for(int i=0; i < count; ++i)
        order.push_back(i);
    return order;
}

}//namespace

TEST_CASE("DataTable column order: a permutation of the model columns, moved and kept by setColumnCount")
{
    Scene<> scene;
    controls::DataTable *table=scene.table;

    table->setColumnCount(4);
    CHECK(table->getColumnOrder() == identity(4));

    // anything but a permutation is ignored
    table->setColumnOrder({0, 1, 2});
    table->setColumnOrder({0, 1, 2, 2});
    table->setColumnOrder({0, 1, 2, 4});
    table->setColumnOrder({-1, 1, 2, 3});
    CHECK(table->getColumnOrder() == identity(4));

    table->setColumnOrder({2, 0, 3, 1});
    CHECK(table->getColumnOrder() == std::vector<int>{2, 0, 3, 1});
    for(int position=0; position < 4; ++position)
        CHECK(table->getColumnPosition(table->getColumnAt(position)) == position);
    CHECK(table->getColumnAt(-1) == -1);
    CHECK(table->getColumnAt(4) == -1);
    CHECK(table->getColumnPosition(4) == -1);

    // the column at position 0 (2) to position 2: the two after it shift left
    CHECK(table->moveColumn(0, 2));
    CHECK(table->getColumnOrder() == std::vector<int>{0, 3, 2, 1});
    CHECK(table->moveColumn(3, 0));
    CHECK(table->getColumnOrder() == std::vector<int>{1, 0, 3, 2});
    CHECK_FALSE(table->moveColumn(1, 1));
    CHECK_FALSE(table->moveColumn(-1, 0));
    CHECK_FALSE(table->moveColumn(0, 4));
    CHECK(table->getColumnOrder() == std::vector<int>{1, 0, 3, 2});

    // fewer columns keep the order of those left, more go to the right
    table->setColumnCount(3);
    CHECK(table->getColumnOrder() == std::vector<int>{1, 0, 2});
    table->setColumnCount(5);
    CHECK(table->getColumnOrder() == std::vector<int>{1, 0, 2, 3, 4});
    for(int position=0; position < 5; ++position)
        CHECK(table->getColumnPosition(table->getColumnAt(position)) == position);
}

TEST_CASE("DataTable column order: cells follow the order, the last displayed column stretches")
{
    Scene<> scene;
    controls::DataTable *table=scene.table;
    std::vector<controls::DataTableRow *> rows;

    table->setColumnCount(4);
    for(int c=0; c < 4; ++c)
        table->setColumnWidth(c, 50+10*c);
    for(int r=0; r < 3; ++r)
    {
        controls::DataTableRow *row=table->addRow();

        for(int c=0; c < 4; ++c)
            row->setCellText(c, "r"+std::to_string(r)+"c"+std::to_string(c));
        rows.push_back(row);
    }
    scene.frame();
    scene.frame();
    checkPlaced(scene, rows);

    const int stretched=table->getColumnLaidOutWidth(3);

    CHECK(stretched > table->getColumnWidth(3));

    table->setColumnOrder({3, 1, 0, 2});
    scene.frame();
    checkPlaced(scene, rows);
    // column 2 is the last displayed now: it takes the spare room
    CHECK(table->getColumnLaidOutWidth(3) == table->getColumnWidth(3));
    CHECK(table->getColumnLaidOutWidth(2) == table->getColumnWidth(2)+stretched-table->getColumnWidth(3));
    // the text stays in its model column
    for(int r=0; r < 3; ++r)
        for(int c=0; c < 4; ++c)
            CHECK(rows[r]->getCellText(c) == "r"+std::to_string(r)+"c"+std::to_string(c));
}

TEST_CASE("DataTable column order: a move lays out in one pass and moves only the moved columns' cells")
{
    Scene<> scene;
    controls::DataTable *table=scene.table;
    std::vector<controls::DataTableRow *> rows;

    table->setColumnCount(4);
    table->setLastColumnStretch(false);
    for(int c=0; c < 4; ++c)
        table->setColumnWidth(c, 60);
    for(int r=0; r < 3; ++r)
        rows.push_back(table->addRow());
    scene.frame();
    scene.frame();

    std::map<controls::Base *, Rect> before;

    for(int c=0; c < 4; ++c)
    {
        before[scene.header(c)]=scene.header(c)->getBounds();
        for(controls::DataTableRow *row : rows)
            before[row->getCell(c)]=row->getCell(c)->getBounds();
    }

    // columns 0 and 1 swap places; 2 and 3 stay
    CHECK(table->moveColumn(0, 1));
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(scene.canvas->getLayoutStats().renderLayout);
    checkPlaced(scene, rows);

    for(auto &&entry : before)
    {
        controls::Base *cell=entry.first;
        const bool moved=(cell == scene.header(0) || cell == scene.header(1));
        bool movedCell=moved;

        for(controls::DataTableRow *row : rows)
            movedCell=movedCell || cell == row->getCell(0) || cell == row->getCell(1);

        CAPTURE(movedCell);
        CHECK((cell->getBounds() == entry.second) == !movedCell);
    }

    // a settled frame lays nothing out
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 0);
}

TEST_CASE("DataTable column order: in source mode a move binds no row")
{
    Scene<> scene;
    controls::DataTable *table=scene.table;
    int binds=0;

    table->setColumnCount(3);
    table->setRowHeight(20);
    table->setRowBinder([&binds](controls::DataTableRow *row, size_t item)
        {
            ++binds;
            for(int c=0; c < 3; ++c)
                row->setCellText(c, std::to_string(item)+":"+std::to_string(c));
        });
    table->setItemCount(1000);
    scene.frame();
    scene.frame();
    REQUIRE(binds > 0);

    std::vector<controls::DataTableRow *> rows;

    for(controls::Base *control : table->getVirtualBody()->getRows())
    {
        auto *row=gweni_cast<controls::DataTableRow>(control);

        if(row && !row->hidden())
            rows.push_back(row);
    }
    REQUIRE(!rows.empty());
    binds=0;

    table->setColumnOrder({2, 0, 1});
    scene.frame();
    CHECK(binds == 0);
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    checkPlaced(scene, rows);
    for(controls::DataTableRow *row : rows)
    {
        const size_t item=table->itemForRow(row);

        for(int c=0; c < 3; ++c)
            CHECK(row->getCellText(c) == std::to_string(item)+":"+std::to_string(c));
    }
}

TEST_CASE("TreeTable column order: the tree column's indent and expander go with its cell")
{
    Scene<controls::TreeTable> scene;
    controls::TreeTable *table=scene.table;

    table->setColumnCount(3);
    table->setRowHeight(20);
    table->setNodeBinder([](controls::DataTableRow *row, controls::TreeTable::NodeId id, size_t)
        {
            row->setCellText(0, "node "+std::to_string(id));
        });
    table->addNode(controls::TreeTable::Root, 1);
    table->addNode(1, 2);
    table->setExpanded(1, true);
    scene.frame();
    scene.frame();

    table->setColumnOrder({1, 2, 0});
    scene.frame();

    for(size_t item=0; item < 2; ++item)
    {
        CAPTURE(item);
        auto *row=gweni_cast<controls::TreeTableRow>(table->rowForItem(item));

        REQUIRE(row != nullptr);
        const Rect cell=row->getCell(0)->getBounds();

        // the tree cell, column 0, is displayed last now
        CHECK(cell.x == table->getColumnLaidOutWidth(1)+table->getColumnLaidOutWidth(2));
        CHECK(row->getCell(0)->getPadding().left
            == controls::DataTableRow::CellPaddingX+int(row->getDepth()+1)*controls::TreeTable::Indent);
        CHECK(row->getExpander()->getX() == cell.x+controls::DataTableRow::CellPaddingX
            +int(row->getDepth())*controls::TreeTable::Indent);
    }
}

TEST_CASE("DataTable column order: the textured row draws its rules at the displayed columns' edges")
{
    Scene<> scene;
    controls::DataTable *table=scene.table;

    table->setColumnCount(3);
    table->setBorders(controls::DataTableBorders::Columns);
    table->setColumnWidth(0, 50);
    table->setColumnWidth(1, 70);
    table->setColumnWidth(2, 90);
    controls::DataTableRow *row=table->addRow();
    scene.frame();
    scene.frame();

    table->setColumnOrder({2, 0, 1});
    scene.frame();

    // a rule's quad is 3 wide, centred on the cell's last column of pixels,
    // in the row's render bounds; the displayed columns 2 and 0 end at 90 and
    // 140 past the row's padding, and the last one, 1, has none
    const int origin=row->getRenderBounds().x+row->getPadding().left;
    std::set<int> edges;

    for(const Rect &rule : scene.renderer.rules)
        edges.insert(rule.x+2-origin);
    CHECK(edges == std::set<int>{90, 140});
    CHECK(scene.renderer.rules.size() == 2);
}

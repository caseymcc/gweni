/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DataTable's column drag (setColumnsReorderable), driven through the input
 *  handler on a real Canvas with the textured renderers of the table's parts.
 *  A press on a header cell moved past the drag threshold drags its column: the
 *  drop indicator shows at the gap the cursor is nearest, a frame that changes
 *  the gap writes the indicator's slot alone and one that keeps it writes
 *  nothing; the release moves the column to the gap (moveColumn), fires
 *  onColumnMoved once with (from, to) and the model column, sorts nothing, and
 *  lays out in one update-phase pass that writes no slot but the moved header
 *  cells' (with their grips) and that of the cell the hover goes to under the
 *  resting mouse; a drop over a body row works as over the header. Escape mid-drag
 *  moves nothing, fires nothing and hides the indicator, and the release after
 *  it sorts nothing; a release off the table cancels too. A drop where the
 *  column is moves and fires nothing. A drag from a cell's grip still resizes
 *  its column and starts no column drag, and with reordering off a dragged
 *  cell moves no column. No GL context or resources are needed.
 */
#include "headlessFixture.h"

#include <gweni/controls/dataTable.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedControls.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace gweni;

namespace
{

class TableSkin: public test::StubSkin
{
public:
    explicit TableSkin(test::StubRenderer *renderer): StubSkin(renderer), m_texturedSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        static const std::set<std::string> names={"DataTable", "DataTableHeader",
            "DataTableHeaderCell", "DataTableColumnGrip", "DataTableRow", "DropIndicator"};

        if(names.count(typeName))
            return m_texturedSkin.getControlRenderer(typeName);
        return StubSkin::getControlRenderer(typeName);
    }

private:
    skin::textured::TexturedSkin m_texturedSkin;
};

struct Counter: public event::Handler
{
    void count(event::Info info)
    {
        ++calls;
        point=info.point;
        integer=info.integer;
    }

    int calls=0;
    Point point;
    size_t integer=0;
};

struct Scene
{
    test::StubRenderer renderer;
    TableSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::DataTable *table=nullptr;
    float clock=0.0f;

    static float nextClock()
    {
        static float start=0.0f;

        start+=1000.0f;
        return start;
    }

    Scene()
    {
        clock=nextClock();
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 400);
        table=canvas->newChild<controls::DataTable>();
        table->setBounds(10, 10, 500, 200);
        table->setColumnCount(4);
        table->setLastColumnStretch(false);
        for(int c=0; c < 4; ++c)
        {
            table->setColumnWidth(c, 80);
            table->setColumnCaption(c, "Column "+std::to_string(c));
        }
        for(int r=0; r < 3; ++r)
        {
            controls::DataTableRow *row=table->addRow();

            for(int c=0; c < 4; ++c)
                row->setCellText(c, "r"+std::to_string(r)+"c"+std::to_string(c));
        }
        table->setColumnsReorderable(true);
        frame();
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        draganddrop::cancel();
        draganddrop::takeCancelledRelease(canvas, false);
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    controls::internal::DataTableHeaderCell *cell(int column) const
    {
        return table->getHeader()->getCells().at(static_cast<size_t>(column));
    }

    static Point centre(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        return Point(at.x+control->getWidth()/2, at.y+control->getHeight()/2);
    }

    void moveTo(Point at)
    {
        canvas->inputMouseMoved(at.x, at.y, 0, 0);
    }

    //! Presses on the point, a second after the last press.
    void press(Point at)
    {
        clock+=1.0f;
        moveTo(at);
        input::onMouseClicked(canvas, 0, true);
    }

    void release()
    {
        input::onMouseClicked(canvas, 0, false);
    }

    //! The primitive ids the control's subtree holds.
    static std::set<size_t> ids(controls::Base *control)
    {
        std::vector<size_t> primitives, texts;
        std::vector<controls::Base *> stack{control};

        while(!stack.empty())
        {
            controls::Base *at=stack.back();

            stack.pop_back();
            if(const skin::Control *skinControl=at->getSkinControl())
                skinControl->appendIds(primitives, texts);
            for(controls::Base *child : at->getActualChildren())
                stack.push_back(child);
        }
        return std::set<size_t>(primitives.begin(), primitives.end());
    }

    std::set<size_t> written() const
    {
        const std::vector<size_t> &list=renderer.writtenPrimitiveIds();

        return std::set<size_t>(list.begin(), list.end());
    }
};

std::vector<int> order(const controls::DataTable *table)
{
    return table->getColumnOrder();
}

}//namespace

TEST_CASE("DataTable column drag: a cell dragged to a gap moves its column and fires onColumnMoved once")
{
    Scene scene;
    controls::DataTable *table=scene.table;
    Counter moved, sorts;

    table->onColumnMoved.add(&moved, &Counter::count);
    table->onSortChanged.add(&sorts, &Counter::count);

    controls::internal::DropIndicator *indicator=table->getColumnDropIndicator();

    REQUIRE(indicator != nullptr);
    CHECK(indicator->hidden());

    const Point start=Scene::centre(scene.cell(0));

    scene.press(start);
    scene.moveTo(Point(start.x+10, start.y));
    CHECK(draganddrop::isDragging());
    CHECK(table->getHeader()->getDraggedColumn() == 0);
    scene.frame();

    // past column 2's middle: the gap after it, at column 3's left edge
    const Point overThree(scene.cell(3)->localPosToCanvas().x+10, start.y);

    scene.moveTo(overThree);
    CHECK(table->getColumnDropGap() == 3);
    scene.frame();
    CHECK_FALSE(indicator->hidden());
    CHECK(indicator->getX()+indicator->getWidth()/2 == scene.cell(3)->getX());

    // a move that keeps the gap writes nothing
    scene.moveTo(Point(overThree.x+2, overThree.y));
    scene.frame();
    CHECK(scene.written().empty());

    // a new gap writes the indicator's slot alone
    scene.moveTo(Point(Scene::centre(scene.cell(2)).x+5, start.y));
    CHECK(table->getColumnDropGap() == 3);
    scene.moveTo(Point(Scene::centre(scene.cell(2)).x-5, start.y));
    CHECK(table->getColumnDropGap() == 2);
    scene.frame();
    {
        const std::set<size_t> written=scene.written();
        const std::set<size_t> mine=Scene::ids(indicator);

        CHECK_FALSE(written.empty());
        CHECK(std::includes(mine.begin(), mine.end(), written.begin(), written.end()));
    }

    // back over the gap after column 2, and let go
    scene.moveTo(overThree);
    scene.frame();

    std::set<size_t> movedIds=Scene::ids(scene.cell(0));
    const std::set<size_t> one=Scene::ids(scene.cell(1));
    const std::set<size_t> two=Scene::ids(scene.cell(2));
    const std::set<size_t> mine=Scene::ids(indicator);

    movedIds.insert(one.begin(), one.end());
    movedIds.insert(two.begin(), two.end());
    movedIds.insert(mine.begin(), mine.end());

    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(order(table) == std::vector<int>{1, 2, 0, 3});
    CHECK(moved.calls == 1);
    CHECK(moved.point.x == 0);
    CHECK(moved.point.y == 2);
    CHECK(moved.integer == 0);
    CHECK(sorts.calls == 0);
    CHECK(table->getSortColumn() == -1);

    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(scene.canvas->getLayoutStats().renderLayout);
    CHECK(indicator->hidden());
    // the hover, left where it was while the drag lasted, goes to the cell
    // under the resting mouse (column 3, which did not move)
    REQUIRE(HoveredControl == scene.cell(3));
    {
        const std::set<size_t> hovered=Scene::ids(scene.cell(3));

        movedIds.insert(hovered.begin(), hovered.end());
    }
    CHECK(table->getColumnDropGap() == -1);
    {
        const std::set<size_t> written=scene.written();

        CHECK_FALSE(written.empty());
        CHECK(std::includes(movedIds.begin(), movedIds.end(), written.begin(), written.end()));
    }
    // the cells are at their new places, column 3's where it was
    CHECK(scene.cell(1)->getX() == 0);
    CHECK(scene.cell(2)->getX() == 80);
    CHECK(scene.cell(0)->getX() == 160);
    CHECK(scene.cell(3)->getX() == 240);
    CHECK(table->getRow(0)->getCell(0)->getX() == 160);

    scene.frame();
    CHECK(scene.written().empty());
    CHECK(scene.canvas->getLayoutStats().passes == 0);
}

TEST_CASE("DataTable column drag: a drop over a body row moves the column as over the header")
{
    Scene scene;
    controls::DataTable *table=scene.table;
    Counter moved;

    table->onColumnMoved.add(&moved, &Counter::count);

    const Point start=Scene::centre(scene.cell(3));
    const Point row=Scene::centre(table->getRow(1)->getCell(0));

    scene.press(start);
    scene.moveTo(Point(start.x-10, start.y));
    scene.moveTo(Point(row.x-20, row.y));
    CHECK(table->getColumnDropGap() == 0);
    scene.release();
    scene.frame();
    CHECK(order(table) == std::vector<int>{3, 0, 1, 2});
    CHECK(moved.calls == 1);
    CHECK(moved.point.x == 3);
    CHECK(moved.point.y == 0);
    CHECK(moved.integer == 3);
}

TEST_CASE("DataTable column drag: Escape or a release off the table cancels, a drop in place does nothing")
{
    Scene scene;
    controls::DataTable *table=scene.table;
    Counter moved, sorts;

    table->onColumnMoved.add(&moved, &Counter::count);
    table->onSortChanged.add(&sorts, &Counter::count);

    const Point start=Scene::centre(scene.cell(1));

    SUBCASE("Escape")
    {
        scene.press(start);
        scene.moveTo(Point(start.x+10, start.y));
        scene.moveTo(Scene::centre(scene.cell(3)));
        scene.frame();
        CHECK_FALSE(table->getColumnDropIndicator()->hidden());

        input::onKeyEvent(scene.canvas, keys::Escape, true);
        input::onKeyEvent(scene.canvas, keys::Escape, false);
        CHECK_FALSE(draganddrop::isDragging());
        scene.frame();
        CHECK(table->getColumnDropIndicator()->hidden());
        CHECK(table->getColumnDropGap() == -1);

        // the release goes nowhere: no sort click
        scene.release();
        scene.frame();
    }

    SUBCASE("a release off the table")
    {
        scene.press(start);
        scene.moveTo(Point(start.x+10, start.y));
        scene.moveTo(Point(560, 380));
        scene.frame();
        CHECK(table->getColumnDropIndicator()->hidden());
        scene.release();
        scene.frame();
    }

    SUBCASE("a drop where it is")
    {
        scene.press(start);
        scene.moveTo(Point(start.x+10, start.y));
        scene.moveTo(Point(start.x+30, start.y));
        CHECK(table->getColumnDropGap() == 2);
        scene.release();
        scene.frame();
    }

    CHECK(order(table) == std::vector<int>{0, 1, 2, 3});
    CHECK(moved.calls == 0);
    CHECK(sorts.calls == 0);
}

TEST_CASE("DataTable column drag: the grip still resizes, and with reordering off a cell drags nothing")
{
    Scene scene;
    controls::DataTable *table=scene.table;
    Counter moved;

    table->onColumnMoved.add(&moved, &Counter::count);

    SUBCASE("the grip")
    {
        const Point grip=Scene::centre(scene.cell(1)->getGrip());

        scene.press(grip);
        scene.moveTo(Point(grip.x+10, grip.y));
        scene.moveTo(Point(grip.x+30, grip.y));
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(table->getColumnDropIndicator()->hidden());
        scene.release();
        scene.frame();
        CHECK(table->getColumnWidth(1) == 110);
    }

    SUBCASE("reordering off")
    {
        table->setColumnsReorderable(false);

        const Point start=Scene::centre(scene.cell(0));

        scene.press(start);
        scene.moveTo(Point(start.x+10, start.y));
        scene.moveTo(Scene::centre(scene.cell(3)));
        CHECK_FALSE(draganddrop::isDragging());
        scene.release();
        scene.frame();
    }

    CHECK(order(table) == std::vector<int>{0, 1, 2, 3});
    CHECK(moved.calls == 0);
}

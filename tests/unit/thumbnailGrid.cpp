/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  ThumbnailGrid on a real Canvas with the StubSkin: the columns are as many
 *  cells as fit the inner panel's width with the gap between and around
 *  them, and the pool is (ceil(viewport/pitch)+1) x columns cells whatever
 *  the item count, so 1 000 and 100 000 items take the same controls and
 *  ids. Every item in a row the viewport shows any of is shown by exactly one
 *  cell, bound to it and placed at left+column*(cellWidth+gap),
 *  gap+row*pitch-offset, left centring the columns in the width; no other
 *  cell shows. A one-row scroll binds exactly
 *  that row's cells; a scroll back binds them again; the wheel moves a row a
 *  notch. A resize that changes the column count keeps the top row's first
 *  item in the top row, binds only the cells whose item changed and lays
 *  out in one pass; scrollToItem puts the item's row in view, and for an
 *  item already in view lays nothing out; a shrinking
 *  count keeps the view valid; deleting the grid gives every id back. Every
 *  frame lays out in one pass with no request.
 */
#include "headlessFixture.h"

#include <gweni/controls/thumbnailGrid.h>
#include <gweni/controls/label.h>
#include <gweni/inputHandler.h>
#include <gweni/primitiveIds.h>

#include <doctest/doctest.h>

#include <map>
#include <set>
#include <vector>

using namespace gweni;

namespace
{

constexpr int CellW=100;
constexpr int CellH=80;
constexpr int Gap=8;
constexpr int Pitch=CellH+Gap;

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::ThumbnailGrid *grid=nullptr;

    std::vector<std::pair<controls::Base *, size_t>> binds;
    std::map<controls::Base *, size_t> boundTo;

    int requests=0;
    int maxPasses=0;
    bool renderLayout=false;

    explicit Scene(size_t count, int width=460, int height=300)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(1000, 800);

        grid=canvas->newChild<controls::ThumbnailGrid>();
        grid->setPos(0, 0);
        grid->setSize(width, height);
        grid->setCellSize(CellW, CellH);
        grid->setGap(Gap);
        grid->setCellBinder([this](controls::Base *cell, size_t index)
            {
                binds.push_back({cell, index});
                boundTo[cell]=index;
                static_cast<controls::ThumbnailCell *>(cell)->setText(std::to_string(index));
            });
        grid->setItemCount(count);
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

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();

        const controls::LayoutStats &layout=canvas->getLayoutStats();

        requests+=layout.requests;
        maxPasses=std::max(maxPasses, layout.passes);
        renderLayout=renderLayout || layout.renderLayout;
    }

    void checkOnePass() const
    {
        CHECK(requests == 0);
        CHECK(maxPasses <= 1);
        CHECK(!renderLayout);
    }

    std::vector<std::pair<controls::Base *, size_t>> takeBinds()
    {
        std::vector<std::pair<controls::Base *, size_t>> taken;

        taken.swap(binds);
        return taken;
    }

    size_t expectedColumns() const
    {
        const int width=grid->getInnerPanel()->getWidth();

        return static_cast<size_t>(std::max(1, (width-Gap)/(CellW+Gap)));
    }

    size_t expectedPool() const
    {
        const int viewport=grid->getViewportHeight();

        return static_cast<size_t>((viewport+Pitch-1)/Pitch+1)*expectedColumns();
    }
};

//! Every item of every row in view is shown by one cell bound to it at its
//! place; no other cell shows, and none is far off screen.
void checkView(Scene &s)
{
    controls::ThumbnailGrid *grid=s.grid;
    const int offset=grid->getVerticalScrollOffset();
    const int viewport=grid->getViewportHeight();
    const size_t count=grid->getItemCount();
    const size_t columns=s.expectedColumns();

    REQUIRE(viewport > 0);
    REQUIRE(grid->getColumnCount() == columns);
    CHECK(offset >= 0);
    CHECK(offset <= grid->getMaxVerticalScrollOffset());
    CHECK(grid->getVirtualContentHeight() == (count == 0?0:static_cast<int>(Gap+(count+columns-1)/columns*Pitch)));

    // the columns centred: half the spare width left of them
    const int width=grid->getInnerPanel()->getWidth();
    const int left=Gap+std::max(0, width-static_cast<int>(columns)*(CellW+Gap)-Gap)/2;
    std::set<controls::Base *> expected;

    for(size_t row=0; row*columns < count; ++row)
    {
        const int top=Gap+static_cast<int>(row)*Pitch-offset;

        if(top >= viewport)
            break;
        if(top+CellH <= 0)
            continue;

        for(size_t column=0; column < columns && row*columns+column < count; ++column)
        {
            const size_t item=row*columns+column;
            controls::Base *cell=grid->cellForItem(item);

            INFO("item ", item, " offset ", offset);
            REQUIRE(cell != nullptr);
            CHECK(!cell->hidden());
            CHECK(grid->itemForCell(cell) == item);
            CHECK(s.boundTo[cell] == item);
            CHECK(cell->getX() == left+static_cast<int>(column)*(CellW+Gap));
            CHECK(cell->getY() == top);
            CHECK(cell->getWidth() == CellW);
            CHECK(cell->getHeight() == CellH);
            CHECK(static_cast<controls::ThumbnailCell *>(cell)->getText() == std::to_string(item));
            expected.insert(cell);
        }
    }

    for(controls::Base *cell : grid->getCells())
    {
        if(!cell->hidden())
            CHECK(expected.count(cell) == 1);
    }
    CHECK(grid->getCells().size() == s.expectedPool());
}

size_t livePrimitiveIds()
{
    return primitiveIdCount()-releasedPrimitiveIdCount();
}

size_t liveTextIds()
{
    return textIdCount()-releasedTextIdCount();
}

std::set<size_t> items(const std::vector<std::pair<controls::Base *, size_t>> &binds)
{
    std::set<size_t> result;

    for(const auto &bind : binds)
        result.insert(bind.second);
    return result;
}

} // namespace

TEST_CASE("ThumbnailGrid: columns from the width, a pool of rows plus one times columns")
{
    for(size_t count : {size_t(1000), size_t(100000)})
    {
        Scene s(count);

        INFO("count ", count);
        CHECK(s.grid->getColumnCount() >= 2);
        checkView(s);
        // the rows on screen bound once
        const auto binds=s.takeBinds();
        CHECK(binds.size() == items(binds).size());
        s.checkOnePass();
    }
}

TEST_CASE("ThumbnailGrid: 1 000 and 100 000 items take the same cells and ids")
{
    // what each grid holds: the ids its deletion gives back (the canvas's
    // own stay with the canvas)
    struct Held
    {
        size_t cells, prims, texts;
    };

    auto held=[](size_t count)
    {
        Scene s(count);
        const size_t prims=livePrimitiveIds();
        const size_t texts=liveTextIds();
        Held h{s.grid->getCells().size(), 0, 0};

        delete s.grid;
        s.grid=nullptr;
        s.frame();
        h.prims=prims-livePrimitiveIds();
        h.texts=texts-liveTextIds();
        return h;
    };

    const Held small=held(1000);
    const Held large=held(100000);

    CHECK(small.cells > 0);
    CHECK(small.prims >= small.cells);
    CHECK(large.cells == small.cells);
    CHECK(large.prims == small.prims);
    CHECK(large.texts == small.texts);
}

TEST_CASE("ThumbnailGrid: a one-row scroll binds that row's cells alone")
{
    for(size_t count : {size_t(1000), size_t(100000)})
    {
        Scene s(count);
        const size_t columns=s.grid->getColumnCount();

        INFO("count ", count);
        // scroll so the top is a row boundary and the next row is wholly new
        s.grid->scrollByRows(3);
        s.frame();
        checkView(s);
        s.takeBinds();

        const size_t endBefore=[&]
        {
            size_t end=0;

            for(controls::Base *cell : s.grid->getCells())
            {
                if(!cell->hidden())
                    end=std::max(end, s.grid->itemForCell(cell)+1);
            }
            return end;
        }();

        s.grid->scrollByRows(1);
        s.frame();
        checkView(s);

        const auto binds=s.takeBinds();

        CHECK(binds.size() == columns);
        for(const auto &bind : binds)
        {
            CHECK(bind.second >= endBefore);
            CHECK(bind.second < endBefore+columns);
        }

        // back up: the row above comes back
        s.grid->scrollByRows(-1);
        s.frame();
        checkView(s);
        CHECK(s.takeBinds().size() == columns);

        // a wheel notch is a row
        const int before=s.grid->getVerticalScrollOffset();
        s.grid->onMouseWheeled(-60);
        s.frame();
        CHECK(s.grid->getVerticalScrollOffset() == before+Pitch);
        checkView(s);
        CHECK(s.takeBinds().size() == columns);

        // a settled frame binds nothing
        s.frame();
        CHECK(s.takeBinds().empty());
        s.checkOnePass();
    }
}

TEST_CASE("ThumbnailGrid: a resize that changes the column count keeps the top item, in one pass")
{
    Scene s(1000);
    const size_t columns=s.grid->getColumnCount();

    s.grid->scrollToItem(200);
    s.frame();
    checkView(s);

    const size_t top=s.grid->firstVisibleItem();
    const int intoRow=s.grid->getVerticalScrollOffset()%Pitch;

    s.takeBinds();

    // wider: one more column
    s.grid->setWidth(s.grid->getWidth()+CellW+Gap);
    s.frame();
    REQUIRE(s.grid->getColumnCount() == columns+1);
    checkView(s);

    // the old top item is in the new top row, as far into it as before
    const size_t newTop=s.grid->firstVisibleItem();
    CHECK(newTop <= top);
    CHECK(top < newTop+columns+1);
    CHECK(s.grid->getVerticalScrollOffset()%Pitch == intoRow);

    // only cells that took another item are bound, each once
    for(const auto &bind : s.takeBinds())
        CHECK(s.boundTo[bind.first] == bind.second);

    // and back
    s.grid->setWidth(s.grid->getWidth()-CellW-Gap);
    s.frame();
    REQUIRE(s.grid->getColumnCount() == columns);
    checkView(s);
    s.checkOnePass();
}

TEST_CASE("ThumbnailGrid: scrollToItem of an item in view lays nothing out")
{
    Scene s(1000);
    const int offset=s.grid->getVerticalScrollOffset();

    s.grid->scrollToItem(1);
    CHECK(!s.grid->layoutDirty());
    s.frame();
    CHECK(s.canvas->getLayoutStats().passes == 0);
    CHECK(s.grid->getVerticalScrollOffset() == offset);

    // one out of view still scrolls
    s.grid->scrollToItem(500);
    s.frame();
    CHECK(s.grid->cellForItem(500) != nullptr);
}

TEST_CASE("ThumbnailGrid: scrollToItem, a shrinking count and an empty grid")
{
    Scene s(100000);

    s.grid->scrollToItem(99999);
    s.frame();
    checkView(s);
    CHECK(s.grid->cellForItem(99999) != nullptr);
    // the last row and its gap below at the viewport's bottom
    CHECK(s.grid->getVerticalScrollOffset() == s.grid->getMaxVerticalScrollOffset());

    s.grid->setItemCount(10);
    s.frame();
    checkView(s);
    CHECK(s.grid->getVerticalScrollOffset() == 0);

    s.grid->setItemCount(0);
    s.frame();
    checkView(s);
    for(controls::Base *cell : s.grid->getCells())
        CHECK(cell->hidden());
    s.checkOnePass();
}

TEST_CASE("ThumbnailGrid: a pressed cell fires onItemPressed with its item")
{
    Scene s(1000);
    size_t pressed=controls::ThumbnailGrid::NoItem;

    struct Handler: event::Handler
    {
        size_t *pressed=nullptr;
        void onPressed(event::Info info) { *pressed=static_cast<size_t>(info.integer); }
    } handler;

    handler.pressed=&pressed;
    s.grid->onItemPressed.add(&handler, &Handler::onPressed);

    controls::Base *cell=s.grid->cellForItem(5);

    REQUIRE(cell != nullptr);
    static_cast<controls::ThumbnailCell *>(cell)->onPress(event::Info(cell));
    CHECK(pressed == 5);
    // the item is selected, in the grid's set, and the cell drawn from it
    CHECK(s.grid->isItemSelected(5));
    CHECK(static_cast<controls::ThumbnailCell *>(cell)->isSelected());
}

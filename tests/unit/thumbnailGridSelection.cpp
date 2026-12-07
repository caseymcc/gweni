/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  ThumbnailGrid's selection on a real Canvas with the StubSkin, driven
 *  through the GLFW translator, in row-major item order. A click selects and
 *  focuses the grid, Ctrl+click toggles, Shift+click selects the range from
 *  the anchor in item order (across rows) and Ctrl+Shift+click adds it, each
 *  user change firing onSelectionChange once, and every shown cell is drawn
 *  selected exactly when its item is in the set. The keys move in 2D: Left
 *  and Right an item, Up and Down a row in the same column, Down from above
 *  a short last row onto its last item (and PageDown from rows above it, in
 *  a column that row lacks), PageUp and PageDown the rows the
 *  viewport shows whole, Home and End the ends, Shift extending, the focus
 *  scrolled into view. Ctrl+A selects every item in Multiple. Return on the
 *  focused grid and a double-click on a cell fire onItemActivated with the
 *  item. A selected item keeps its look when it scrolls away and back, and
 *  the cell that took it meanwhile shows another item unselected; with index
 *  keys a shrinking count drops the keys past it.
 */
#include "headlessFixture.h"

#include <gweni/controls/thumbnailGrid.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <set>
#include <vector>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::ThumbnailGrid *grid=nullptr;
    input::GLFW3 glfw;
    float clock=10.0f;

    std::vector<size_t> changes;
    std::vector<size_t> activations;

    struct Handler: event::Handler
    {
        Scene *scene=nullptr;
        void changed(event::Info info) { scene->changes.push_back(static_cast<size_t>(info.integer)); }
        void activated(event::Info info) { scene->activations.push_back(static_cast<size_t>(info.integer)); }
    } handler;

    explicit Scene(size_t count, bool multiple=true)
    {
        platform::setTimeSource([this]() { return clock; });
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(800, 600);
        glfw.initialize(canvas);

        grid=canvas->newChild<controls::ThumbnailGrid>();
        grid->setBounds(10, 10, 460, 300);
        grid->setCellSize(100, 80);
        grid->setGap(8);
        grid->setItemCount(count);
        if(multiple)
            grid->setSelectionMode(controls::SelectionMode::Multiple);
        handler.scene=this;
        grid->onSelectionChange.add(&handler, &Handler::changed);
        grid->onItemActivated.add(&handler, &Handler::activated);
        frame();
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        glfw.processFocus(false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        input::resetPointerState();
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void glfwKey(int key, int action, int mods)
    {
        glfw.processKeyEvent(input::GLFW3::KeyEvent{key, 0, action, mods});
    }

    void holdMods(int mods, bool down)
    {
        const bool ctrl=(mods & GLFW_MOD_CONTROL) != 0;
        const bool shiftKey=(mods & GLFW_MOD_SHIFT) != 0;

        if(down)
        {
            if(ctrl)
                glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, GLFW_MOD_CONTROL);
            if(shiftKey)
                glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, mods);
            return;
        }
        if(shiftKey)
            glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE, ctrl?GLFW_MOD_CONTROL:0);
        if(ctrl)
            glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, 0);
    }

    //! A key's press and release, then a frame.
    void key(int key, int mods=0)
    {
        holdMods(mods, true);
        glfwKey(key, GLFW_PRESS, mods);
        glfwKey(key, GLFW_RELEASE, mods);
        holdMods(mods, false);
        frame();
    }

    Point centreOf(size_t item)
    {
        controls::Base *cell=grid->cellForItem(item);

        REQUIRE(cell != nullptr);

        const Point at=cell->localPosToCanvas();

        return Point(at.x+cell->getWidth()/2, at.y+cell->getHeight()/2);
    }

    //! A whole left click on the cell showing the item, then a frame.
    void click(size_t item, int mods=0)
    {
        clock+=1.0f;

        const Point at=centreOf(item);

        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        holdMods(mods, true);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        holdMods(mods, false);
        frame();
    }

    void doubleClick(size_t item)
    {
        clock+=1.0f;

        const Point at=centreOf(item);

        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        for(int i=0; i < 2; ++i)
        {
            canvas->inputMouseButton(0, true);
            canvas->inputMouseButton(0, false);
        }
        frame();
    }

    std::set<uint64_t> selected() const
    {
        return std::set<uint64_t>(grid->getSelectedKeys().begin(), grid->getSelectedKeys().end());
    }

    //! Every shown cell is drawn selected exactly when its item is selected.
    void checkLooks()
    {
        for(controls::Base *cell : grid->getCells())
        {
            if(cell->hidden())
                continue;

            const size_t item=grid->itemForCell(cell);

            INFO("item ", item);
            CHECK(static_cast<controls::ThumbnailCell *>(cell)->isSelected() == grid->isItemSelected(item));
        }
    }
};

std::set<uint64_t> range(uint64_t from, uint64_t to)
{
    std::set<uint64_t> keys;

    for(uint64_t key=from; key <= to; ++key)
        keys.insert(key);
    return keys;
}

} // namespace

TEST_CASE("ThumbnailGrid selection: clicks select, Ctrl toggles, Shift selects the row-major range")
{
    Scene s(1000);
    const size_t columns=s.grid->getColumnCount();

    REQUIRE(columns >= 3);

    s.click(2);
    CHECK(s.selected() == std::set<uint64_t>{2});
    CHECK(KeyboardFocus == s.grid);
    CHECK(s.changes == std::vector<size_t>{2});
    s.checkLooks();

    s.click(columns+1, GLFW_MOD_CONTROL);
    CHECK(s.selected() == std::set<uint64_t>{2, columns+1});
    s.click(2, GLFW_MOD_CONTROL);
    CHECK(s.selected() == std::set<uint64_t>{columns+1});
    s.checkLooks();

    // across a row's end, in item order
    s.click(1);
    s.click(columns+2, GLFW_MOD_SHIFT);
    CHECK(s.selected() == range(1, columns+2));
    s.click(2*columns, GLFW_MOD_CONTROL|GLFW_MOD_SHIFT);
    CHECK(s.selected() == range(1, 2*columns));
    s.checkLooks();
    // one event per change: the plain click again changes nothing
    const size_t events=s.changes.size();

    CHECK(events == 6);
    s.click(5);
    s.click(5);
    CHECK(s.changes.size() == events+1);
}

TEST_CASE("ThumbnailGrid selection: the keys move in 2D")
{
    Scene s(1000);
    const size_t c=s.grid->getColumnCount();
    const size_t pageRows=static_cast<size_t>(s.grid->getViewportHeight()/s.grid->getRowPitch());

    REQUIRE(c >= 3);
    REQUIRE(pageRows >= 1);

    s.click(c+1);
    s.key(GLFW_KEY_RIGHT);
    CHECK(s.grid->getFocusedItem() == c+2);
    s.key(GLFW_KEY_DOWN);
    CHECK(s.grid->getFocusedItem() == 2*c+2);
    s.key(GLFW_KEY_UP);
    s.key(GLFW_KEY_UP);
    CHECK(s.grid->getFocusedItem() == 2);
    // the top row: Up stays
    s.key(GLFW_KEY_UP);
    CHECK(s.grid->getFocusedItem() == 2);
    s.key(GLFW_KEY_LEFT);
    s.key(GLFW_KEY_LEFT);
    s.key(GLFW_KEY_LEFT);
    CHECK(s.grid->getFocusedItem() == 0);
    CHECK(s.selected() == std::set<uint64_t>{0});

    s.key(GLFW_KEY_PAGE_DOWN);
    CHECK(s.grid->getFocusedItem() == pageRows*c);
    s.key(GLFW_KEY_PAGE_UP);
    CHECK(s.grid->getFocusedItem() == 0);

    // End scrolls the last item into view, Home the first
    s.key(GLFW_KEY_END);
    CHECK(s.grid->getFocusedItem() == 999);
    CHECK(s.grid->cellForItem(999) != nullptr);
    CHECK(s.grid->getVerticalScrollOffset() > 0);
    s.key(GLFW_KEY_HOME);
    CHECK(s.grid->getFocusedItem() == 0);
    CHECK(s.grid->getVerticalScrollOffset() == 0);

    // Shift extends from the anchor
    s.key(GLFW_KEY_DOWN, GLFW_MOD_SHIFT);
    CHECK(s.selected() == range(0, c));
    s.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT);
    CHECK(s.selected() == range(0, c+1));
    s.checkLooks();
}

TEST_CASE("ThumbnailGrid selection: Down above a short last row goes to its last item")
{
    Scene s(10);
    const size_t c=s.grid->getColumnCount();

    REQUIRE(c == 4);
    // items 0..9: the last row holds 8 and 9
    s.click(6);
    s.key(GLFW_KEY_DOWN);
    CHECK(s.grid->getFocusedItem() == 9);
    s.key(GLFW_KEY_DOWN);
    CHECK(s.grid->getFocusedItem() == 9);
    s.key(GLFW_KEY_RIGHT);
    CHECK(s.grid->getFocusedItem() == 9);
    s.click(5);
    s.key(GLFW_KEY_DOWN);
    CHECK(s.grid->getFocusedItem() == 9);
    s.click(4);
    s.key(GLFW_KEY_PAGE_DOWN);
    CHECK(s.grid->getFocusedItem() == 8);
}

TEST_CASE("ThumbnailGrid selection: PageDown into a short last row from a column it lacks")
{
    Scene s(10);
    const size_t c=s.grid->getColumnCount();
    const size_t pageRows=static_cast<size_t>(s.grid->getViewportHeight()/s.grid->getRowPitch());

    REQUIRE(c == 4);
    REQUIRE(pageRows >= 2);
    // items 0..9: the last row holds 8 and 9; from the top row's columns 2
    // and 3, two or more rows above it, PageDown lands on its last item
    s.click(2);
    s.key(GLFW_KEY_PAGE_DOWN);
    CHECK(s.grid->getFocusedItem() == 9);
    s.click(3);
    s.key(GLFW_KEY_PAGE_DOWN);
    CHECK(s.grid->getFocusedItem() == 9);
    // a column the last row has: that column of the last row
    s.click(1);
    s.key(GLFW_KEY_PAGE_DOWN);
    CHECK(s.grid->getFocusedItem() == 9);
    s.click(0);
    s.key(GLFW_KEY_PAGE_DOWN);
    CHECK(s.grid->getFocusedItem() == 8);
}

TEST_CASE("ThumbnailGrid selection: Ctrl+A, Return and a double-click")
{
    Scene s(1000);

    s.click(3);
    s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    CHECK(s.grid->getSelectedKeys().size() == 1000);
    s.checkLooks();

    s.key(GLFW_KEY_ENTER);
    CHECK(s.activations == std::vector<size_t>{3});

    s.doubleClick(6);
    CHECK(s.activations == std::vector<size_t>{3, 6});
    CHECK(s.selected() == std::set<uint64_t>{6});

    // in Single Ctrl+A selects nothing more
    Scene single(1000, false);

    single.click(3);
    single.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    CHECK(single.selected() == std::set<uint64_t>{3});
}

TEST_CASE("ThumbnailGrid selection: kept across a scroll, dropped past a shrinking count")
{
    Scene s(1000);

    s.click(2);
    controls::Base *cell=s.grid->cellForItem(2);

    s.grid->scrollByRows(20);
    s.frame();
    CHECK(s.grid->cellForItem(2) == nullptr);
    s.checkLooks();
    // the cell that showed item 2 shows another, unselected
    if(!cell->hidden())
        CHECK(!static_cast<controls::ThumbnailCell *>(cell)->isSelected());

    s.grid->scrollByRows(-20);
    s.frame();
    REQUIRE(s.grid->cellForItem(2) != nullptr);
    CHECK(static_cast<controls::ThumbnailCell *>(s.grid->cellForItem(2))->isSelected());
    s.checkLooks();

    s.grid->setSelectedKeys({2, 900});
    s.grid->setItemCount(500);
    s.frame();
    CHECK(s.selected() == std::set<uint64_t>{2});
}

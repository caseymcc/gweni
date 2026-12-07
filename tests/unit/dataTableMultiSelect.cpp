/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DataTable source mode's multi-selection (setSelectionMode(Multiple)) on a
 *  real Canvas with the StubSkin, driven through the GLFW translator: a click
 *  selects one item, Ctrl+click toggles one, Shift+click selects the range in
 *  item order from the anchor and Ctrl+Shift+click adds it; Shift with Up,
 *  Down, PageDown, Home and End extends from the anchor and a plain key moves
 *  the one selection; Ctrl+A selects every item while the table has the
 *  focus. Each user change of the set fires onSelectionChange once and marks
 *  only the pooled rows whose look changed (the same rows, at 1 000 and
 *  100 000 items), a gesture that changes nothing fires and marks nothing,
 *  and every pooled row is drawn selected exactly when its item's key is in
 *  the set, whichever row holds it: across a scroll, and across the app's
 *  sort (its own keys, setItemKeys, and rebind()). setSelection and the mode
 *  switch fire nothing; Single (the default) still selects one item for every
 *  gesture and keeps Ctrl+A off the table, and an app's own accelerator on
 *  the table fires without the table's focus, as before (only Multiple keeps
 *  the table's accelerators to its focus).
 */
#include "headlessFixture.h"

#include <gweni/controls/dataTable.h>
#include <gweni/controls/virtualList.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

using namespace gweni;

namespace
{

constexpr int RowHeight=20;

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::DataTable *table=nullptr;
    input::GLFW3 glfw;
    float clock=10.0f;
    //! The app's records shown in reverse once it "sorted" descending.
    bool reversed=false;

    explicit Scene(size_t count, bool multiple=true)
    {
        // a second apart per click, so two clicks are never a double click
        platform::setTimeSource([this]() { return clock; });
        // nothing of an earlier scene's mouse (its hover, its last click)
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 500);
        glfw.initialize(canvas);

        table=canvas->newChild<controls::DataTable>();
        table->setBounds(10, 10, 400, 300);
        table->setColumnCount(2);
        table->setRowHeight(RowHeight);
        table->setRowBinder([this](controls::DataTableRow *row, size_t item)
            {
                row->setCellText(0, "r"+std::to_string(record(item)));
            });
        table->setItemCount(count);
        // the record is the key: item i shows record(i)
        table->setItemKeys([this](size_t item) { return uint64_t(record(item)); },
            [this](uint64_t key) { return size_t(reversed?this->count()-1-key:key); });
        if(multiple)
            table->setSelectionMode(controls::SelectionMode::Multiple);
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

    size_t count() const { return table->getItemCount(); }
    size_t record(size_t item) const { return reversed?count()-1-item:item; }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void glfwKey(int key, int action, int mods)
    {
        glfw.processKeyEvent(input::GLFW3::KeyEvent{key, 0, action, mods});
    }

    //! Ctrl, then Shift, held down; let go in the reverse order.
    void holdMods(int mods, bool down)
    {
        const bool ctrl=(mods & GLFW_MOD_CONTROL) != 0;
        const bool shift=(mods & GLFW_MOD_SHIFT) != 0;

        if(down)
        {
            if(ctrl)
                glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_PRESS, GLFW_MOD_CONTROL);
            if(shift)
                glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_PRESS, mods);
            return;
        }
        if(shift)
            glfwKey(GLFW_KEY_LEFT_SHIFT, GLFW_RELEASE, ctrl?GLFW_MOD_CONTROL:0);
        if(ctrl)
            glfwKey(GLFW_KEY_LEFT_CONTROL, GLFW_RELEASE, 0);
    }

    //! A key with modifiers, no frame after it.
    void key(int key, int mods=0)
    {
        holdMods(mods, true);
        glfwKey(key, GLFW_PRESS, mods);
        glfwKey(key, GLFW_RELEASE, mods);
        holdMods(mods, false);
    }

    //! A whole left click on the row showing item, with modifiers, no frame
    //! after it.
    void click(size_t item, int mods=0)
    {
        controls::DataTableRow *row=table->rowForItem(item);

        REQUIRE(row != nullptr);
        clock+=1.0f;

        const Point at=row->localPosToCanvas();
        controls::VirtualList *list=table->getVirtualBody();

        // the row's middle is in the viewport
        REQUIRE(at.y+row->getHeight()/2 < list->localPosToCanvas().y+list->getViewportHeight());
        canvas->inputMouseMoved(at.x+row->getWidth()/2, at.y+row->getHeight()/2, 0, 0);
        holdMods(mods, true);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        holdMods(mods, false);
    }

    std::vector<controls::DataTableRow *> shownRows() const
    {
        std::vector<controls::DataTableRow *> rows;

        for(controls::Base *control : table->getVirtualBody()->getRows())
        {
            controls::DataTableRow *row=gweni_cast<controls::DataTableRow>(control);

            REQUIRE(row != nullptr);
            if(!row->hidden())
                rows.push_back(row);
        }
        return rows;
    }

    //! The records of the shown rows with a state change pending (the row
    //! or anything in it).
    std::set<size_t> markedRecords() const
    {
        std::set<size_t> marked;

        for(controls::DataTableRow *row : shownRows())
        {
            if(subtreeMarked(row))
                marked.insert(record(table->itemForRow(row)));
        }
        return marked;
    }

    static bool subtreeMarked(controls::Base *control)
    {
        if(control->getStateChange() != controls::StateChange_Nothing)
            return true;
        for(controls::Base *child : control->getActualChildren())
        {
            if(subtreeMarked(child))
                return true;
        }
        return false;
    }

    //! The record of the row the mouse is over, if any.
    std::set<size_t> hoveredRecord() const
    {
        for(controls::Base *control=HoveredControl; control; control=control->getParent())
        {
            if(controls::DataTableRow *row=gweni_cast<controls::DataTableRow>(control))
            {
                const size_t item=table->itemForRow(row);

                if(item != controls::DataTable::NoItem)
                    return {record(item)};
            }
        }
        return {};
    }

    std::set<uint64_t> selection() const
    {
        const controls::ItemSelection::Keys keys=table->getSelection();

        return std::set<uint64_t>(keys.begin(), keys.end());
    }

    //! Every shown row is drawn selected exactly when its record is.
    void checkLooks() const
    {
        const std::set<uint64_t> keys=selection();

        for(controls::DataTableRow *row : shownRows())
        {
            const size_t item=table->itemForRow(row);

            INFO("item ", item);
            CHECK(row->isSelected() == (keys.count(record(item)) == 1));
            CHECK(row->isSelected() == table->isItemSelected(item));
        }
    }
};

class Counter: public event::Handler
{
public:
    void count(event::Info info)
    {
        ++calls;
        integer=info.integer;
    }

    void listen(event::Caller &caller) { caller.add(this, &Counter::count); }

    int calls=0;
    size_t integer=0;
};

std::set<uint64_t> range(uint64_t a, uint64_t b)
{
    std::set<uint64_t> keys;

    for(uint64_t k=a; k <= b; ++k)
        keys.insert(k);
    return keys;
}

//! One script of gestures; what each one changed (the records whose rows it
//! marked, the events) goes into the trace, which is the same at any count.
std::vector<std::string> runGestures(size_t count)
{
    Scene s(count);
    controls::DataTable *table=s.table;
    Counter changes;
    std::vector<std::string> trace;

    changes.listen(table->onSelectionChange);

    std::set<uint64_t> before;
    std::set<size_t> shownBefore;
    std::set<size_t> hoverBefore;

    // what the rows show before a gesture: its marks are made before the
    // frame that may scroll
    auto ready=[&]()
    {
        before=s.selection();
        hoverBefore=s.hoveredRecord();
        shownBefore.clear();
        for(controls::DataTableRow *row : s.shownRows())
            shownBefore.insert(s.record(table->itemForRow(row)));
    };
    auto step=[&](const char *name, const std::set<uint64_t> &expected, int calls)
    {
        INFO(name);
        std::set<size_t> changed;

        for(size_t record : shownBefore)
        {
            if((before.count(record) == 1) != (expected.count(record) == 1))
                changed.insert(record);
        }
        CHECK(s.selection() == expected);

        // marked: the rows whose selection changed, and the hover's (the
        // row it left, the one it is on, which a click presses)
        std::set<size_t> hover=hoverBefore;
        std::set<size_t> allowed=changed;

        for(size_t record : s.hoveredRecord())
            hover.insert(record);
        allowed.insert(hover.begin(), hover.end());

        const std::set<size_t> marked=s.markedRecords();

        CHECK(std::includes(marked.begin(), marked.end(), changed.begin(), changed.end()));
        CHECK(std::includes(allowed.begin(), allowed.end(), marked.begin(), marked.end()));
        CHECK(changes.calls == calls);
        s.frame();
        s.checkLooks();
        // a settled frame marks nothing
        s.frame();
        CHECK(s.markedRecords().empty());
        trace.push_back(std::string(name)+" changed="+std::to_string(changed.size())
            +" marked="+std::to_string(marked.size()));
        ready();
    };

    ready();
    s.click(3);
    step("click", {3}, 1);
    CHECK(table->getSelectedItem() == 3);

    s.click(3);
    step("click again", {3}, 1);

    s.click(5, GLFW_MOD_CONTROL);
    step("ctrl+click", {3, 5}, 2);
    CHECK(table->getSelectedItem() == 5);

    s.click(3, GLFW_MOD_CONTROL);
    step("ctrl+click off", {5}, 3);
    // the focus and the anchor (3) are not selected
    CHECK(table->getSelectedItem() == controls::DataTable::NoItem);

    s.click(1);
    step("click", {1}, 4);
    s.click(6, GLFW_MOD_SHIFT);
    step("shift+click", range(1, 6), 5);
    CHECK(table->getSelectedItem() == 6);

    s.click(4, GLFW_MOD_SHIFT);
    step("shift+click back", range(1, 4), 6);

    s.click(8, GLFW_MOD_CONTROL);
    step("ctrl+click", {1, 2, 3, 4, 8}, 7);
    s.click(9, GLFW_MOD_CONTROL|GLFW_MOD_SHIFT);
    step("ctrl+shift+click", {1, 2, 3, 4, 8, 9}, 8);

    s.key(GLFW_KEY_DOWN, GLFW_MOD_SHIFT);
    step("shift+down", {8, 9, 10}, 9);
    CHECK(table->getSelectedItem() == 10);

    s.key(GLFW_KEY_UP, GLFW_MOD_SHIFT);
    step("shift+up", {8, 9}, 10);
    s.key(GLFW_KEY_UP, GLFW_MOD_SHIFT);
    step("shift+up", {8}, 11);
    s.key(GLFW_KEY_UP, GLFW_MOD_SHIFT);
    step("shift+up past the anchor", {7, 8}, 12);

    s.key(GLFW_KEY_DOWN);
    step("down", {8}, 13);

    const size_t page=table->pageRows();

    s.key(GLFW_KEY_PAGE_DOWN, GLFW_MOD_SHIFT);
    step("shift+pagedown", range(8, 8+page), 14);

    s.key(GLFW_KEY_HOME, GLFW_MOD_SHIFT);
    step("shift+home", range(0, 8), 15);

    s.key(GLFW_KEY_END, GLFW_MOD_SHIFT);
    step("shift+end", range(8, count-1), 16);
    return trace;
}

}//namespace

TEST_CASE("DataTable multi-selection: clicks, Ctrl, Shift and the keys change the set and only the rows they change")
{
    const std::vector<std::string> small=runGestures(1000);
    const std::vector<std::string> large=runGestures(100000);

    CHECK(small == large);
}

TEST_CASE("DataTable multi-selection: Ctrl+A selects every item and marks only the rows on screen")
{
    for(size_t count : {size_t(1000), size_t(100000)})
    {
        Scene s(count);
        Counter changes;

        changes.listen(s.table->onSelectionChange);
        s.click(2);
        s.frame();
        CHECK(changes.calls == 1);

        s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
        CHECK(changes.calls == 2);
        CHECK(s.selection().size() == count);

        std::set<size_t> expected;

        for(controls::DataTableRow *row : s.shownRows())
        {
            const size_t record=s.record(s.table->itemForRow(row));

            if(record != 2)
                expected.insert(record);
        }
        CHECK(s.markedRecords() == expected);
        s.frame();
        s.checkLooks();

        // again: nothing changes, no event
        s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
        CHECK(changes.calls == 2);
        CHECK(s.markedRecords().empty());

        // the last item, scrolled to, is drawn selected
        s.table->scrollToItem(count-1);
        s.frame();
        REQUIRE(s.table->rowForItem(count-1) != nullptr);
        CHECK(s.table->rowForItem(count-1)->isSelected());
        s.checkLooks();

        // without the focus, Ctrl+A is not the table's
        s.table->setSelection({7});
        KeyboardFocus=nullptr;
        s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
        CHECK(changes.calls == 2);
        CHECK(s.selection() == std::set<uint64_t>{7});
    }
}

TEST_CASE("DataTable multi-selection: the set follows the app's keys across a sort and a scroll")
{
    Scene s(1000);
    controls::DataTable *table=s.table;
    Counter changes;

    changes.listen(table->onSelectionChange);
    s.click(2);
    s.click(4, GLFW_MOD_SHIFT);
    s.click(7, GLFW_MOD_CONTROL);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{2, 3, 4, 7});
    CHECK(changes.calls == 3);

    // the app sorts descending: item i now shows record 999-i
    s.reversed=true;
    table->rebind();
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{2, 3, 4, 7});
    CHECK(changes.calls == 3);
    s.checkLooks();
    for(controls::DataTableRow *row : s.shownRows())
        CHECK(!row->isSelected());

    // the records are at the end now
    table->scrollToItem(999);
    s.frame();
    s.checkLooks();
    for(size_t record : {2, 3, 4, 7})
    {
        controls::DataTableRow *row=table->rowForItem(999-record);

        REQUIRE(row != nullptr);
        CHECK(row->isSelected());
    }
    CHECK(table->getSelectedItem() == 999-7);

    // a Shift range runs in the order shown: from the anchor (record 7,
    // item 992) up to item 990 (record 9)
    s.click(990, GLFW_MOD_SHIFT);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{7, 8, 9});
    s.checkLooks();
    CHECK(changes.calls == 4);

    // scrolled out and back, kept
    table->scrollToItem(0);
    s.frame();
    s.checkLooks();
    table->scrollToItem(999);
    s.frame();
    s.checkLooks();
    CHECK(s.selection() == std::set<uint64_t>{7, 8, 9});

    // a deleted record leaves the set, silently
    table->deselectKey(8);
    CHECK(s.selection() == std::set<uint64_t>{7, 9});
    CHECK(changes.calls == 4);
    s.frame();
    s.checkLooks();
}

TEST_CASE("DataTable multi-selection: setSelection and the mode switch fire nothing")
{
    Scene s(1000, false);
    controls::DataTable *table=s.table;
    Counter changes;

    changes.listen(table->onSelectionChange);
    s.click(4);
    CHECK(changes.calls == 1);

    table->setSelectionMode(controls::SelectionMode::Multiple);
    CHECK(s.selection() == std::set<uint64_t>{4});
    CHECK(table->getSelectedItem() == 4);
    s.frame();
    s.checkLooks();

    table->setSelection({1, 2, 6});
    CHECK(s.selection() == std::set<uint64_t>{1, 2, 6});
    // the last key is the focus
    CHECK(table->getSelectedItem() == 6);
    s.frame();
    s.checkLooks();

    // the anchor (1) is where a Shift range starts
    s.click(3, GLFW_MOD_SHIFT);
    CHECK(s.selection() == std::set<uint64_t>{1, 2, 3});
    CHECK(changes.calls == 2);

    // back to Single keeps the focus
    table->setSelectionMode(controls::SelectionMode::Single);
    CHECK(s.selection() == std::set<uint64_t>{3});
    CHECK(table->getSelectedItem() == 3);
    s.frame();
    s.checkLooks();
    CHECK(changes.calls == 2);
}

TEST_CASE("DataTable single selection: Ctrl, Shift and Ctrl+A select one item as before")
{
    Scene s(1000, false);
    controls::DataTable *table=s.table;
    Counter changes;

    changes.listen(table->onSelectionChange);
    s.click(2);
    s.click(5, GLFW_MOD_CONTROL);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{5});
    s.click(8, GLFW_MOD_SHIFT);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{8});
    CHECK(table->getSelectedItem() == 8);
    s.key(GLFW_KEY_DOWN, GLFW_MOD_SHIFT);
    CHECK(table->getSelectedItem() == 9);
    s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    CHECK(s.selection() == std::set<uint64_t>{9});
    CHECK(changes.calls == 4);
    CHECK(table->m_accelerators.empty());
    s.frame();
    s.checkLooks();
}

TEST_CASE("DataTable single selection: an app's accelerator on the table fires without its focus as before")
{
    Scene s(1000, false);
    Counter refresh;

    s.table->addAccelerator("Ctrl + R", &Counter::count, &refresh);
    s.click(2);
    KeyboardFocus=nullptr;
    s.key(GLFW_KEY_R, GLFW_MOD_CONTROL);
    CHECK(refresh.calls == 1);

    // Multiple keeps the table's accelerators (its Ctrl+A) to its focus
    s.table->setSelectionMode(controls::SelectionMode::Multiple);
    s.key(GLFW_KEY_R, GLFW_MOD_CONTROL);
    CHECK(refresh.calls == 1);
}

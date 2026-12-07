/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  VirtualList's selection on a real Canvas with the StubSkin, driven through
 *  the GLFW translator. Off (the default), a click on a default row selects
 *  nothing and fires onItemPressed alone, as before. On, in Multiple: a click
 *  selects, Ctrl+click toggles, Shift+click selects the range from the anchor
 *  and Ctrl+Shift+click adds it; Shift with Down, Up, PageDown, Home and End
 *  extends from the anchor and a plain key moves the one selection; each user
 *  change fires onSelectionChange once, marks only the pooled rows whose look
 *  changed (the same at 1 000 and 100 000 items), and every shown row is drawn
 *  selected exactly when its item's key is in the set. Ctrl+A selects every
 *  item while the list has the focus and marks only the rows on screen. The
 *  app's keys carry the set across an insert above the viewport and a scroll,
 *  deselectKey and setSelectedKeys fire nothing, and with index keys a
 *  shrinking count drops the keys past it. A factory's Selectable row is drawn
 *  from the set and selects through rowPressed(), and a binder reads
 *  isItemSelected(). Single selects one item for every gesture.
 */
#include "headlessFixture.h"

#include <gweni/controls/virtualList.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/input/glfw3.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace gweni;

namespace
{

constexpr int RowHeight=20;

//! A factory row: a Selectable that leaves its selection to the list and
//! reports its press.
class AppRow: public controls::Selectable
{
public:
    GWENI_CONTROL_INLINE(AppRow, controls::Selectable)
    {
        setKeyboardInputEnabled(false);
    }

    void onPress(event::Info info) override
    {
        Button::onPress(info);
        if(list)
            list->rowPressed(this);
    }

    void toggle() override {}

    controls::VirtualList *list=nullptr;
};

//! A factory row that keeps a Selectable's own toggle: its press flips its
//! look before the list's gesture runs.
class TogglingRow: public controls::Selectable
{
public:
    GWENI_CONTROL_INLINE(TogglingRow, controls::Selectable)
    {
        setKeyboardInputEnabled(false);
    }

    void onPress(event::Info info) override
    {
        Selectable::onPress(info);
        if(list)
            list->rowPressed(this);
    }

    controls::VirtualList *list=nullptr;
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::VirtualList *list=nullptr;
    input::GLFW3 glfw;
    float clock=10.0f;
    //! Item i shows record(i): an insert at the top shifts them by `shift`.
    size_t shift=0;
    std::map<controls::Base *, bool> boundSelected;

    explicit Scene(size_t count, bool selectable=true, bool factory=false, bool toggling=false)
    {
        platform::setTimeSource([this]() { return clock; });
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 500);
        glfw.initialize(canvas);

        list=canvas->newChild<controls::VirtualList>();
        list->setBounds(10, 10, 300, 300);
        list->setRowHeight(RowHeight);
        if(factory)
        {
            list->setRowFactory([this, toggling](controls::Base *parent) -> controls::Base *
                {
                    if(toggling)
                    {
                        TogglingRow *row=parent->newChild<TogglingRow>();

                        row->list=list;
                        return static_cast<controls::Base *>(row);
                    }

                    AppRow *row=parent->newChild<AppRow>();

                    row->list=list;
                    return static_cast<controls::Base *>(row);
                });
        }
        list->setRowBinder([this](controls::Base *row, size_t index)
            {
                boundSelected[row]=list->isItemSelected(index);
                if(controls::Button *button=gweni_cast<controls::Button>(row))
                    button->setText("item "+std::to_string(record(index)));
            });
        list->setItemCount(count);
        if(selectable)
            list->setSelectionMode(controls::SelectionMode::Multiple);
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

    size_t record(size_t index) const { return index >= shift?index-shift:1000000+index; }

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

    void key(int key, int mods=0)
    {
        holdMods(mods, true);
        glfwKey(key, GLFW_PRESS, mods);
        glfwKey(key, GLFW_RELEASE, mods);
        holdMods(mods, false);
    }

    //! A whole left click on the row showing the item, no frame after it.
    void click(size_t item, int mods=0)
    {
        controls::Base *row=list->rowForItem(item);

        REQUIRE(row != nullptr);
        clock+=1.0f;

        const Point at=row->localPosToCanvas();

        REQUIRE(at.y+row->getHeight()/2 < list->localPosToCanvas().y+list->getViewportHeight());
        canvas->inputMouseMoved(at.x+row->getWidth()/2, at.y+row->getHeight()/2, 0, 0);
        holdMods(mods, true);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        holdMods(mods, false);
    }

    std::vector<controls::Base *> shownRows() const
    {
        std::vector<controls::Base *> rows;

        for(controls::Base *row : list->getRows())
        {
            if(!row->hidden())
                rows.push_back(row);
        }
        return rows;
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

    std::set<size_t> markedItems() const
    {
        std::set<size_t> marked;

        for(controls::Base *row : shownRows())
        {
            if(subtreeMarked(row))
                marked.insert(list->itemForRow(row));
        }
        return marked;
    }

    std::set<size_t> shownItems() const
    {
        std::set<size_t> shown;

        for(controls::Base *row : shownRows())
            shown.insert(list->itemForRow(row));
        return shown;
    }

    std::set<size_t> hoveredItem() const
    {
        for(controls::Base *control=HoveredControl; control; control=control->getParent())
        {
            const size_t item=list->itemForRow(control);

            if(item != controls::VirtualList::NoItem)
                return {item};
        }
        return {};
    }

    std::set<uint64_t> selection() const
    {
        const auto &keys=list->getSelectedKeys();

        return std::set<uint64_t>(keys.begin(), keys.end());
    }

    void checkLooks() const
    {
        const std::set<uint64_t> keys=selection();

        for(controls::Base *control : shownRows())
        {
            const size_t item=list->itemForRow(control);
            controls::Selectable *row=gweni_cast<controls::Selectable>(control);

            INFO("item ", item);
            REQUIRE(row != nullptr);
            CHECK(row->isSelected() == (keys.count(list->itemKey(item)) == 1));
            CHECK(row->isSelected() == list->isItemSelected(item));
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

std::vector<std::string> runGestures(size_t count)
{
    Scene s(count);
    controls::VirtualList *list=s.list;
    Counter changes;
    std::vector<std::string> trace;
    std::set<uint64_t> before;
    std::set<size_t> shownBefore;
    std::set<size_t> hoverBefore;

    changes.listen(list->onSelectionChange);

    auto ready=[&]()
    {
        before=s.selection();
        shownBefore=s.shownItems();
        hoverBefore=s.hoveredItem();
    };
    auto step=[&](const char *name, const std::set<uint64_t> &expected, int calls)
    {
        INFO(name);
        std::set<size_t> changed;

        for(size_t item : shownBefore)
        {
            if((before.count(item) == 1) != (expected.count(item) == 1))
                changed.insert(item);
        }
        CHECK(s.selection() == expected);
        CHECK(changes.calls == calls);

        std::set<size_t> allowed=changed;

        allowed.insert(hoverBefore.begin(), hoverBefore.end());
        for(size_t item : s.hoveredItem())
            allowed.insert(item);

        const std::set<size_t> marked=s.markedItems();

        CHECK(std::includes(marked.begin(), marked.end(), changed.begin(), changed.end()));
        CHECK(std::includes(allowed.begin(), allowed.end(), marked.begin(), marked.end()));
        s.frame();
        s.checkLooks();
        s.frame();
        CHECK(s.markedItems().empty());
        trace.push_back(std::string(name)+" changed="+std::to_string(changed.size())
            +" marked="+std::to_string(marked.size())+" calls="+std::to_string(changes.calls));
        ready();
    };

    ready();
    s.click(3);
    step("click", {3}, 1);
    CHECK(list->getSelectedItem() == 3);
    CHECK(KeyboardFocus == list);

    s.click(3);
    step("click again", {3}, 1);

    s.click(5, GLFW_MOD_CONTROL);
    step("ctrl+click", {3, 5}, 2);
    s.click(3, GLFW_MOD_CONTROL);
    step("ctrl+click off", {5}, 3);
    CHECK(list->getSelectedItem() == controls::VirtualList::NoItem);

    s.click(1);
    step("click", {1}, 4);
    s.click(6, GLFW_MOD_SHIFT);
    step("shift+click", range(1, 6), 5);
    s.click(4, GLFW_MOD_SHIFT);
    step("shift+click back", range(1, 4), 6);
    s.click(8, GLFW_MOD_CONTROL);
    step("ctrl+click", {1, 2, 3, 4, 8}, 7);
    s.click(10, GLFW_MOD_CONTROL|GLFW_MOD_SHIFT);
    step("ctrl+shift+click", {1, 2, 3, 4, 8, 9, 10}, 8);

    s.key(GLFW_KEY_DOWN, GLFW_MOD_SHIFT);
    step("shift+down", range(8, 11), 9);
    s.key(GLFW_KEY_UP, GLFW_MOD_SHIFT);
    step("shift+up", range(8, 10), 10);
    s.key(GLFW_KEY_DOWN);
    step("down", {11}, 11);

    const size_t page=static_cast<size_t>(list->getViewportHeight()/RowHeight);

    s.key(GLFW_KEY_PAGE_DOWN, GLFW_MOD_SHIFT);
    step("shift+pagedown", range(11, 11+page), 12);
    s.key(GLFW_KEY_HOME, GLFW_MOD_SHIFT);
    step("shift+home", range(0, 11), 13);
    s.key(GLFW_KEY_END, GLFW_MOD_SHIFT);
    step("shift+end", range(11, count-1), 14);
    return trace;
}

}//namespace

TEST_CASE("VirtualList selection: off by default a click selects nothing and only presses")
{
    Scene s(1000, false);
    Counter presses;
    Counter changes;

    presses.listen(s.list->onItemPressed);
    changes.listen(s.list->onSelectionChange);
    s.click(3);
    s.frame();
    CHECK(presses.calls == 1);
    CHECK(presses.integer == 3);
    CHECK(changes.calls == 0);
    CHECK(s.selection().empty());
    for(controls::Base *control : s.shownRows())
        CHECK_FALSE(gweni_cast<controls::Selectable>(control)->isSelected());
    // the row, not the list, takes the focus, as before
    CHECK(KeyboardFocus != s.list);
}

TEST_CASE("VirtualList selection: clicks, Ctrl, Shift and the keys mark only the rows they change")
{
    const std::vector<std::string> small=runGestures(1000);
    const std::vector<std::string> large=runGestures(100000);

    CHECK(small == large);
}

TEST_CASE("VirtualList selection: Ctrl+A selects every item and marks only the rows on screen")
{
    for(size_t count : {size_t(1000), size_t(100000)})
    {
        Scene s(count);
        Counter changes;

        changes.listen(s.list->onSelectionChange);
        s.click(2);
        s.frame();
        s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
        CHECK(changes.calls == 2);
        CHECK(s.selection().size() == count);

        std::set<size_t> expected=s.shownItems();

        expected.erase(2);
        CHECK(s.markedItems() == expected);
        s.frame();
        s.checkLooks();

        s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
        CHECK(changes.calls == 2);

        s.list->scrollToItem(count-1);
        s.frame();
        s.checkLooks();

        // without the focus, Ctrl+A is not the list's
        s.list->setSelectedKeys({7});
        KeyboardFocus=nullptr;
        s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
        CHECK(changes.calls == 2);
        CHECK(s.selection() == std::set<uint64_t>{7});
    }
}

TEST_CASE("VirtualList selection: the app's keys carry the set across an insert above and a scroll")
{
    Scene s(1000);
    controls::VirtualList *list=s.list;
    Counter changes;

    // the record is the key
    list->setItemKeys([&s](size_t index) { return uint64_t(s.record(index)); },
        [&s](uint64_t key) { return size_t(key+s.shift); });
    changes.listen(list->onSelectionChange);
    list->scrollToItem(100);
    s.frame();
    list->setSelectedKeys({101, 102, 105});
    CHECK(changes.calls == 0);
    s.frame();
    s.checkLooks();

    // three items inserted at the top: the records move down three items
    s.shift=3;
    list->insertItems(0, 3);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{101, 102, 105});
    CHECK(list->isItemSelected(104));
    CHECK_FALSE(list->isItemSelected(101));
    s.checkLooks();

    // scrolled away and back
    list->scrollToItem(0);
    s.frame();
    s.checkLooks();
    list->scrollToItem(108);
    s.frame();
    s.checkLooks();
    REQUIRE(list->rowForItem(108) != nullptr);
    CHECK(gweni_cast<controls::Selectable>(list->rowForItem(108))->isSelected());

    CHECK(list->deselectKey(105));
    CHECK_FALSE(list->deselectKey(105));
    s.frame();
    s.checkLooks();
    CHECK(changes.calls == 0);
}

TEST_CASE("VirtualList selection: index keys past a shrunk count leave the set")
{
    Scene s(100);
    Counter changes;

    changes.listen(s.list->onSelectionChange);
    s.list->setSelectedKeys({5, 60, 90});
    s.list->setItemCount(50);
    CHECK(s.selection() == std::set<uint64_t>{5});
    CHECK(changes.calls == 1);
    s.list->setItemCount(40);
    CHECK(changes.calls == 1);
}

TEST_CASE("VirtualList selection: a factory row is drawn from the set and a binder reads it")
{
    Scene s(1000, true, true);
    Counter changes;

    changes.listen(s.list->onSelectionChange);
    REQUIRE(gweni_cast<AppRow>(s.list->rowForItem(0)) != nullptr);
    s.click(2);
    s.click(4, GLFW_MOD_SHIFT);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{2, 3, 4});
    CHECK(changes.calls == 2);
    s.checkLooks();

    // a row bound to a selected item sees it selected in the binder
    s.list->scrollToItem(300);
    s.frame();
    s.list->setSelectedKeys({300});
    s.list->refresh();
    s.frame();
    CHECK(s.boundSelected[s.list->rowForItem(300)]);
    CHECK_FALSE(s.boundSelected[s.list->rowForItem(301)]);
}

TEST_CASE("VirtualList selection: a toggling factory row clicked again stays drawn selected")
{
    Scene s(1000, true, true, true);

    REQUIRE(gweni_cast<TogglingRow>(s.list->rowForItem(0)) != nullptr);
    s.click(3);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{3});
    s.checkLooks();

    // the row's own toggle turns it off, the list's select changes nothing
    s.click(3);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{3});
    s.checkLooks();
}

TEST_CASE("VirtualList selection: index keys keep the rows drawn from the set across an insert and a removal")
{
    Scene s(1000);

    s.list->setSelectedKeys({5});
    s.frame();
    s.checkLooks();

    // index keys: the set stays {5}, so item 5 is now the one inserted before it
    s.list->insertItems(0, 1);
    s.checkLooks();
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{5});
    s.checkLooks();

    s.list->removeItems(0, 2);
    s.checkLooks();
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{5});
    s.checkLooks();
}

TEST_CASE("VirtualList selection: Single selects one item for every gesture")
{
    Scene s(1000, false);
    Counter changes;

    s.list->setSelectionMode(controls::SelectionMode::Single);
    s.frame();
    changes.listen(s.list->onSelectionChange);
    s.click(2);
    s.click(5, GLFW_MOD_CONTROL);
    s.click(8, GLFW_MOD_SHIFT);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{8});
    s.key(GLFW_KEY_DOWN, GLFW_MOD_SHIFT);
    s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    s.frame();
    CHECK(s.selection() == std::set<uint64_t>{9});
    CHECK(changes.calls == 4);
    s.checkLooks();

    // off again: nothing selected, the rows take the focus again
    s.list->setSelectable(false);
    s.frame();
    CHECK(s.selection().empty());
    for(controls::Base *control : s.shownRows())
        CHECK_FALSE(gweni_cast<controls::Selectable>(control)->isSelected());
}

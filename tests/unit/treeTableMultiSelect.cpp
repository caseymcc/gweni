/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  TreeTable's multi-selection (setSelectionMode(Multiple)), keyed by NodeId,
 *  on a real Canvas with the StubSkin, driven through the GLFW translator: a
 *  click, Ctrl+click, Shift+click and Shift+Down change the set in the shown
 *  order, each user change firing onSelectionChange once with the focus's id
 *  and marking only the rows whose look changed, the same rows at 1 000 and
 *  100 000 nodes; every pooled row is drawn selected exactly when its node is
 *  in the set. The set is kept by node across an expand, a collapse (a hidden
 *  child stays selected, with no event), an insert above the viewport, a move
 *  and a sort, and a Shift range after a sort runs in the order shown; a
 *  removed node (removeNode, resetChildren) leaves it with one event; Ctrl+A
 *  selects the shown nodes and never a placeholder row, which a click does
 *  not select either; Right and Left act on the focus; the mode switch fires
 *  nothing, seeds the set with the selected node and, back in Single, keeps
 *  the focus, hidden or not; setSelectedNode in Multiple makes the set that
 *  node alone, silently.
 */
#include "headlessFixture.h"

#include <gweni/controls/treeTable.h>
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

using Tree=controls::TreeTable;
using Id=Tree::NodeId;
constexpr Id Root=Tree::Root;

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    Tree *tree=nullptr;
    input::GLFW3 glfw;
    float clock=10.0f;
    size_t roots=0;

    //! `count` roots, ids 0..count-1; root 1 holds 5 children, ids
    //! count..count+4, collapsed.
    explicit Scene(size_t count, bool multiple=true): roots(count)
    {
        platform::setTimeSource([this]() { return clock; });
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 500);
        glfw.initialize(canvas);

        tree=canvas->newChild<Tree>();
        tree->setBounds(10, 10, 400, 300);
        tree->setColumnCount(2);
        tree->setRowHeight(20);
        tree->setNodeBinder([](controls::DataTableRow *row, Id id, size_t)
            {
                row->setCellText(0, "node "+std::to_string(id));
            });
        for(size_t i=0; i < count; ++i)
            REQUIRE(tree->addNode(Root, i) == i);
        for(size_t i=0; i < 5; ++i)
            tree->addNode(1, count+i);
        if(multiple)
            tree->setSelectionMode(controls::SelectionMode::Multiple);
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

    Id child(size_t i) const { return roots+i; }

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

    void key(int key, int mods=0)
    {
        holdMods(mods, true);
        glfwKey(key, GLFW_PRESS, mods);
        glfwKey(key, GLFW_RELEASE, mods);
        holdMods(mods, false);
    }

    //! A whole left click on the row showing the node (or the item), no
    //! frame after it.
    void clickItem(size_t item, int mods=0)
    {
        controls::DataTableRow *row=tree->rowForItem(item);

        REQUIRE(row != nullptr);
        clock+=1.0f;

        const Point at=row->localPosToCanvas();
        controls::VirtualList *list=tree->getVirtualBody();

        REQUIRE(at.y+row->getHeight()/2 < list->localPosToCanvas().y+list->getViewportHeight());
        canvas->inputMouseMoved(at.x+row->getWidth()/2, at.y+row->getHeight()/2, 0, 0);
        holdMods(mods, true);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        holdMods(mods, false);
    }

    void click(Id id, int mods=0)
    {
        const size_t item=tree->itemForNode(id);

        REQUIRE(item != Tree::NoItem);
        clickItem(item, mods);
    }

    std::vector<controls::DataTableRow *> shownRows() const
    {
        std::vector<controls::DataTableRow *> rows;

        for(controls::Base *control : tree->getVirtualBody()->getRows())
        {
            controls::DataTableRow *row=gweni_cast<controls::DataTableRow>(control);

            REQUIRE(row != nullptr);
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

    //! The nodes of the shown rows with a state change pending.
    std::set<Id> markedNodes() const
    {
        std::set<Id> marked;

        for(controls::DataTableRow *row : shownRows())
        {
            if(subtreeMarked(row))
                marked.insert(tree->nodeForItem(tree->itemForRow(row)));
        }
        return marked;
    }

    std::set<Id> shownNodes() const
    {
        std::set<Id> shown;

        for(controls::DataTableRow *row : shownRows())
            shown.insert(tree->nodeForItem(tree->itemForRow(row)));
        return shown;
    }

    std::set<Id> hoveredNode() const
    {
        for(controls::Base *control=HoveredControl; control; control=control->getParent())
        {
            if(controls::DataTableRow *row=gweni_cast<controls::DataTableRow>(control))
                return {tree->nodeForItem(tree->itemForRow(row))};
        }
        return {};
    }

    std::set<Id> selection() const
    {
        std::set<Id> ids;

        for(uint64_t key : tree->getSelection())
            ids.insert(static_cast<Id>(key));
        return ids;
    }

    //! Every shown row is drawn selected exactly when its node is.
    void checkLooks() const
    {
        const std::set<Id> ids=selection();

        for(controls::DataTableRow *row : shownRows())
        {
            const Id id=tree->nodeForItem(tree->itemForRow(row));

            INFO("node ", id);
            CHECK(row->isSelected() == (ids.count(id) == 1));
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

std::vector<std::string> runGestures(size_t count)
{
    Scene s(count);
    Tree *tree=s.tree;
    Counter changes;
    std::vector<std::string> trace;
    std::set<Id> before;
    std::set<Id> shownBefore;
    std::set<Id> hoverBefore;

    changes.listen(tree->onSelectionChange);

    auto ready=[&]()
    {
        before=s.selection();
        shownBefore=s.shownNodes();
        hoverBefore=s.hoveredNode();
    };
    // marked: the shown rows whose selection changed, and the hover's
    auto step=[&](const char *name, const std::set<Id> &expected, int calls)
    {
        INFO(name);
        std::set<Id> changed;

        for(Id id : shownBefore)
        {
            if((before.count(id) == 1) != (expected.count(id) == 1))
                changed.insert(id);
        }
        CHECK(s.selection() == expected);
        CHECK(changes.calls == calls);

        std::set<Id> allowed=changed;

        allowed.insert(hoverBefore.begin(), hoverBefore.end());
        for(Id id : s.hoveredNode())
            allowed.insert(id);

        const std::set<Id> marked=s.markedNodes();

        CHECK(std::includes(marked.begin(), marked.end(), changed.begin(), changed.end()));
        CHECK(std::includes(allowed.begin(), allowed.end(), marked.begin(), marked.end()));
        s.frame();
        s.checkLooks();
        s.frame();
        CHECK(s.markedNodes().empty());
        trace.push_back(std::string(name)+" changed="+std::to_string(changed.size())
            +" marked="+std::to_string(marked.size())+" calls="+std::to_string(changes.calls));
        ready();
    };

    ready();
    s.click(0);
    step("click", {0}, 1);
    CHECK(changes.integer == 0);
    CHECK(tree->getSelectedNode() == 0);

    s.click(3, GLFW_MOD_CONTROL);
    step("ctrl+click", {0, 3}, 2);
    CHECK(changes.integer == 3);
    CHECK(tree->getSelectedNode() == 3);

    // expanding root 1 shows its children between 1 and 2: the range from
    // the anchor (3) to 1 runs through them
    tree->setExpanded(1, true);
    s.frame();
    s.checkLooks();
    CHECK(changes.calls == 2);
    ready();
    s.click(1, GLFW_MOD_SHIFT);
    {
        std::set<Id> range{1, 2, 3};

        for(size_t i=0; i < 5; ++i)
            range.insert(s.child(i));
        step("shift+click over the expanded children", range, 3);
    }

    s.click(s.child(2));
    step("click a child", {s.child(2)}, 4);
    s.key(GLFW_KEY_DOWN, GLFW_MOD_SHIFT);
    step("shift+down", {s.child(2), s.child(3)}, 5);

    // a collapse hides the selected children: they stay selected, no event
    tree->setExpanded(1, false);
    s.frame();
    CHECK(s.selection() == std::set<Id>{s.child(2), s.child(3)});
    CHECK(changes.calls == 5);
    s.checkLooks();
    tree->setExpanded(1, true);
    s.frame();
    s.checkLooks();
    REQUIRE(tree->rowForItem(tree->itemForNode(s.child(3))) != nullptr);
    CHECK(tree->rowForItem(tree->itemForNode(s.child(3)))->isSelected());
    CHECK(changes.calls == 5);
    return trace;
}

}//namespace

TEST_CASE("TreeTable multi-selection: clicks, Ctrl, Shift and the keys go by node and mark only the rows they change")
{
    const std::vector<std::string> small=runGestures(1000);
    const std::vector<std::string> large=runGestures(100000);

    CHECK(small == large);
}

TEST_CASE("TreeTable multi-selection: the set follows its nodes across live edits and a sort")
{
    Scene s(1000);
    Tree *tree=s.tree;
    Counter changes;

    changes.listen(tree->onSelectionChange);
    s.click(2);
    s.click(4, GLFW_MOD_SHIFT);
    s.click(7, GLFW_MOD_CONTROL);
    s.frame();
    REQUIRE(s.selection() == std::set<Id>{2, 3, 4, 7});
    REQUIRE(changes.calls == 3);

    // an insert at the top moves every item down a place: kept by node
    tree->insertNode(Root, 0, 5000);
    s.frame();
    CHECK(s.selection() == std::set<Id>{2, 3, 4, 7});
    CHECK(tree->itemForNode(2) == 3);
    s.checkLooks();

    // a move keeps it too
    tree->moveNode(7, Root, 1);
    s.frame();
    CHECK(s.selection() == std::set<Id>{2, 3, 4, 7});
    s.checkLooks();
    CHECK(changes.calls == 3);

    // removing a selected node leaves the set with one event, an unselected
    // one changes nothing
    tree->removeNode(3);
    s.frame();
    CHECK(s.selection() == std::set<Id>{2, 4, 7});
    CHECK(changes.calls == 4);
    tree->removeNode(5);
    s.frame();
    CHECK(changes.calls == 4);
    s.checkLooks();

    // resetChildren of root 1 with a hidden selected child: the child goes,
    // one event
    tree->setSelection({1000, 2});
    tree->resetChildren(1);
    s.frame();
    CHECK(s.selection() == std::set<Id>{2});
    CHECK(changes.calls == 5);

    // a sort (descending by id): kept by node, a Shift range in shown order
    tree->setSelection({10, 2});
    tree->setSortComparator(0, [](Id a, Id b) { return a < b; });
    tree->setSortColumn(0, controls::SortDirection::Descending);
    s.frame();
    CHECK(s.selection() == std::set<Id>{2, 10});
    tree->scrollToItem(0);
    s.frame();
    s.checkLooks();
    CHECK(changes.calls == 5);

    // a Shift range runs in the order shown: from the anchor (5000, on top)
    // down the descending ids to 998, where the app's order would hold 7, 0, 1...
    tree->setSelection({5000});
    s.frame();
    s.click(998, GLFW_MOD_SHIFT);
    s.frame();
    CHECK(s.selection() == std::set<Id>{998, 999, 5000});
    CHECK(changes.calls == 6);
    s.checkLooks();
}

TEST_CASE("TreeTable multi-selection: Ctrl+A and a click never select a placeholder and the keys act on the focus")
{
    Scene s(10);
    Tree *tree=s.tree;
    Counter changes;

    changes.listen(tree->onSelectionChange);
    // a lazy folder: expanded, it shows its one placeholder row
    tree->addNode(Root, 500, true);
    tree->setExpanded(500, true);
    s.frame();

    const size_t placeholder=tree->itemForNode(500)+1;

    REQUIRE(tree->nodeForItem(placeholder) == Tree::NoNode);
    s.click(0);
    s.frame();
    REQUIRE(changes.calls == 1);
    s.clickItem(placeholder);
    s.frame();
    CHECK(s.selection() == std::set<Id>{0});
    CHECK(changes.calls == 1);

    s.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    s.frame();
    CHECK(changes.calls == 2);

    std::set<Id> shown;

    for(const Tree::VisibleNode &node : tree->getVisibleNodes())
    {
        if(node.id != Tree::NoNode)
            shown.insert(node.id);
    }
    CHECK(s.selection() == shown);
    CHECK(s.selection().count(Tree::NoNode) == 0);
    s.checkLooks();

    // Right on the focused root 1 expands it, Right again goes to its first
    // child, selecting it alone; Left goes back to the parent
    s.click(1);
    s.frame();
    s.key(GLFW_KEY_RIGHT);
    s.frame();
    CHECK(tree->isExpanded(1));
    s.key(GLFW_KEY_RIGHT);
    s.frame();
    CHECK(s.selection() == std::set<Id>{s.child(0)});
    s.key(GLFW_KEY_LEFT);
    s.frame();
    CHECK(s.selection() == std::set<Id>{1});
    s.checkLooks();
}

TEST_CASE("TreeTable multi-selection: the mode switch and setSelectedNode fire nothing")
{
    Scene s(100, false);
    Tree *tree=s.tree;
    Counter changes;

    changes.listen(tree->onSelectionChange);
    s.click(4);
    s.frame();
    REQUIRE(changes.calls == 1);
    REQUIRE(tree->getSelectedNode() == 4);

    tree->setSelectionMode(controls::SelectionMode::Multiple);
    CHECK(s.selection() == std::set<Id>{4});
    CHECK(tree->getSelectedNode() == 4);
    s.frame();
    s.checkLooks();

    CHECK(tree->setSelectedNode(6));
    CHECK(s.selection() == std::set<Id>{6});
    // a hidden node is refused
    CHECK_FALSE(tree->setSelectedNode(s.child(0)));
    CHECK(s.selection() == std::set<Id>{6});

    // a hidden focus is the node Single keeps
    tree->setExpanded(1, true);
    s.frame();
    s.click(s.child(1), GLFW_MOD_CONTROL);
    s.frame();
    CHECK(changes.calls == 2);
    tree->setExpanded(1, false);
    s.frame();
    tree->setSelectionMode(controls::SelectionMode::Single);
    CHECK(tree->getSelectedNode() == s.child(1));
    CHECK(s.selection() == std::set<Id>{s.child(1)});
    CHECK(changes.calls == 2);
    s.frame();
    s.checkLooks();
}

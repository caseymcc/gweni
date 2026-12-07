/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::TreeTableReorder (TreeTable::setNodesReorderable) on a real
 *  TreeTable with the StubSkin, rows 20 units high, driven through the input
 *  handler: 50 roots, ids 0..49, root 1 holding 100, 101 and 102, and 101
 *  holding 200, 201 and 202, both expanded; root 7 holding 300 and 301,
 *  collapsed, and root 9 a lazy node (setHasChildren).
 *
 *  A row's top quarter is the gap before it, its bottom quarter the gap after
 *  it and its middle a drop into its node, the indicator then framing the row
 *  (DropIndicator::framesItem). At a gap the cursor's x picks the depth, a
 *  level per Indent from the tree cell's indent, held between the row below's
 *  depth and the row above's (one more when it shows its children), and the
 *  indicator is the gap's bar indented to that level. The drop reports the
 *  dragged node, the new parent and the index in the parent's app-order
 *  children once the node has left them, at depths 0, 1 and 2, as the first
 *  child of an expanded node and into a node; a drop where the node is
 *  reports nothing. A drop into the dragged node or under it is refused: no
 *  indicator, the No cursor, nothing reported. setCanDrop's rule is asked
 *  once per change of the place, with the keys, parent and index, and a
 *  refused place shows nothing. Escape cancels the drag, reporting nothing.
 *  A move that keeps the place renders no control, and one that changes it
 *  renders the indicator alone.
 *
 *  A drop into a collapsed folder held for ExpandDelay expands it, the place
 *  staying into it, and a lazy one asks for its children once; a place left
 *  before the delay expands nothing, and a dragged folder held into its own
 *  row (a refused place) never expands. With multi-selection a drag of a
 *  selected node drags the selection less the nodes under a selected one, in
 *  the tree's order: the drop reports them all with the index once they have
 *  left, refuses a place under any of them, and a drag of a node that is not
 *  selected drags it alone. The cursor in the viewport's bottom band scrolls
 *  the tree, and the drop is at the place under it then.
 */
#include "headlessFixture.h"

#include <gweni/controls/reorderable.h>
#include <gweni/controls/treeTable.h>
#include <gweni/controls/virtualList.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace gweni;
using controls::Reorderable;
using controls::TreeTableReorder;

namespace
{

using Tree=controls::TreeTable;
using Id=Tree::NodeId;
constexpr Id Root=Tree::Root;
constexpr int RowHeight=20;

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    Tree *tree=nullptr;
    TreeTableReorder *reorder=nullptr;
    float clock=10.0f;
    std::vector<TreeTableReorder::NodeDrop> drops;

    Scene()
    {
        platform::setTimeSource([this]() { return clock; });
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 500);

        tree=canvas->newChild<Tree>();
        tree->setBounds(10, 10, 400, 480);
        tree->setColumnCount(2);
        tree->setRowHeight(RowHeight);
        tree->setNodeBinder([](controls::DataTableRow *row, Id id, size_t)
            {
                row->setCellText(0, "node "+std::to_string(id));
            });
        for(Id i=0; i < 50; ++i)
            REQUIRE(tree->addNode(Root, i) == i);
        for(Id i=100; i < 103; ++i)
            tree->addNode(1, i);
        for(Id i=200; i < 203; ++i)
            tree->addNode(101, i);
        tree->setExpanded(1, true);
        tree->setExpanded(101, true);
        // a collapsed folder and a lazy one
        tree->addNode(7, 300);
        tree->addNode(7, 301);
        tree->setHasChildren(9, true);

        reorder=tree->setNodesReorderable(true);
        REQUIRE(reorder);
        REQUIRE(tree->getNodeReorderable() == reorder);
        reorder->setOnNodesDropped([this](const TreeTableReorder::NodeDrop &drop) { drops.push_back(drop); });
        frame();
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        draganddrop::cancel();
        input::onMouseClicked(canvas, 0, false);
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

    //! \p seconds of the clock in one frame
    void step(float seconds)
    {
        clock+=seconds;
        frame();
    }

    void move(Point to)
    {
        canvas->inputMouseMoved(to.x, to.y, 0, 0);
        frame();
    }

    size_t item(Id id) const
    {
        const size_t item=tree->itemForNode(id);
        REQUIRE(item != Tree::NoItem);
        return item;
    }

    controls::DataTableRow *row(Id id) const
    {
        controls::DataTableRow *row=tree->rowForItem(item(id));
        REQUIRE(row);
        return row;
    }

    //! Where depth 0's indent starts in the row
    int origin(Id id) const
    {
        return row(id)->getCell(0)->getX()+controls::DataTableRow::CellPaddingX;
    }

    //! A canvas point \p y units down the node's row, at depth \p depth's
    //! level (a negative depth: the row's left edge)
    Point at(Id id, int y, int depth) const
    {
        const int x=(depth < 0) ? 1 : origin(id)+depth*Tree::Indent+3;
        return row(id)->localPosToCanvas(Point(x, y));
    }

    Point before(Id id, int depth) const { return at(id, 2, depth); }
    Point after(Id id, int depth) const { return at(id, RowHeight-2, depth); }
    Point into(Id id) const { return at(id, RowHeight/2, 0); }

    //! Presses the node's row and moves 6 units right
    void startDrag(Id id)
    {
        clock+=1.0f;
        const Point p=into(id);
        move(p);
        input::onMouseClicked(canvas, 0, true);
        frame();
        move(Point(p.x+6, p.y));
        REQUIRE(draganddrop::isDragging());
        REQUIRE(Reorderable::dragSource() == reorder);
    }

    void release()
    {
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    //! A whole drag of \p id released at \p to; the drops it reported
    std::vector<TreeTableReorder::NodeDrop> dropAt(Id id, Point to)
    {
        drops.clear();
        startDrag(id);
        move(to);
        release();
        CHECK_FALSE(draganddrop::isDragging());
        return drops;
    }

    //! A move to \p to and the counts of the frame drawing it
    controls::CanvasFrameStats moveFrame(Point to)
    {
        canvas->inputMouseMoved(to.x, to.y, 0, 0);
        frame();
        frame();
        return canvas->previousFrameStats();
    }
};

//! Counts onChildrenRequested, checking it is for root 9
struct Requests: public event::Handler
{
    int count=0;
    void requested(event::Info info)
    {
        ++count;
        CHECK(info.integer == 9);
    }
};

void checkDrop(const std::vector<TreeTableReorder::NodeDrop> &drops, Id id, Id parent, size_t index)
{
    REQUIRE(drops.size() == 1);
    CHECK(drops[0].keys == std::vector<uint64_t>{id});
    CHECK(drops[0].parent == parent);
    CHECK(drops[0].index == index);
}

}//namespace

TEST_CASE("TreeTableReorder: a row's quarters are the gaps before and after it, its middle a drop into it")
{
    Scene scene;

    scene.startDrag(5);

    scene.move(scene.before(0, 0));
    CHECK(scene.reorder->gap() == scene.item(0));
    CHECK_FALSE(scene.reorder->dropsInto());
    CHECK(scene.reorder->dropParent() == Root);
    CHECK(scene.reorder->dropIndex() == 0);
    CHECK(scene.reorder->indicatorShown());
    CHECK_FALSE(scene.reorder->getIndicator()->framesItem());

    scene.move(scene.into(3));
    CHECK(scene.reorder->gap() == scene.item(3));
    CHECK(scene.reorder->dropsInto());
    CHECK(scene.reorder->dropParent() == 3);
    CHECK(scene.reorder->dropIndex() == 0);
    CHECK(scene.reorder->dropDepth() == 1);
    // the indicator frames the row
    CHECK(scene.reorder->getIndicator()->framesItem());
    CHECK(scene.reorder->getIndicator()->getBounds().y == scene.row(3)->getY());
    CHECK(scene.reorder->getIndicator()->getBounds().h == RowHeight);

    scene.move(scene.after(3, 0));
    CHECK(scene.reorder->gap() == scene.item(3)+1);
    CHECK_FALSE(scene.reorder->dropsInto());
    CHECK(scene.reorder->dropParent() == Root);
    CHECK(scene.reorder->dropIndex() == 4);
    CHECK_FALSE(scene.reorder->getIndicator()->framesItem());
}

TEST_CASE("TreeTableReorder: the cursor's x picks the depth at a gap, held to what the rows either side allow")
{
    Scene scene;

    scene.startDrag(5);

    // after 202 (the last child of 101, depth 2), before 102 (depth 1)
    scene.move(scene.after(202, 2));
    CHECK(scene.reorder->dropDepth() == 2);
    CHECK(scene.reorder->dropParent() == 101);
    CHECK(scene.reorder->dropIndex() == 3);
    // the bar indented to depth 2's level
    CHECK(scene.reorder->getIndicator()->getX() == scene.origin(202)+2*Tree::Indent);

    scene.move(scene.after(202, 1));
    CHECK(scene.reorder->dropDepth() == 1);
    CHECK(scene.reorder->dropParent() == 1);
    CHECK(scene.reorder->dropIndex() == 2);
    CHECK(scene.reorder->getIndicator()->getX() == scene.origin(202)+Tree::Indent);

    // further left than the row below allows: its depth
    scene.move(scene.after(202, -1));
    CHECK(scene.reorder->dropDepth() == 1);
    CHECK(scene.reorder->dropParent() == 1);

    // further right than the row above allows: its depth
    scene.move(scene.after(202, 5));
    CHECK(scene.reorder->dropDepth() == 2);

    // after 102 (depth 1, collapsed leaf), before root 2: depths 0 and 1
    scene.move(scene.after(102, 0));
    CHECK(scene.reorder->dropDepth() == 0);
    CHECK(scene.reorder->dropParent() == Root);
    CHECK(scene.reorder->dropIndex() == 2);
    scene.move(scene.after(102, 1));
    CHECK(scene.reorder->dropParent() == 1);
    CHECK(scene.reorder->dropIndex() == 3);
    scene.move(scene.after(102, 3));
    CHECK(scene.reorder->dropDepth() == 1);

    // between 101 and its first child: that child's depth alone
    scene.move(scene.before(200, 0));
    CHECK(scene.reorder->dropDepth() == 2);
    CHECK(scene.reorder->dropParent() == 101);
    CHECK(scene.reorder->dropIndex() == 0);
}

TEST_CASE("TreeTableReorder: a drop reports the node, its new parent and its index once it has left")
{
    Scene scene;

    checkDrop(scene.dropAt(5, scene.before(0, 0)), 5, Root, 0);
    checkDrop(scene.dropAt(5, scene.into(3)), 5, 3, 0);
    checkDrop(scene.dropAt(5, scene.into(101)), 5, 101, 3);
    checkDrop(scene.dropAt(5, scene.after(202, 2)), 5, 101, 3);
    checkDrop(scene.dropAt(5, scene.after(202, 1)), 5, 1, 2);
    checkDrop(scene.dropAt(5, scene.before(200, 0)), 5, 101, 0);
    // root 3 before root 5: 5 is at 5 among the roots, 4 once 3 has left
    checkDrop(scene.dropAt(3, scene.before(5, 0)), 3, Root, 4);
    // a child out to the roots, after its old parent
    checkDrop(scene.dropAt(201, scene.after(102, 0)), 201, Root, 2);
    // 200 after 202 within 101: index 2 once it has left
    checkDrop(scene.dropAt(200, scene.after(202, 2)), 200, 101, 2);

    // where it is: nothing
    CHECK(scene.dropAt(3, scene.before(3, 0)).empty());
    CHECK(scene.dropAt(3, scene.after(3, 0)).empty());
    CHECK(scene.dropAt(201, scene.after(200, 2)).empty());
}

TEST_CASE("TreeTableReorder: a drop into the dragged node or under it is refused")
{
    Scene scene;

    scene.startDrag(101);

    for(const Point &p : {scene.into(101), scene.into(200), scene.after(202, 2), scene.before(200, 0),
        scene.after(200, 2)})
    {
        scene.move(p);
        CHECK_FALSE(scene.reorder->gapAllowed());
        CHECK_FALSE(scene.reorder->indicatorShown());
        CHECK(draganddrop::isDropRefused());
    }

    // out of it: taken
    scene.move(scene.after(202, 1));
    CHECK(scene.reorder->gapAllowed());
    CHECK(scene.reorder->dropParent() == 1);
    CHECK(scene.reorder->indicatorShown());
    CHECK_FALSE(draganddrop::isDropRefused());

    scene.move(scene.into(200));
    scene.release();
    CHECK(scene.drops.empty());
}

TEST_CASE("TreeTableReorder: setCanDrop is asked once per change of the place, with the keys, parent and index")
{
    Scene scene;
    struct Ask
    {
        std::vector<uint64_t> keys;
        Id parent;
        size_t index;
    };
    std::vector<Ask> asks;

    scene.reorder->setCanDrop([&](Reorderable *source, const std::vector<uint64_t> &keys, Id parent, size_t index)
        {
            CHECK(source == scene.reorder);
            asks.push_back({keys, parent, index});
            // nothing into a leaf at depth 2
            return parent != 200;
        });

    scene.startDrag(5);
    asks.clear();

    scene.move(scene.after(202, 2));
    REQUIRE(asks.size() == 1);
    CHECK(asks[0].keys == std::vector<uint64_t>{5});
    CHECK(asks[0].parent == 101);
    CHECK(asks[0].index == 3);

    // the same place, the cursor moved within it: not asked
    Point p=scene.after(202, 2);
    scene.move(Point(p.x+4, p.y+1));
    CHECK(asks.size() == 1);

    // another depth: asked
    scene.move(scene.after(202, 1));
    REQUIRE(asks.size() == 2);
    CHECK(asks[1].parent == 1);
    CHECK(asks[1].index == 2);

    // a refused place shows nothing
    scene.move(scene.into(200));
    REQUIRE(asks.size() == 3);
    CHECK(asks[2].parent == 200);
    CHECK_FALSE(scene.reorder->gapAllowed());
    CHECK_FALSE(scene.reorder->indicatorShown());
    CHECK(draganddrop::isDropRefused());
    scene.release();
    CHECK(scene.drops.empty());
}

TEST_CASE("TreeTableReorder: Escape cancels the drag, reporting nothing")
{
    Scene scene;

    scene.startDrag(5);
    scene.move(scene.into(3));
    REQUIRE(scene.reorder->indicatorShown());

    input::onKeyEvent(scene.canvas, keys::Escape, true);
    input::onKeyEvent(scene.canvas, keys::Escape, false);
    scene.frame();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(Reorderable::dragSource() == nullptr);
    CHECK_FALSE(scene.reorder->indicatorShown());

    scene.release();
    CHECK(scene.drops.empty());
}

TEST_CASE("TreeTableReorder: a move that keeps the place renders nothing, one that changes it the indicator alone")
{
    Scene scene;

    scene.startDrag(5);
    scene.move(scene.after(202, 2));
    REQUIRE(scene.reorder->indicatorShown());
    scene.frame();

    const Point p=scene.after(202, 2);
    const controls::CanvasFrameStats kept=scene.moveFrame(Point(p.x+3, p.y));
    CHECK(kept.render.visited == 0);
    CHECK(kept.render.controls == 0);
    CHECK(kept.layout.passes == 0);

    // another depth, another gap, into a node, back to a gap: the indicator alone
    for(const Point &to : {scene.after(202, 1), scene.after(102, 0), scene.into(3), scene.before(3, 0)})
    {
        const controls::CanvasFrameStats changed=scene.moveFrame(to);
        CHECK(changed.render.visited == 1);
        CHECK(changed.render.controls == 1);
    }
}

TEST_CASE("TreeTableReorder: a collapsed folder held as the drop's place for ExpandDelay expands")
{
    Scene scene;

    scene.startDrag(5);
    scene.move(scene.into(7));
    REQUIRE(scene.reorder->dropsInto());
    CHECK(scene.reorder->expandPending() == 7);

    scene.step(static_cast<float>(TreeTableReorder::ExpandDelay)-0.1f);
    CHECK_FALSE(scene.tree->isExpanded(7));
    scene.step(0.15f);
    CHECK(scene.tree->isExpanded(7));
    CHECK(scene.reorder->expandPending() == Tree::NoNode);
    // the children show under it, the place still into it
    CHECK(scene.tree->itemForNode(300) == scene.item(7)+1);
    CHECK(scene.reorder->dropsInto());
    CHECK(scene.reorder->dropParent() == 7);
    CHECK(scene.reorder->dropIndex() == 2);

    scene.release();
    checkDrop(scene.drops, 5, 7, 2);
}

TEST_CASE("TreeTableReorder: a place left before ExpandDelay expands nothing, and a leaf never expands")
{
    Scene scene;
    const float delay=static_cast<float>(TreeTableReorder::ExpandDelay);

    scene.startDrag(5);
    scene.move(scene.into(7));
    scene.step(delay*0.6f);
    // a gap before it: the timer goes
    scene.move(scene.before(7, 0));
    CHECK(scene.reorder->expandPending() == Tree::NoNode);
    scene.step(delay);
    CHECK_FALSE(scene.tree->isExpanded(7));

    // back into it: the delay counts again from there
    scene.move(scene.into(7));
    scene.step(delay*0.6f);
    CHECK_FALSE(scene.tree->isExpanded(7));
    scene.step(delay*0.6f);
    CHECK(scene.tree->isExpanded(7));

    // a leaf: nothing waits
    scene.move(scene.into(3));
    CHECK(scene.reorder->expandPending() == Tree::NoNode);

    // Escape with a folder waiting: nothing expands after
    scene.tree->setExpanded(7, false);
    scene.frame();
    scene.move(scene.into(7));
    CHECK(scene.reorder->expandPending() == 7);
    input::onKeyEvent(scene.canvas, keys::Escape, true);
    input::onKeyEvent(scene.canvas, keys::Escape, false);
    scene.frame();
    CHECK(scene.reorder->expandPending() == Tree::NoNode);
    scene.step(delay*2);
    CHECK_FALSE(scene.tree->isExpanded(7));
}

TEST_CASE("TreeTableReorder: a dragged collapsed folder held on its own row never expands")
{
    Scene scene;
    Requests counter;
    const int &requests=counter.count;
    const float delay=static_cast<float>(TreeTableReorder::ExpandDelay);

    scene.tree->onChildrenRequested.add(&counter, &Requests::requested);

    // pressed in the middle of its row: the place is into itself, refused
    scene.startDrag(7);
    CHECK(scene.reorder->expandPending() == Tree::NoNode);
    scene.step(delay*2);
    CHECK_FALSE(scene.tree->isExpanded(7));
    input::onKeyEvent(scene.canvas, keys::Escape, true);
    input::onKeyEvent(scene.canvas, keys::Escape, false);
    scene.frame();

    // the lazy one: nothing asked for
    scene.startDrag(9);
    CHECK(scene.reorder->expandPending() == Tree::NoNode);
    scene.step(delay*2);
    CHECK_FALSE(scene.tree->isExpanded(9));
    CHECK(requests == 0);
    scene.release();
    CHECK(scene.drops.empty());
}

TEST_CASE("TreeTableReorder: a lazy folder held as the drop's place asks for its children once")
{
    Scene scene;
    Requests counter;
    const int &requests=counter.count;

    scene.tree->onChildrenRequested.add(&counter, &Requests::requested);

    scene.startDrag(5);
    scene.move(scene.into(9));
    CHECK(scene.reorder->expandPending() == 9);
    scene.step(static_cast<float>(TreeTableReorder::ExpandDelay)+0.05f);
    CHECK(requests == 1);
    CHECK(scene.tree->isExpanded(9));
    // its placeholder under it, the place still into it
    CHECK(scene.tree->nodeForItem(scene.item(9)+1) == Tree::NoNode);
    CHECK(scene.reorder->dropsInto());
    CHECK(scene.reorder->dropParent() == 9);

    // the app answers during the drag
    REQUIRE(scene.tree->insertNodes(9, 0, {400, 401}));
    scene.frame();
    CHECK(scene.tree->itemForNode(400) == scene.item(9)+1);
    CHECK(scene.reorder->dropParent() == 9);
    CHECK(scene.reorder->dropIndex() == 2);

    scene.step(static_cast<float>(TreeTableReorder::ExpandDelay)*2);
    CHECK(requests == 1);
    scene.release();
    checkDrop(scene.drops, 5, 9, 2);
}

TEST_CASE("TreeTableReorder: a drag of a selected node drags the selection")
{
    Scene scene;

    scene.tree->setSelectionMode(controls::SelectionMode::Multiple);
    // 200 is under 101, so it goes with it
    scene.tree->setSelection({6, 200, 3, 101});
    scene.frame();

    scene.drops.clear();
    scene.startDrag(3);
    CHECK(scene.reorder->draggedKeys() == std::vector<uint64_t>{101, 3, 6});

    // before root 8: 8 is at 8 among the roots, 6 once 3 and 6 have left
    scene.move(scene.before(8, 0));
    CHECK(scene.reorder->dropParent() == Root);
    CHECK(scene.reorder->dropIndex() == 6);

    // under any of them: refused
    scene.move(scene.into(200));
    CHECK_FALSE(scene.reorder->gapAllowed());
    scene.move(scene.into(101));
    CHECK_FALSE(scene.reorder->gapAllowed());

    scene.move(scene.before(0, 0));
    REQUIRE(scene.reorder->gapAllowed());
    scene.release();
    REQUIRE(scene.drops.size() == 1);
    CHECK(scene.drops[0].keys == std::vector<uint64_t>{101, 3, 6});
    CHECK(scene.drops[0].parent == Root);
    CHECK(scene.drops[0].index == 0);
    CHECK(scene.reorder->draggedKeys().empty());
    // the selection is kept
    CHECK(scene.tree->getSelection().size() == 4);

    // a node that is not selected: alone
    checkDrop(scene.dropAt(5, scene.before(0, 0)), 5, Root, 0);

    // in Single the selected node alone too
    scene.tree->setSelectionMode(controls::SelectionMode::Single);
    scene.tree->setSelectedNode(3);
    scene.frame();
    checkDrop(scene.dropAt(3, scene.before(0, 0)), 3, Root, 0);
}

TEST_CASE("TreeTableReorder: the cursor in the viewport's bottom band scrolls the tree")
{
    Scene scene;
    controls::VirtualList *body=scene.tree->getVirtualBody();

    scene.tree->setHeight(300);
    scene.frame();

    scene.startDrag(5);
    REQUIRE(body->getVerticalScrollOffset() == 0);

    const Rect &viewport=body->getViewport();
    const Point band=body->localPosToCanvas(Point(viewport.x+40, viewport.y+viewport.h-4));

    scene.move(band);
    for(int i=0; i < 20; ++i)
        scene.step(1.0f/60.0f);

    const int offset=body->getVerticalScrollOffset();
    CHECK(offset > 0);
    CHECK(scene.reorder->autoScrollDirection() == 1);

    // out of the band, on a row in the middle: it stops
    const Id middle=scene.tree->nodeForItem(body->firstVisibleItem()+8);
    scene.move(scene.into(middle));
    scene.step(0.5f);
    CHECK(scene.reorder->autoScrollDirection() == 0);
    CHECK(body->getVerticalScrollOffset() == offset);

    // the drop is at the place under the cursor now
    scene.release();
    checkDrop(scene.drops, 5, middle, 0);
}

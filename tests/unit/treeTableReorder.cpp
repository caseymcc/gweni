/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::TreeTableReorder (TreeTable::setNodesReorderable) on a real
 *  TreeTable with the StubSkin, rows 20 units high, driven through the input
 *  handler: 50 roots, ids 0..49, root 1 holding 100, 101 and 102, and 101
 *  holding 200, 201 and 202, both expanded.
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
        tree->setBounds(10, 10, 400, 300);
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

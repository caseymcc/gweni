/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  TreeTable's filter (setFilter, setFilterText) on a real TreeTable with the
 *  StubSkin, rows 20 units high: a scene of named nodes, each node's filter
 *  text its name.
 *
 *  A query keeps the nodes whose name holds it, ASCII letters folded, and the
 *  shown rows are those nodes and their ancestors, each ancestor expanded,
 *  their other children hidden; a predicate does the same with the app's
 *  test. Clearing gives back the expansion every node had as the filter was
 *  set, a collapse made while filtered included, and the selection, Single
 *  and Multiple, stays on its nodes through the filter and its clear. Live
 *  edits while filtered are filtered: an insert that matches shows with its
 *  path expanded and one that does not stays hidden, a rename in and out of
 *  the match shows and hides the node and its path, a removal and a move
 *  hide an ancestor left with nothing kept, and a lazy node's children
 *  arriving are filtered as they come; a leaf turned a folder (setHasChildren,
 *  addNode with children) while sorted folders first moves to its place
 *  among the shown rows past a hidden folder. A query change binds only the
 *  pooled rows that show another node (none for one that keeps the rows on
 *  screen, one for one that changes the first row alone), the same number at
 *  1 000 and 10 000 roots.
 */
#include "headlessFixture.h"

#include <gweni/controls/treeTable.h>
#include <gweni/controls/virtualList.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <map>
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
    std::map<Id, std::string> names;
    size_t binds=0;

    explicit Scene(int height=400)
    {
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 500);

        tree=canvas->newChild<Tree>();
        tree->setBounds(10, 10, 400, height);
        tree->setColumnCount(1);
        tree->setRowHeight(20);
        tree->setNodeBinder([this](controls::DataTableRow *row, Id id, size_t)
            {
                ++binds;
                row->setCellText(0, names[id]);
            });
        tree->setFilterText([this](Id id) { return names[id]; });
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        input::resetPointerState();
    }

    void add(Id parent, Id id, const std::string &name)
    {
        names[id]=name;
        REQUIRE(tree->addNode(parent, id) == id);
    }

    //! The scene: Camera; Lights {Sun, Lamp, Spot}; Props {Table {Lamp shade,
    //! Leg}, Chair}; Player {Mesh, Skeleton {Spine}}; Folder (lazy). Lights
    //! expanded.
    void buildScene()
    {
        add(Root, 1, "Camera");
        add(Root, 2, "Lights");
        add(2, 20, "Sun");
        add(2, 21, "Lamp");
        add(2, 22, "Spot");
        add(Root, 3, "Props");
        add(3, 30, "Table");
        add(30, 300, "Lamp shade");
        add(30, 301, "Leg");
        add(3, 31, "Chair");
        add(Root, 4, "Player");
        add(4, 40, "Mesh");
        add(4, 41, "Skeleton");
        add(41, 410, "Spine");
        add(Root, 5, "Folder");
        tree->setHasChildren(5, true);
        tree->setExpanded(2, true);
        frame();
        frame();
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    std::vector<Id> shown() const
    {
        std::vector<Id> ids;

        for(const Tree::VisibleNode &node : tree->getVisibleNodes())
            ids.push_back(node.id);
        return ids;
    }
};

using Ids=std::vector<Id>;

}//namespace

TEST_CASE("TreeTable filter: a query shows the matching nodes and their ancestors, the paths expanded")
{
    Scene scene;
    scene.buildScene();
    REQUIRE(scene.shown() == Ids{1, 2, 20, 21, 22, 3, 4, 5});

    scene.tree->setFilter(String("lamp"));
    CHECK(scene.tree->isFiltered());
    CHECK(scene.tree->filterMatchCount() == 2);
    CHECK(scene.shown() == Ids{2, 21, 3, 30, 300});
    CHECK(scene.tree->isExpanded(3));
    CHECK(scene.tree->isExpanded(30));
    CHECK(scene.tree->filterMatches(21));
    CHECK_FALSE(scene.tree->filterMatches(3));
    CHECK(scene.tree->filterKeeps(3));
    CHECK_FALSE(scene.tree->filterKeeps(20));
    // the depths are the tree's
    CHECK(scene.tree->getVisibleNodes()[4].depth == 2);

    // case-folded
    scene.tree->setFilter(String("LAMP S"));
    CHECK(scene.shown() == Ids{3, 30, 300});

    // nothing matches: nothing shows
    scene.tree->setFilter(String("zebra"));
    CHECK(scene.shown().empty());
    CHECK(scene.tree->filterMatchCount() == 0);
}

TEST_CASE("TreeTable filter: a predicate takes the app's own test")
{
    Scene scene;
    scene.buildScene();

    scene.tree->setFilter([](Id id) { return id == 410 || id == 1; });
    CHECK(scene.shown() == Ids{1, 4, 41, 410});
    CHECK(scene.tree->isExpanded(41));
    CHECK(scene.tree->getFilterQuery().empty());

    scene.tree->setFilter(Tree::FilterPredicate());
    CHECK_FALSE(scene.tree->isFiltered());
    CHECK(scene.shown() == Ids{1, 2, 20, 21, 22, 3, 4, 5});
}

TEST_CASE("TreeTable filter: clearing gives back the expansion the filter found")
{
    Scene scene;
    scene.buildScene();

    scene.tree->setFilter(String("lamp"));
    // collapsed and expanded while filtered
    scene.tree->setExpanded(30, false);
    CHECK(scene.shown() == Ids{2, 21, 3, 30});
    scene.tree->setExpanded(2, false);
    CHECK(scene.shown() == Ids{2, 3, 30});
    // another query keeps the expansion the first one found
    scene.tree->setFilter(String("e"));

    scene.tree->clearFilter();
    CHECK_FALSE(scene.tree->isFiltered());
    CHECK(scene.shown() == Ids{1, 2, 20, 21, 22, 3, 4, 5});
    CHECK(scene.tree->isExpanded(2));
    CHECK_FALSE(scene.tree->isExpanded(3));
    CHECK_FALSE(scene.tree->isExpanded(30));
    CHECK_FALSE(scene.tree->isExpanded(41));

    // an empty query clears too
    scene.tree->setExpanded(4, true);
    scene.tree->setFilter(String("spine"));
    CHECK(scene.shown() == Ids{4, 41, 410});
    scene.tree->setFilter(String(""));
    CHECK(scene.shown() == Ids{1, 2, 20, 21, 22, 3, 4, 40, 41, 5});
}

TEST_CASE("TreeTable filter: the selection stays on its nodes, shown or not")
{
    SUBCASE("Single")
    {
        Scene scene;
        scene.buildScene();
        REQUIRE(scene.tree->setSelectedNode(22));

        scene.tree->setFilter(String("lamp"));
        CHECK(scene.tree->getSelectedNode() == 22);
        CHECK(scene.tree->getSelectedItem() == Tree::NoItem);

        scene.tree->clearFilter();
        CHECK(scene.tree->getSelectedNode() == 22);
        CHECK(scene.tree->getSelectedItem() == scene.tree->itemForNode(22));
    }

    SUBCASE("Multiple")
    {
        Scene scene;
        scene.buildScene();
        scene.tree->setSelectionMode(controls::SelectionMode::Multiple);
        scene.tree->setSelection({1, 21});

        scene.tree->setFilter(String("lamp"));
        CHECK(scene.tree->getSelection() == controls::ItemSelection::Keys{1, 21});
        CHECK(scene.tree->isItemSelected(scene.tree->itemForNode(21)));

        scene.tree->clearFilter();
        CHECK(scene.tree->getSelection() == controls::ItemSelection::Keys{1, 21});
        CHECK(scene.tree->isItemSelected(scene.tree->itemForNode(1)));
    }
}

TEST_CASE("TreeTable filter: live edits while filtered are filtered")
{
    Scene scene;
    scene.buildScene();
    scene.tree->setFilter(String("lamp"));
    REQUIRE(scene.shown() == Ids{2, 21, 3, 30, 300});

    // a matching insert under a node not shown: its path shows, expanded
    scene.names[10]="Desk lamp";
    REQUIRE(scene.tree->insertNode(1, 0, 10) == 10);
    CHECK(scene.shown() == Ids{1, 10, 2, 21, 3, 30, 300});
    CHECK(scene.tree->isExpanded(1));

    // one that does not match: hidden
    scene.names[42]="Box";
    REQUIRE(scene.tree->insertNode(4, 0, 42) == 42);
    CHECK(scene.shown() == Ids{1, 10, 2, 21, 3, 30, 300});

    // a rename into the match shows the node, one out of it hides it and an
    // ancestor left with nothing kept
    scene.names[31]="Lamp post";
    scene.tree->nodeChanged(31);
    CHECK(scene.shown() == Ids{1, 10, 2, 21, 3, 30, 300, 31});
    scene.names[21]="Bulb";
    scene.tree->nodeChanged(21);
    CHECK(scene.shown() == Ids{1, 10, 3, 30, 300, 31});
    CHECK(scene.tree->filterMatchCount() == 3);

    // a removal and a move do the same
    REQUIRE(scene.tree->removeNode(300));
    CHECK(scene.shown() == Ids{1, 10, 3, 31});
    REQUIRE(scene.tree->moveNode(10, 4, 0));
    CHECK(scene.shown() == Ids{3, 31, 4, 10});
    CHECK(scene.tree->isExpanded(4));
    CHECK(scene.tree->getVisibleNodes()[3].depth == 1);

    // a lazy node's children come in filtered
    scene.names[50]="Lamp oil";
    scene.names[51]="Rope";
    REQUIRE(scene.tree->insertNodes(5, 0, {50, 51}));
    CHECK(scene.shown() == Ids{3, 31, 4, 10, 5, 50});

    // cleared: the expansion as the filter found it (4 and 1 collapsed), the
    // new nodes there under their parents
    scene.tree->clearFilter();
    CHECK(scene.shown() == Ids{1, 2, 20, 21, 22, 3, 4, 5});
    CHECK_FALSE(scene.tree->isExpanded(4));
    scene.tree->setExpanded(4, true);
    CHECK(scene.shown() == Ids{1, 2, 20, 21, 22, 3, 4, 10, 42, 40, 41, 5});
}

TEST_CASE("TreeTable filter: a leaf turning a folder while filtered and sorted folders first moves among the shown rows")
{
    // Folders first, the folder 1 hidden by the filter: the node turned a
    // folder sorts before 1, the next sibling keepSorted would splice at
    Scene scene;

    scene.add(Root, 1, "x-other");
    scene.add(1, 10, "inner");
    scene.add(Root, 2, "a-match");
    scene.frame();
    scene.tree->setSortComparator(0, [&scene](Id a, Id b) { return scene.names[a] < scene.names[b]; });
    scene.tree->setFoldersFirst(true);
    scene.tree->setSortColumn(0, controls::SortDirection::Ascending);
    scene.frame();

    SUBCASE("setHasChildren")
    {
        scene.add(Root, 3, "c-match");
        scene.tree->setFilter(String("match"));
        REQUIRE(scene.shown() == Ids{2, 3});
        scene.tree->setHasChildren(3, true);
    }
    SUBCASE("addNode with children")
    {
        scene.tree->setFilter(String("match"));
        REQUIRE(scene.shown() == Ids{2});
        scene.names[3]="c-match";
        REQUIRE(scene.tree->addNode(Root, 3, true) == 3);
    }
    CHECK(scene.shown() == Ids{3, 2});
    scene.frame();
    scene.tree->clearFilter();
    CHECK(scene.shown() == Ids{3, 1, 2});
    scene.frame();
}

TEST_CASE("TreeTable filter: a query change binds only the rows showing another node, at any size")
{
    std::vector<size_t> counts;

    for(size_t roots : {1000, 10000})
    {
        Scene scene(200);

        // five "top" roots, then "item" ones
        for(Id i=0; i < roots; ++i)
            scene.add(Root, i, (i < 5 ? "top " : "item ")+std::to_string(i));
        scene.frame();
        scene.frame();

        const size_t pool=scene.tree->getVirtualBody()->getRows().size();

        // every root matches "t": nothing to bind again
        scene.binds=0;
        scene.tree->setFilter(String("t"));
        scene.frame();
        CHECK(scene.shown().size() == roots);
        CHECK(scene.binds == 0);

        // "top": the five top rows keep their nodes, the rest show nothing
        scene.tree->setFilter(String("top"));
        scene.frame();
        CHECK(scene.shown() == Ids{0, 1, 2, 3, 4});
        CHECK(scene.binds == 0);

        // "top 3": the first row shows another node, the others nothing
        scene.tree->setFilter(String("top 3"));
        scene.frame();
        CHECK(scene.shown() == Ids{3});
        CHECK(scene.binds == 1);

        // cleared: every row on screen bound again but the one showing 3
        scene.binds=0;
        scene.tree->clearFilter();
        scene.frame();
        CHECK(scene.shown().size() == roots);
        CHECK(scene.binds > 0);
        CHECK(scene.binds <= pool);
        counts.push_back(scene.binds);
    }
    CHECK(counts[0] == counts[1]);
}

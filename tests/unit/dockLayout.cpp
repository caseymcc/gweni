/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DockLayout is the docking workspace as data: the split tree, its tab
 *  groups, the floating windows and the hidden panels. These pin each
 *  operation's result (where a docked panel goes, which split a move
 *  collapses, what a group merge or a float leaves), the moves it refuses
 *  (onto its own place, Center on a split), hide/show in place and the tab
 *  shown, and the JSON round trip: the same bytes back, duplicates, empty
 *  groups and one-child splits dropped, bad text refused with the layout
 *  kept. A seeded run of random operations checks after every step that the
 *  tree holds no empty group, no one-child split and no stray node, and that
 *  its JSON reads back to the same JSON.
 */

#include <gweni/controls/dockLayout.h>

#include <doctest/doctest.h>

#include <random>
#include <set>
#include <string>
#include <vector>

using gweni::Rect;
using gweni::controls::DockArea;
using gweni::controls::DockLayout;

namespace
{

using NodeId=DockLayout::NodeId;

//! Walks a tree, checking its links and the invariants; counts its nodes.
void checkTree(const DockLayout &layout, NodeId id, NodeId parent, size_t &nodes, std::set<std::string> &seen)
{
    const DockLayout::Node *node=layout.node(id);

    REQUIRE(node);
    CHECK(node->parent == parent);
    ++nodes;
    if(node->kind == DockLayout::Kind::Split)
    {
        REQUIRE(node->children[0] != DockLayout::NoNode);
        REQUIRE(node->children[1] != DockLayout::NoNode);
        CHECK(node->fraction >= 0.0f);
        CHECK(node->fraction <= 1.0f);
        checkTree(layout, node->children[0], id, nodes, seen);
        checkTree(layout, node->children[1], id, nodes, seen);
        return;
    }
    REQUIRE(!node->panels.empty());
    CHECK(std::find(node->panels.begin(), node->panels.end(), node->active) != node->panels.end());
    for(const std::string &panel:node->panels)
    {
        CHECK(seen.insert(panel).second);
        CHECK(layout.groupOf(panel) == id);
    }
}

//! Every invariant of the whole layout, and its JSON reading back to itself.
void checkLayout(const DockLayout &layout)
{
    size_t nodes=0;
    std::set<std::string> seen;

    if(layout.root() != DockLayout::NoNode)
        checkTree(layout, layout.root(), DockLayout::NoNode, nodes, seen);
    for(const DockLayout::Floating &floating:layout.floating())
        checkTree(layout, floating.root, DockLayout::NoNode, nodes, seen);
    CHECK(nodes == layout.nodeCount());
    CHECK(layout.panels().size() == seen.size());

    DockLayout read;
    REQUIRE(read.fromJson(layout.toJson()));
    CHECK(read.toJson() == layout.toJson());
}

std::string tabsOf(const DockLayout &layout, NodeId group)
{
    std::string out;

    for(const std::string &panel:layout.node(group)->panels)
        out+=(out.empty()?"":",")+panel;
    return out;
}

}//namespace

TEST_CASE("DockLayout: the first panel is the root group, Center adds a tab and makes it active")
{
    DockLayout layout;

    CHECK(layout.empty());
    CHECK(layout.dock("a", DockLayout::Root, DockArea::Left));
    REQUIRE(layout.root() != DockLayout::NoNode);
    CHECK(layout.node(layout.root())->kind == DockLayout::Kind::Group);
    CHECK(layout.dock("b", layout.root(), DockArea::Center));
    CHECK(layout.dock("c", layout.root(), DockArea::Center, 0.5f, 0));
    CHECK(tabsOf(layout, layout.root()) == "c,a,b");
    CHECK(layout.node(layout.root())->active == "c");
    CHECK(layout.nodeCount() == 1);
    checkLayout(layout);
}

TEST_CASE("DockLayout: an edge area splits the target, the new group on that side with its share")
{
    struct Case { DockArea area; DockLayout::Orientation orientation; int newChild; float fraction; };
    const Case cases[]={
        {DockArea::Left, DockLayout::Orientation::Horizontal, 0, 0.25f},
        {DockArea::Right, DockLayout::Orientation::Horizontal, 1, 0.75f},
        {DockArea::Top, DockLayout::Orientation::Vertical, 0, 0.25f},
        {DockArea::Bottom, DockLayout::Orientation::Vertical, 1, 0.75f}};

    for(const Case &c:cases)
    {
        DockLayout layout;
        layout.dock("a", DockLayout::Root, DockArea::Center);

        const NodeId a=layout.root();
        REQUIRE(layout.dock("b", a, c.area, 0.25f));

        const DockLayout::Node *split=layout.node(layout.root());
        REQUIRE(split->kind == DockLayout::Kind::Split);
        CHECK(split->orientation == c.orientation);
        CHECK(split->fraction == doctest::Approx(c.fraction));
        CHECK(split->children[1-c.newChild] == a);
        CHECK(split->children[c.newChild] == layout.groupOf("b"));
        checkLayout(layout);
    }
}

TEST_CASE("DockLayout: Root with an edge area docks beside the whole tree, the space's edge")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Right);

    const NodeId inner=layout.root();
    REQUIRE(layout.dock("out", DockLayout::Root, DockArea::Bottom, 0.2f));

    const DockLayout::Node *top=layout.node(layout.root());
    REQUIRE(top->kind == DockLayout::Kind::Split);
    CHECK(top->orientation == DockLayout::Orientation::Vertical);
    CHECK(top->children[0] == inner);
    CHECK(top->children[1] == layout.groupOf("out"));
    CHECK(top->fraction == doctest::Approx(0.8f));
    checkLayout(layout);
}

TEST_CASE("DockLayout: moving a group's last panel removes the group and collapses its split")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Right);

    const NodeId a=layout.groupOf("a");
    CHECK(layout.nodeCount() == 3);
    REQUIRE(layout.dock("b", a, DockArea::Center));
    CHECK(layout.root() == a);
    CHECK(tabsOf(layout, a) == "a,b");
    CHECK(layout.nodeCount() == 1);
    checkLayout(layout);
}

TEST_CASE("DockLayout: a move onto its own place, Center on a split and unknown targets are refused")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Right);

    const std::string before=layout.toJson();
    const NodeId b=layout.groupOf("b");

    CHECK_FALSE(layout.dock("b", b, DockArea::Center));
    CHECK_FALSE(layout.dock("b", b, DockArea::Left));
    CHECK_FALSE(layout.dock("a", layout.root(), DockArea::Center));
    CHECK_FALSE(layout.dock("a", 12345, DockArea::Left));
    CHECK_FALSE(layout.dock("", b, DockArea::Center));
    CHECK_FALSE(layout.dockGroup(b, b, DockArea::Left));
    CHECK_FALSE(layout.dockGroup(layout.root(), b, DockArea::Left));
    CHECK(layout.toJson() == before);

    // With a second tab the group stays, so splitting it with its own panel
    // is a move.
    layout.dock("c", b, DockArea::Center);
    CHECK(layout.dock("c", b, DockArea::Bottom));
    CHECK(tabsOf(layout, b) == "b");
    checkLayout(layout);
}

TEST_CASE("DockLayout: a panel moved beside the split its group's removal collapses lands beside what is left")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Right);

    const NodeId a=layout.groupOf("a");
    REQUIRE(layout.dock("b", layout.root(), DockArea::Top));

    const DockLayout::Node *top=layout.node(layout.root());
    REQUIRE(top->kind == DockLayout::Kind::Split);
    CHECK(top->orientation == DockLayout::Orientation::Vertical);
    CHECK(top->children[0] == layout.groupOf("b"));
    CHECK(top->children[1] == a);
    CHECK(layout.nodeCount() == 3);
    checkLayout(layout);
}

TEST_CASE("DockLayout: dockGroup merges a group's tabs, or moves the group beside a node")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Right);
    layout.dock("c", layout.groupOf("b"), DockArea::Center);
    layout.setActive("b");

    const NodeId a=layout.groupOf("a");
    const NodeId bc=layout.groupOf("b");

    SUBCASE("Center merges, the moved group's active tab active")
    {
        REQUIRE(layout.dockGroup(bc, a, DockArea::Center));
        CHECK(layout.root() == a);
        CHECK(tabsOf(layout, a) == "a,b,c");
        CHECK(layout.node(a)->active == "b");
        CHECK(layout.node(bc) == nullptr);
    }
    SUBCASE("an edge moves the group node itself")
    {
        REQUIRE(layout.dockGroup(bc, a, DockArea::Top));
        const DockLayout::Node *top=layout.node(layout.root());
        CHECK(top->orientation == DockLayout::Orientation::Vertical);
        CHECK(top->children[0] == bc);
        CHECK(top->children[1] == a);
    }
    SUBCASE("its own split as the target is beside the sibling")
    {
        REQUIRE(layout.dockGroup(bc, layout.root(), DockArea::Left, 0.3f));
        const DockLayout::Node *top=layout.node(layout.root());
        CHECK(top->orientation == DockLayout::Orientation::Horizontal);
        CHECK(top->children[0] == bc);
        CHECK(top->children[1] == a);
        CHECK(top->fraction == doctest::Approx(0.3f));
        CHECK(layout.nodeCount() == 3);
    }
    checkLayout(layout);
}

TEST_CASE("DockLayout: floating windows have trees of their own and go when emptied")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Center);

    const DockLayout::FloatId window=layout.floatPanel("b", Rect(10, 20, 300, 200));
    REQUIRE(window != DockLayout::NoFloat);
    REQUIRE(layout.floating().size() == 1);
    CHECK(layout.findFloating(window)->rect == Rect(10, 20, 300, 200));
    CHECK(layout.floatingOf(layout.groupOf("b")) == window);
    CHECK(layout.floatingOf(layout.groupOf("a")) == DockLayout::NoFloat);

    // Its only panel, floated again, is refused; a window takes splits.
    CHECK(layout.floatPanel("b", Rect()) == DockLayout::NoFloat);
    CHECK(layout.floatGroup(layout.groupOf("b"), Rect()) == DockLayout::NoFloat);
    REQUIRE(layout.dock("c", layout.groupOf("b"), DockArea::Right));
    CHECK(layout.floatingOf(layout.groupOf("c")) == window);
    CHECK(layout.setFloatingRect(window, Rect(1, 2, 3, 4)));
    CHECK_FALSE(layout.setFloatingRect(window, Rect(1, 2, 3, 4)));
    checkLayout(layout);

    // Docked again, the window empties and goes.
    REQUIRE(layout.dock("b", layout.groupOf("a"), DockArea::Center));
    REQUIRE(layout.dock("c", layout.groupOf("a"), DockArea::Left));
    CHECK(layout.floating().empty());
    checkLayout(layout);

    // A whole group floats out, and its split collapses.
    const DockLayout::FloatId second=layout.floatGroup(layout.groupOf("c"), Rect(5, 5, 50, 50));
    REQUIRE(second != DockLayout::NoFloat);
    CHECK(second != window);
    CHECK(layout.node(layout.root())->kind == DockLayout::Kind::Group);
    checkLayout(layout);
}

TEST_CASE("DockLayout: a hidden panel stays in place, its group shows while another tab does")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Center);
    layout.dock("c", layout.root(), DockArea::Center);
    layout.dock("d", layout.root(), DockArea::Right);

    const NodeId abc=layout.groupOf("a");
    layout.setActive("b");

    REQUIRE(layout.setHidden("b", true));
    CHECK_FALSE(layout.setHidden("b", true));
    CHECK(layout.groupOf("b") == abc);
    CHECK(layout.shownPanel(abc) == "c");
    layout.setHidden("c", true);
    CHECK(layout.shownPanel(abc) == "a");
    CHECK(layout.isShown(abc));
    layout.setHidden("a", true);
    CHECK(layout.shownPanel(abc) == "");
    CHECK_FALSE(layout.isShown(abc));
    CHECK(layout.isShown(layout.root()));
    layout.setHidden("d", true);
    CHECK_FALSE(layout.isShown(layout.root()));
    checkLayout(layout);

    CHECK(layout.setHidden("b", false));
    CHECK(layout.shownPanel(abc) == "b");
    CHECK(tabsOf(layout, abc) == "a,b,c");

    // Docking a hidden panel shows it.
    REQUIRE(layout.dock("a", layout.groupOf("d"), DockArea::Center));
    CHECK_FALSE(layout.isHidden("a"));
    checkLayout(layout);
}

TEST_CASE("DockLayout: removing the active tab activates its neighbour, and collapse and the split's setters")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Center);
    layout.dock("c", layout.root(), DockArea::Center);
    layout.setActive("b");

    const NodeId group=layout.root();
    REQUIRE(layout.remove("b"));
    CHECK(layout.node(group)->active == "c");
    CHECK_FALSE(layout.remove("b"));
    CHECK(layout.remove("c"));
    CHECK(layout.node(group)->active == "a");

    CHECK(layout.setCollapsed(group, true));
    CHECK_FALSE(layout.setCollapsed(group, true));
    CHECK(layout.node(group)->collapsed);

    layout.dock("e", group, DockArea::Left);

    const NodeId split=layout.root();
    CHECK_FALSE(layout.setCollapsed(split, true));
    CHECK(layout.setFixedSize(split, 0, 180));
    CHECK(layout.node(split)->fixedPane == 0);
    CHECK(layout.node(split)->fixedSize == 180);
    CHECK_FALSE(layout.setFixedSize(split, 0, 180));
    CHECK_FALSE(layout.setFixedSize(split, 2, 10));
    CHECK(layout.setSplitFraction(split, 1.5f));
    CHECK(layout.node(split)->fraction == 1.0f);
    CHECK(layout.node(split)->fixedPane == -1);
    CHECK_FALSE(layout.setSplitFraction(group, 0.5f));
    checkLayout(layout);

    REQUIRE(layout.remove("a"));
    REQUIRE(layout.remove("e"));
    CHECK(layout.empty());
    CHECK(layout.nodeCount() == 0);
}

TEST_CASE("DockLayout: the JSON round trip gives the same bytes on a fresh layout")
{
    DockLayout layout;
    layout.dock("scene", DockLayout::Root, DockArea::Center);
    layout.dock("game", layout.root(), DockArea::Center);
    layout.dock("hierarchy", DockLayout::Root, DockArea::Left, 0.2f);
    layout.dock("inspector", DockLayout::Root, DockArea::Right, 0.25f);
    layout.dock("console", layout.groupOf("scene"), DockArea::Bottom, 0.3f);
    layout.dock("log", layout.groupOf("console"), DockArea::Center);
    layout.setActive("console");
    layout.setHidden("log", true);
    layout.setCollapsed(layout.groupOf("inspector"), true);
    layout.setFixedSize(layout.node(layout.groupOf("hierarchy"))->parent, 0, 240);
    layout.floatPanel("profiler", Rect(100, 80, 400, 300));
    layout.dock("stats", layout.groupOf("profiler"), DockArea::Bottom);

    const std::string json=layout.toJson();
    DockLayout read;
    REQUIRE(read.fromJson(json));
    CHECK(read.toJson() == json);
    CHECK(read.panels() == layout.panels());
    CHECK(read.isHidden("log"));
    CHECK(read.node(read.groupOf("inspector"))->collapsed);
    CHECK(read.node(read.groupOf("console"))->active == "console");
    REQUIRE(read.floating().size() == 1);
    CHECK(read.floating()[0].rect == Rect(100, 80, 400, 300));
    checkLayout(read);

    // Read into a layout that had nodes, the ids go on counting: none of
    // the old ids comes back.
    const NodeId oldRoot=layout.root();
    REQUIRE(layout.fromJson(json));
    CHECK(layout.root() > oldRoot);
    CHECK(layout.toJson() == json);
}

TEST_CASE("DockLayout: fromJson drops duplicates, empty groups and one-child splits, ignores unknown keys")
{
    DockLayout layout;
    REQUIRE(layout.fromJson(R"({"version":1,"extra":true,"root":{"split":"horizontal","fraction":0.25,
        "children":[{"tabs":["a","b","a",""],"active":"zz","hidden":["b","q"]},
                    {"split":"vertical","children":[{"tabs":["b"]},{"tabs":["c"],"collapsed":true}]}]},
        "floating":[{"rect":[1,2,3,4],"root":{"tabs":["a"]}},{"rect":[0,0,9,9],"root":{"tabs":["d"]}}]})"));

    const DockLayout::Node *top=layout.node(layout.root());
    REQUIRE(top->kind == DockLayout::Kind::Split);
    CHECK(tabsOf(layout, top->children[0]) == "a,b");
    CHECK(layout.node(top->children[0])->active == "a");
    CHECK(layout.isHidden("b"));
    CHECK_FALSE(layout.contains("q"));
    // The vertical split lost its "b" child, so "c" took its place.
    CHECK(top->children[1] == layout.groupOf("c"));
    CHECK(layout.node(layout.groupOf("c"))->collapsed);
    REQUIRE(layout.floating().size() == 1);
    CHECK(layout.floating()[0].rect == Rect(0, 0, 9, 9));
    checkLayout(layout);
}

TEST_CASE("DockLayout: text that is no layout is refused and the layout kept")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Left);

    const std::string before=layout.toJson();
    std::string deep="{\"tabs\":[\"x\"]}";
    for(int i=0; i < 100; ++i)
        deep="{\"split\":\"vertical\",\"children\":["+deep+",{\"tabs\":[\"y"+std::to_string(i)+"\"]}]}";

    const char *bad[]={
        "", "[]", "{", "{\"root\":null}", "{\"version\":2,\"root\":null}",
        "{\"version\":1}",
        "{\"version\":1,\"root\":{\"split\":\"diagonal\",\"children\":[null,null]}}",
        "{\"version\":1,\"root\":{\"split\":\"vertical\",\"children\":[null]}}",
        "{\"version\":1,\"root\":{\"split\":\"vertical\",\"fixedPane\":3,\"children\":[null,null]}}",
        "{\"version\":1,\"root\":{\"tabs\":\"a\"}}",
        "{\"version\":1,\"root\":{\"tabs\":[1]}}",
        "{\"version\":1,\"root\":null,\"floating\":[{\"rect\":[1,2,3],\"root\":null}]}",
        "{\"version\":1,\"root\":null,\"floating\":{}}"};

    for(const char *text:bad)
    {
        CHECK_FALSE(layout.fromJson(text));
        CHECK(layout.toJson() == before);
    }
    CHECK_FALSE(layout.fromJson("{\"version\":1,\"root\":"+deep+"}"));
    CHECK(layout.toJson() == before);

    // An empty layout is a layout.
    CHECK(layout.fromJson("{\"version\":1,\"root\":null,\"floating\":[]}"));
    CHECK(layout.empty());
}

TEST_CASE("DockLayout: prune takes out the panels the app does not know")
{
    DockLayout layout;
    layout.dock("a", DockLayout::Root, DockArea::Center);
    layout.dock("b", layout.root(), DockArea::Right);
    layout.dock("c", layout.groupOf("a"), DockArea::Center);
    layout.floatPanel("d", Rect(0, 0, 10, 10));

    layout.prune([](const std::string &panel) { return panel != "b" && panel != "d"; });
    CHECK(layout.panels() == std::vector<std::string>{"a", "c"});
    CHECK(layout.floating().empty());
    CHECK(layout.nodeCount() == 1);
    checkLayout(layout);
}

TEST_CASE("DockLayout: random operations keep every invariant and the JSON round trip")
{
    std::mt19937 random(20261207);
    DockLayout layout;
    const char *names[]={"p0", "p1", "p2", "p3", "p4", "p5", "p6", "p7"};
    const DockArea areas[]={DockArea::Center, DockArea::Left, DockArea::Right, DockArea::Top, DockArea::Bottom};

    auto anyNode=[&]() -> NodeId
    {
        std::vector<NodeId> ids;
        std::function<void(NodeId)> walk=[&](NodeId id)
        {
            const DockLayout::Node *node=layout.node(id);
            if(!node)
                return;
            ids.push_back(id);
            if(node->kind == DockLayout::Kind::Split)
            {
                walk(node->children[0]);
                walk(node->children[1]);
            }
        };
        walk(layout.root());
        for(const DockLayout::Floating &floating:layout.floating())
            walk(floating.root);
        ids.push_back(DockLayout::Root);
        return ids[random()%ids.size()];
    };

    for(int step=0; step < 3000; ++step)
    {
        const std::string panel=names[random()%8];
        const NodeId target=anyNode();

        switch(random()%9)
        {
        case 0: case 1: case 2:
            layout.dock(panel, target, areas[random()%5], 0.1f*(float)(random()%11));
            break;
        case 3:
            if(target != DockLayout::Root)
                layout.dockGroup(target, anyNode(), areas[random()%5]);
            break;
        case 4:
            if(random()%2)
                layout.floatPanel(panel, Rect((int)(random()%100), 0, 50, 50));
            else if(target != DockLayout::Root)
                layout.floatGroup(target, Rect(0, (int)(random()%100), 50, 50));
            break;
        case 5:
            layout.remove(panel);
            break;
        case 6:
            layout.setHidden(panel, random()%2);
            break;
        case 7:
            layout.setActive(panel);
            layout.setCollapsed(target, random()%2);
            break;
        case 8:
        {
            DockLayout read;
            REQUIRE(read.fromJson(layout.toJson()));
            layout=read;
            break;
        }
        }
        checkLayout(layout);
        if(layout.nodeCount() > 64)
            FAIL("the layout grew past its panels: ", layout.nodeCount(), " nodes");
    }
}

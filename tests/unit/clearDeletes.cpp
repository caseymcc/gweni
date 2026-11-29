/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  What ScrollControl::clear() on a plain ScrollControl, TreeControl::clear()
 *  and CollapsibleCategory::remove(name) / remove(button) take away is
 *  deleted, on a real Canvas drawn by the StubSkin on a StubRenderer (#923):
 *  once the delayed deletes have run, no control they took is found by its id
 *  (Base::getControlById), and the live controls (liveControlCount()) and the
 *  live primitive and text ids are back where they were before those
 *  controls were added. A clear() that only detached left every one of them
 *  alive, off the tree, holding its ids. What is not taken stays: the
 *  ScrollControl, the tree and the category, and a category's other entries.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/collapsibleCategory.h>
#include <gweni/controls/collapsibleList.h>
#include <gweni/controls/label.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/treeControl.h>
#include <gweni/controls/treeNode.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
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

    void settle()
    {
        for(int i=0; i < 3; ++i)
        {
            canvas->updateCanvas();
            canvas->renderCanvas();
        }
    }
};

//! What a test compares before the controls are added and after they are
//! taken away.
struct Counts
{
    size_t controls;
    size_t primitives;
    size_t texts;

    static Counts now()
    {
        const test::IdBankCounts ids=test::IdBankCounts::now();

        return {controls::liveControlCount(), ids.livePrimitives(), ids.liveTexts()};
    }
};

//! The ids of \p control and every control under it.
void subtreeIds(controls::Base *control, std::vector<size_t> &ids)
{
    ids.push_back(control->getControlId());
    for(controls::Base *child : control->getChildren())
        subtreeIds(child, ids);
}

//! The ids of \p control's children's subtrees (getChildren(), an inner
//! panel's), not its own.
std::vector<size_t> childrenIds(controls::Base *control)
{
    std::vector<size_t> ids;

    for(controls::Base *child : control->getChildren())
        subtreeIds(child, ids);
    return ids;
}

//! How many of \p ids still name a live control.
size_t stillAlive(const std::vector<size_t> &ids)
{
    size_t alive=0;

    for(size_t id : ids)
    {
        if(controls::Base::getControlById(id))
            ++alive;
    }
    return alive;
}

void checkBack(const Counts &before)
{
    const Counts after=Counts::now();

    CHECK(after.controls == before.controls);
    CHECK(after.primitives == before.primitives);
    CHECK(after.texts == before.texts);
}

}//namespace

TEST_CASE("clear deletes: ScrollControl::clear() on a plain ScrollControl deletes its content")
{
    Scene scene;
    controls::ScrollControl *scroll=scene.canvas->newChild<controls::ScrollControl>();

    scroll->setPos(10, 10);
    scroll->setSize(200, 150);
    scene.settle();

    const Counts before=Counts::now();

    for(int i=0; i < 12; ++i)
    {
        controls::Label *label=scroll->newChild<controls::Label>();

        label->setText("Row");
        label->setDock(DockPosition::Top);
    }
    scroll->newChild<controls::Button>()->setText("Button");
    scene.settle();

    const std::vector<size_t> taken=childrenIds(scroll);

    REQUIRE(taken.size() >= 13);
    REQUIRE(Counts::now().controls > before.controls);

    scroll->clear();
    scene.settle();

    CHECK(stillAlive(taken) == 0);
    CHECK(scroll->getChildren().empty());
    checkBack(before);
}

TEST_CASE("clear deletes: TreeControl::clear() deletes its nodes")
{
    Scene scene;
    controls::TreeControl *tree=scene.canvas->newChild<controls::TreeControl>();

    tree->setPos(10, 10);
    tree->setSize(200, 300);
    scene.settle();

    const Counts before=Counts::now();

    for(int i=0; i < 4; ++i)
    {
        controls::TreeNode *node=tree->addNode("Node");

        node->addNode("Leaf")->addNode("Deeper");
        node->addNode("Leaf");
        node->open();
    }
    scene.settle();

    // getChildren() is the tree's ScrollControl's inner panel's: the nodes
    const std::vector<size_t> taken=childrenIds(tree);

    REQUIRE(taken.size() >= 4*4);

    tree->clear();
    scene.settle();

    CHECK(stillAlive(taken) == 0);
    checkBack(before);

    // the tree still takes nodes
    tree->addNode("Again");
    scene.settle();
    CHECK(Counts::now().controls > before.controls);
}

TEST_CASE("clear deletes: CollapsibleCategory::remove(name) and remove(button) delete the entry")
{
    Scene scene;
    controls::CollapsibleList *list=scene.canvas->newChild<controls::CollapsibleList>();

    list->setPos(10, 10);
    list->setSize(200, 300);

    controls::CollapsibleCategory *category=list->add("Category");

    category->add("Kept");
    scene.settle();

    const Counts before=Counts::now();
    controls::CategoryButton *byName=category->add("ByName");
    controls::CategoryButton *byButton=category->add("ByButton");

    scene.settle();

    std::vector<size_t> taken;

    subtreeIds(byName, taken);
    subtreeIds(byButton, taken);
    REQUIRE(Counts::now().controls > before.controls);

    category->remove("ByName");
    category->remove(byButton);
    scene.settle();

    CHECK(stillAlive(taken) == 0);
    checkBack(before);
}

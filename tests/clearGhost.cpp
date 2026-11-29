/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  What ScrollControl::clear() on a plain ScrollControl, TreeControl::clear()
 *  and CollapsibleCategory::remove(name) / remove(button) take away leaves
 *  nothing drawn (#923): with the textured skin, once the delayed deletes
 *  have run, the canvas draws byte for byte as it did before that content was
 *  added. A clear() that only detached left the content alive off the tree
 *  with its slots still in the renderer's mirror, drawn where they were last
 *  written. tests/unit/clearDeletes.cpp holds the same calls to the controls
 *  and ids they give back.
 */
#include <doctest/doctest.h>

#include "gpuRenderer.h"

#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/collapsibleCategory.h>
#include <gweni/controls/collapsibleList.h>
#include <gweni/controls/label.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/treeControl.h>
#include <gweni/controls/treeNode.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <functional>
#include <vector>

namespace
{

struct Scene
{
    gweni::skin::textured::TexturedSkin *skin;
    gweni::controls::Canvas *canvas;

    Scene()
    {
        const gweni::Point viewSize=gweni::test::viewSize();

        skin=new gweni::skin::textured::TexturedSkin(&gweni::test::gpuRenderer());
        REQUIRE(skin->init("DefaultSkin.json"));
        skin->setDefaultFont("OpenSans.ttf", 11);

        canvas=new gweni::controls::Canvas(skin);
        canvas->setSize(viewSize.x, viewSize.y);
    }

    ~Scene()
    {
        delete canvas;
        delete skin;

        gweni::renderer::SlotRenderer &renderer=gweni::test::gpuRenderer();

        renderer.begin();
        renderer.end();
    }

    std::vector<uint8_t> settle()
    {
        std::vector<uint8_t> pixels;

        for(int i=0; i < 3; ++i)
        {
            gweni::test::clearView(gweni::Color(0, 0, 0, 255));
            canvas->updateCanvas();
            canvas->renderCanvas();
        }
        gweni::test::readView(pixels);
        return pixels;
    }
};

size_t differingBytes(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b)
{
    REQUIRE(a.size() == b.size());

    size_t differing=0;

    for(size_t i=0; i < a.size(); ++i)
    {
        if(a[i] != b[i])
            ++differing;
    }
    return differing;
}

//! The scene's frame with its containers empty, then with \p fill's content
//! drawn (which must differ, so the content showed), then after \p take: the
//! first again.
void checkNoGhost(Scene &scene, const std::function<void()> &fill,
    const std::function<void()> &take)
{
    const std::vector<uint8_t> empty=scene.settle();

    fill();
    const std::vector<uint8_t> filled=scene.settle();

    REQUIRE(differingBytes(empty, filled) > 0);

    take();
    const std::vector<uint8_t> after=scene.settle();

    CHECK(differingBytes(empty, after) == 0);
}

}//namespace

TEST_CASE("Clear ghost: ScrollControl::clear() leaves nothing of its content drawn")
{
    Scene scene;
    gweni::controls::ScrollControl *scroll=scene.canvas->newChild<gweni::controls::ScrollControl>();

    scroll->setPos(10, 10);
    scroll->setSize(200, 150);

    checkNoGhost(scene,
        [&]()
        {
            for(int i=0; i < 12; ++i)
            {
                gweni::controls::Label *label=scroll->newChild<gweni::controls::Label>();

                label->setText("Row");
                label->setDock(gweni::DockPosition::Top);
            }
            gweni::controls::Button *button=scroll->newChild<gweni::controls::Button>();

            button->setText("Button");
            button->setDock(gweni::DockPosition::Top);
        },
        [&]() { scroll->clear(); });
}

TEST_CASE("Clear ghost: TreeControl::clear() leaves nothing of its nodes drawn")
{
    Scene scene;
    gweni::controls::TreeControl *tree=scene.canvas->newChild<gweni::controls::TreeControl>();

    tree->setPos(10, 10);
    tree->setSize(200, 300);

    checkNoGhost(scene,
        [&]()
        {
            for(int i=0; i < 4; ++i)
            {
                gweni::controls::TreeNode *node=tree->addNode("Node");

                node->addNode("Leaf")->addNode("Deeper");
                node->addNode("Leaf");
                node->open();
            }
        },
        [&]() { tree->clear(); });
}

TEST_CASE("Clear ghost: CollapsibleCategory::remove() leaves nothing of the entries drawn")
{
    Scene scene;
    gweni::controls::CollapsibleList *list=scene.canvas->newChild<gweni::controls::CollapsibleList>();

    list->setPos(10, 10);
    list->setSize(200, 300);

    gweni::controls::CollapsibleCategory *category=list->add("Category");

    category->add("Kept");

    gweni::controls::CategoryButton *byButton=nullptr;

    checkNoGhost(scene,
        [&]()
        {
            category->add("ByName");
            byButton=category->add("ByButton");
        },
        [&]()
        {
            category->remove("ByName");
            category->remove(byButton);
        });
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  ToolBar's vertical orientation and its alignment, on the StubRenderer. A
 *  vertical bar lays its items out in a column, each its preferred height
 *  and the content width (an addControl item its preferred width, centred),
 *  its separators horizontal rules across it; its preferred width is the
 *  widest item's and its preferred height the column that shows every item.
 *  As its container shortens the Normal items overflow from the bottom one
 *  at a time, the overflow button shown at the bottom, each in one
 *  update-phase pass with layout verification finding nothing, and
 *  lengthened they come back in order; an item the overflow shows again has
 *  the width the bar has now, its parts laid out at it. The overflow
 *  button's menu opens on its right. Up and Down move the focus over the
 *  tool items (Left and Right are not taken), and in a horizontal bar Up and
 *  Down are not taken. setAlignment(Center) and (End) put the block of
 *  shown items in the middle and at the end of the room the overflow button
 *  leaves, in a row and in a column, and below the length the items need it
 *  is Start's. A bar turned vertical and back has its first bounds again.
 */
#include "headlessFixture.h"

#include <gweni/controls/menu.h>
#include <gweni/controls/separator.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/toolBar.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;
using controls::ToolBar;
using controls::ToolBarAlignment;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;
    controls::Base *box;
    ToolBar *bar;

    float clock=nextClock();

    static float nextClock()
    {
        static float start=500.0f;

        start+=1000.0f;
        return start;
    }

    explicit Scene(bool vertical)
    {
        platform::setTimeSource([this]() { return clock; });
        controls::setLayoutVerify(true);
        canvas=new controls::Canvas(&skin);
        canvas->setSize(1200, 900);
        box=canvas->newChild<controls::Base>();
        box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        box->setBounds(0, 0, vertical?200:1100, vertical?800:100);
        bar=box->newChild<ToolBar>();
        if(vertical)
        {
            bar->setDock(DockPosition::Left);
            bar->setOrientation(ToolBar::Orientation::Vertical);
        }
    }

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        controls::setLayoutVerify(false);
        platform::setTimeSource(nullptr);
    }

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        frame();
    }

    const controls::LayoutStats &frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
        return canvas->getLayoutStats();
    }

    void settle()
    {
        for(int i=0; i < 10 && frame().passes != 0; ++i)
            ;
    }

    std::string shown() const
    {
        std::string s;

        for(controls::Base *item : bar->getItems())
        {
            if(item->hidden())
                continue;
            if(!s.empty())
                s+=" ";
            s+=gweni_cast<controls::Separator>(item)?"|":item->getName();
        }
        if(!bar->getOverflowButton()->hidden())
            s+=s.empty()?"+":" +";
        return s;
    }

    //! The container's height (a vertical bar's) or width.
    void setLength(int length)
    {
        if(bar->isVertical())
            box->setBounds(0, 0, 200, length);
        else
            box->setBounds(0, 0, length, 100);
    }
};

void checkOnePass(const controls::LayoutStats &stats)
{
    INFO("re-dirtied by " << std::string(stats.redirtiedType?stats.redirtiedType:"none")
        << "#" << stats.redirtiedId);
    CHECK(stats.passes == 1);
    CHECK(stats.redirtiedType == nullptr);
    CHECK_FALSE(stats.renderLayout);
}

controls::ToolButton *button(ToolBar *bar, const char *name, const char *text=nullptr)
{
    controls::ToolButton *b=bar->addButton(text?text:(std::string(name)+" button"));

    b->setName(name);
    return b;
}

//! a b | c d | e f
void fill(ToolBar *bar)
{
    button(bar, "a1");
    button(bar, "b1", "a wider b1 button");
    bar->addSeparator();
    button(bar, "c1");
    button(bar, "d1");
    bar->addSeparator();
    button(bar, "e1");
    button(bar, "f1");
}

}//namespace

TEST_CASE("ToolBar vertical: the items are a column, its separators horizontal")
{
    Scene scene(true);
    ToolBar *bar=scene.bar;

    fill(bar);
    controls::TextBox *search=bar->newChild<controls::TextBox>();
    search->setWidth(40);
    search->setName("search");
    bar->addControl(search);
    scene.settle();

    const std::vector<controls::Base *> &items=bar->getItems();
    const int content=bar->getWidth()-2*ToolBar::Padding;
    int widest=0;

    for(controls::Base *item : items)
    {
        if(!gweni_cast<controls::Separator>(item))
            widest=std::max(widest, item->getPreferredSize().width);
    }
    CHECK(widest > items[0]->getPreferredSize().width);
    CHECK(bar->getPreferredSize().width == widest+2*ToolBar::Padding);
    CHECK(bar->getWidth() == bar->getPreferredSize().width);
    CHECK(scene.shown() == "a1 b1 | c1 d1 | e1 f1 search");

    int y=ToolBar::Padding;
    for(size_t i=0; i < items.size(); ++i)
    {
        controls::Base *item=items[i];
        INFO("item " << i);

        if(auto *separator=gweni_cast<controls::Separator>(item))
        {
            CHECK(separator->isHorizontal());
            CHECK(item->getHeight() == 1);
            CHECK(item->getY() == y+(ToolBar::SeparatorSlot-1)/2);
            CHECK(item->getX() == ToolBar::Padding+ToolBar::SeparatorInset);
            CHECK(item->getWidth() == content-2*ToolBar::SeparatorInset);
            y+=ToolBar::SeparatorSlot+ToolBar::Spacing;
            continue;
        }
        CHECK(item->getY() == y);
        CHECK(item->getHeight() == item->getPreferredSize().height);
        if(item == search)
        {
            CHECK(item->getWidth() == search->getPreferredSize().width);
            CHECK(item->getX() == ToolBar::Padding+(content-item->getWidth())/2);
        }
        else
        {
            CHECK(item->getX() == ToolBar::Padding);
            CHECK(item->getWidth() == content);
        }
        y+=item->getHeight()+ToolBar::Spacing;
    }
    CHECK(bar->getPreferredSize().height == y-ToolBar::Spacing+ToolBar::Padding);
    CHECK(bar->fullLength() == bar->getPreferredSize().height);
}

TEST_CASE("ToolBar vertical: Normal items overflow from the bottom one at a time, in one pass, and come back")
{
    Scene scene(true);
    ToolBar *bar=scene.bar;

    fill(bar);
    scene.settle();

    const size_t failures=controls::layoutVerifyFailures();
    const int full=bar->fullLength();
    const int item=bar->getItems()[0]->getHeight();
    const int button=bar->getOverflowButton()->getPreferredSize().height;
    const int width=bar->getPreferredSize().width;
    const auto rowOf=[&](int items, int separators)
        {
            return 2*ToolBar::Padding+items*item+separators*ToolBar::SeparatorSlot
                +(items+separators)*ToolBar::Spacing+button;
        };
    const std::vector<std::pair<int, std::string>> steps=
    {
        {full-1, "a1 b1 | c1 d1 | e1 +"},
        {rowOf(5, 2)-1, "a1 b1 | c1 d1 +"},
        {rowOf(4, 1)-1, "a1 b1 | c1 +"},
        {rowOf(3, 1)-1, "a1 b1 +"},
        {rowOf(2, 0)-1, "a1 +"},
    };

    scene.setLength(full);
    scene.settle();
    REQUIRE(scene.shown() == "a1 b1 | c1 d1 | e1 f1");

    for(const auto &step : steps)
    {
        INFO("height " << step.first);
        scene.setLength(step.first);
        checkOnePass(scene.frame());
        CHECK(scene.shown() == step.second);
        CHECK(bar->getHeight() == step.first);
        CHECK(bar->getPreferredSize().width == width);
        CHECK(controls::layoutVerifyFailures() == failures);
        CHECK(scene.frame().passes == 0);

        controls::Base *overflow=bar->getOverflowButton();

        CHECK(overflow->getY() == step.first-ToolBar::Padding-button);
        CHECK(overflow->getHeight() == button);
        CHECK(overflow->getX() == ToolBar::Padding);
        CHECK(overflow->getWidth() == width-2*ToolBar::Padding);
    }

    // the bar's width changed while f1 was overflowed: shown again it has it
    const int wider=width+30;

    bar->setWidth(wider);
    bar->setSizeFlags({SizeFlag::Fixed, SizeFlag::Elastic});
    checkOnePass(scene.frame());
    CHECK(controls::layoutVerifyFailures() == failures);

    for(size_t n=steps.size(); n > 0; --n)
    {
        const int length=(n > 1)?steps[n-2].first:full;
        INFO("height " << length);
        scene.setLength(length);
        checkOnePass(scene.frame());
        CHECK(scene.shown() == ((n > 1)?steps[n-2].second:"a1 b1 | c1 d1 | e1 f1"));
        CHECK(controls::layoutVerifyFailures() == failures);
    }
    for(controls::Base *shown : bar->getItems())
    {
        if(!gweni_cast<controls::Separator>(shown))
            CHECK(shown->getWidth() == wider-2*ToolBar::Padding);
    }
    CHECK(bar->getOverflowButton()->hidden());
}

TEST_CASE("ToolBar vertical: the overflow menu opens on the button's right")
{
    Scene scene(true);
    ToolBar *bar=scene.bar;

    fill(bar);
    scene.settle();
    scene.setLength(bar->fullLength()-1);
    scene.settle();
    REQUIRE_FALSE(bar->getOverflowButton()->hidden());

    bar->getOverflowButton()->openMenu(controls::MenuFocus::None);
    scene.frame();

    controls::Menu *menu=bar->getOverflowButton()->getMenu();
    const Rect button=bar->getOverflowButton()->getCanvasBounds();
    const Rect placed=menu->getCanvasBounds();

    REQUIRE_FALSE(menu->hidden());
    CHECK(placed.x >= button.x+button.w);
    CHECK(placed.y == button.y);
}

TEST_CASE("ToolBar vertical: Up and Down move the focus, Left and Right are not taken")
{
    Scene scene(true);
    ToolBar *bar=scene.bar;

    fill(bar);
    scene.settle();

    std::vector<controls::Base *> order;
    for(controls::Base *item : bar->getItems())
    {
        if(!gweni_cast<controls::Separator>(item))
            order.push_back(item);
    }

    order[0]->focus();
    scene.frame();
    for(size_t i=1; i < order.size(); ++i)
    {
        scene.key(keys::Down);
        CHECK(KeyboardFocus == order[i]);
    }
    scene.key(keys::Down);
    CHECK(KeyboardFocus == order.back());
    scene.key(keys::Up);
    CHECK(KeyboardFocus == order[order.size()-2]);
    scene.key(keys::Left);
    CHECK(KeyboardFocus == order[order.size()-2]);
    scene.key(keys::Right);
    CHECK(KeyboardFocus == order[order.size()-2]);
    scene.key(keys::Home);
    CHECK(KeyboardFocus == order.front());

    // a row leaves Up and Down alone
    bar->setOrientation(ToolBar::Orientation::Horizontal);
    scene.settle();
    order[0]->focus();
    scene.frame();
    scene.key(keys::Down);
    CHECK(KeyboardFocus == order[0]);
    scene.key(keys::Right);
    CHECK(KeyboardFocus == order[1]);
}

TEST_CASE("ToolBar: Center and End place the block of shown items, in a row and a column")
{
    for(const bool vertical : {false, true})
    {
        INFO("vertical " << vertical);
        Scene scene(vertical);
        ToolBar *bar=scene.bar;

        fill(bar);
        scene.settle();

        const Dim along=vertical?Dim::Y:Dim::X;
        const auto pos=[&](const controls::Base *c) { return (along == Dim::X)?c->getX():c->getY(); };
        const auto len=[&](const controls::Base *c) { return (along == Dim::X)?c->getWidth():c->getHeight(); };
        const int block=bar->fullLength()-2*ToolBar::Padding;
        const int length=bar->fullLength()+60;
        controls::Base *first=bar->getItems().front();
        controls::Base *last=bar->getItems().back();

        scene.setLength(length);
        scene.settle();
        CHECK(len(bar) == length);
        CHECK(pos(first) == ToolBar::Padding);

        bar->setAlignment(ToolBarAlignment::Center);
        checkOnePass(scene.frame());
        CHECK(pos(first) == ToolBar::Padding+30);
        CHECK(pos(last)+len(last) == ToolBar::Padding+30+block);

        bar->setAlignment(ToolBarAlignment::End);
        checkOnePass(scene.frame());
        CHECK(pos(first) == ToolBar::Padding+60);
        CHECK(pos(last)+len(last) == length-ToolBar::Padding);
        CHECK(bar->getItemAlignment() == ToolBarAlignment::End);

        // with the overflow button the room is what it leaves: End is
        // against it, and the button stays at the end
        controls::Base *overflow=bar->getOverflowButton();

        scene.setLength(bar->fullLength()-1);
        checkOnePass(scene.frame());
        REQUIRE_FALSE(overflow->hidden());
        const int button=len(overflow);
        CHECK(pos(overflow)+button == bar->fullLength()-1-ToolBar::Padding);

        controls::Base *lastShown=nullptr;
        for(controls::Base *item : bar->getItems())
        {
            if(!item->hidden())
                lastShown=item;
        }
        REQUIRE(lastShown != nullptr);
        CHECK(pos(lastShown)+len(lastShown)+ToolBar::Spacing == pos(overflow));

        bar->setAlignment(ToolBarAlignment::Center);
        checkOnePass(scene.frame());
        const int room=bar->fullLength()-1-2*ToolBar::Padding-button-ToolBar::Spacing;
        const int shownLength=pos(lastShown)+len(lastShown)-pos(first);
        CHECK(pos(first) == ToolBar::Padding+(room-shownLength)/2);

        // below what the AlwaysShow items need: Start's
        bar->setOverflowPriority(first, controls::OverflowPriority::AlwaysShow);
        bar->setOverflowPriority(bar->getItems()[1], controls::OverflowPriority::AlwaysShow);
        scene.setLength(bar->minimumLength()-10);
        scene.settle();
        CHECK(pos(first) == ToolBar::Padding);
    }
}

TEST_CASE("ToolBar: turned vertical and back, a bar has its first bounds again")
{
    Scene scene(false);
    ToolBar *bar=scene.bar;

    fill(bar);
    scene.settle();

    std::vector<Rect> before;
    for(controls::Base *item : bar->getItems())
        before.push_back(item->getBounds());
    const Rect barBefore=bar->getBounds();

    bar->setOrientation(ToolBar::Orientation::Vertical);
    scene.settle();
    CHECK(bar->getItems()[0]->getY() != bar->getItems()[1]->getY());
    CHECK(gweni_cast<controls::Separator>(bar->getItems()[2])->isHorizontal());

    bar->setOrientation(ToolBar::Orientation::Horizontal);
    scene.settle();
    CHECK((bar->getBounds() == barBefore));
    for(size_t i=0; i < before.size(); ++i)
    {
        INFO("item " << i);
        CHECK((bar->getItems()[i]->getBounds() == before[i]));
    }
    CHECK_FALSE(gweni_cast<controls::Separator>(bar->getItems()[2])->isHorizontal());
}

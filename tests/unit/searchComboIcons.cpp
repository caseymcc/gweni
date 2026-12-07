/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SearchComboBox option icons, on a real Canvas with the stub skin.
 *
 *  A box whose options have no icon gives its rows no icon panel and its text
 *  ComboBox's inset. Once an option has one, every row binds an icon panel
 *  IconSize square at the left of an icon column (its text inset by the
 *  column), showing its option's icon and nothing for an option, header or
 *  row without one; a keystroke that binds rows again makes no control. A
 *  single-select box keeps a column before its text showing the selection's
 *  icon, which follows each pick and clears for an option with none, and the
 *  box is wider by the column. A multi-select pick's chip shows its option's
 *  icon at IconSize before its label, and a plain multi-select box keeps no
 *  column of its own.
 */
#include "headlessFixture.h"

#include <gweni/controls/chip.h>
#include <gweni/controls/imagePanel.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;
using controls::ImagePanel;
using controls::SearchComboBox;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    float clock=10.0f;

    Scene()
    {
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 600);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    //! Apple (a.png), Bean (b.png), Cherry (none), Carrot (b.png).
    SearchComboBox *box(bool icons)
    {
        SearchComboBox *box=canvas->newChild<SearchComboBox>();

        box->setSizeFlags({SizeFlag::Shrink, SizeFlag::Fixed});
        box->setPos(20, 20);
        box->addOption("Apple", "apple", "", icons?"a.png":"");
        box->addOption("Bean", "bean", "", icons?"b.png":"");
        box->addOption("Cherry", "cherry");
        box->addOption("Carrot", "carrot", "", icons?"b.png":"");
        frame();
        return box;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void clickOn(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        clock+=1.0f;
        canvas->inputMouseMoved(at.x+control->getWidth()/2, at.y+control->getHeight()/2, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    void type(const char *text)
    {
        for(const char *c=text; *c; ++c)
        {
            canvas->inputCharacter(static_cast<UnicodeChar>(*c));
            frame();
        }
    }
};

controls::internal::SearchComboBoxRow *rowAt(SearchComboBox *box, size_t position)
{
    return gweni_cast<controls::internal::SearchComboBoxRow>(box->getOptionsList()->rowForItem(position));
}

//! The icon each shown row's panel holds ("-" for no panel).
std::vector<String> rowIcons(SearchComboBox *box)
{
    std::vector<String> icons;

    for(size_t i=0; i < box->shownRowCount(); ++i)
    {
        controls::internal::SearchComboBoxRow *row=rowAt(box, i);

        REQUIRE(row);
        icons.push_back(row->getIconPanel()?row->getIconPanel()->getImage():String("-"));
    }
    return icons;
}

}//namespace

TEST_CASE("SearchComboBox icons: no icon, no panel and ComboBox's text inset")
{
    Scene scene;
    SearchComboBox *box=scene.box(false);

    CHECK(!box->hasIcons());
    CHECK(!box->getIconPanel());
    CHECK(box->getTextPadding().left == SearchComboBox::ChevronInset);
    scene.clickOn(box);
    REQUIRE(box->isListOpen());
    CHECK(rowIcons(box) == std::vector<String>{"-", "-", "-", "-"});
}

TEST_CASE("SearchComboBox icons: every row binds its option's icon in a column, a keystroke making no control")
{
    Scene scene;
    SearchComboBox *box=scene.box(true);

    box->setFilterable(true);
    scene.frame();
    CHECK(box->hasIcons());
    scene.clickOn(box);
    REQUIRE(box->isListOpen());
    CHECK(rowIcons(box) == std::vector<String>{"a.png", "b.png", "", "b.png"});

    controls::internal::SearchComboBoxRow *row=rowAt(box, 0);
    ImagePanel *icon=row->getIconPanel();

    REQUIRE(icon);
    CHECK(icon->getWidth() == SearchComboBox::IconSize);
    CHECK(icon->getHeight() == SearchComboBox::IconSize);
    // the text starts after the column
    CHECK(row->getTextPadding().left >= icon->right()+SearchComboBox::IconGap);
    CHECK(icon->getY() == (row->getHeight()-SearchComboBox::IconSize)/2);

    const size_t controls=controls::liveControlCount();

    // "c": Cherry and Carrot, the rows bound again
    box->getField()->onSelectAll(box->getField());
    scene.type("c");
    CHECK(rowIcons(box) == std::vector<String>{"", "b.png"});
    CHECK(controls::liveControlCount() == controls);
}

TEST_CASE("SearchComboBox icons: the box shows the selection's icon before its text, wider by the column")
{
    Scene plainScene;
    SearchComboBox *plain=plainScene.box(false);
    Scene scene;
    SearchComboBox *box=scene.box(true);

    REQUIRE(box->getIconPanel());
    CHECK(box->getIconPanel()->getImage() == "a.png");
    CHECK(box->getTextPadding().left == SearchComboBox::ChevronInset+SearchComboBox::IconSize+
        SearchComboBox::IconGap);
    CHECK(box->getWidth() == plain->getWidth()+SearchComboBox::IconSize+SearchComboBox::IconGap);

    box->setSelectedIndex(1);
    scene.frame();
    CHECK(box->getIconPanel()->getImage() == "b.png");
    // no icon: nothing shown in the column
    box->setSelectedIndex(2);
    scene.frame();
    CHECK(box->getIconPanel()->getImage() == "");
    CHECK(box->getTextPadding().left == SearchComboBox::ChevronInset+SearchComboBox::IconSize+
        SearchComboBox::IconGap);

    // a pick from the list
    scene.clickOn(box);
    REQUIRE(box->isListOpen());
    scene.clickOn(rowAt(box, 0));
    CHECK(box->getSelectedIndex() == 0);
    CHECK(box->getIconPanel()->getImage() == "a.png");
}

TEST_CASE("SearchComboBox icons: a multi-select pick's chip shows its option's icon")
{
    Scene scene;
    SearchComboBox *box=scene.box(true);

    box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
    box->setWidth(300);
    box->setMultiSelect(true);
    box->setSelectedIndices({1, 2});
    scene.frame();
    // the chips carry the icons, the box keeps no column of its own
    CHECK(box->getTextPadding().left == SearchComboBox::ChevronInset);
    CHECK(box->getIconPanel()->getImage() == "");

    const std::vector<controls::Chip *> chips=box->getChips();

    REQUIRE(chips.size() == 2);
    REQUIRE(chips[0]->getImagePanel());
    CHECK(chips[0]->getImageName() == "b.png");
    CHECK(chips[0]->getImagePanel()->getWidth() == SearchComboBox::IconSize);
    CHECK(chips[0]->getTextPadding().left >= SearchComboBox::IconSize+SearchComboBox::IconGap);
    CHECK(!chips[1]->getImagePanel());
}

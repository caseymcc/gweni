/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SearchComboBox::setMaxSelected, the multi-select limit, on a real Canvas
 *  with the stub skin.
 *
 *  Below the limit every row is enabled and picks. At it the unpicked rows
 *  are bound disabled and the picked ones stay enabled; a click on an
 *  unpicked row (disabled: Button's press ignores it) and a press reaching
 *  one anyway pick nothing and each fire onPickRefused with its option once;
 *  Down and Up move the highlight over the picked rows alone, and a
 *  highlight on a row the limit takes is taken away. A chip's x and
 *  Backspace in the empty field lift it: the rows are enabled again and the
 *  next pick is taken. With free text the Add row shows disabled at the
 *  limit and Return on a typed text refuses it (onCustomValue not asked,
 *  the field in the refused colour, onPickRefused with NoOption).
 *  setSelectedIndices keeps the first limit's worth of picks, and with no
 *  limit (0) nothing is refused.
 */
#include "headlessFixture.h"

#include <gweni/controls/chip.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;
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

    //! A filterable multi-select box of "Option 0".."Option 5", limit 2.
    SearchComboBox *box()
    {
        SearchComboBox *box=canvas->newChild<SearchComboBox>();

        box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
        box->setBounds(20, 20, 300, 20);
        for(int i=0; i < 6; ++i)
            box->addOption("Option "+std::to_string(i), "o"+std::to_string(i));
        box->setMultiSelect(true);
        box->setFilterable(true);
        box->setMaxSelected(2);
        frame();
        box->getField()->focus();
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

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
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

class Counter: public event::Handler
{
public:
    void count(event::Info info)
    {
        ++calls;
        last=info.integer;
    }

    void listen(event::Caller &caller)
    {
        caller.add(this, &Counter::count);
    }

    int calls=0;
    size_t last=0;
};

controls::internal::SearchComboBoxRow *rowAt(SearchComboBox *box, size_t position)
{
    return gweni_cast<controls::internal::SearchComboBoxRow>(box->getOptionsList()->rowForItem(position));
}

//! Each shown row's enabled state, 1 for enabled.
std::vector<int> rowsEnabled(SearchComboBox *box)
{
    std::vector<int> enabled;

    for(size_t i=0; i < box->shownRowCount(); ++i)
    {
        controls::internal::SearchComboBoxRow *row=rowAt(box, i);

        REQUIRE(row);
        enabled.push_back(row->isDisabled()?0:1);
    }
    return enabled;
}

void openList(Scene &scene, SearchComboBox *box)
{
    scene.key(keys::Down);
    REQUIRE(box->isListOpen());
}

}//namespace

TEST_CASE("SearchComboBox limit: at it the unpicked rows are disabled and refuse a pick")
{
    Scene scene;
    SearchComboBox *box=scene.box();
    Counter refused;
    Counter changes;

    refused.listen(box->onPickRefused);
    changes.listen(box->onSelectionChange);
    CHECK(box->getMaxSelected() == 2);
    openList(scene, box);
    CHECK(rowsEnabled(box) == std::vector<int>{1, 1, 1, 1, 1, 1});

    scene.clickOn(rowAt(box, 1));
    CHECK(!box->atSelectionLimit());
    scene.clickOn(rowAt(box, 3));
    CHECK(box->atSelectionLimit());
    CHECK(box->getSelectedIndices() == std::vector<int>{1, 3});
    CHECK(changes.calls == 2);
    REQUIRE(box->isListOpen());
    CHECK(rowsEnabled(box) == std::vector<int>{0, 1, 0, 1, 0, 0});

    // a click past the limit picks nothing and is reported
    scene.clickOn(rowAt(box, 4));
    CHECK(box->getSelectedIndices() == std::vector<int>{1, 3});
    CHECK(changes.calls == 2);
    CHECK(refused.calls == 1);
    CHECK(refused.last == 4);

    // a press reaching an unpicked row anyway (the list's onItemPressed) is
    // refused and reported
    event::Info press(box->getOptionsList());

    press.integer=5;
    box->getOptionsList()->onItemPressed.call(box->getOptionsList(), press);
    scene.frame();
    CHECK(box->getSelectedIndices() == std::vector<int>{1, 3});
    CHECK(refused.calls == 2);
    CHECK(refused.last == 5);
}

TEST_CASE("SearchComboBox limit: the keys move over the picked rows alone")
{
    Scene scene;
    SearchComboBox *box=scene.box();

    box->setSelectedIndices({1, 4});
    scene.frame();
    openList(scene, box);
    REQUIRE(box->atSelectionLimit());

    std::vector<int> visited;

    for(int i=0; i < 4; ++i)
    {
        scene.key(keys::Down);
        visited.push_back(box->getHighlightedIndex());
    }
    CHECK(visited.size() == 4);
    for(int option : visited)
        CHECK(((option == 1) || (option == 4)));
    CHECK(visited[0] != visited[1]);
    for(size_t i=0; i < box->shownRowCount(); ++i)
        CHECK((!rowAt(box, i)->isHighlighted() || !rowAt(box, i)->isDisabled()));
}

TEST_CASE("SearchComboBox limit: a chip's x and Backspace lift it")
{
    Scene scene;
    SearchComboBox *box=scene.box();
    Counter refused;

    refused.listen(box->onPickRefused);
    box->setSelectedIndices({0, 2});
    scene.frame();
    openList(scene, box);
    CHECK(rowsEnabled(box) == std::vector<int>{1, 0, 1, 0, 0, 0});

    std::vector<controls::Chip *> chips=box->getChips();

    REQUIRE(chips.size() == 2);
    REQUIRE(chips[0]->getRemoveButton());
    scene.clickOn(chips[0]->getRemoveButton());
    CHECK(!box->atSelectionLimit());
    CHECK(box->getSelectedIndices() == std::vector<int>{2});
    REQUIRE(box->isListOpen());
    CHECK(rowsEnabled(box) == std::vector<int>{1, 1, 1, 1, 1, 1});

    // the next pick is taken, reaching the limit again
    scene.clickOn(rowAt(box, 5));
    CHECK(box->getSelectedIndices() == std::vector<int>{2, 5});
    CHECK(box->atSelectionLimit());
    CHECK(refused.calls == 0);

    // Backspace in the empty field takes the last pick away
    box->getField()->focus();
    scene.frame();
    scene.key(keys::Backspace);
    CHECK(box->getSelectedIndices() == std::vector<int>{2});
    CHECK(!box->atSelectionLimit());
}

TEST_CASE("SearchComboBox limit: a free text past it is refused, the Add row disabled")
{
    Scene scene;
    SearchComboBox *box=scene.box();
    Counter refused;
    Counter custom;

    box->setAllowCustomValue(true);
    refused.listen(box->onPickRefused);
    custom.listen(box->onCustomValue);
    box->setSelectedIndices({0, 1});
    scene.frame();
    box->getField()->focus();
    scene.frame();
    scene.type("zz");
    REQUIRE(box->isListOpen());
    REQUIRE(box->isAddRowShown());
    REQUIRE(box->shownRowCount() == 1);
    CHECK(rowAt(box, 0)->isDisabled());
    CHECK(!box->isAddRowHighlighted());

    scene.key(keys::Return);
    CHECK(custom.calls == 0);
    CHECK(box->getSelectedValues() == std::vector<String>{"o0", "o1"});
    CHECK(box->isCustomValueRefused());
    CHECK(refused.calls >= 1);
    CHECK(refused.last == static_cast<size_t>(SearchComboBox::NoOption));
}

TEST_CASE("SearchComboBox limit: setSelectedIndices keeps the first picks and no limit refuses nothing")
{
    Scene scene;
    SearchComboBox *box=scene.box();

    box->setSelectedIndices({5, 3, 1});
    CHECK(box->getSelectedIndices() == std::vector<int>{5, 3});

    box->setMaxSelected(0);
    box->setSelectedIndices({5, 3, 1});
    CHECK(box->getSelectedIndices() == std::vector<int>{5, 3, 1});
    CHECK(!box->atSelectionLimit());
    scene.frame();
    openList(scene, box);
    CHECK(rowsEnabled(box) == std::vector<int>{1, 1, 1, 1, 1, 1});
}

TEST_CASE("SearchComboBox limit: an option's label typed past it is refused as the field resolves")
{
    Scene scene;
    SearchComboBox *box=scene.box();
    Counter refused;
    Counter changes;

    box->setAllowCustomValue(true);
    refused.listen(box->onPickRefused);
    changes.listen(box->onSelectionChange);
    box->setSelectedIndices({0, 1});
    scene.frame();
    box->getField()->focus();
    scene.frame();
    scene.type("Option 4");

    // the focus leaving resolves the text: past the limit it picks nothing
    box->getField()->unfocus();
    scene.frame();
    CHECK(box->getSelectedIndices() == std::vector<int>{0, 1});
    CHECK(changes.calls == 0);
    CHECK(refused.calls == 1);
    CHECK(refused.last == 4);
    CHECK(box->isCustomValueRefused());
}

TEST_CASE("SearchComboBox limit: a pick taken away under a lowered limit shows its row disabled")
{
    Scene scene;
    SearchComboBox *box=scene.box();

    box->setMaxSelected(0);
    box->setSelectedIndices({0, 1, 2});
    box->setMaxSelected(2);
    scene.frame();
    REQUIRE(box->atSelectionLimit());
    openList(scene, box);
    CHECK(rowsEnabled(box) == std::vector<int>{1, 1, 1, 0, 0, 0});

    // still at the limit with two picks: the row taken away is one it refuses
    scene.clickOn(rowAt(box, 2));
    CHECK(box->getSelectedIndices() == std::vector<int>{0, 1});
    REQUIRE(box->atSelectionLimit());
    REQUIRE(box->isListOpen());
    CHECK(rowsEnabled(box) == std::vector<int>{1, 1, 0, 0, 0, 0});
}

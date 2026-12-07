/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Option categories: controls::FilteredList's grouped rows, and the
 *  SearchComboBox headers on them, on a real Canvas with the stub skin.
 *
 *  FilteredList: with a category on any option the shown rows are the
 *  matches grouped, those in no category first, then each category in index
 *  order behind its header key, each group in the matcher's order; a
 *  category with no match shows no header, and with no match at all no row.
 *  Without categories the rows are the matches as matched (a
 *  CommandPalette's). A header takes no highlight: step() passes over it
 *  both ways, wrapping, page() lands beside it, a highlight() on it is none,
 *  and the highlighted option is never a header.
 *
 *  SearchComboBox: options added with a category show under a header row
 *  bound in the same pool, its text the category's, a header and disabled,
 *  never highlighted; Down and Up on the open list pass over headers, a
 *  click on a header picks nothing and leaves the list open, and Up and Down
 *  on the closed box step the selection in the list's order. Filtering
 *  hides a header with no match beneath it, and a keystroke binds again
 *  only the rows whose key (option or header) changed.
 */
#include "headlessFixture.h"

#include <gweni/controls/filteredList.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;
using controls::FilteredList;
using controls::SearchComboBox;

namespace
{

constexpr size_t H0=FilteredList::headerKey(0);
constexpr size_t H1=FilteredList::headerKey(1);
constexpr size_t None=FilteredList::NoCategory;

//! Options "a0" none, "b1" in 1, "c2" in 0, "d3" none, "e4" in 1, "f5" in 0.
void fill(FilteredList &list)
{
    list.addText("a0", None);
    list.addText("b1", 1);
    list.addText("c2", 0);
    list.addText("d3", None);
    list.addText("e4", 1);
    list.addText("f5", 0);
}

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

    //! Fruit (Apple, Cherry), Vegetable (Bean, Carrot) and an uncategorised
    //! Water, added in that order: the list shows Water, Fruit, Apple,
    //! Cherry, Vegetable, Bean, Carrot.
    SearchComboBox *box(bool filterable)
    {
        SearchComboBox *box=canvas->newChild<SearchComboBox>();

        box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        box->setBounds(20, 20, 160, 20);
        box->addOption("Apple", "apple", "Fruit");
        box->addOption("Bean", "bean", "Vegetable");
        box->addOption("Cherry", "cherry", "Fruit");
        box->addOption("Carrot", "carrot", "Vegetable");
        box->addOption("Water", "water");
        if(filterable)
            box->setFilterable(true);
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

controls::internal::SearchComboBoxRow *rowAt(SearchComboBox *box, size_t position)
{
    return gweni_cast<controls::internal::SearchComboBoxRow>(box->getOptionsList()->rowForItem(position));
}

//! Each shown row's text, a header's in brackets.
std::vector<String> rowTexts(SearchComboBox *box)
{
    std::vector<String> texts;

    for(size_t i=0; i < box->shownRowCount(); ++i)
    {
        controls::internal::SearchComboBoxRow *row=rowAt(box, i);

        REQUIRE(row);
        texts.push_back(row->isHeader()?"["+row->getText()+"]":row->getText());
    }
    return texts;
}

}//namespace

TEST_CASE("FilteredList: categories group the matches behind their headers, none first")
{
    FilteredList list;

    fill(list);
    CHECK(list.hasCategories());
    list.match();
    CHECK(list.matches() == std::vector<size_t>{0, 1, 2, 3, 4, 5});
    CHECK(list.shownKeys() == std::vector<size_t>{0, 3, H0, 2, 5, H1, 1, 4});
    CHECK(list.shownRowCount() == 8);
    CHECK(list.highlightableCount() == 6);
    CHECK(FilteredList::isHeaderKey(H1));
    CHECK(FilteredList::headerCategory(H1) == 1);
    CHECK(!FilteredList::isHeaderKey(controls::VirtualList::NoItem));
    CHECK(!FilteredList::isHeaderKey(5));

    // "b" and "e": only category 1 has matches beneath it
    list.setQuery("1");
    list.match();
    CHECK(list.shownKeys() == std::vector<size_t>{H1, 1});
    list.setQuery("e");
    list.match();
    CHECK(list.shownKeys() == std::vector<size_t>{H1, 4});
    list.setQuery("x");
    list.match();
    CHECK(list.shownKeys().empty());
    CHECK(list.shownRowCount() == 0);

    // no categories: the matches as matched
    FilteredList plain;

    plain.addText("a");
    plain.addText("b");
    plain.match();
    CHECK(!plain.hasCategories());
    CHECK(plain.shownKeys() == plain.matches());
}

TEST_CASE("FilteredList: step and page pass over the headers, which take no highlight")
{
    FilteredList list;

    fill(list);
    list.match();
    // rows: 0 a0, 1 d3, 2 [H0], 3 c2, 4 f5, 5 [H1], 6 b1, 7 e4
    list.step(1);
    CHECK(list.highlightPosition() == 0);
    list.step(1);
    CHECK(list.highlightPosition() == 1);
    list.step(1);
    CHECK(list.highlightPosition() == 3);
    CHECK(list.highlightedOption() == 2);
    list.step(1);
    list.step(1);
    CHECK(list.highlightPosition() == 6);
    list.step(-1);
    CHECK(list.highlightPosition() == 4);
    list.step(2);
    CHECK(list.highlightPosition() == 7);
    // wraps
    list.step(1);
    CHECK(list.highlightPosition() == 0);
    list.step(-1);
    CHECK(list.highlightPosition() == 7);

    // a highlight on a header is none
    list.highlight(5, false);
    CHECK(list.highlightPosition() == controls::VirtualList::NoItem);
    CHECK(list.highlightedOption() == FilteredList::NoOption);
    CHECK(!list.isHighlightable(2));
    CHECK(list.isHighlightable(3));
    CHECK(list.firstHighlightable(2) == 3);

    // a page landing on a header goes on past it, and back at the end
    list.highlight(0, false);
    list.page(1, 2);
    CHECK(list.highlightPosition() == 3);
    list.page(1, 2);
    CHECK(list.highlightPosition() == 6);
    list.page(-1, 1);
    CHECK(list.highlightPosition() == 4);

    // with the query only under a header
    list.setQuery("c");
    list.match();
    list.setHighlightState(list.firstHighlightable());
    CHECK(list.highlightPosition() == 1);
    CHECK(list.highlightedOption() == 2);
}

TEST_CASE("SearchComboBox: options with a category show under a header row, which the keys and a click pass over")
{
    Scene scene;
    SearchComboBox *box=scene.box(false);

    CHECK(box->getCategories() == std::vector<String>{"Fruit", "Vegetable"});
    CHECK(box->getOption(0).category == "Fruit");
    // the first option added is selected
    CHECK(box->getSelectedIndex() == 0);

    scene.clickOn(box);
    REQUIRE(box->isListOpen());
    CHECK(rowTexts(box) == std::vector<String>{"Water", "[Fruit]", "Apple", "Cherry", "[Vegetable]", "Bean", "Carrot"});

    controls::internal::SearchComboBoxRow *header=rowAt(box, 1);

    CHECK(header->isHeader());
    CHECK(header->isDisabled());
    CHECK(!header->isHighlighted());
    CHECK(!rowAt(box, 2)->isHeader());
    // the selection's row, not its option index, highlighted
    CHECK(box->getHighlightedRow() == 2);
    CHECK(box->getHighlightedIndex() == 0);

    scene.key(keys::Down);
    CHECK(box->getHighlightedIndex() == 2);
    // past the Vegetable header
    scene.key(keys::Down);
    CHECK(box->getHighlightedRow() == 5);
    CHECK(box->getHighlightedIndex() == 1);
    CHECK(!rowAt(box, 4)->isHighlighted());
    scene.key(keys::Up);
    scene.key(keys::Up);
    // past the Fruit header to Water
    scene.key(keys::Up);
    CHECK(box->getHighlightedRow() == 0);
    CHECK(box->getHighlightedIndex() == 4);

    // the mouse over a header leaves the highlight where it is
    const Point at=header->localPosToCanvas();

    scene.canvas->inputMouseMoved(at.x+5, at.y+header->getHeight()/2, 0, 0);
    scene.frame();
    CHECK(box->getHighlightedIndex() == 4);
    CHECK(!header->isHighlighted());

    // a click on it picks nothing
    scene.clickOn(header);
    CHECK(box->isListOpen());
    CHECK(box->getSelectedIndex() == 0);

    scene.clickOn(rowAt(box, 6));
    CHECK(!box->isListOpen());
    CHECK(box->getSelectedIndex() == 3);
    CHECK(box->getValue() == "carrot");
}

TEST_CASE("SearchComboBox: Up and Down on the closed box step the selection in the list's order")
{
    Scene scene;
    SearchComboBox *box=scene.box(false);
    std::vector<int> order;

    box->setSelectedIndex(SearchComboBox::NoOption);
    scene.frame();
    box->focus();
    for(int i=0; i < 6; ++i)
    {
        scene.key(keys::Down);
        order.push_back(box->getSelectedIndex());
    }
    // Water, Apple, Cherry, Bean, Carrot, and no further
    CHECK(order == std::vector<int>{4, 0, 2, 1, 3, 3});
    scene.key(keys::Up);
    scene.key(keys::Up);
    CHECK(box->getSelectedIndex() == 2);
}

TEST_CASE("SearchComboBox: filtering hides a header with no match beneath it, binding only the rows whose key changed")
{
    Scene scene;
    SearchComboBox *box=scene.box(true);

    box->getField()->focus();
    scene.frame();
    box->getField()->onSelectAll(box->getField());
    scene.type("a");
    REQUIRE(box->isListOpen());
    // Water, Apple, Bean, Carrot hold an "a"; Cherry does not
    CHECK(rowTexts(box) == std::vector<String>{"Water", "[Fruit]", "Apple", "[Vegetable]", "Bean", "Carrot"});
    CHECK(box->getHighlightedIndex() == 4);

    const size_t binds=box->getRowBindCount();

    // "ar": only Carrot; Fruit has none beneath it, nor does the
    // uncategorised group
    scene.type("r");
    CHECK(rowTexts(box) == std::vector<String>{"[Vegetable]", "Carrot"});
    // both rows show another key
    CHECK(box->getRowBindCount()-binds == 2);
    CHECK(box->getHighlightedRow() == 1);

    // Down and Up wrap onto Carrot alone
    scene.key(keys::Down);
    CHECK(box->getHighlightedIndex() == 3);
    scene.key(keys::Up);
    CHECK(box->getHighlightedRow() == 1);

    // "c": only Cherry and Carrot, each under its header, the first match
    // highlighted
    scene.key(keys::Backspace);
    scene.key(keys::Backspace);
    scene.type("c");
    CHECK(rowTexts(box) == std::vector<String>{"[Fruit]", "Cherry", "[Vegetable]", "Carrot"});
    CHECK(box->getHighlightedRow() == 1);
    scene.key(keys::Return);
    CHECK(box->getSelectedIndex() == 2);
}

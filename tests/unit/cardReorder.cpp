/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::CardReorder on real ScrollControls (vertical columns of toggle
 *  Buttons docked Top, the second one's first card holding a Label), driven
 *  through the input handler.
 *
 *  A press on a card, or on a part of it (the Label), moved 5 units starts
 *  the column's drag of that card, keyed by its control id: the pressed
 *  Button is let go without a click (not toggled, not depressed). A press
 *  moved less is a plain click. A press that a part of the card takes for a
 *  drag of its own (a Slider's thumb, a TextBox's selection) starts no card
 *  drag: the part keeps the mouse to its release. So do the press that
 *  focuses a select-all TextBox, a TextBox's double-click and the press that
 *  opens a filterable SearchComboBox's list from its field, keeping the text
 *  selected through the move and the list open, and each lets the mouse go
 *  at its release, a select-all latch still armed or not. A press on the column's
 *  scroll bar starts no drag. The card dragged is the one pressed, keyed at
 *  the press: a card added above it or a scroll between the press and the
 *  5-unit move drags it, not the card then under the press point, and one
 *  deleted before the move starts no drag. The gap is the half-height rule
 *  over the cards' bounds and its bar is centred in the space between two
 *  cards, or at the viewport's edge, wholly inside it, when that space is
 *  scrolled past it (tall cards, the one under the cursor partly out, the
 *  cursor in its outer half clear of the auto-scroll band). A drop within the
 *  column and one on another member of the group report the card's key and
 *  indexes, and gweni moves no card. A card the app adds above the gap during
 *  the drag keeps the gap before the card it was before, the bar following
 *  it, in one layout pass, and the drop reports the indexes as they are then.
 *  Cards added or removed in the input phase of the release, with no update
 *  between, drop before the card the gap was before (or at the end), the drop
 *  rule asked again for that index. The dragged card deleted cancels the drag
 *  with nothing reported. Escape cancels, hiding the looks. The release of
 *  the button after a cancel it did not make (Escape, the dragged card
 *  deleted, the source column hidden) reaches no control: not the column's
 *  scroll bar track, not another card's Button; the next press and release
 *  are a click, also when that release was lost. A drop handler on the other
 *  column that takes reordering off the source column
 *  (setReorderable(nullptr)) or deletes it ends the drag, the drop reported
 *  once, with nothing read of the freed Reorderable (a real check in the ASAN
 *  tree). A drag sets the Normal cursor as it starts, whatever cursor the
 *  pressed control had set, and the canvas deleted mid-drag sets it back to
 *  Normal from No. A target column hidden during the drag stops being the
 *  target at the next update (the No cursor; a release drops nothing into
 *  it). A source or target column hidden mid-drag (itself, or the target's
 *  page) is dropped before that frame's layout, in its one pass: the source
 *  cancels the drag, the target is the target no more. One the layout itself
 *  hides is dropped in the next update phase, the canvas having work until
 *  then, and a release before it drops nothing. A card the app adds in the
 *  same input phase as a move that changes the gap is seen: the dragged index
 *  and the veil follow it. Hiding or showing a card during the drag
 *  re-resolves the dragged index and the gap before its card, re-checks the
 *  drop rule and places the veil on the dragged card in one pass. This
 *  includes a hide/show pair with no change in visible card count. Hiding the
 *  dragged card cancels, including when the target column was arranged
 *  before the source: one pass, neither update nor render leaving layout
 *  dirty. Its looks stop drawing in that frame and their posted hide runs
 *  next frame. A wheel during the drag scrolls the column under the
 *  pointer, leaving the source column and hover alone. The gap follows the
 *  scrolled cards and the drop reports the dragged key and that new gap. A
 *  wheel that scrolls the page holding the columns finds the target and gap
 *  again at the resting cursor in the next frame, each in one pass: the gap
 *  among the cards now under it, no target once the columns have gone from
 *  under it (a release then cancels), the other column once it is there.
 *
 *  Auto-scroll, on the stepped canvas clock (1/60 s a frame): the cursor
 *  resting in the bottom band of an overflowing column's viewport scrolls it
 *  every frame after the first, by the band depth's share of the speed (a
 *  deeper cursor scrolls faster), the gap following the content under it,
 *  with one animation registered on the column; at the content's end it stops
 *  and a frame runs no animation; it stops too when the cursor leaves the
 *  band, when the drag ends and over a list that does not take the item; the
 *  top band scrolls back up, and at offset 0 does nothing. A refused gap
 *  first allowed by auto-scroll or a card insert shows its bar in that layout
 *  pass, with no second pass or render-phase layout, both on the first drag
 *  and when the indicator is reused from an earlier drag. A card the app
 *  appends to the source or the target column while the drag rests over it
 *  leaves the looks the panel's last children, numbered over it, in one
 *  layout pass. The target column's Reorderable replaced mid-drag is the
 *  target in the next frame, the cursor resting (its gap, bar and drop) or
 *  moved; taken off, the column is no target (the No cursor, nothing
 *  dropped).
 */
#include "headlessFixture.h"

#include <gweni/gweni.h>
#include <gweni/anim.h>
#include <gweni/controls/button.h>
#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/label.h>
#include <gweni/controls/reorderable.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/textBox.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;
using controls::CardReorder;
using controls::ItemDrop;
using controls::Reorderable;

namespace
{

constexpr int CardHeight=30;
constexpr int CardGap=4;

struct Column
{
    controls::ScrollControl *list=nullptr;
    CardReorder *reorder=nullptr;
    std::vector<controls::Button *> cards;
    std::vector<ItemDrop> drops;
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    float clock=10.0f;
    Column todo;
    Column running;
    controls::ReorderGroup group;

    //! Two 150-wide columns docked left and right of a 400x300 canvas: Todo
    //! with \p todoCards cards, Running with 3, in one group.
    explicit Scene(int todoCards=4)
    {
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
        column(todo, DockPosition::Left, todoCards);
        column(running, DockPosition::Right, 3);
        group.add(todo.reorder);
        group.add(running.reorder);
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
        platform::setTimeSource(nullptr);
    }

    void column(Column &column, DockPosition dock, int cards)
    {
        column.list=canvas->newChild<controls::ScrollControl>();
        column.list->setDock(dock);
        column.list->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
        column.list->setWidth(150);
        column.list->setScroll(false, true);
        column.reorder=CardReorder::attach(column.list);
        column.reorder->setOnItemDropped([&column](const ItemDrop &drop) { column.drops.push_back(drop); });

        for(int i=0; i < cards; ++i)
            column.cards.push_back(card(column));
    }

    controls::Button *card(Column &column)
    {
        controls::Button *card=column.list->newChild<controls::Button>();
        card->setDock(DockPosition::Top);
        card->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
        card->setHeight(CardHeight);
        card->setMargin(Margin(0, 0, 0, CardGap));
        card->setIsToggle(true);
        return card;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    //! A frame 1/60 s after the last on the canvas clock
    void step()
    {
        clock+=1.0f/60.0f;
        frame();
    }

    void move(Point to)
    {
        canvas->inputMouseMoved(to.x, to.y, 0, 0);
        frame();
    }

    //! A canvas point \p y units down \p card, in its middle across
    static Point on(controls::Base *card, int y)
    {
        return card->localPosToCanvas(Point(card->getWidth()/2, y));
    }

    void press(Point at)
    {
        clock+=1.0f;
        move(at);
        input::onMouseClicked(canvas, 0, true);
        frame();
    }

    //! Presses \p card a quarter of the way down and moves 6 units right
    void startDrag(controls::Base *card)
    {
        const Point at=on(card, card->getHeight()/4);
        press(at);
        move(Point(at.x+6, at.y));
    }

    void release()
    {
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    //! Runs a frame for what was done since the last one and returns its
    //! counts: previousFrameStats() is taken as the next frame starts, so this
    //! runs one more (with nothing to do)
    controls::CanvasFrameStats inputFrame()
    {
        frame();
        frame();
        return canvas->previousFrameStats();
    }
};

}//namespace

TEST_CASE("CardReorder: a press on a card or a part of it starts its drag, and a short one is a click")
{
    SUBCASE("on the card, then on a Label inside one")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];

        scene.startDrag(card);
        REQUIRE(draganddrop::isDragging());
        CHECK(draganddrop::SourceControl == scene.todo.list);
        CHECK(Reorderable::dragSource() == scene.todo.reorder);
        CHECK(scene.todo.reorder->dragKey() == CardReorder::keyOf(card));
        CHECK(scene.todo.reorder->dragIndex() == 1);
        // the Button let go of its press, and is not clicked by the release
        CHECK_FALSE(card->isDepressed());
        scene.release();
        CHECK_FALSE(card->getToggleState());
        CHECK_FALSE(card->isDepressed());

        // a part of a card: the Label inside Running's first card
        controls::Label *label=scene.running.cards[0]->newChild<controls::Label>();
        label->setDock(DockPosition::Center);
        label->setText("part");
        scene.frame();
        REQUIRE(label->getHeight() > 0);
        scene.startDrag(label);
        REQUIRE(draganddrop::isDragging());
        CHECK(draganddrop::SourceControl == scene.running.list);
        CHECK(scene.running.reorder->dragKey() == CardReorder::keyOf(scene.running.cards[0]));
        scene.release();
    }

    SUBCASE("moved less than 5 units: a click")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[2];
        const Point at=Scene::on(card, 10);

        scene.press(at);
        scene.move(Point(at.x+2, at.y+1));
        CHECK_FALSE(draganddrop::isDragging());
        scene.release();
        CHECK(card->getToggleState());
    }
}

TEST_CASE("CardReorder: the card pressed is the one dragged, whatever the column did before the move")
{
    SUBCASE("a card added above between the press and the move")
    {
        Scene scene;
        controls::Button *pressed=scene.todo.cards[2];
        const Point at=Scene::on(pressed, CardHeight/4);

        scene.press(at);
        controls::Button *added=scene.card(scene.todo);
        added->sendToBack();
        scene.frame();

        scene.move(Point(at.x+6, at.y));
        REQUIRE(draganddrop::isDragging());
        CHECK(scene.todo.reorder->dragKey() == CardReorder::keyOf(pressed));
        CHECK(scene.todo.reorder->dragIndex() == 3);
        scene.release();
    }

    SUBCASE("the column scrolled between the press and the move")
    {
        Scene scene(20);
        controls::Button *pressed=scene.todo.cards[2];
        const Point at=Scene::on(pressed, CardHeight/4);

        scene.press(at);
        scene.todo.list->setVerticalScrollOffset(CardHeight+CardGap);
        scene.frame();
        REQUIRE(scene.todo.list->getVerticalScrollOffset() == CardHeight+CardGap);
        scene.move(Point(at.x+6, at.y));
        REQUIRE(draganddrop::isDragging());
        CHECK(scene.todo.reorder->dragKey() == CardReorder::keyOf(pressed));
        scene.release();
    }

    SUBCASE("the pressed card deleted before the move starts no drag")
    {
        Scene scene;
        controls::Button *pressed=scene.todo.cards[1];
        const Point at=Scene::on(pressed, CardHeight/4);

        scene.press(at);
        delete pressed;
        scene.todo.cards.erase(scene.todo.cards.begin()+1);
        scene.frame();
        scene.move(Point(at.x+6, at.y));
        CHECK_FALSE(draganddrop::isDragging());
        scene.release();
        CHECK(scene.todo.drops.empty());
    }
}

TEST_CASE("CardReorder: a card setCanDrag refuses starts no drag, its press a click")
{
    Scene scene;
    controls::Button *pinned=scene.todo.cards[0];
    std::vector<uint64_t> asked;

    scene.todo.reorder->setCanDrag([&asked, pinned](uint64_t key) {
        asked.push_back(key);
        return key != CardReorder::keyOf(pinned);
    });

    scene.startDrag(pinned);
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(Reorderable::dragSource() == nullptr);
    REQUIRE_FALSE(asked.empty());
    CHECK(asked.back() == CardReorder::keyOf(pinned));
    scene.move(Scene::on(scene.todo.cards[3], 25));
    CHECK_FALSE(draganddrop::isDragging());
    CHECK_FALSE(scene.todo.reorder->showsGap());
    // back on the card, the release clicks it: the press stayed the card's
    scene.move(Scene::on(pinned, 10));
    scene.release();
    CHECK(scene.todo.drops.empty());
    CHECK(pinned->getToggleState());

    // another card still drags
    scene.startDrag(scene.todo.cards[1]);
    CHECK(draganddrop::isDragging());
    CHECK(scene.todo.reorder->dragKey() == CardReorder::keyOf(scene.todo.cards[1]));
    scene.release();
}

TEST_CASE("CardReorder: a press that a part of the card takes for its own drag starts no card drag")
{
    SUBCASE("a Slider's thumb")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        card->setHeight(60);
        auto *slider=card->newChild<controls::HorizontalSlider>();
        slider->setDock(DockPosition::Center);
        slider->setRange(0, 100);
        slider->setFloatValue(50);
        scene.frame();
        scene.frame();

        controls::internal::SliderBar *thumb=slider->getSliderBar();
        const Point at=thumb->localPosToCanvas(Point(thumb->getWidth()/2, thumb->getHeight()/2));
        scene.press(at);
        REQUIRE(thumb->isDepressed());
        scene.move(Point(at.x+10, at.y));
        CHECK_FALSE(draganddrop::isDragging());
        scene.move(Point(at.x+30, at.y));
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(slider->getFloatValue() > 60.0f);
        scene.release();
        CHECK_FALSE(thumb->isDepressed());
        CHECK(scene.todo.drops.empty());
    }

    SUBCASE("a TextBox's selection")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        auto *box=card->newChild<controls::TextBox>();
        box->setDock(DockPosition::Center);
        box->setText("select me");
        scene.frame();
        scene.frame();

        const Point at=box->localPosToCanvas(Point(4, box->getHeight()/2));
        scene.press(at);
        scene.move(Point(at.x+40, at.y));
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(MouseFocus == box);
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(scene.todo.drops.empty());
    }

    // The press that focuses a select-all box selects its text and holds the
    // mouse to its release: a move neither drags the card nor undoes the
    // select-all with a drag selection.
    SUBCASE("a select-all TextBox's first press")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        auto *box=card->newChild<controls::TextBox>();
        box->setDock(DockPosition::Center);
        box->setText("select me");
        box->setSelectAllOnFocus(true);
        scene.frame();
        scene.frame();

        // the last click's time is the input handler's, over scenes: a press
        // at the subcase before's point and clock would be a double-click
        scene.clock+=5.0f;
        const Point at=box->localPosToCanvas(Point(4, box->getHeight()/2));
        scene.press(at);
        CHECK(MouseFocus == box);
        scene.move(Point(at.x+6, at.y));
        scene.move(Point(at.x+6, at.y+90));
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(box->getSelection() == "select me");
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(box->getSelection() == "select me");
        CHECK(scene.todo.drops.empty());
    }

    // A double-click selects the text too and holds the mouse to the
    // release of its second press.
    SUBCASE("a TextBox's double-click")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        auto *box=card->newChild<controls::TextBox>();
        box->setDock(DockPosition::Center);
        box->setText("select me");
        scene.frame();
        scene.frame();

        // a clock 2 s past the select-all subcase's press at this point (the
        // handler's test, now - last < 0.5, also holds for a last click at a
        // later clock), so the first press is a single click; checked below
        scene.clock+=7.0f;
        const Point at=box->localPosToCanvas(Point(4, box->getHeight()/2));
        scene.press(at);
        scene.release();
        CHECK(box->getSelection() == "");
        scene.clock-=0.9f;  // press() steps a second: the second one 0.1 s on
        scene.press(at);
        CHECK(box->getSelection() == "select me");
        CHECK(MouseFocus == box);
        scene.move(Point(at.x+6, at.y));
        scene.move(Point(at.x+6, at.y+90));
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(box->getSelection() == "select me");
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(box->getSelection() == "select me");
        CHECK(scene.todo.drops.empty());
    }

    // A filterable SearchComboBox's field, pressed while the box is closed,
    // opens the list with the text selected and holds the mouse as a TextBox
    // press does: no card drag with the list open, the selection kept.
    SUBCASE("a filterable SearchComboBox's opening press on its field")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        auto *box=card->newChild<controls::SearchComboBox>();
        box->setDock(DockPosition::Center);
        box->addOption("Alpha");
        box->addOption("Beta");
        box->setFilterable(true);
        box->setSelectedIndex(0);
        scene.frame();
        scene.frame();

        controls::internal::SearchComboBoxField *field=box->getField();
        REQUIRE(field);
        scene.clock+=5.0f;
        const Point at=field->localPosToCanvas(Point(6, field->getHeight()/2));
        scene.press(at);
        REQUIRE(box->isListOpen());
        CHECK(MouseFocus == field);
        scene.move(Point(at.x+6, at.y));
        scene.move(Point(at.x+6, at.y+90));
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(box->isListOpen());
        CHECK(field->getSelection() == "Alpha");
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(box->isListOpen());
        CHECK(KeyboardFocus == field);
        CHECK(field->getSelection() == "Alpha");
        CHECK(scene.todo.drops.empty());
    }

    // A held press is let go by its release even where TextBox's select-all
    // latch is still armed: a double-click on a box whose select-all was
    // armed again, and the opening press of a field set to select all on
    // focus, hold without consuming it. The next press on another card is
    // that card's, a click toggling it.
    SUBCASE("a double-click with select-all armed lets the mouse go at its release")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        auto *box=card->newChild<controls::TextBox>();
        box->setDock(DockPosition::Center);
        box->setText("select me");
        scene.frame();
        scene.frame();

        scene.clock+=9.0f;
        const Point at=box->localPosToCanvas(Point(4, box->getHeight()/2));
        scene.press(at);
        scene.release();
        CHECK(box->getSelection() == "");
        box->setSelectAllOnFocus(true);
        scene.clock-=0.9f;  // the second press 0.1 s on: a double-click
        scene.press(at);
        CHECK(MouseFocus == box);
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(box->getSelection() == "select me");

        scene.clock+=5.0f;
        controls::Button *other=scene.todo.cards[0];
        scene.press(Scene::on(other, 10));
        scene.release();
        CHECK(other->getToggleState());
        CHECK(scene.todo.drops.empty());
    }

    SUBCASE("a select-all field's opening press lets the mouse go at its release")
    {
        Scene scene;
        controls::Button *card=scene.todo.cards[1];
        auto *box=card->newChild<controls::SearchComboBox>();
        box->setDock(DockPosition::Center);
        box->addOption("Alpha");
        box->addOption("Beta");
        box->setFilterable(true);
        box->setSelectedIndex(0);
        scene.frame();
        scene.frame();

        controls::internal::SearchComboBoxField *field=box->getField();
        REQUIRE(field);
        field->setSelectAllOnFocus(true);
        scene.clock+=11.0f;
        const Point at=field->localPosToCanvas(Point(6, field->getHeight()/2));
        scene.press(at);
        REQUIRE(box->isListOpen());
        CHECK(MouseFocus == field);
        scene.release();
        CHECK(MouseFocus == nullptr);
        CHECK(field->getSelection() == "Alpha");

        scene.clock+=5.0f;
        controls::Button *other=scene.todo.cards[0];
        scene.press(Scene::on(other, 10));
        scene.release();
        CHECK(other->getToggleState());
        CHECK(scene.todo.drops.empty());
    }
}

TEST_CASE("CardReorder: a press on the column's scroll bar starts no drag")
{
    Scene scene(12);
    controls::Base *bar=nullptr;

    for(controls::Base *child : scene.todo.list->getActualChildren())
    {
        if(child != scene.todo.list->getInnerPanel() && child->visible())
            bar=child;
    }
    REQUIRE(bar != nullptr);
    REQUIRE(bar->getHeight() > 20);

    const Point at=bar->localPosToCanvas(Point(bar->getWidth()/2, bar->getHeight()/2));
    scene.press(at);
    scene.move(Point(at.x, at.y+8));
    CHECK_FALSE(draganddrop::isDragging());
    scene.release();
}

TEST_CASE("CardReorder: the gap is the half-height rule over the cards, its bar between two cards")
{
    Scene scene;
    const std::vector<controls::Button *> &cards=scene.todo.cards;

    scene.startDrag(cards[0]);
    REQUIRE(draganddrop::isDragging());

    // card 2's upper half: before it; its lower half: after it
    scene.move(Scene::on(cards[2], CardHeight/2-1));
    CHECK(scene.todo.reorder->gap() == 2);

    controls::internal::DropIndicator *indicator=scene.todo.reorder->getIndicator();
    REQUIRE(indicator != nullptr);
    CHECK(scene.todo.reorder->indicatorShown());
    // centred in the 4-unit space between cards 1 and 2
    const int between=(cards[1]->getY()+cards[1]->getHeight()+cards[2]->getY())/2;
    CHECK(indicator->getY() == between-Reorderable::IndicatorThickness/2);
    CHECK(indicator->getHeight() == Reorderable::IndicatorThickness);
    CHECK(indicator->getWidth() == scene.todo.list->getInnerPanel()->getWidth());

    scene.move(Scene::on(cards[2], CardHeight/2+1));
    CHECK(scene.todo.reorder->gap() == 3);

    // the veil over the dragged card
    controls::internal::DragSourceVeil *veil=scene.todo.reorder->getSourceVeil();
    REQUIRE(veil != nullptr);
    CHECK(scene.todo.reorder->veilShown());
    CHECK(veil->getBounds().y == cards[0]->getY());
    CHECK(veil->getBounds().h == CardHeight);
    scene.release();
}

// A gap's boundary outside the viewport: the card under the cursor partly
// scrolled out, the cursor in its outer half but clear of the auto-scroll
// band, so nothing scrolls. The bar of the gap a release drops at is drawn
// inside the viewport, at its edge, not placed past it and clipped away.
TEST_CASE("CardReorder: the bar of a gap past the viewport's edge lies inside the viewport")
{
    Scene scene(0);
    std::vector<controls::Button *> &cards=scene.todo.cards;
    controls::ScrollControl *list=scene.todo.list;

    for(int i=0; i < 6; ++i)
    {
        controls::Button *card=scene.card(scene.todo);
        card->setHeight(100);
        cards.push_back(card);
    }
    scene.frame();

    // the viewport's top and bottom on the canvas
    auto viewTop=[list]() { return list->localPosToCanvas(Point(0, list->getViewport().y)).y; };
    auto viewBottom=[list]() { return list->localPosToCanvas(Point(0, list->getViewport().y+list->getViewport().h)).y; };
    // the card whose top lies in [from, to) on the canvas, if any
    auto cardTopIn=[&cards](int from, int to) -> controls::Button *
    {
        for(controls::Button *card : cards)
        {
            const int top=card->localPosToCanvas(Point(0, 0)).y;

            if(top >= from && top < to)
                return card;
        }
        return nullptr;
    };

    auto checkBar=[&scene, &viewTop, &viewBottom](size_t gap)
    {
        REQUIRE(scene.todo.reorder->gap() == gap);
        REQUIRE(scene.todo.reorder->indicatorShown());
        CHECK(draganddrop::currentCursor() == cursor::Normal);
        controls::Base *indicator=scene.todo.reorder->getIndicator();
        const int barTop=indicator->localPosToCanvas(Point(0, 0)).y;
        CHECK(indicator->getHeight() == Reorderable::IndicatorThickness);
        CHECK(barTop >= viewTop());
        CHECK(barTop+indicator->getHeight() <= viewBottom());
    };

    SUBCASE("above the viewport's top")
    {
        list->setVerticalScrollOffset(114);
        scene.frame();
        // card 1's top above the viewport, 30 units below it in its upper half
        REQUIRE(cards[1]->localPosToCanvas(Point(0, 0)).y < viewTop());
        REQUIRE(cards[1]->localPosToCanvas(Point(0, 50)).y > viewTop()+30);

        scene.startDrag(cards[3]);
        REQUIRE(draganddrop::isDragging());
        const Point at(list->localPosToCanvas(Point(50, 0)).x, viewTop()+30);
        scene.move(at);
        checkBar(1);
        for(int i=0; i < 10; ++i)
            scene.step();
        CHECK(list->getVerticalScrollOffset() == 114);
        checkBar(1);
        scene.release();
        REQUIRE(scene.todo.drops.size() == 1);
        CHECK(scene.todo.drops[0].targetIndex == 1);
    }

    SUBCASE("below the viewport's bottom")
    {
        // a card whose middle is more than 30 units above the viewport's
        // bottom and whose bottom is below it
        controls::Button *straddling=nullptr;

        for(int offset=0; offset < 300 && !straddling; ++offset)
        {
            list->setVerticalScrollOffset(offset);
            scene.frame();
            straddling=cardTopIn(viewBottom()-99, viewBottom()-80);
        }
        REQUIRE(straddling != nullptr);
        const int offset=list->getVerticalScrollOffset();
        size_t index=0;

        while(cards[index] != straddling)
            ++index;
        REQUIRE(index > 0);

        scene.startDrag(cards[index-1]);
        REQUIRE(draganddrop::isDragging());
        const Point at(list->localPosToCanvas(Point(50, 0)).x, viewBottom()-30);
        REQUIRE(at.y > straddling->localPosToCanvas(Point(0, 50)).y);
        scene.move(at);
        checkBar(index+1);
        for(int i=0; i < 10; ++i)
            scene.step();
        CHECK(list->getVerticalScrollOffset() == offset);
        checkBar(index+1);
        scene.release();
        REQUIRE(scene.todo.drops.size() == 1);
        // after the dragged card's removal from above it
        CHECK(scene.todo.drops[0].targetIndex == index);
    }
}

TEST_CASE("CardReorder: drops within the column and on the other one report the card and its indexes")
{
    Scene scene;

    // card 0 below card 2: gap 3, index 2 once it has left
    scene.startDrag(scene.todo.cards[0]);
    scene.move(Scene::on(scene.todo.cards[2], CardHeight-2));
    scene.release();
    REQUIRE(scene.todo.drops.size() == 1);
    CHECK(scene.todo.drops[0].key == CardReorder::keyOf(scene.todo.cards[0]));
    CHECK(scene.todo.drops[0].sourceIndex == 0);
    CHECK(scene.todo.drops[0].targetIndex == 2);
    CHECK(scene.todo.reorder->cards() == std::vector<controls::Base *>(scene.todo.cards.begin(),
        scene.todo.cards.end()));

    // Todo's card 3 onto Running, before its card 1
    scene.startDrag(scene.todo.cards[3]);
    scene.move(Scene::on(scene.running.cards[1], 3));
    scene.release();
    REQUIRE(scene.running.drops.size() == 1);
    const ItemDrop &drop=scene.running.drops[0];
    CHECK(drop.source == scene.todo.reorder);
    CHECK(drop.target == scene.running.reorder);
    CHECK(drop.key == CardReorder::keyOf(scene.todo.cards[3]));
    CHECK(drop.sourceIndex == 3);
    CHECK(drop.targetIndex == 1);
    CHECK(scene.todo.drops.size() == 1);
}

TEST_CASE("CardReorder: a card added above the gap keeps it before the same card, in one pass")
{
    Scene scene;
    std::vector<controls::Button *> &cards=scene.todo.cards;

    // card 3 dragged, the gap before card 2
    scene.startDrag(cards[3]);
    scene.move(Scene::on(cards[2], 3));
    REQUIRE(scene.todo.reorder->gap() == 2);
    scene.frame();

    // the app adds a card at the top
    controls::Button *added=scene.card(scene.todo);
    added->sendToBack();
    const controls::CanvasFrameStats stats=scene.inputFrame();

    CHECK(draganddrop::isDragging());
    CHECK(scene.todo.reorder->gap() == 3);
    CHECK(scene.todo.reorder->dragIndex() == 4);
    CHECK(stats.layout.passes == 1);
    controls::internal::DropIndicator *indicator=scene.todo.reorder->getIndicator();
    REQUIRE(indicator != nullptr);
    CHECK(indicator->getY() == (cards[1]->getY()+cards[1]->getHeight()+cards[2]->getY())/2
        -Reorderable::IndicatorThickness/2);
    CHECK(scene.todo.reorder->getSourceVeil()->getY() == cards[3]->getY());

    scene.release();
    REQUIRE(scene.todo.drops.size() == 1);
    CHECK(scene.todo.drops[0].key == CardReorder::keyOf(cards[3]));
    CHECK(scene.todo.drops[0].sourceIndex == 4);
    CHECK(scene.todo.drops[0].targetIndex == 3);
}

TEST_CASE("CardReorder: cards edited just before the release, with no update between, drop at the held gap")
{
    // The app's edit and the release in one input phase (a live update applied
    // between two frames, then the mouseup): the drop is before the card the
    // gap was before, or at the end, as the column is at the release.
    Scene scene;
    std::vector<controls::Button *> &cards=scene.todo.cards;

    SUBCASE("a card added above")
    {
        scene.startDrag(cards[3]);
        scene.move(Scene::on(cards[2], 3));
        REQUIRE(scene.todo.reorder->gap() == 2);
        scene.frame();

        scene.card(scene.todo)->sendToBack();
        input::onMouseClicked(scene.canvas, 0, false);
        scene.frame();
        REQUIRE(scene.todo.drops.size() == 1);
        CHECK(scene.todo.drops[0].sourceIndex == 4);
        CHECK(scene.todo.drops[0].targetIndex == 3);
    }

    SUBCASE("a card removed above")
    {
        scene.startDrag(cards[3]);
        scene.move(Scene::on(cards[2], 3));
        REQUIRE(scene.todo.reorder->gap() == 2);
        scene.frame();

        delete cards[0];
        input::onMouseClicked(scene.canvas, 0, false);
        scene.frame();
        REQUIRE(scene.todo.drops.size() == 1);
        CHECK(scene.todo.drops[0].sourceIndex == 2);
        CHECK(scene.todo.drops[0].targetIndex == 1);
    }

    SUBCASE("two removed below, the gap at the end")
    {
        scene.startDrag(cards[0]);
        scene.move(Scene::on(cards[3], CardHeight-3));
        REQUIRE(scene.todo.reorder->gap() == 4);
        scene.frame();

        delete cards[3];
        delete cards[2];
        input::onMouseClicked(scene.canvas, 0, false);
        scene.frame();
        REQUIRE(scene.todo.drops.size() == 1);
        CHECK(scene.todo.drops[0].sourceIndex == 0);
        // two cards left, one after the item's removal: the end is index 1
        CHECK(scene.todo.drops[0].targetIndex == 1);
    }

    SUBCASE("the rule asked again for the index the edit gave the gap")
    {
        std::vector<size_t> asked;

        // index 3 refused: allowed as the gap is found (2), refused once a
        // card added above moves it to 3
        scene.todo.reorder->setCanDrop([&asked](Reorderable *, uint64_t, Reorderable *, size_t index) {
            asked.push_back(index);
            return index != 3;
        });
        scene.startDrag(cards[3]);
        scene.move(Scene::on(cards[2], 3));
        REQUIRE(scene.todo.reorder->gap() == 2);
        REQUIRE(scene.todo.reorder->indicatorShown());
        scene.frame();

        asked.clear();
        scene.card(scene.todo)->sendToBack();
        input::onMouseClicked(scene.canvas, 0, false);
        scene.frame();
        CHECK(asked == std::vector<size_t>{3});
        CHECK(scene.todo.drops.empty());
        CHECK_FALSE(draganddrop::isDragging());
    }
}

TEST_CASE("CardReorder: the dragged card deleted cancels the drag, and Escape hides the looks")
{
    SUBCASE("deleted")
    {
        Scene scene;
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(scene.running.cards[0], 3));
        REQUIRE(draganddrop::isDragging());

        delete scene.todo.cards[1];
        scene.frame();
        CHECK_FALSE(draganddrop::isDragging());
        scene.release();
        CHECK(scene.running.drops.empty());
        CHECK(scene.todo.drops.empty());
    }

    SUBCASE("Escape")
    {
        Scene scene;
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(scene.todo.cards[3], 3));
        REQUIRE(scene.todo.reorder->getIndicator()->visible());

        input::onKeyEvent(scene.canvas, keys::Escape, true);
        input::onKeyEvent(scene.canvas, keys::Escape, false);
        scene.frame();
        CHECK_FALSE(draganddrop::isDragging());
        CHECK_FALSE(scene.todo.reorder->getIndicator()->visible());
        CHECK_FALSE(scene.todo.reorder->getSourceVeil()->visible());
        scene.release();
        CHECK(scene.todo.drops.empty());
        CHECK_FALSE(scene.todo.cards[1]->getToggleState());
    }
}

namespace
{

// Counts a Button's presses and releases
struct ClickCounts: public event::Handler
{
    int ups=0;
    int presses=0;

    void up(event::Info) { ++ups; }
    void pressed(event::Info) { ++presses; }

    void watch(controls::Button *button)
    {
        button->onUpCaller.add(this, &ClickCounts::up);
        button->onPressCaller.add(this, &ClickCounts::pressed);
    }
};

void escape(Scene &scene)
{
    input::onKeyEvent(scene.canvas, keys::Escape, true);
    input::onKeyEvent(scene.canvas, keys::Escape, false);
    scene.frame();
}

}//namespace

TEST_CASE("CardReorder: the release after a cancel with the button down goes nowhere")
{
    SUBCASE("Escape, released over the column's scroll bar track")
    {
        Scene scene(20);
        controls::ScrollControl *list=scene.todo.list;
        REQUIRE(list->getMaxVerticalScrollOffset() > 0);
        REQUIRE(list->getVerticalScrollOffset() == 0);

        scene.startDrag(scene.todo.cards[1]);
        REQUIRE(draganddrop::isDragging());
        scene.move(list->localPosToCanvas(Point(list->getWidth()-4, list->getHeight()/2)));
        escape(scene);
        REQUIRE_FALSE(draganddrop::isDragging());

        scene.release();
        scene.frame();
        CHECK(list->getVerticalScrollOffset() == 0);
        CHECK(scene.todo.drops.empty());
    }

    SUBCASE("Escape, released over another card")
    {
        Scene scene;
        controls::Button *other=scene.todo.cards[3];
        ClickCounts counts;

        counts.watch(other);
        scene.startDrag(scene.todo.cards[0]);
        REQUIRE(draganddrop::isDragging());
        scene.move(Scene::on(other, CardHeight/2));
        escape(scene);
        REQUIRE_FALSE(draganddrop::isDragging());

        scene.release();
        CHECK(counts.ups == 0);
        CHECK(counts.presses == 0);
        CHECK_FALSE(other->getToggleState());
    }

    SUBCASE("the dragged card deleted, released over another card")
    {
        Scene scene;
        controls::Button *other=scene.running.cards[0];
        ClickCounts counts;

        counts.watch(other);
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(other, CardHeight/2));
        REQUIRE(draganddrop::isDragging());
        delete scene.todo.cards[1];
        scene.frame();
        REQUIRE_FALSE(draganddrop::isDragging());

        scene.release();
        CHECK(counts.ups == 0);
        CHECK(counts.presses == 0);
        CHECK_FALSE(other->getToggleState());
    }

    SUBCASE("the source column hidden, released over a card of the other one")
    {
        Scene scene;
        controls::Button *other=scene.running.cards[0];
        ClickCounts counts;

        counts.watch(other);
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(other, CardHeight/2));
        REQUIRE(draganddrop::isDragging());
        scene.todo.list->hide();
        scene.frame();
        REQUIRE_FALSE(draganddrop::isDragging());

        scene.release();
        CHECK(counts.ups == 0);
        CHECK(counts.presses == 0);
        CHECK_FALSE(other->getToggleState());
    }

    SUBCASE("the next press and release after it are a click again")
    {
        Scene scene;
        controls::Button *other=scene.todo.cards[3];
        ClickCounts counts;

        counts.watch(other);
        scene.startDrag(scene.todo.cards[0]);
        scene.move(Scene::on(other, CardHeight/2));
        escape(scene);
        scene.release();
        REQUIRE(counts.ups == 0);

        scene.press(Scene::on(other, CardHeight/2));
        scene.release();
        CHECK(counts.presses == 1);
        CHECK(other->getToggleState());
    }

    SUBCASE("a release lost off the window: the next press is a click")
    {
        Scene scene;
        controls::Button *other=scene.todo.cards[3];
        ClickCounts counts;

        counts.watch(other);
        scene.startDrag(scene.todo.cards[0]);
        scene.move(Scene::on(other, CardHeight/2));
        escape(scene);

        // no release came: the next press and release are a click
        scene.press(Scene::on(other, CardHeight/2));
        scene.release();
        CHECK(counts.presses == 1);
        CHECK(other->getToggleState());
    }
}

TEST_CASE("CardReorder: a drag sets the Normal cursor as it starts, over a cursor a control set")
{
    Scene scene;
    std::vector<int> asked;
    // Clear the observer before its captured vector and Scene are destroyed,
    // including when REQUIRE aborts the test and Scene cancels the drag.
    struct ResetCursorHandler
    {
        ~ResetCursorHandler() { platform::setCursorHandler(nullptr); }
    } resetCursorHandler;
    platform::setCursorHandler([&asked](unsigned char cursor) { asked.push_back(cursor); });

    // a card with a cursor of its own (a LabelClickable's Finger, a TextBox's
    // Beam), which the canvas sets as the mouse moves over it
    scene.todo.cards[1]->setCursor(cursor::Finger);
    const Point at=Scene::on(scene.todo.cards[1], CardHeight/4);
    scene.press(at);
    asked.clear();
    scene.move(Point(at.x+6, at.y));
    REQUIRE(draganddrop::isDragging());
    CHECK_FALSE(asked.empty());
    CHECK((asked.empty() ? -1 : asked.back()) == cursor::Normal);
    scene.release();
}

// The canvas deleted mid-drag ends it with nothing of it called; the platform
// cursor the drag set (a page's CSS cursor) goes back to Normal with it.
TEST_CASE("CardReorder: the canvas deleted mid-drag sets the platform cursor back to Normal")
{
    Scene scene;
    std::vector<int> asked;
    struct ResetCursorHandler
    {
        ~ResetCursorHandler() { platform::setCursorHandler(nullptr); }
    } resetCursorHandler;
    platform::setCursorHandler([&asked](unsigned char cursor) { asked.push_back(cursor); });

    scene.startDrag(scene.todo.cards[1]);
    REQUIRE(draganddrop::isDragging());
    // between the columns: nothing takes the card
    scene.move(Point(200, 100));
    REQUIRE(draganddrop::currentCursor() == cursor::No);
    REQUIRE((asked.empty() ? -1 : asked.back()) == cursor::No);

    asked.clear();
    delete scene.canvas;
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(draganddrop::currentCursor() == cursor::Normal);
    CHECK((asked.empty() ? -1 : asked.back()) == cursor::Normal);

    scene.canvas=new controls::Canvas(&scene.skin);
    scene.canvas->setSize(400, 300);
    scene.frame();
}

TEST_CASE("CardReorder: a target column hidden during the drag is the target no more")
{
    Scene scene;
    scene.startDrag(scene.todo.cards[1]);
    scene.move(Scene::on(scene.running.cards[0], 3));
    REQUIRE(Reorderable::dropTarget() == scene.running.reorder);

    scene.running.list->hide();
    scene.frame();
    CHECK(draganddrop::isDragging());
    CHECK(Reorderable::dropTarget() == nullptr);
    CHECK(draganddrop::currentCursor() == cursor::No);

    // a release with no move after the hide drops nothing into it
    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(scene.running.drops.empty());
    CHECK(scene.todo.drops.empty());
}

TEST_CASE("CardReorder: a card added in the input phase of a gap-changing move is seen")
{
    Scene scene;
    std::vector<controls::Button *> &cards=scene.todo.cards;

    scene.startDrag(cards[3]);
    scene.move(Scene::on(cards[2], 3));
    REQUIRE(scene.todo.reorder->gap() == 2);
    REQUIRE(scene.todo.reorder->dragIndex() == 3);
    scene.frame();

    // the app adds a card at the top, and in the same input phase the mouse
    // moves to another gap (the indicator is placed again)
    controls::Button *added=scene.card(scene.todo);
    added->sendToBack();
    scene.canvas->inputMouseMoved(Scene::on(cards[0], 3).x, Scene::on(cards[0], 3).y, 0, 0);
    scene.frame();
    scene.frame();

    CHECK(draganddrop::isDragging());
    CHECK(scene.todo.reorder->dragIndex() == 4);
    CHECK(scene.todo.reorder->getSourceVeil()->getY() == cards[3]->getY());
}

TEST_CASE("CardReorder: hiding and showing a card above the drag updates its index, veil and rule")
{
    Scene scene(6);
    Column &column=scene.todo;
    size_t ruleCalls=0;
    column.reorder->setCanDrop([&ruleCalls](Reorderable *, uint64_t, Reorderable *, size_t index) {
        ++ruleCalls;
        return index >= 2;
    });
    scene.startDrag(column.cards[3]);
    scene.move(Scene::on(column.cards[2], 3));
    REQUIRE(column.reorder->dragIndex() == 3);
    REQUIRE(column.reorder->gap() == 2);
    REQUIRE(column.reorder->indicatorShown());
    const unsigned serial=scene.canvas->treeSerial();
    const size_t calls=ruleCalls;

    column.cards[0]->hide();
    scene.frame();
    CHECK(scene.canvas->treeSerial() == serial);
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK(draganddrop::isDragging());
    CHECK(column.reorder->dragKey() == CardReorder::keyOf(column.cards[3]));
    CHECK(column.reorder->dragIndex() == 2);
    CHECK(column.reorder->getSourceVeil()->getY() == column.cards[3]->getY());
    CHECK(column.reorder->gap() == 1);
    CHECK(ruleCalls > calls);
    CHECK_FALSE(column.reorder->indicatorShown());
    CHECK(draganddrop::currentCursor() == cursor::No);

    column.cards[0]->show();
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK(column.reorder->dragIndex() == 3);
    CHECK(column.reorder->getSourceVeil()->getY() == column.cards[3]->getY());
    CHECK(column.reorder->gap() == 2);
    CHECK(column.reorder->indicatorShown());
    CHECK(draganddrop::currentCursor() == cursor::Normal);
    const size_t afterShow=ruleCalls;
    column.list->invalidate();
    scene.frame();
    CHECK(ruleCalls == afterShow);

    scene.release();
    REQUIRE(column.drops.size() == 1);
    CHECK(column.drops[0].sourceIndex == 3);
    CHECK(column.drops[0].targetIndex == 2);
}

TEST_CASE("CardReorder: a hide and show with the same card count keeps the drag on its key")
{
    Scene scene(6);
    Column &column=scene.todo;
    column.cards[4]->hide();
    scene.frame();
    scene.startDrag(column.cards[3]);
    scene.move(Scene::on(column.cards[2], 3));
    REQUIRE(column.reorder->dragIndex() == 3);
    const size_t count=column.reorder->cards().size();
    const unsigned serial=scene.canvas->treeSerial();

    column.cards[0]->hide();
    column.cards[4]->show();
    scene.frame();
    CHECK(scene.canvas->treeSerial() == serial);
    CHECK(column.reorder->cards().size() == count);
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK(draganddrop::isDragging());
    CHECK(column.reorder->dragIndex() == 2);
    CHECK(column.reorder->getSourceVeil()->getY() == column.cards[3]->getY());
    CHECK(column.reorder->gap() == 1);
    scene.release();
    REQUIRE(column.drops.size() == 1);
    CHECK(column.drops[0].key == CardReorder::keyOf(column.cards[3]));
    CHECK(column.drops[0].sourceIndex == 2);
    CHECK(column.drops[0].targetIndex == 1);
}

TEST_CASE("CardReorder: target cards hidden or shown keep the gap and rule before the same card")
{
    Scene scene;
    Column &target=scene.running;
    controls::Button *other=nullptr;

    SUBCASE("the visible count changes") {}
    SUBCASE("the visible count stays the same")
    {
        other=scene.card(target);
        other->hide();
        scene.frame();
    }

    target.reorder->setCanDrop([](Reorderable *, uint64_t, Reorderable *, size_t index) {
        return index >= 2;
    });
    scene.startDrag(scene.todo.cards[3]);
    scene.move(Scene::on(target.cards[2], 3));
    REQUIRE(target.reorder->gap() == 2);
    REQUIRE(target.reorder->indicatorShown());
    const unsigned serial=scene.canvas->treeSerial();

    target.cards[0]->hide();
    if(other)
        other->show();
    scene.frame();
    CHECK(scene.canvas->treeSerial() == serial);
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK(draganddrop::isDragging());
    CHECK(target.reorder->gap() == 1);
    CHECK_FALSE(target.reorder->indicatorShown());
    CHECK(draganddrop::currentCursor() == cursor::No);

    target.cards[0]->show();
    if(other)
        other->hide();
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK(target.reorder->gap() == 2);
    CHECK(target.reorder->indicatorShown());
    CHECK(target.reorder->getIndicator()->getY() == target.cards[2]->getY()-CardGap/2
        -Reorderable::IndicatorThickness/2);
    CHECK(draganddrop::currentCursor() == cursor::Normal);
    scene.release();
    REQUIRE(target.drops.size() == 1);
    CHECK(target.drops[0].sourceIndex == 3);
    CHECK(target.drops[0].targetIndex == 2);
}

TEST_CASE("CardReorder: hiding the dragged card cancels with no drop")
{
    Scene scene;
    scene.startDrag(scene.todo.cards[1]);
    scene.move(Scene::on(scene.running.cards[2], 3));
    REQUIRE(draganddrop::isDragging());

    scene.todo.cards[1]->hide();
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(draganddrop::isDragging());
    CHECK_FALSE(scene.todo.reorder->veilShown());
    CHECK_FALSE(scene.running.reorder->indicatorShown());
    // A visibility change posted by a cancel during layout settles too.
    scene.frame();
    scene.release();
    CHECK(scene.todo.drops.empty());
    CHECK(scene.running.drops.empty());
}

TEST_CASE("CardReorder: a drop handler that takes reordering off the source column or deletes it ends the drag")
{
    SUBCASE("setReorderable(nullptr)")
    {
        Scene scene;
        scene.running.reorder->setOnItemDropped([&scene](const ItemDrop &drop) {
            scene.running.drops.push_back(drop);
            // the app takes reordering off the column the card left
            scene.todo.list->setReorderable(nullptr);
            scene.todo.reorder=nullptr;
        });
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(scene.running.cards[0], 3));
        REQUIRE(draganddrop::isDragging());

        scene.release();
        CHECK(scene.running.drops.size() == 1);
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(scene.todo.list->getReorderable() == nullptr);
        scene.frame();
    }

    SUBCASE("the source column deleted")
    {
        Scene scene;
        scene.running.reorder->setOnItemDropped([&scene](const ItemDrop &drop) {
            scene.running.drops.push_back(drop);
            // the app deletes the column the card left
            delete scene.todo.list;
            scene.todo=Column();
        });
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(scene.running.cards[0], 3));
        REQUIRE(draganddrop::isDragging());

        scene.release();
        CHECK(scene.running.drops.size() == 1);
        CHECK_FALSE(draganddrop::isDragging());
        scene.frame();
    }
}

// The handler is the Reorderable's own member: a handler that deletes the
// Reorderable (its list deleted, or reordering taken off it) must not destroy
// itself while it runs. Its captures are read after the deletion, so the ASAN
// tree reports a use after free if the call runs on the member.
TEST_CASE("CardReorder: a drop handler that deletes its own column or Reorderable runs to its end")
{
    SUBCASE("a drop within the column, the column deleted")
    {
        Scene scene;
        size_t seen=0;
        scene.todo.reorder->setOnItemDropped([&scene, &seen, tag=std::string(64, 'x')](const ItemDrop &) {
            // the app rebuilds the column from its model: the old one goes
            delete scene.todo.list;
            scene.todo=Column();
            seen=tag.size();
        });
        scene.startDrag(scene.todo.cards[0]);
        scene.move(Scene::on(scene.todo.cards[3], 25));
        REQUIRE(draganddrop::isDragging());

        scene.release();
        CHECK(seen == 64);
        CHECK_FALSE(draganddrop::isDragging());
        scene.frame();
    }

    SUBCASE("a drop on the other column, reordering taken off it")
    {
        Scene scene;
        size_t seen=0;
        scene.running.reorder->setOnItemDropped([&scene, &seen, tag=std::string(64, 'x')](const ItemDrop &) {
            scene.running.list->setReorderable(nullptr);
            scene.running.reorder=nullptr;
            seen=tag.size();
        });
        scene.startDrag(scene.todo.cards[1]);
        scene.move(Scene::on(scene.running.cards[0], 3));
        REQUIRE(draganddrop::isDragging());

        scene.release();
        CHECK(seen == 64);
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(scene.running.list->getReorderable() == nullptr);
        scene.frame();
    }
}

namespace
{

//! A canvas point \p fromBottom units above the bottom of \p list's viewport,
//! in the middle across
Point aboveViewportBottom(controls::ScrollControl *list, int fromBottom)
{
    const Rect &viewport=list->getViewport();
    return list->localPosToCanvas(Point(viewport.x+viewport.w/2, viewport.y+viewport.h-1-fromBottom));
}

}//namespace

TEST_CASE("CardReorder: a refused gap allowed by auto-scroll shows its indicator in one layout pass")
{
    Scene scene(20);
    controls::ScrollControl *list=scene.todo.list;
    CardReorder *reorder=scene.todo.reorder;
    size_t previousIndicatorId=0;

    SUBCASE("a fresh indicator") {}
    SUBCASE("an indicator hidden after an earlier drag")
    {
        scene.startDrag(scene.todo.cards[0]);
        REQUIRE(reorder->indicatorShown());
        previousIndicatorId=reorder->getIndicator()->getControlId();
        scene.release();
        REQUIRE(reorder->getIndicator()->hidden());
    }

    reorder->setCanDrop([](Reorderable *, uint64_t, Reorderable *, size_t index) {
        return index >= 10;
    });
    scene.startDrag(scene.todo.cards[0]);
    REQUIRE(draganddrop::isDragging());
    scene.move(aboveViewportBottom(list, 2));
    REQUIRE_FALSE(reorder->showsGap());
    REQUIRE_FALSE(reorder->indicatorShown());
    REQUIRE(draganddrop::currentCursor() == cursor::No);
    REQUIRE(anim::activeCount(list) == 1);

    bool allowed=false;
    for(int frame=0; frame < 40; ++frame)
    {
        scene.step();
        const controls::LayoutStats &stats=scene.canvas->getLayoutStats();
        INFO("frame ", frame, ", gap ", reorder->gap());
        CHECK(stats.passes <= 1);
        CHECK_FALSE(stats.renderLayout);
        CHECK(reorder->indicatorShown() == reorder->showsGap());
        allowed=allowed || reorder->showsGap();
    }
    CHECK(allowed);
    CHECK(draganddrop::isDragging());
    CHECK(draganddrop::currentCursor() == cursor::Normal);
    REQUIRE(reorder->getIndicator());
    if(previousIndicatorId)
        CHECK(reorder->getIndicator()->getControlId() == previousIndicatorId);
    scene.release();
    CHECK_FALSE(reorder->indicatorShown());
    CHECK(anim::activeCount(list) == 0);
}

// A drag cancelled inside a layout pass (its card hidden) posts the hide of
// its parked indicator. The next drag, started before that post runs, takes the
// same indicator into use parked; the post must leave it so, or the gap first
// allowed during auto-scroll unhides it inside a layout pass (two passes).
TEST_CASE("CardReorder: a hide posted by a cancel in a pass leaves the next drag's indicator alone")
{
    Scene scene(20);
    controls::ScrollControl *list=scene.todo.list;
    CardReorder *reorder=scene.todo.reorder;

    reorder->setCanDrop([](Reorderable *, uint64_t, Reorderable *, size_t index) { return index >= 10; });

    // a drag cancelled inside a layout pass: its dragged card hidden
    scene.startDrag(scene.todo.cards[1]);
    REQUIRE(draganddrop::isDragging());
    scene.todo.cards[1]->hide();
    scene.frame();
    REQUIRE_FALSE(draganddrop::isDragging());

    // the next drag, in the same input phase (before the posted hide runs)
    input::onMouseClicked(scene.canvas, 0, false);
    const Point at=Scene::on(scene.todo.cards[0], scene.todo.cards[0]->getHeight()/4);
    scene.canvas->inputMouseMoved(at.x, at.y, 0, 0);
    input::onMouseClicked(scene.canvas, 0, true);
    scene.canvas->inputMouseMoved(at.x+6, at.y, 0, 0);
    REQUIRE(draganddrop::isDragging());
    const Point band=aboveViewportBottom(list, 2);
    scene.canvas->inputMouseMoved(band.x, band.y, 0, 0);
    REQUIRE_FALSE(reorder->showsGap());

    int maxPasses=0;
    bool allowed=false;

    for(int frame=0; frame < 40; ++frame)
    {
        scene.step();
        maxPasses=std::max(maxPasses, scene.canvas->getLayoutStats().passes);
        // the posted hide has run by now: the indicator is still the drag's
        CHECK_FALSE(reorder->getIndicator()->hidden());
        allowed=allowed || reorder->showsGap();
        CHECK(reorder->indicatorShown() == reorder->showsGap());
    }
    CHECK(allowed);
    CHECK(maxPasses <= 1);
    scene.release();
}

TEST_CASE("CardReorder: a refused gap allowed by a card insert shows its indicator in one layout pass")
{
    Scene scene;
    CardReorder *reorder=scene.todo.reorder;

    SUBCASE("a fresh indicator") {}
    SUBCASE("an indicator hidden after an earlier drag")
    {
        scene.startDrag(scene.todo.cards[3]);
        REQUIRE(reorder->indicatorShown());
        scene.release();
        REQUIRE(reorder->getIndicator()->hidden());
    }

    reorder->setCanDrop([](Reorderable *, uint64_t, Reorderable *, size_t index) {
        return index == 1;
    });
    scene.startDrag(scene.todo.cards[3]);
    scene.move(Scene::on(scene.todo.cards[0], 3));
    REQUIRE_FALSE(reorder->showsGap());
    REQUIRE_FALSE(reorder->indicatorShown());
    REQUIRE(reorder->gap() == 0);

    // The edit is discovered by listArranged, after the panel placed its
    // cards. The gap stays before the same card, now at allowed index 1.
    scene.card(scene.todo)->sendToBack();
    scene.frame();
    const controls::LayoutStats &stats=scene.canvas->getLayoutStats();
    CHECK(stats.passes == 1);
    CHECK_FALSE(stats.renderLayout);
    CHECK(draganddrop::isDragging());
    CHECK(reorder->gap() == 1);
    CHECK(reorder->indicatorShown());
    CHECK(draganddrop::currentCursor() == cursor::Normal);
    scene.release();
    REQUIRE(scene.todo.drops.size() == 1);
    CHECK(scene.todo.drops[0].sourceIndex == 4);
    CHECK(scene.todo.drops[0].targetIndex == 1);
}

TEST_CASE("CardReorder: the wheel during a drag scrolls the column under the pointer without hover")
{
    Scene scene(20);
    for(int i=0; i < 17; ++i)
        scene.running.cards.push_back(scene.card(scene.running));
    scene.frame();

    scene.startDrag(scene.todo.cards[2]);
    REQUIRE(draganddrop::isDragging());
    const uint64_t key=scene.todo.reorder->dragKey();
    scene.move(Scene::on(scene.running.cards[3], 10));
    REQUIRE(scene.running.reorder->gap() == 3);
    REQUIRE(HoveredControl == nullptr);

    // half a notch: half the 60-unit wheel step, a card
    CHECK(scene.canvas->inputMouseWheel(-30));
    const controls::CanvasFrameStats stats=scene.inputFrame();
    CHECK(scene.running.list->getVerticalScrollOffset() > 0);
    CHECK(scene.todo.list->getVerticalScrollOffset() == 0);
    CHECK(scene.running.reorder->gap() == 4);
    CHECK(stats.layout.passes == 1);
    CHECK_FALSE(stats.layout.renderLayout);
    CHECK(draganddrop::isDragging());
    CHECK(scene.todo.reorder->dragKey() == key);
    CHECK(scene.todo.reorder->dragIndex() == 2);
    CHECK((scene.todo.reorder->getSourceVeil()->getBounds() == scene.todo.cards[2]->getBounds()));
    CHECK(HoveredControl == nullptr);
    for(controls::Button *card : scene.running.cards)
        CHECK_FALSE(card->isHovered());

    scene.release();
    REQUIRE(scene.running.drops.size() == 1);
    CHECK(scene.running.drops[0].key == key);
    CHECK(scene.running.drops[0].sourceIndex == 2);
    CHECK(scene.running.drops[0].targetIndex == 4);
}

namespace
{

//! A vertically scrolling page of two fitting 4-card columns, 150 high and
//! docked Top one below the other, in one group, then a 600-high spacer: a
//! wheel over a column bubbles to the page, which scrolls both.
struct PageScene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::ScrollControl *page=nullptr;
    float clock=10.0f;
    Column upper;
    Column lower;
    controls::ReorderGroup group;

    PageScene()
    {
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
        page=canvas->newChild<controls::ScrollControl>();
        page->setDock(DockPosition::Center);
        page->setScroll(false, true);
        column(upper);
        column(lower);
        group.add(upper.reorder);
        group.add(lower.reorder);
        controls::Base *spacer=page->newChild<controls::Base>();
        spacer->setDock(DockPosition::Top);
        spacer->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
        spacer->setHeight(600);
        frame();
        frame();
    }

    PageScene(const PageScene &)=delete;
    PageScene &operator=(const PageScene &)=delete;

    ~PageScene()
    {
        draganddrop::cancel();
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    void column(Column &column)
    {
        column.list=page->newChild<controls::ScrollControl>();
        column.list->setDock(DockPosition::Top);
        column.list->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
        column.list->setHeight(150);
        column.list->setScroll(false, true);
        column.reorder=CardReorder::attach(column.list);
        column.reorder->setOnItemDropped([&column](const ItemDrop &drop) { column.drops.push_back(drop); });

        for(int i=0; i < 4; ++i)
        {
            controls::Button *card=column.list->newChild<controls::Button>();
            card->setDock(DockPosition::Top);
            card->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
            card->setHeight(CardHeight);
            card->setMargin(Margin(0, 0, 0, CardGap));
            column.cards.push_back(card);
        }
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

    void startDrag(controls::Base *card)
    {
        const Point at=Scene::on(card, card->getHeight()/4);
        clock+=1.0f;
        move(at);
        input::onMouseClicked(canvas, 0, true);
        frame();
        move(Point(at.x+6, at.y));
    }

    //! \p notches wheel notches down, each followed by a frame, then one more
    //! frame; every frame laid out in one update-phase pass at most, and
    //! the frame after each notch's work for the idle loop
    void wheel(int notches)
    {
        for(int i=0; i < notches; ++i)
        {
            CHECK(canvas->inputMouseWheel(-60));
            frame();
            // the target is found again in the next frame: an idle loop
            // draws it
            CHECK(canvas->nextWorkTime() == controls::Canvas::WorkNow);
            CHECK(canvas->getLayoutStats().passes <= 1);
            CHECK_FALSE(canvas->getLayoutStats().renderLayout);
        }
        frame();
        CHECK(canvas->getLayoutStats().passes <= 1);
        CHECK_FALSE(canvas->getLayoutStats().renderLayout);
    }

    void release()
    {
        input::onMouseClicked(canvas, 0, false);
        frame();
    }
};

//! The gap the half-height rule gives at canvas height \p y over \p column's
//! cards where they are now
size_t gapAt(const Column &column, int y)
{
    size_t gap=0;

    for(controls::Button *card : column.cards)
    {
        if(card->localPosToCanvas(Point(0, card->getHeight()/2)).y < y)
            ++gap;
    }
    return gap;
}

}//namespace

TEST_CASE("CardReorder: a wheel that scrolls the page under a resting drag moves the gap to the cursor")
{
    PageScene scene;
    controls::ScrollControl *upper=scene.upper.list;

    scene.startDrag(scene.upper.cards[0]);
    REQUIRE(draganddrop::isDragging());
    // (a card up: the notch moves the page its 60-unit step, two cards, and the cursor stays over the column)
    const Point cursor=Scene::on(scene.upper.cards[1], 10);
    scene.move(cursor);
    REQUIRE(scene.upper.reorder->gap() == 1);
    const int columnTop=upper->localPosToCanvas(Point(0, 0)).y;

    scene.wheel(1);
    REQUIRE(scene.page->getVerticalScrollOffset() > 0);
    REQUIRE(upper->localPosToCanvas(Point(0, 0)).y < columnTop);
    CHECK(Reorderable::dropTarget() == scene.upper.reorder);
    const size_t expected=gapAt(scene.upper, cursor.y);
    REQUIRE(expected == 3);
    CHECK(scene.upper.reorder->gap() == expected);
    CHECK(scene.upper.reorder->indicatorShown());
    CHECK(HoveredControl == nullptr);

    scene.release();
    REQUIRE(scene.upper.drops.size() == 1);
    CHECK(scene.upper.drops[0].sourceIndex == 0);
    CHECK(scene.upper.drops[0].targetIndex == 2);
}

TEST_CASE("CardReorder: wheels that carry the column from under the cursor leave no target")
{
    PageScene scene;
    controls::ScrollControl *upper=scene.upper.list;

    scene.startDrag(scene.upper.cards[0]);
    REQUIRE(draganddrop::isDragging());
    const Point cursor=Scene::on(scene.upper.cards[2], 20);
    scene.move(cursor);
    REQUIRE(scene.upper.reorder->indicatorShown());

    // both columns go up past the cursor, which rests over the spacer
    scene.wheel(8);
    REQUIRE(scene.lower.list->localPosToCanvas(Point(0, 150)).y < cursor.y);
    CHECK(Reorderable::dropTarget() == nullptr);
    CHECK_FALSE(scene.upper.reorder->indicatorShown());
    CHECK_FALSE(scene.lower.reorder->indicatorShown());
    CHECK(draganddrop::currentCursor() == cursor::No);
    CHECK(draganddrop::isDragging());
    CHECK(upper->getVerticalScrollOffset() == 0);

    scene.release();
    CHECK(scene.upper.drops.empty());
    CHECK(scene.lower.drops.empty());
    CHECK_FALSE(draganddrop::isDragging());
}

TEST_CASE("CardReorder: a wheel that brings another column under the cursor makes it the target")
{
    PageScene scene;

    scene.startDrag(scene.upper.cards[1]);
    REQUIRE(draganddrop::isDragging());
    // below the upper column's last card: its end gap
    const Point cursor=scene.upper.list->localPosToCanvas(Point(75, 142));
    scene.move(cursor);
    REQUIRE(Reorderable::dropTarget() == scene.upper.reorder);
    REQUIRE(scene.upper.reorder->gap() == 4);

    scene.wheel(1);
    REQUIRE(scene.lower.list->localPosToCanvas(Point(0, 0)).y < cursor.y);
    CHECK(Reorderable::dropTarget() == scene.lower.reorder);
    CHECK_FALSE(scene.upper.reorder->indicatorShown());
    CHECK(scene.lower.reorder->indicatorShown());
    CHECK(scene.lower.reorder->gap() == gapAt(scene.lower, cursor.y));
    CHECK(draganddrop::currentCursor() == cursor::Normal);

    scene.release();
    CHECK(scene.upper.drops.empty());
    REQUIRE(scene.lower.drops.size() == 1);
    CHECK(scene.lower.drops[0].sourceIndex == 1);
    CHECK(scene.lower.drops[0].targetIndex == gapAt(scene.lower, cursor.y));
}

TEST_CASE("CardReorder: the cursor resting in the bottom band scrolls the column, faster deeper in")
{
    Scene scene(12);
    controls::ScrollControl *list=scene.todo.list;
    REQUIRE(list->getMaxVerticalScrollOffset() > 60);

    scene.startDrag(scene.todo.cards[0]);
    REQUIRE(draganddrop::isDragging());

    // 3 units into the 24-unit band from its bottom edge: depth 21
    scene.move(aboveViewportBottom(list, 2));
    CHECK(scene.todo.reorder->autoScrollDirection() == 1);
    CHECK(anim::activeCount(list) == 1);
    CHECK(scene.todo.reorder->autoScrollRate() == doctest::Approx(600.0f*22/24));

    std::vector<int> deep;
    for(int frame=0; frame < 4; ++frame)
    {
        const int before=list->getVerticalScrollOffset();
        scene.step();
        deep.push_back(list->getVerticalScrollOffset()-before);
    }
    // every frame scrolled, 550 units a second at 1/60 s a frame: 9 or 10
    for(int delta : deep)
        CHECK((delta == 9 || delta == 10));

    // the gap follows the content under the resting cursor: 6 frames scroll
    // more than a card (34 units)
    const size_t gap=scene.todo.reorder->gap();
    for(int frame=0; frame < 6; ++frame)
        scene.step();
    CHECK(scene.todo.reorder->gap() > gap);

    // shallower: 4 units into the band, 100 units a second, about 2 a frame
    scene.move(aboveViewportBottom(list, 20));
    CHECK(scene.todo.reorder->autoScrollRate() == doctest::Approx(600.0f*4/24));
    int shallow=0;
    for(int frame=0; frame < 6; ++frame)
    {
        const int before=list->getVerticalScrollOffset();
        scene.step();
        shallow+=list->getVerticalScrollOffset()-before;
    }
    CHECK(shallow >= 8);
    CHECK(shallow <= 12);

    scene.release();
}

TEST_CASE("CardReorder: the auto-scroll stops at the content's end, off the band and at the drag's end")
{
    SUBCASE("at the end, a frame runs no animation")
    {
        Scene scene(12);
        controls::ScrollControl *list=scene.todo.list;

        scene.startDrag(scene.todo.cards[0]);
        scene.move(aboveViewportBottom(list, 0));
        for(int frame=0; frame < 120 && anim::activeCount(list) > 0; ++frame)
            scene.step();

        CHECK(list->getVerticalScrollOffset() == list->getMaxVerticalScrollOffset());
        CHECK(anim::activeCount(list) == 0);
        CHECK(scene.todo.reorder->autoScrollDirection() == 0);
        scene.step();
        const controls::CanvasFrameStats stats=scene.inputFrame();
        CHECK(stats.update.animsRun == 0);
        // the last gap: past the last card
        CHECK(scene.todo.reorder->gap() == scene.todo.cards.size());
        CHECK(draganddrop::isDragging());
        scene.release();
    }

    SUBCASE("the cursor leaves the band, then the drag ends in it")
    {
        Scene scene(12);
        controls::ScrollControl *list=scene.todo.list;

        scene.startDrag(scene.todo.cards[0]);
        scene.move(aboveViewportBottom(list, 2));
        scene.step();
        scene.step();
        REQUIRE(anim::activeCount(list) == 1);

        scene.move(aboveViewportBottom(list, 60));
        CHECK(anim::activeCount(list) == 0);
        const int offset=list->getVerticalScrollOffset();
        scene.step();
        scene.step();
        CHECK(list->getVerticalScrollOffset() == offset);

        scene.move(aboveViewportBottom(list, 2));
        REQUIRE(anim::activeCount(list) == 1);
        input::onKeyEvent(scene.canvas, keys::Escape, true);
        input::onKeyEvent(scene.canvas, keys::Escape, false);
        CHECK(anim::activeCount(list) == 0);
        const int cancelled=list->getVerticalScrollOffset();
        scene.step();
        scene.step();
        CHECK(list->getVerticalScrollOffset() == cancelled);
        scene.release();
    }

    SUBCASE("over a column that does not take the item")
    {
        Scene scene(12);
        // Running's own: it is not reordered within, and Todo takes none of it
        scene.todo.reorder->setAcceptsFromGroup(false);
        controls::ScrollControl *list=scene.todo.list;

        scene.startDrag(scene.running.cards[0]);
        scene.move(aboveViewportBottom(list, 2));
        CHECK(Reorderable::dropTarget() == nullptr);
        CHECK(anim::activeCount(list) == 0);
        scene.step();
        CHECK(list->getVerticalScrollOffset() == 0);
        scene.release();
    }
}

TEST_CASE("CardReorder: the top band scrolls back up, and at the top does nothing")
{
    Scene scene(12);
    controls::ScrollControl *list=scene.todo.list;
    const Rect &viewport=list->getViewport();
    const Point top=list->localPosToCanvas(Point(viewport.x+viewport.w/2, viewport.y+2));

    scene.startDrag(scene.todo.cards[0]);
    scene.move(top);
    CHECK(anim::activeCount(list) == 0);
    CHECK(scene.todo.reorder->autoScrollDirection() == 0);

    // down a while, then up
    scene.move(aboveViewportBottom(list, 2));
    for(int frame=0; frame < 8; ++frame)
        scene.step();
    const int down=list->getVerticalScrollOffset();
    REQUIRE(down > 30);

    scene.move(top);
    CHECK(scene.todo.reorder->autoScrollDirection() == -1);
    scene.step();
    scene.step();
    CHECK(list->getVerticalScrollOffset() < down);
    for(int frame=0; frame < 60 && anim::activeCount(list) > 0; ++frame)
        scene.step();
    CHECK(list->getVerticalScrollOffset() == 0);
    CHECK(anim::activeCount(list) == 0);
    scene.release();
}

TEST_CASE("CardReorder: a card appended to a column under a resting drag keeps the looks last, in one pass")
{
    Scene scene;
    scene.startDrag(scene.todo.cards[0]);
    REQUIRE(draganddrop::isDragging());
    Column *column=&scene.todo;

    SUBCASE("the source column")
    {
        scene.move(Scene::on(scene.todo.cards[2], 20));
        REQUIRE(scene.todo.reorder->gap() == 3);
    }
    SUBCASE("the target column")
    {
        column=&scene.running;
        scene.move(Scene::on(scene.running.cards[1], 20));
        REQUIRE(Reorderable::dropTarget() == scene.running.reorder);
    }
    REQUIRE(column->reorder->indicatorShown());
    scene.frame();

    // live data: the app appends a card, with no move
    controls::Button *added=scene.card(*column);
    column->cards.push_back(added);
    scene.frame();

    const controls::LayoutStats &stats=scene.canvas->getLayoutStats();
    CHECK(stats.passes <= 1);
    CHECK_FALSE(stats.renderLayout);
    CHECK_FALSE(scene.canvas->layoutDirty());
    // still the panel's last children, so drawn over the new card
    controls::internal::DropIndicator *indicator=column->reorder->getIndicator();
    REQUIRE(indicator != nullptr);
    CHECK(column->reorder->getPanel()->getChildren().back() == indicator);
    CHECK(indicator->getZIndex() > added->getZIndex());
    CHECK(column->reorder->indicatorShown());
    scene.release();
}


TEST_CASE("CardReorder: the target column's Reorderable replaced mid-drag is the target at once")
{
    Scene scene;
    scene.startDrag(scene.todo.cards[0]);
    REQUIRE(draganddrop::isDragging());
    scene.move(Scene::on(scene.running.cards[1], 20));
    REQUIRE(Reorderable::dropTarget() == scene.running.reorder);
    REQUIRE(scene.running.reorder->indicatorShown());

    SUBCASE("replaced")
    {
        // an app attaching again, as DataTable::setItemsReorderable() does on
        // every call
        scene.running.reorder=CardReorder::attach(scene.running.list);
        scene.group.add(scene.running.reorder);
        std::vector<ItemDrop> &drops=scene.running.drops;
        scene.running.reorder->setOnItemDropped([&drops](const ItemDrop &drop) { drops.push_back(drop); });

        SUBCASE("the cursor resting")
        {
            scene.frame();
            CHECK(Reorderable::dropTarget() == scene.running.reorder);
            CHECK(scene.running.reorder->gap() == 2);
            CHECK(scene.running.reorder->indicatorShown());
            CHECK(draganddrop::currentCursor() == cursor::Normal);
            CHECK(scene.canvas->getLayoutStats().passes <= 1);
            scene.release();
            REQUIRE(drops.size() == 1);
            CHECK(drops[0].targetIndex == 2);
        }
        SUBCASE("a move after it")
        {
            scene.move(Scene::on(scene.running.cards[0], 3));
            CHECK(Reorderable::dropTarget() == scene.running.reorder);
            CHECK(scene.running.reorder->gap() == 0);
            CHECK(scene.running.reorder->indicatorShown());
            scene.release();
            REQUIRE(drops.size() == 1);
            CHECK(drops[0].targetIndex == 0);
        }
    }
    SUBCASE("taken off")
    {
        scene.running.list->setReorderable(nullptr);
        scene.running.reorder=nullptr;
        scene.frame();
        CHECK(Reorderable::dropTarget() == nullptr);
        CHECK(draganddrop::currentCursor() == cursor::No);
        scene.release();
        CHECK_FALSE(draganddrop::isDragging());
        CHECK(scene.todo.drops.empty());
    }
}

namespace
{

//! The frame after \p scene's lists were hidden: what its update phase leaves
//! for the render phase and how many passes it took
struct HideFrame
{
    bool dirtyAfterUpdate;
    bool renderLayout;
    int passes;
};

HideFrame hideFrame(Scene &scene)
{
    scene.canvas->updateCanvas();
    const bool dirty=scene.canvas->layoutDirty();
    scene.canvas->renderCanvas();
    const controls::LayoutStats &stats=scene.canvas->getLayoutStats();
    return {dirty, stats.renderLayout, stats.passes};
}

}//namespace

TEST_CASE("CardReorder: cancelling after the target was arranged leaves the frame in one pass")
{
    Scene scene;
    scene.startDrag(scene.running.cards[1]);
    scene.move(Scene::on(scene.todo.cards[2], 3));
    REQUIRE(draganddrop::isDragging());
    REQUIRE(scene.todo.reorder->indicatorShown());

    const auto checkCancelled=[&]() {
        const HideFrame cancelled=hideFrame(scene);
        CHECK(cancelled.passes == 1);
        CHECK_FALSE(cancelled.dirtyAfterUpdate);
        CHECK_FALSE(cancelled.renderLayout);
        CHECK_FALSE(draganddrop::isDragging());
        CHECK_FALSE(scene.todo.reorder->indicatorShown());
        CHECK_FALSE(scene.running.reorder->veilShown());

        SUBCASE("the posted hides run")
        {
            scene.frame();
            CHECK(scene.todo.reorder->getIndicator()->hidden());
            CHECK(scene.running.reorder->getSourceVeil()->hidden());
        }
        SUBCASE("the next drag takes the looks before the posted hides")
        {
            input::onMouseClicked(scene.canvas, 0, false);
            const Point at=Scene::on(scene.running.cards[0], CardHeight/4);
            scene.canvas->inputMouseMoved(at.x, at.y, 0, 0);
            input::onMouseClicked(scene.canvas, 0, true);
            scene.canvas->inputMouseMoved(at.x+6, at.y, 0, 0);
            const Point to=Scene::on(scene.todo.cards[2], 3);
            scene.canvas->inputMouseMoved(to.x, to.y, 0, 0);
            REQUIRE(draganddrop::isDragging());
            scene.frame();
            CHECK(scene.todo.reorder->indicatorShown());
            CHECK(scene.running.reorder->veilShown());
            escape(scene);
        }
        scene.release();
        CHECK(scene.todo.drops.empty());
        CHECK(scene.running.drops.empty());
    };

    SUBCASE("the dragged card deleted")
    {
        delete scene.running.cards[1];
        checkCancelled();
    }
    SUBCASE("the dragged card hidden")
    {
        scene.running.cards[1]->hide();
        checkCancelled();
    }
}

namespace
{

//! Hides \p target in its first postLayout() once armed: a list the layout
//! hides, after the update phase's own look at the lists
class LayoutHider: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(LayoutHider, controls::Base)
    {}

    GWENI_DRAWS_NOTHING

    void postLayout(skin::Base *skin) override
    {
        controls::Base::postLayout(skin);

        if(target)
        {
            target->hide();
            target=nullptr;
        }
    }

    controls::Base *target=nullptr;
};

}//namespace

TEST_CASE("CardReorder: a list hidden mid-drag is dropped before the layout, in its one pass")
{
    Scene scene;
    scene.startDrag(scene.todo.cards[1]);
    scene.move(Scene::on(scene.running.cards[0], 3));
    REQUIRE(Reorderable::dropTarget() == scene.running.reorder);
    REQUIRE(scene.running.reorder->indicatorShown());
    REQUIRE(scene.todo.reorder->veilShown());
    scene.frame();

    bool sourceHidden=false;

    SUBCASE("the target")
    {
        scene.running.list->hide();
    }
    SUBCASE("the source")
    {
        scene.todo.list->hide();
        sourceHidden=true;
    }
    SUBCASE("both")
    {
        scene.todo.list->hide();
        scene.running.list->hide();
        sourceHidden=true;
    }

    const HideFrame hidden=hideFrame(scene);
    CHECK_FALSE(hidden.dirtyAfterUpdate);
    CHECK_FALSE(hidden.renderLayout);
    CHECK(hidden.passes <= 1);
    CHECK(Reorderable::dropTarget() == nullptr);
    CHECK_FALSE(scene.running.reorder->indicatorShown());

    if(sourceHidden)
    {
        CHECK_FALSE(draganddrop::isDragging());
        CHECK_FALSE(scene.todo.reorder->veilShown());
        CHECK(draganddrop::currentCursor() == cursor::Normal);
    }
    else
    {
        CHECK(draganddrop::isDragging());
        CHECK(draganddrop::currentCursor() == cursor::No);
    }

    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(scene.todo.drops.empty());
    CHECK(scene.running.drops.empty());
}

TEST_CASE("CardReorder: the target's page hidden mid-drag is dropped before the layout, in its one pass")
{
    Scene scene;
    controls::Base *page=scene.canvas->newChild<controls::Base>();
    page->setDock(DockPosition::Right);
    page->setWidth(150);
    page->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
    scene.running.list->setParent(page);
    scene.running.list->setDock(DockPosition::Center);
    scene.frame();
    scene.frame();
    scene.startDrag(scene.todo.cards[1]);
    scene.move(Scene::on(scene.running.cards[0], 3));
    REQUIRE(Reorderable::dropTarget() == scene.running.reorder);
    REQUIRE(scene.running.reorder->indicatorShown());
    scene.frame();

    // as a TabControl leaves the page it switched away from
    page->hide();
    const HideFrame hidden=hideFrame(scene);
    CHECK_FALSE(hidden.dirtyAfterUpdate);
    CHECK_FALSE(hidden.renderLayout);
    CHECK(hidden.passes <= 1);
    CHECK(Reorderable::dropTarget() == nullptr);
    CHECK(draganddrop::isDragging());
    CHECK(draganddrop::currentCursor() == cursor::No);

    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(scene.running.drops.empty());
}

TEST_CASE("CardReorder: a list the layout hides mid-drag is dropped in the next update phase")
{
    Scene scene;
    LayoutHider *hider=scene.canvas->newChild<LayoutHider>();
    hider->setDock(DockPosition::Top);
    hider->setHeight(1);
    scene.frame();
    scene.startDrag(scene.todo.cards[1]);
    scene.move(Scene::on(scene.running.cards[0], 3));
    REQUIRE(Reorderable::dropTarget() == scene.running.reorder);
    scene.frame();

    hider->target=scene.running.list;
    hider->invalidate();
    scene.frame();
    REQUIRE_FALSE(scene.running.list->visible());
    // found after the layout: left for the next update phase, which is work
    CHECK(draganddrop::isDragging());
    CHECK(scene.canvas->nextWorkTime() == controls::Canvas::WorkNow);

    SUBCASE("the next frame drops it")
    {
        const HideFrame next=hideFrame(scene);
        CHECK_FALSE(next.dirtyAfterUpdate);
        CHECK_FALSE(next.renderLayout);
        CHECK(next.passes <= 1);
        CHECK(Reorderable::dropTarget() == nullptr);
        CHECK_FALSE(scene.running.reorder->indicatorShown());
        CHECK(draganddrop::currentCursor() == cursor::No);
        CHECK(scene.canvas->nextWorkTime() != controls::Canvas::WorkNow);
    }
    SUBCASE("a release before it drops nothing")
    {
    }

    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(scene.running.drops.empty());
}

TEST_CASE("CardReorder: a source list the layout hides mid-drag cancels in the next update phase")
{
    Scene scene;
    LayoutHider *hider=scene.canvas->newChild<LayoutHider>();
    hider->setDock(DockPosition::Top);
    hider->setHeight(1);
    scene.frame();
    scene.startDrag(scene.todo.cards[1]);
    scene.move(Scene::on(scene.running.cards[0], 3));
    REQUIRE(Reorderable::dropTarget() == scene.running.reorder);
    scene.frame();

    hider->target=scene.todo.list;
    hider->invalidate();
    scene.frame();
    REQUIRE_FALSE(scene.todo.list->visible());
    // found after the layout: the drag lasts to the next update phase
    CHECK(draganddrop::isDragging());
    CHECK(scene.canvas->nextWorkTime() == controls::Canvas::WorkNow);

    SUBCASE("the next frame cancels it")
    {
        const HideFrame next=hideFrame(scene);
        CHECK_FALSE(next.dirtyAfterUpdate);
        CHECK_FALSE(next.renderLayout);
        CHECK(next.passes <= 1);
        CHECK_FALSE(draganddrop::isDragging());
        CHECK_FALSE(scene.todo.reorder->veilShown());
        CHECK_FALSE(scene.running.reorder->indicatorShown());
    }
    SUBCASE("a release before it drops nothing")
    {
    }

    scene.release();
    CHECK_FALSE(draganddrop::isDragging());
    CHECK(scene.todo.drops.empty());
    CHECK(scene.running.drops.empty());
}

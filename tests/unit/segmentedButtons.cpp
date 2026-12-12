/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SegmentedButtons on a real Canvas with the real (un-init()'d) textured
 *  skin on a StubRenderer, clicked through input::onMouseClicked and
 *  Canvas::inputMouseMoved.
 *
 *  Exclusive (the default): the first segment added is selected and exactly
 *  one is from then on, by click or setSelected(); deselecting it is refused,
 *  and a click on it keeps it, unless setAllowNone(true), which lets either
 *  clear it (turning it off again selects the first). Multi: each segment
 *  toggles on its own. onSelectionChange fires once per real change with the
 *  changed segment in info.control (the newly selected one when the exclusive
 *  selection moves, the cleared one when it is cleared), and never for a
 *  call that changes nothing; switching modes keeps the first selected
 *  segment. The segments are their content's width (wider with the check's
 *  room, whether selected or not) or, with setEqualWidths(true), the widest
 *  one's, all the tallest one's height, each one starting Joint units left of
 *  the previous one's right edge; the row is their width and height. A
 *  disabled row disables every segment and gives each its own state back.
 *  Disabling a held segment's row cancels its press without selecting it,
 *  including after re-enabling; the physical release ends retained capture.
 *  Removing a segment gives its ids back and moves the exclusive selection to
 *  the next enabled segment, else the previous one, as does a segment the app
 *  deletes itself; a segment removed from its own click's onSelectionChange
 *  is deleted after the click is done with it. A row of 17 or more segments
 *  (Base's arrange walking only the changed children) places every segment
 *  again after a text change or a removal. The exclusive selection refuses
 *  its own deselect (straight on the segment too) unless none is allowed; an
 *  image-only segment's tooltip follows its text; Return goes on up from an
 *  exclusive row and toggles in a multi row; a row made taller than its
 *  segments keeps them at the tallest one's height; a segment moved to
 *  another parent leaves the row (the selection moving on, its changes firing
 *  nothing there), from an onSelectionChange handler of its own click too.
 *  A handler adding or removing a segment while setMode(Exclusive) deselects
 *  the others leaves exactly the first selected one selected.
 *
 *  The keyboard, through input::onKeyEvent: the row is one Tab stop, entered
 *  at the exclusive selection (else the first enabled segment) and left from
 *  whichever segment holds the focus, both ways. Left/Up and Right/Down step
 *  to the previous and next enabled segment and Home/End to the first and
 *  last, never wrapping; in an exclusive row the selection moves with the
 *  focus, firing once per move, and in a multi row only the focus moves while
 *  Space and Return toggle the focused segment. A disabled row takes no key
 *  and is no Tab stop.
 */
#include "headlessFixture.h"

#include <gweni/controls/segmentedButtons.h>
#include <gweni/controls/textBox.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;
using controls::SegmentedButton;
using controls::SegmentedButtons;

namespace
{

size_t livePrimitives()
{
    return primitiveIdCount()-releasedPrimitiveIdCount();
}

size_t liveTexts()
{
    return textIdCount()-releasedTextIdCount();
}

struct Scene
{
    test::StubRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    float clock=nextClock();

    //! The input handler keeps the last click's time and place across cases,
    //! so each case's clock starts well after the last one's.
    static float nextClock()
    {
        static float start=0.0f;

        start+=1000.0f;
        return start;
    }

    Scene()
    {
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        input::onMouseClicked(canvas, 0, false);
        for(int key : {keys::Shift, keys::Tab})
            input::onKeyEvent(canvas, key, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    SegmentedButtons *row(std::initializer_list<const char *> texts)
    {
        SegmentedButtons *buttons=canvas->newChild<SegmentedButtons>();

        buttons->setPos(20, 20);
        for(const char *text : texts)
            buttons->addSegment(text);
        frame();
        return buttons;
    }

    void click(controls::Base *control)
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

    void shiftTab()
    {
        input::onKeyEvent(canvas, keys::Shift, true);
        key(keys::Tab);
        input::onKeyEvent(canvas, keys::Shift, false);
    }

    //! The index of the row's segment holding the focus, -1 for none.
    static int focused(const SegmentedButtons *row)
    {
        return row->indexOf(KeyboardFocus);
    }
};

//! Records onSelectionChange's segments.
struct Changes: public event::Handler
{
    std::vector<controls::Base *> segments;

    void changed(event::Info info)
    {
        segments.push_back(info.control);
    }
};

}//namespace

TEST_CASE("SegmentedButtons: an exclusive row has exactly one selected, by click or setSelected")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"Day", "Week", "Month"});

    CHECK(row->getMode() == SegmentedButtons::Mode::Exclusive);
    CHECK(row->segmentCount() == 3);
    CHECK(row->getSelectedIndex() == 0);
    CHECK(row->getSelectedIndices() == std::vector<int>{0});

    scene.click(row->getSegment(2));
    CHECK(row->getSelectedIndex() == 2);
    CHECK(row->getSelectedIndices() == std::vector<int>{2});

    // a click on the selected one keeps it, and so does deselecting it
    scene.click(row->getSegment(2));
    CHECK(row->getSelectedIndex() == 2);
    row->setSelected(2, false);
    CHECK(row->getSelectedIndex() == 2);

    row->setSelected(1, true);
    CHECK(row->getSelectedIndices() == std::vector<int>{1});
    CHECK(row->getSegment(1)->isSelected());
    CHECK_FALSE(row->getSegment(2)->isSelected());

    // out of range: nothing
    row->setSelected(5, true);
    row->setSelected(-1, true);
    CHECK(row->getSelectedIndices() == std::vector<int>{1});
    CHECK(row->getSegment(5) == nullptr);
    CHECK_FALSE(row->isSelected(5));
}

TEST_CASE("SegmentedButtons: setAllowNone lets a click or setSelected clear the exclusive selection")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C"});

    row->setAllowNone(true);
    scene.click(row->getSegment(0));
    CHECK(row->getSelectedIndex() == -1);
    CHECK(row->getSelectedIndices().empty());

    scene.click(row->getSegment(1));
    CHECK(row->getSelectedIndex() == 1);
    scene.click(row->getSegment(2));
    CHECK(row->getSelectedIndices() == std::vector<int>{2});
    row->setSelected(2, false);
    CHECK(row->getSelectedIndex() == -1);

    // a segment added to an empty selection that allows none stays off
    row->addSegment("D");
    CHECK(row->getSelectedIndex() == -1);

    // not allowed again: the first is selected, and a click keeps it
    row->setAllowNone(false);
    CHECK(row->getSelectedIndex() == 0);
    scene.frame();
    scene.click(row->getSegment(0));
    CHECK(row->getSelectedIndex() == 0);
}

TEST_CASE("SegmentedButtons: a multi row toggles each segment on its own")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"Bold", "Italic", "Underline"});

    // switching keeps the selection
    row->setMode(SegmentedButtons::Mode::Multi);
    CHECK(row->getSelectedIndices() == std::vector<int>{0});

    scene.click(row->getSegment(2));
    CHECK(row->getSelectedIndices() == std::vector<int>({0, 2}));
    scene.click(row->getSegment(0));
    CHECK(row->getSelectedIndices() == std::vector<int>{2});
    scene.click(row->getSegment(2));
    CHECK(row->getSelectedIndices().empty());
    CHECK(row->getSelectedIndex() == -1);

    row->setSelected(1, true);
    row->setSelected(2, true);
    CHECK(row->getSelectedIndices() == std::vector<int>({1, 2}));
    CHECK(row->getSelectedIndex() == 1);

    // back to exclusive: the first selected one stays
    row->setMode(SegmentedButtons::Mode::Exclusive);
    CHECK(row->getSelectedIndices() == std::vector<int>{1});

    // and with none selected, the first is
    row->setMode(SegmentedButtons::Mode::Multi);
    row->setSelected(1, false);
    CHECK(row->getSelectedIndices().empty());
    row->setMode(SegmentedButtons::Mode::Exclusive);
    CHECK(row->getSelectedIndices() == std::vector<int>{0});
}

TEST_CASE("SegmentedButtons: onSelectionChange fires once per real change, never for a no-op")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C"});
    Changes changes;

    row->onSelectionChange.add(&changes, &Changes::changed);

    // the selection moves: the new one, once
    scene.click(row->getSegment(1));
    REQUIRE(changes.segments.size() == 1);
    CHECK(changes.segments[0] == row->getSegment(1));

    // no-ops: a click on it, selecting it again, a refused deselect
    scene.click(row->getSegment(1));
    row->setSelected(1, true);
    row->setSelected(1, false);
    CHECK(changes.segments.size() == 1);

    // from the app
    row->setSelected(2, true);
    REQUIRE(changes.segments.size() == 2);
    CHECK(changes.segments[1] == row->getSegment(2));

    // cleared: the cleared one
    row->setAllowNone(true);
    CHECK(changes.segments.size() == 2);
    scene.click(row->getSegment(2));
    REQUIRE(changes.segments.size() == 3);
    CHECK(changes.segments[2] == row->getSegment(2));
    row->setSelected(2, false);
    CHECK(changes.segments.size() == 3);

    // multi: each toggle, once
    row->setMode(SegmentedButtons::Mode::Multi);
    CHECK(changes.segments.size() == 3);
    scene.click(row->getSegment(0));
    scene.click(row->getSegment(1));
    scene.click(row->getSegment(0));
    REQUIRE(changes.segments.size() == 6);
    CHECK(changes.segments[3] == row->getSegment(0));
    CHECK(changes.segments[4] == row->getSegment(1));
    CHECK(changes.segments[5] == row->getSegment(0));
    row->setSelected(1, true);
    row->setSelected(0, false);
    CHECK(changes.segments.size() == 6);

    // to exclusive with 1 selected: nothing changes, nothing fires
    row->setMode(SegmentedButtons::Mode::Exclusive);
    CHECK(changes.segments.size() == 6);
}

TEST_CASE("SegmentedButtons: segments are their content's width or the widest one's, sharing a border")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "Much longer", "Mid"});
    const int count=row->segmentCount();

    auto checkJoined=[&]() {
        for(int i=0; i < count; ++i)
        {
            const SegmentedButton *segment=row->getSegment(i);

            CHECK(segment->getY() == 0);
            CHECK(segment->getHeight() == row->getHeight());
            if(i == 0)
                CHECK(segment->getX() == 0);
            else
                CHECK(segment->getX() == row->getSegment(i-1)->right()-SegmentedButtons::Joint);
        }
        CHECK(row->getWidth() == row->getSegment(count-1)->right());
    };

    std::vector<int> natural;

    for(int i=0; i < count; ++i)
    {
        const SegmentedButton *segment=row->getSegment(i);

        natural.push_back(segment->getWidth());
        CHECK(segment->getWidth() == segment->getPreferredSize().width);
        CHECK(segment->getWidth() > 2*SegmentedButton::SidePadding);
    }
    CHECK(natural[1] > natural[2]);
    CHECK(natural[2] > natural[0]);
    checkJoined();

    row->setEqualWidths(true);
    scene.frame();
    for(int i=0; i < count; ++i)
        CHECK(row->getSegment(i)->getWidth() == natural[1]);
    checkJoined();

    row->setEqualWidths(false);
    row->setShowCheck(true);
    scene.frame();
    for(int i=0; i < count; ++i)
    {
        CHECK(row->getSegment(i)->getWidth()
            == natural[static_cast<size_t>(i)]+SegmentedButton::CheckSize+SegmentedButton::CheckGap);
        CHECK(row->getSegment(i)->getCheckRect().w == SegmentedButton::CheckSize);
    }
    checkJoined();

    // the static rule
    std::vector<int> x;

    CHECK(SegmentedButtons::segmentPositions({10, 20, 30}, x) == 58);
    CHECK(x == std::vector<int>({0, 9, 28}));
}

TEST_CASE("SegmentedButtons: the row is its tallest segment's height")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B"});
    const int textRow=row->getHeight();

    CHECK(textRow == row->getSegment(0)->getPreferredSize().height);
    row->getSegment(1)->setFont(row->getSegment(1)->getFont().facename, 40, false);
    scene.frame();
    CHECK(row->getHeight() > textRow);
    CHECK(row->getSegment(0)->getHeight() == row->getHeight());
    CHECK(row->getSegment(1)->getHeight() == row->getHeight());
}

TEST_CASE("SegmentedButtons: a disabled row disables its segments and gives their own state back")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C"});

    row->getSegment(2)->setDisabled(true);
    row->setDisabled(true);
    for(int i=0; i < 3; ++i)
        CHECK(row->getSegment(i)->isDisabled());

    scene.click(row->getSegment(1));
    CHECK(row->getSelectedIndex() == 0);

    row->setDisabled(false);
    CHECK_FALSE(row->getSegment(0)->isDisabled());
    CHECK_FALSE(row->getSegment(1)->isDisabled());
    CHECK(row->getSegment(2)->isDisabled());
    scene.click(row->getSegment(2));
    CHECK(row->getSelectedIndex() == 0);
    scene.click(row->getSegment(1));
    CHECK(row->getSelectedIndex() == 1);
}

TEST_CASE("SegmentedButtons: removing a segment gives its ids back and moves the selection to a neighbour")
{
    Scene scene;
    const size_t primitives=livePrimitives();
    const size_t texts=liveTexts();
    SegmentedButtons *row=scene.row({"A", "B", "C", "D"});
    Changes changes;

    row->onSelectionChange.add(&changes, &Changes::changed);
    row->setSelected(1, true);
    scene.frame();

    const size_t rowPrimitives=livePrimitives();
    const size_t rowTexts=liveTexts();

    CHECK(rowPrimitives > primitives);
    CHECK(rowTexts > texts);

    // the selected one: the next is selected
    SegmentedButton *next=row->getSegment(2);

    changes.segments.clear();
    row->removeSegment(1);
    scene.frame();
    CHECK(row->segmentCount() == 3);
    CHECK(row->getSegment(1) == next);
    CHECK(row->getSelectedIndex() == 1);
    REQUIRE(changes.segments.size() == 1);
    CHECK(changes.segments[0] == next);
    CHECK(livePrimitives() < rowPrimitives);
    CHECK(liveTexts() < rowTexts);
    // the row is narrower and its segments still joined
    CHECK(row->getSegment(1)->getX() == row->getSegment(0)->right()-SegmentedButtons::Joint);

    // the last, selected, with the one before it disabled: the first enabled
    // one before it
    row->setSelected(2, true);
    row->getSegment(1)->setDisabled(true);
    row->removeSegment(2);
    CHECK(row->getSelectedIndex() == 0);

    // an unselected one: the selection stays
    row->removeSegment(1);
    CHECK(row->getSelectedIndex() == 0);
    CHECK(row->segmentCount() == 1);

    // deleted by the app: the row lets it go
    row->addSegment("E");
    row->setSelected(1, true);
    delete row->getSegment(1);
    CHECK(row->segmentCount() == 1);
    CHECK(row->getSelectedIndex() == 0);
    scene.frame();

    delete row;
    scene.frame();
    CHECK(livePrimitives() == primitives);
    CHECK(liveTexts() == texts);
}

namespace
{

//! Removes the segment a change names, from inside onSelectionChange.
struct RemoveOnChange: public event::Handler
{
    SegmentedButtons *row=nullptr;
    int calls=0;

    void changed(event::Info info)
    {
        ++calls;
        if(calls == 1)
            row->removeSegment(static_cast<SegmentedButton *>(info.control));
    }
};

// Moves the clicked segment to \p to on the first change: the row's handler
// for that segment's onSelect is the one running then.
struct ReparentOnChange: public event::Handler
{
    controls::Base *to=nullptr;
    SegmentedButton *moved=nullptr;
    int calls=0;

    void changed(event::Info info)
    {
        ++calls;
        if(calls == 1)
        {
            moved=static_cast<SegmentedButton *>(info.control);
            moved->setParent(to);
        }
    }
};

}//namespace

// Base's arrange walks only the changed children from MinChangedWalk (16)
// on, and never calls arrangeHorizontal/arrangeVertical there: the row must
// still place every segment.
TEST_CASE("SegmentedButtons: a row of 17 or more segments places them again after a change")
{
    Scene scene;
    SegmentedButtons *row=scene.canvas->newChild<SegmentedButtons>();

    row->setDock(DockPosition::Top);
    for(int i=0; i < 20; ++i)
        row->addSegment("S");
    scene.frame();
    scene.frame();

    auto joined=[row]()
    {
        for(int i=1; i < row->segmentCount(); ++i)
        {
            if(row->getSegment(i)->getX() != row->getSegment(i-1)->right()-SegmentedButtons::Joint)
                return false;
        }
        return true;
    };

    REQUIRE(joined());

    // a longer text: the segment takes its new width, the ones after it move
    SegmentedButton *second=row->getSegment(2);

    second->setText("A much longer segment");
    scene.frame();
    CHECK(second->getWidth() == second->getPreferredSize().width);
    CHECK(joined());

    // a removal: the ones after it close the gap
    const int x1=row->getSegment(1)->getX();

    row->removeSegment(1);
    scene.frame();
    CHECK(row->segmentCount() == 19);
    CHECK(row->getSegment(1)->getX() == x1);
    CHECK(joined());

    delete row;
    scene.frame();
}

// The click goes on in Button::onPress after the handler returns, on the
// segment the handler removed: it must still be alive then (an ASAN tree
// reports a heap-use-after-free otherwise).
TEST_CASE("SegmentedButtons: a segment removed from its own onSelectionChange is deleted after the click")
{
    Scene scene;
    const size_t primitives=livePrimitives();
    const size_t texts=liveTexts();
    SegmentedButtons *row=scene.row({"A", "B", "C"});
    RemoveOnChange remover;

    remover.row=row;
    row->onSelectionChange.add(&remover, &RemoveOnChange::changed);

    scene.click(row->getSegment(1));
    CHECK(remover.calls == 2);
    CHECK(row->segmentCount() == 2);
    CHECK(row->getSegment(1)->getText() == "C");
    // the selection moved on to the next segment, which fired the second call
    CHECK(row->getSelectedIndex() == 1);
    scene.frame();
    CHECK(row->getSegment(1)->getX() == row->getSegment(0)->right()-SegmentedButtons::Joint);

    delete row;
    scene.frame();
    CHECK(livePrimitives() == primitives);
    CHECK(liveTexts() == texts);
}

TEST_CASE("SegmentedButtons: in an exclusive row the arrows, Home and End move the selection with the focus")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C", "D", "E"});
    Changes changes;

    row->getSegment(2)->setDisabled(true);
    row->onSelectionChange.add(&changes, &Changes::changed);
    row->getSegment(0)->focus();
    scene.frame();

    struct Step
    {
        int key;
        int index;
    };
    // C is passed over, the ends stop the arrows, and a key that moves
    // nothing fires nothing
    const Step steps[]={
        {keys::Right, 1}, {keys::Right, 3}, {keys::Down, 4}, {keys::Right, 4}, {keys::Left, 3},
        {keys::Up, 1}, {keys::Left, 0}, {keys::Left, 0}, {keys::End, 4}, {keys::Home, 0}, {keys::Home, 0}};
    int moves=0;

    for(const Step &step : steps)
    {
        const int before=row->getSelectedIndex();

        CAPTURE(step.key);
        scene.key(step.key);
        CHECK(Scene::focused(row) == step.index);
        CHECK(row->getSelectedIndex() == step.index);
        CHECK(row->getSelectedIndices().size() == 1);
        if(step.index != before)
            ++moves;
        REQUIRE(changes.segments.size() == static_cast<size_t>(moves));
        CHECK(changes.segments.back() == row->getSegment(step.index));
    }

    // Space and Return keep it
    scene.key(keys::Space);
    scene.key(keys::Return);
    CHECK(row->getSelectedIndex() == 0);
    CHECK(changes.segments.size() == static_cast<size_t>(moves));

    // the first and last enabled: Home and End stop short of disabled ends
    row->getSegment(0)->setDisabled(true);
    row->getSegment(4)->setDisabled(true);
    scene.key(keys::End);
    CHECK(Scene::focused(row) == 3);
    scene.key(keys::Home);
    CHECK(Scene::focused(row) == 1);
    CHECK(row->getSelectedIndex() == 1);
}

TEST_CASE("SegmentedButtons: in a multi row the arrows move the focus alone and Space and Return toggle")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C", "D"});
    Changes changes;

    row->setMode(SegmentedButtons::Mode::Multi);
    row->getSegment(1)->setDisabled(true);
    row->onSelectionChange.add(&changes, &Changes::changed);
    row->getSegment(0)->focus();
    scene.frame();

    scene.key(keys::Right);
    CHECK(Scene::focused(row) == 2);
    CHECK(row->getSelectedIndices() == std::vector<int>{0});
    CHECK(changes.segments.empty());

    scene.key(keys::Space);
    CHECK(row->getSelectedIndices() == std::vector<int>({0, 2}));
    scene.key(keys::End);
    CHECK(Scene::focused(row) == 3);
    scene.key(keys::Return);
    CHECK(row->getSelectedIndices() == std::vector<int>({0, 2, 3}));
    scene.key(keys::Home);
    CHECK(Scene::focused(row) == 0);
    scene.key(keys::Space);
    CHECK(row->getSelectedIndices() == std::vector<int>({2, 3}));
    scene.key(keys::Up);
    CHECK(Scene::focused(row) == 0);
    scene.key(keys::Down);
    CHECK(Scene::focused(row) == 2);
    scene.key(keys::Return);
    CHECK(row->getSelectedIndices() == std::vector<int>{3});

    REQUIRE(changes.segments.size() == 4);
    CHECK(changes.segments[0] == row->getSegment(2));
    CHECK(changes.segments[1] == row->getSegment(3));
    CHECK(changes.segments[2] == row->getSegment(0));
    CHECK(changes.segments[3] == row->getSegment(2));
}

TEST_CASE("SegmentedButtons: the row is one Tab stop, entered at the selected segment")
{
    Scene scene;
    controls::TextBox *before=scene.canvas->newChild<controls::TextBox>();
    SegmentedButtons *row=scene.row({"A", "B", "C", "D"});
    controls::TextBox *after=scene.canvas->newChild<controls::TextBox>();

    before->setPos(20, 100);
    after->setPos(20, 140);
    row->setSelected(2, true);
    before->focus();
    scene.frame();

    // in at the selection, out past the rest of the row, back to it
    scene.key(keys::Tab);
    CHECK(Scene::focused(row) == 2);
    CHECK(row->getTabStop() == row->getSegment(2));
    scene.key(keys::Tab);
    CHECK(KeyboardFocus == after);
    scene.shiftTab();
    CHECK(Scene::focused(row) == 2);
    scene.shiftTab();
    CHECK(KeyboardFocus == before);

    // a disabled selection: the first enabled segment
    row->getSegment(0)->setDisabled(true);
    row->getSegment(2)->setDisabled(true);
    scene.key(keys::Tab);
    CHECK(Scene::focused(row) == 1);

    // multi: in at the first enabled, and out from wherever the focus moved
    row->getSegment(2)->setDisabled(false);
    row->setMode(SegmentedButtons::Mode::Multi);
    before->focus();
    scene.frame();
    scene.key(keys::Tab);
    CHECK(Scene::focused(row) == 1);
    scene.key(keys::End);
    CHECK(Scene::focused(row) == 3);
    scene.shiftTab();
    CHECK(KeyboardFocus == before);
    scene.key(keys::Tab);
    scene.key(keys::Right);
    scene.key(keys::Tab);
    CHECK(KeyboardFocus == after);
}

TEST_CASE("SegmentedButtons: a disabled row takes no key and no Tab")
{
    Scene scene;
    controls::TextBox *before=scene.canvas->newChild<controls::TextBox>();
    SegmentedButtons *row=scene.row({"A", "B", "C"});
    controls::TextBox *after=scene.canvas->newChild<controls::TextBox>();
    Changes changes;

    before->setPos(20, 100);
    after->setPos(20, 140);
    row->onSelectionChange.add(&changes, &Changes::changed);
    row->getSegment(0)->focus();
    row->setDisabled(true);
    scene.frame();

    for(int key : {keys::Right, keys::End, keys::Down, keys::Space, keys::Return})
        scene.key(key);
    CHECK(row->getSelectedIndex() == 0);
    CHECK(changes.segments.empty());
    CHECK(row->getTabStop() == nullptr);
    CHECK_FALSE(row->moveFocus(1));

    before->focus();
    scene.frame();
    scene.key(keys::Tab);
    CHECK(KeyboardFocus == after);
}

TEST_CASE("SegmentedButtons: the exclusive selection refuses its own deselect unless none is allowed")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C"});
    Changes changes;

    row->onSelectionChange.add(&changes, &Changes::changed);
    row->setSelected(1, true);
    changes.segments.clear();

    // straight on the segment, not through the row
    row->getSegment(1)->setSelected(false);
    CHECK(row->getSelectedIndex() == 1);
    CHECK(changes.segments.empty());
    // an unselected one deselected: nothing to do
    row->getSegment(2)->setSelected(false);
    CHECK(row->getSelectedIndex() == 1);
    // the group moving the selection still deselects the old one
    row->getSegment(2)->setSelected(true);
    CHECK(row->getSelectedIndices() == std::vector<int>{2});

    row->setAllowNone(true);
    row->getSegment(2)->setSelected(false);
    CHECK(row->getSelectedIndex() == -1);

    // a multi row's segments deselect freely
    row->setMode(SegmentedButtons::Mode::Multi);
    row->getSegment(0)->setSelected(true);
    row->getSegment(0)->setSelected(false);
    CHECK(row->getSelectedIndices().empty());
}

TEST_CASE("SegmentedButtons: an image-only segment's tooltip follows its text")
{
    Scene scene;
    SegmentedButtons *row=scene.row({});
    SegmentedButton *image=row->addSegment("Zoom in", "test16.png", true);
    SegmentedButton *both=row->addSegment("Grid", "test16.png", false);

    CHECK(image->getToolTipText() == "Zoom in");
    image->setText("Zoom out");
    CHECK(image->getToolTipText() == "Zoom out");
    both->setText("List");
    CHECK(both->getToolTipText().empty());
    image->setImageOnly(false);
    CHECK(image->getToolTipText().empty());
}

TEST_CASE("SegmentedButtons: Return goes on up from an exclusive row and toggles in a multi row")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B"});
    SegmentedButton *segment=row->getSegment(0);

    // a key goes to the focused segment
    segment->focus();
    REQUIRE(KeyboardFocus == segment);
    CHECK_FALSE(segment->onKeyReturn(true));
    CHECK(row->getSelectedIndex() == 0);

    row->setMode(SegmentedButtons::Mode::Multi);
    CHECK(segment->onKeyReturn(true));
    CHECK_FALSE(row->isSelected(0));
}

TEST_CASE("SegmentedButtons: a row made taller than its segments keeps them at the tallest one's height")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B"});
    const int height=row->getSegment(0)->getPreferredSize().height;

    row->setDock(DockPosition::Center);
    scene.frame();
    REQUIRE(row->getHeight() > height+20);
    for(int i=0; i < row->segmentCount(); ++i)
    {
        CHECK(row->getSegment(i)->getHeight() == height);
        CHECK(row->getSegment(i)->getY() == row->getPadding().top);
    }
}

TEST_CASE("SegmentedButtons: a segment moved to another parent leaves the row")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C"});
    Changes changes;

    row->onSelectionChange.add(&changes, &Changes::changed);
    row->setSelected(1, true);
    changes.segments.clear();

    SegmentedButton *moved=row->getSegment(1);

    moved->setParent(scene.canvas);
    CHECK(row->segmentCount() == 2);
    CHECK(row->indexOf(moved) < 0);
    CHECK(moved->getSegmentedButtons() == nullptr);
    CHECK(moved->getPlacement() == controls::Placement::Parent);
    CHECK_FALSE(moved->hasCheckRoom());
    // the selection moved on to the next segment, which fired
    CHECK(row->getSelectedIndex() == 1);
    REQUIRE(changes.segments.size() == 1);
    CHECK(changes.segments[0] == row->getSegment(1));

    // the moved one is the row's no more: its changes fire nothing there
    changes.segments.clear();
    moved->setSelected(false);
    moved->setSelected(true);
    CHECK(changes.segments.empty());
    CHECK(row->getSelectedIndex() == 1);
    scene.frame();
}

// The row's handler runs inside the segment's onSelect Caller when the app's
// handler moves the segment, so leaving the row must not take the handler
// out of that Caller (an ASAN tree reports a heap-use-after-free in
// Caller::call otherwise).
TEST_CASE("SegmentedButtons: a segment moved from its own click's onSelectionChange leaves the row")
{
    Scene scene;
    SegmentedButtons *row=scene.row({"A", "B", "C"});
    ReparentOnChange mover;

    mover.to=scene.canvas;
    row->onSelectionChange.add(&mover, &ReparentOnChange::changed);

    scene.click(row->getSegment(1));
    REQUIRE(mover.moved != nullptr);
    CHECK(mover.calls == 2);
    CHECK(row->segmentCount() == 2);
    CHECK(row->indexOf(mover.moved) < 0);
    CHECK(mover.moved->getParent() == static_cast<controls::Base *>(scene.canvas));
    // the selection moved on to the next segment, which fired the second call
    CHECK(row->getSelectedIndex() == 1);
    CHECK(row->getSegment(1)->getText() == "C");
    scene.frame();

    // the moved one is the row's no more: its changes fire nothing there
    mover.moved->setSelected(false);
    mover.moved->setSelected(true);
    CHECK(mover.calls == 2);
    CHECK(row->getSelectedIndex() == 1);
    scene.frame();
}

// Adds a segment on the first change, as an app's handler may.
struct AddOnChange: public event::Handler
{
    SegmentedButtons *row=nullptr;
    int calls=0;

    void changed(event::Info)
    {
        ++calls;
        if(calls == 1)
            row->addSegment("E");
    }
};

// Deletes the third segment outright on the first change, as an app's
// handler may: the row then holds a segment fewer, and the mode change must
// not read the deleted one (its own list of segments is a copy).
struct DeleteOnChange: public event::Handler
{
    SegmentedButtons *row=nullptr;
    int calls=0;

    void changed(event::Info)
    {
        ++calls;
        if(calls == 1)
            delete row->getSegment(2);
    }
};

// setMode(Exclusive) deselects all but the first selected segment, each a
// change the app's handler sees: one that adds or removes a segment then
// must not leave the mode change walking a stale list (an ASAN tree reports
// a heap-use-after-free for the add otherwise, and for the delete when the
// mode change asks the deleted segment whether it is still the row's:
// break: segmentedButtons.cpp setMode, `indexOf(segment) < 0` ->
// `!isOwnSegment(segment)` in both loops; the ASAN tree's "deleted" subcase
// aborts with heap-use-after-free in isOwnSegment called from setMode).
TEST_CASE("SegmentedButtons: a handler adding or removing a segment during setMode(Exclusive) leaves one selected")
{
    Scene scene;

    SUBCASE("added")
    {
        SegmentedButtons *row=scene.row({"A", "B", "C", "D"});
        AddOnChange adder;

        row->setMode(SegmentedButtons::Mode::Multi);
        row->setSelected(1, true);
        adder.row=row;
        row->onSelectionChange.add(&adder, &AddOnChange::changed);

        row->setMode(SegmentedButtons::Mode::Exclusive);
        CHECK(adder.calls >= 1);
        CHECK(row->segmentCount() == 5);
        CHECK(row->getSelectedIndices() == std::vector<int>{0});
        CHECK(row->getSelectedIndex() == 0);
        scene.frame();
        delete row;
    }
    SUBCASE("removed")
    {
        SegmentedButtons *row=scene.row({"A", "B", "C", "D"});
        RemoveOnChange remover;

        row->setMode(SegmentedButtons::Mode::Multi);
        row->setSelected(1, true);
        row->setSelected(2, true);
        remover.row=row;
        row->onSelectionChange.add(&remover, &RemoveOnChange::changed);

        row->setMode(SegmentedButtons::Mode::Exclusive);
        CHECK(remover.calls == 2);
        CHECK(row->segmentCount() == 3);
        CHECK(row->getSegment(1)->getText() == "C");
        CHECK(row->getSelectedIndices() == std::vector<int>{0});
        scene.frame();
        delete row;
    }
    SUBCASE("deleted")
    {
        SegmentedButtons *row=scene.row({"A", "B", "C", "D"});
        DeleteOnChange deleter;

        row->setMode(SegmentedButtons::Mode::Multi);
        row->setSelected(1, true);
        deleter.row=row;
        row->onSelectionChange.add(&deleter, &DeleteOnChange::changed);

        row->setMode(SegmentedButtons::Mode::Exclusive);
        CHECK(deleter.calls == 1);
        CHECK(row->segmentCount() == 3);
        CHECK(row->getSegment(2)->getText() == "D");
        CHECK(row->getSelectedIndices() == std::vector<int>{0});
        scene.frame();
        delete row;
    }
    scene.frame();
}

TEST_CASE("SegmentedButtons: disabling a held segment row cancels selection through enable and release")
{
    for(bool reenable : {false, true})
    {
        CAPTURE(reenable);
        Scene scene;
        auto *row=scene.row({"A", "B", "C"});
        auto *segment=row->getSegment(1);
        Changes changes;
        row->onSelectionChange.add(&changes, &Changes::changed);
        auto *next=scene.canvas->newChild<controls::Button>();
        next->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        next->setBounds(20, 100, 100, 30);
        next->setIsToggle(true);
        scene.frame();
        const Point at=segment->localPosToCanvas();
        scene.clock+=1;
        scene.canvas->inputMouseMoved(at.x+segment->getWidth()/2, at.y+segment->getHeight()/2, 0, 0);
        scene.canvas->inputMouseButton(0, true);
        REQUIRE(MouseFocus == segment);
        REQUIRE(segment->isDepressed());
        row->setDisabled(true);
        CHECK_FALSE(segment->isDepressed());
        CHECK(MouseFocus == segment);
        CHECK(row->getSelectedIndex() == 0);
        CHECK(changes.segments.empty());
        if(reenable) row->setDisabled(false);
        scene.canvas->inputMouseButton(0, false);
        scene.frame();
        CHECK(MouseFocus == nullptr);
        CHECK_FALSE(segment->isDepressed());
        CHECK_FALSE(input::isLeftMouseDown());
        CHECK(row->getSelectedIndex() == 0);
        CHECK(changes.segments.empty());
        scene.click(next);
        CHECK(next->getToggleState());
        CHECK(HoveredControl == next);
    }
}

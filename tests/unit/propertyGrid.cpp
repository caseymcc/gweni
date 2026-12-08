/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  PropertyGrid and PropertyGroup: groups of typed rows under one split.
 *
 *  A grid's top-level rows, a group's rows and a nested group's rows share
 *  the grid's one split: every value starts at the same x, the grid's
 *  setSplitWidth() moving them all, and so does a drag of its bar from any
 *  row, a nested group's included (the bar takes the press in front of the
 *  groups), each row drawn again (its label column fill ends at its
 *  label). The user's edit of any row (a key step
 *  on a focused DragNumber row, a whole Begin, Update, Commit) arrives
 *  through the grid's onEdit with the row in info.control and its value in
 *  info.string; the row's own setValueText() fires nothing there. A group
 *  with a row builder makes no row until its first expand, then its rows in
 *  that frame (once), and their edits reach the grid too. A group's
 *  setGroupEnabled(false) disables every row under it, nested groups' rows
 *  and switches included, and gives them back on true, firing nothing; a
 *  click on its enable switch is the user's toggle, onEnabledChanged once,
 *  and a row's own setDisabled() is kept apart from the group's.
 */
#include "headlessFixture.h"

#include <gweni/controls/dragNumber.h>
#include <gweni/controls/propertyGrid.h>
#include <gweni/controls/switch.h>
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
    controls::Canvas *canvas;
    controls::PropertyGrid *grid;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(500, 600);
        grid=canvas->newChild<controls::PropertyGrid>();
        grid->setDock(DockPosition::Center);
    }

    ~Scene()
    {
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        input::resetPointerState();
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        frame();
    }

    void click(controls::Base *control)
    {
        input::resetPointerState();
        const Point at=control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));

        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        frame();
    }

    //! A left drag from \p from to \p to, in canvas units.
    void drag(Point from, Point to)
    {
        input::resetPointerState();
        canvas->inputMouseMoved(from.x, from.y, 0, 0);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseMoved(to.x, to.y, to.x-from.x, to.y-from.y);
        canvas->inputMouseButton(0, false);
        frame();
    }
};

struct EditLog: event::Handler
{
    struct Entry
    {
        controls::Base *row;
        size_t phase;
        String value;
    };
    std::vector<Entry> entries;

    void edited(event::Info info)
    {
        entries.push_back({info.control, info.integer, info.string});
    }
};

struct Count: event::Handler
{
    int count=0;
    size_t last=99;

    void fired(event::Info info)
    {
        ++count;
        last=info.integer;
    }
};

int canvasX(controls::Base *control)
{
    return control->localPosToCanvas(Point(0, 0)).x;
}

} // namespace

TEST_CASE("PropertyGrid rows at the top level, in a group and in a nested group share one split")
{
    Scene scene;

    controls::PropertyRow *top=scene.grid->addRow(nullptr, "Top", "float");
    controls::PropertyGroup *group=scene.grid->addGroup("Transform");
    controls::PropertyRow *inGroup=scene.grid->addRow(group, "Position", "vec3");
    controls::PropertyGroup *nested=scene.grid->addGroup("Pivot", group);
    controls::PropertyRow *inNested=scene.grid->addRow(nested, "Offset", "float");

    REQUIRE(top != nullptr);
    REQUIRE(inGroup != nullptr);
    REQUIRE(inNested != nullptr);
    CHECK(inGroup->getType() == "vec3");
    CHECK((group->getGrid() == scene.grid));
    CHECK((nested->getGrid() == scene.grid));
    CHECK((scene.grid->getGroups() == std::vector<controls::PropertyGroup *>{group}));
    CHECK((group->getGroups() == std::vector<controls::PropertyGroup *>{nested}));
    CHECK((group->findRow("Position") == inGroup));
    CHECK((scene.grid->getRows() == std::vector<controls::PropertyRow *>{top, inGroup, inNested}));

    scene.frame();

    const int valueX=canvasX(top->getEditor());
    CHECK(canvasX(inGroup->getEditor()) == valueX);
    CHECK(canvasX(inNested->getEditor()) == valueX);
    CHECK(inNested->getLabel()->getWidth() < inGroup->getLabel()->getWidth());
    CHECK(inGroup->getLabel()->getWidth() < top->getLabel()->getWidth());

    scene.grid->setSplitWidth(160);
    CHECK(scene.grid->getSplitWidth() == 160);
    scene.frame();
    CHECK(canvasX(top->getEditor()) == valueX+80);
    CHECK(canvasX(inGroup->getEditor()) == valueX+80);
    CHECK(canvasX(inNested->getEditor()) == valueX+80);
}

TEST_CASE("the grid's split is dragged from a point over it on a nested group's row, every row following")
{
    Scene scene;

    controls::PropertyRow *top=scene.grid->addRow(nullptr, "Top", "float");
    controls::PropertyGroup *group=scene.grid->addGroup("Transform");
    controls::PropertyRow *inGroup=scene.grid->addRow(group, "Position", "vec3");
    controls::PropertyGroup *nested=scene.grid->addGroup("Pivot", group);
    controls::PropertyRow *inNested=scene.grid->addRow(nested, "Offset", "float");

    scene.frame();

    const int split=scene.grid->getSplitWidth();
    const int valueX=canvasX(top->getEditor());
    const Point at(canvasX(scene.grid->getBody())+split+1,
                   inNested->localPosToCanvas(Point(0, inNested->getHeight()/2)).y);

    // the bar is in front of the groups: the point over the nested row is its
    CHECK(gweni_cast<controls::SplitterBar>(scene.canvas->getControlAt(at.x, at.y)) != nullptr);

    scene.drag(at, Point(at.x+40, at.y));
    CHECK(scene.grid->getSplitWidth() == split+40);

    // each row's label column fill ends at its label: drawn again
    input::resetPointerState();
    scene.canvas->inputMouseMoved(at.x+40, at.y, 0, 0);
    scene.canvas->inputMouseButton(0, true);
    scene.canvas->inputMouseMoved(at.x+60, at.y, 20, 0);
    scene.canvas->inputMouseButton(0, false);
    scene.canvas->updateCanvas();
    for(controls::PropertyRow *row : {top, inGroup, inNested})
        CHECK((row->getStateChange()&controls::StateChange_Background) != 0);
    scene.canvas->renderCanvas();
    scene.drag(Point(at.x+60, at.y), Point(at.x+40, at.y));
    CHECK(scene.grid->getSplitWidth() == split+40);
    CHECK(canvasX(top->getEditor()) == valueX+40);
    CHECK(canvasX(inGroup->getEditor()) == valueX+40);
    CHECK(canvasX(inNested->getEditor()) == valueX+40);
}

TEST_CASE("a user's edit of a row arrives through the grid's onEdit with the row, and a set fires nothing")
{
    Scene scene;
    controls::PropertyGroup *group=scene.grid->addGroup("Motion");
    controls::PropertyRow *speed=scene.grid->addRow(group, "Speed", "float");
    controls::PropertyRow *top=scene.grid->addRow(nullptr, "Count", "int");
    EditLog log;

    scene.grid->onEdit.add(&log, &EditLog::edited);
    scene.frame();

    CHECK(speed->setValueText("2"));
    CHECK(top->setValueText("5"));
    scene.frame();
    CHECK(log.entries.empty());

    auto *number=gweni_cast<controls::DragNumber>(speed->getEditor());
    REQUIRE(number != nullptr);
    number->focus();
    scene.key(keys::Up);

    REQUIRE(log.entries.size() == 3);
    for(const EditLog::Entry &entry : log.entries)
        CHECK((entry.row == speed));
    CHECK(log.entries[0].phase == size_t(controls::EditPhase::Begin));
    CHECK(log.entries[1].phase == size_t(controls::EditPhase::Update));
    CHECK(log.entries[2].phase == size_t(controls::EditPhase::Commit));
    CHECK(log.entries[2].value == speed->getValueText());
    CHECK(speed->getValueText() != "2");

    log.entries.clear();
    top->getEditor()->focus();
    scene.key(keys::Up);
    REQUIRE(log.entries.size() == 3);
    CHECK((log.entries[2].row == top));
    CHECK(log.entries[2].value == "6");
}

TEST_CASE("a group's row builder makes its rows on its first expand, once, and their edits reach the grid")
{
    Scene scene;
    controls::PropertyGroup *group=scene.grid->addGroup("Lazy");
    int builds=0;

    group->setExpanded(false);
    group->setRowBuilder([&builds](controls::PropertyGroup *g) {
        ++builds;
        g->addRow("Width", "float");
        g->addRow("Visible", "bool");
    });
    scene.frame();
    CHECK(builds == 0);
    CHECK(group->getRows().empty());

    group->setExpanded(true);
    scene.frame();
    CHECK(builds == 1);
    REQUIRE(group->getRows().size() == 2);

    group->setExpanded(false);
    scene.frame();
    group->setExpanded(true);
    scene.frame();
    CHECK(builds == 1);

    EditLog log;
    scene.grid->onEdit.add(&log, &EditLog::edited);
    controls::PropertyRow *width=group->findRow("Width");
    REQUIRE(width != nullptr);
    width->getEditor()->focus();
    scene.key(keys::Up);
    REQUIRE(log.entries.size() == 3);
    CHECK((log.entries[0].row == width));
}

TEST_CASE("a group's enable switch disables its rows and nested groups', firing only for the user's toggle")
{
    Scene scene;
    controls::PropertyGroup *group=scene.grid->addGroup("Light");
    group->setEnableSwitch(true);
    controls::PropertyRow *intensity=group->addRow("Intensity", "float");
    controls::PropertyGroup *nested=group->addGroup("Shadow");
    nested->setEnableSwitch(true);
    controls::PropertyRow *bias=nested->addRow("Bias", "float");
    Count changes;

    group->onEnabledChanged.add(&changes, &Count::fired);
    REQUIRE(group->hasEnableSwitch());
    scene.frame();

    CHECK_FALSE(intensity->getEditor()->isDisabled());
    group->setGroupEnabled(false);
    CHECK_FALSE(group->isGroupEnabled());
    CHECK_FALSE(group->getEnableSwitch()->isOn());
    CHECK(intensity->isDisabledByGroup());
    CHECK(intensity->getEditor()->isDisabled());
    CHECK(intensity->getLabel()->isDisabled());
    CHECK(bias->getEditor()->isDisabled());
    CHECK(nested->getEnableSwitch()->isDisabled());
    CHECK(changes.count == 0);

    // a row added to a disabled group starts disabled
    controls::PropertyRow *range=group->addRow("Range", "float");
    CHECK(range->getEditor()->isDisabled());

    group->setGroupEnabled(true);
    CHECK_FALSE(intensity->getEditor()->isDisabled());
    CHECK_FALSE(bias->getEditor()->isDisabled());
    CHECK_FALSE(range->getEditor()->isDisabled());
    CHECK_FALSE(nested->getEnableSwitch()->isDisabled());
    CHECK(changes.count == 0);

    // the nested switch off disables its rows alone
    nested->setGroupEnabled(false);
    CHECK(bias->getEditor()->isDisabled());
    CHECK_FALSE(intensity->getEditor()->isDisabled());
    nested->setGroupEnabled(true);

    // a row disabled by the app stays so across the group's toggle
    intensity->setDisabled(true);
    group->setGroupEnabled(false);
    group->setGroupEnabled(true);
    CHECK(intensity->getEditor()->isDisabled());
    intensity->setDisabled(false);
    CHECK_FALSE(intensity->getEditor()->isDisabled());

    scene.frame();
    scene.click(group->getEnableSwitch());
    CHECK(changes.count == 1);
    CHECK(changes.last == 0);
    CHECK_FALSE(group->isGroupEnabled());
    CHECK(intensity->getEditor()->isDisabled());
    // the click toggled the switch, not the panel
    CHECK(group->isExpanded());
}

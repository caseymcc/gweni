/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  PropertyTree on the PropertyGrid, and the property:: classes as value
 *  editors.
 *
 *  A PropertyTree's category (add()) is a PropertyGroup holding the
 *  Properties add() returns: find() and findGroup() give them back by title,
 *  expandAll() and collapseAll() fold them, every category's rows share the
 *  tree's one split (their values start at one x, setSplitWidth() moving
 *  them all, as does a drag of the tree's bar over a category's row), and
 *  the tree's search finds a category's row by its label or
 *  the category's title. A legacy property reports the user's edits as a
 *  typed editor does: typing into a property::Text row is a Begin, Updates
 *  and a Commit on its focus leaving, and a click on a property::CheckBox's
 *  box a whole Begin, Update, Commit, each through the tree's onEdit with the
 *  row; setPropertyValue() fires none.
 */
#include "headlessFixture.h"

#include <gweni/controls/property/checkBox.h>
#include <gweni/controls/propertyTree.h>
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
    controls::PropertyTree *tree;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(500, 600);
        tree=canvas->newChild<controls::PropertyTree>();
        tree->setDock(DockPosition::Center);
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
    std::vector<std::pair<controls::Base *, size_t>> entries;

    void edited(event::Info info)
    {
        entries.push_back({info.control, info.integer});
    }
};

int canvasX(controls::Base *control)
{
    return control->localPosToCanvas(Point(0, 0)).x;
}

} // namespace

TEST_CASE("a PropertyTree's categories are PropertyGroups whose rows share the tree's split and are searched")
{
    Scene s;
    controls::Properties *one=s.tree->add("Item One");
    controls::PropertyRow *name=one->add("Name");
    controls::Properties *two=s.tree->add("Item Two");
    controls::PropertyRow *colour=two->add("Colour");

    CHECK((s.tree->find("Item One") == one));
    CHECK((s.tree->find("Item Two") == two));
    CHECK(s.tree->find("Item Three") == nullptr);
    controls::PropertyGroup *group=s.tree->findGroup("Item Two");
    REQUIRE(group != nullptr);
    CHECK((one->getSplitOwner() == s.tree->getBody()));
    CHECK((s.tree->getRows() == std::vector<controls::PropertyRow *>{name, colour}));

    s.tree->collapseAll();
    CHECK_FALSE(group->isExpanded());
    s.tree->expandAll();
    CHECK(group->isExpanded());
    s.frame();

    CHECK(canvasX(name->getEditor()) == canvasX(colour->getEditor()));
    const int x=canvasX(name->getEditor());
    s.tree->setSplitWidth(s.tree->getSplitWidth()+40);
    s.frame();
    CHECK(canvasX(name->getEditor()) == x+40);
    CHECK(canvasX(colour->getEditor()) == x+40);

    s.tree->setFilter("colour");
    CHECK(name->hidden());
    CHECK_FALSE(colour->hidden());
    CHECK(s.tree->findGroup("Item One")->hidden());
    s.tree->setFilter("item one");
    CHECK_FALSE(name->hidden());
    CHECK(colour->hidden());
    s.tree->clearFilter();
    CHECK_FALSE(colour->hidden());
}

TEST_CASE("a PropertyTree's split is dragged from a point over it on a category's row")
{
    Scene s;
    controls::Properties *one=s.tree->add("Item One");
    controls::PropertyRow *name=one->add("Name");
    controls::Properties *two=s.tree->add("Item Two");
    controls::PropertyRow *colour=two->add("Colour");

    s.frame();

    const int split=s.tree->getSplitWidth();
    const int x=canvasX(name->getEditor());
    const Point at(canvasX(s.tree->getBody())+split+1,
                   name->localPosToCanvas(Point(0, name->getHeight()/2)).y);

    CHECK(gweni_cast<controls::SplitterBar>(s.canvas->getControlAt(at.x, at.y)) != nullptr);
    s.drag(at, Point(at.x+50, at.y));
    CHECK(s.tree->getSplitWidth() == split+50);
    CHECK(canvasX(name->getEditor()) == x+50);
    CHECK(canvasX(colour->getEditor()) == x+50);
}

TEST_CASE("a legacy property row reports the user's edits through the tree's onEdit, and setPropertyValue none")
{
    Scene s;
    controls::Properties *props=s.tree->add("Item");
    controls::PropertyRow *text=props->add("Name", "abc");
    auto *check=props->newChild<controls::property::CheckBox>();
    controls::PropertyRow *checkRow=props->add("Flag", check, "0");
    EditLog log;

    s.tree->onEdit.add(&log, &EditLog::edited);
    s.frame();

    text->getProperty()->setPropertyValue("xyz", true);
    check->setPropertyValue("1", true);
    s.frame();
    CHECK(log.entries.empty());

    s.click(check->m_checkbox);
    REQUIRE(log.entries.size() == 3);
    for(const auto &entry : log.entries)
        CHECK((entry.first == checkRow));
    CHECK(log.entries[0].second == size_t(controls::EditPhase::Begin));
    CHECK(log.entries[2].second == size_t(controls::EditPhase::Commit));
    CHECK(checkRow->getValueText() == "0");

    log.entries.clear();
    auto *field=static_cast<controls::property::Text *>(text->getProperty())->m_textBox;
    field->focus();
    s.canvas->inputCharacter('q');
    s.frame();
    REQUIRE_FALSE(log.entries.empty());
    CHECK((log.entries.front().first == text));
    CHECK(log.entries.front().second == size_t(controls::EditPhase::Begin));
    field->unfocus();
    s.frame();
    CHECK(log.entries.back().second == size_t(controls::EditPhase::Commit));
    CHECK((log.entries.back().first == text));
}

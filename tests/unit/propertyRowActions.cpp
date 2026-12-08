/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A PropertyRow's actions and its context menu.
 *
 *  The reset action shows only while the row's value differs from its
 *  default (setDefaultValueText()), after a set and after a user edit alike;
 *  it keeps its place while the row has a default, unshown at opacity 0 and
 *  taking no mouse, so the editor keeps its width and showing it lays nothing
 *  out. A click on it gives the default back as
 *  the user's edit (Begin, Update, Commit through the grid's onEdit, the row
 *  in info.control) and hides it; resetToDefault() changes nothing at the
 *  default or on a read-only editor. An app's action (addAction()) sits at
 *  the row's right, takes its own click and leaves the value as it is.
 *
 *  A right press on a row opens the split owner's one shared menu, filled for
 *  that row (Copy, Paste and, with a default, Reset to default): Copy on one
 *  float row and Paste on another give the second the first's value, the
 *  paste a user edit of the second row, and the menu is one control for
 *  every row. The menu goes when the grid does.
 */
#include "headlessFixture.h"

#include <gweni/controls/menu.h>
#include <gweni/controls/menuItem.h>
#include <gweni/controls/propertyGrid.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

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
        input::onMouseClicked(canvas, 1, false);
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

    void click(controls::Base *control, int button=0)
    {
        input::resetPointerState();
        const Point at=control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));

        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        canvas->inputMouseButton(button, true);
        canvas->inputMouseButton(button, false);
        frame();
    }

    //! A right click on the row's label, then the item named \p text of the
    //! menu it opened clicked.
    void choose(controls::PropertyRow *row, const String &text)
    {
        click(row->getLabel(), 1);

        controls::Menu *menu=row->getContextMenu();
        REQUIRE(menu != nullptr);
        REQUIRE((canvas->shownContextMenu() == menu));
        frame();

        controls::MenuItem *item=findItem(menu, text);
        REQUIRE(item != nullptr);
        click(item);
    }

    static controls::MenuItem *findItem(controls::Base *control, const String &text)
    {
        for(controls::Base *child : control->getChildren())
        {
            if(auto *item=gweni_cast<controls::MenuItem>(child))
            {
                if(item->getText() == text)
                    return item;
            }
            if(controls::MenuItem *found=findItem(child, text))
                return found;
        }
        return nullptr;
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

struct Presses: event::Handler
{
    int count=0;

    void pressed(event::Info) { ++count; }
};

} // namespace

TEST_CASE("a row's reset shows only while the value differs from its default, and a click gives the default back as an edit")
{
    Scene scene;
    controls::PropertyRow *row=scene.grid->addRow(nullptr, "Speed", "float");
    EditLog log;

    scene.grid->onEdit.add(&log, &EditLog::edited);
    REQUIRE(row->setValueText("1"));
    CHECK(row->getResetAction() == nullptr);
    row->setDefaultValueText("1");
    REQUIRE(row->getResetAction() != nullptr);
    CHECK(row->isAtDefault());
    scene.frame();
    CHECK_FALSE(row->isResetShown());
    // unshown, it keeps its place: drawn at opacity 0, taking no mouse
    CHECK_FALSE(row->getResetAction()->hidden());
    CHECK(row->getResetAction()->effectiveSurfaceOpacity() == 0.0f);
    CHECK_FALSE(row->getResetAction()->getMouseInputEnabled());

    const int editorWidth=row->getEditor()->getWidth();

    CHECK(row->setValueText("3"));
    CHECK_FALSE(row->isAtDefault());
    CHECK(row->isResetShown());
    scene.frame();
    // shown by its opacity: the frame laid nothing out
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    CHECK(row->getResetAction()->effectiveSurfaceOpacity() == 1.0f);
    CHECK(row->getResetAction()->getMouseInputEnabled());
    // its room was kept: the editor's width did not change
    CHECK(row->getEditor()->getWidth() == editorWidth);
    const Rect reset=row->getResetAction()->getBounds();
    CHECK(reset.x >= row->getEditor()->getBounds().x+editorWidth);
    CHECK(reset.x+reset.w <= row->getWidth());
    CHECK(log.entries.empty());

    scene.click(row->getResetAction());
    CHECK(row->getValueText() == "1");
    CHECK_FALSE(row->isResetShown());
    REQUIRE(log.entries.size() == 3);
    CHECK((log.entries[0].first == row));
    CHECK(log.entries[0].second == size_t(controls::EditPhase::Begin));
    CHECK(log.entries[2].second == size_t(controls::EditPhase::Commit));

    // nothing to do at the default, and nothing on a read-only editor
    CHECK_FALSE(row->resetToDefault());
    row->setValueText("4");
    row->getValueEditor()->setReadOnly(true);
    CHECK_FALSE(row->resetToDefault());
    CHECK(row->getValueText() == "4");
    row->getValueEditor()->setReadOnly(false);

    // a user edit away from the default shows it again
    log.entries.clear();
    row->setValueText("1");
    CHECK_FALSE(row->isResetShown());
    row->getEditor()->focus();
    input::onKeyEvent(scene.canvas, keys::Up, true);
    input::onKeyEvent(scene.canvas, keys::Up, false);
    scene.frame();
    CHECK(log.entries.size() == 3);
    CHECK(row->isResetShown());

    row->clearDefaultValue();
    CHECK_FALSE(row->isResetShown());
    CHECK(row->isAtDefault());
}

TEST_CASE("an app's row action sits at the row's right and takes its own click")
{
    Scene scene;
    controls::PropertyRow *row=scene.grid->addRow(nullptr, "Speed", "float");
    controls::Button *favourite=row->addAction("Fav");
    Presses presses;

    favourite->onPressCaller.add(&presses, &Presses::pressed);
    REQUIRE(row->setValueText("2"));
    scene.frame();

    const Rect action=favourite->getBounds();
    const Rect editor=row->getEditor()->getBounds();
    CHECK(action.w > 0);
    CHECK(action.x >= editor.x+editor.w);
    CHECK(action.x+action.w <= row->getWidth());
    CHECK((row->getActions() == std::vector<controls::Button *>{favourite}));

    scene.click(favourite);
    CHECK(presses.count == 1);
    CHECK(row->getValueText() == "2");

    // disabled with the row
    row->setDisabled(true);
    CHECK(favourite->isDisabled());
    row->setDisabled(false);
    CHECK_FALSE(favourite->isDisabled());
}

TEST_CASE("a row's context menu copies one row's value and pastes it into another as a user edit, through one shared menu")
{
    const size_t controlsBefore=controls::liveControlCount();
    {
        Scene scene;
        controls::PropertyRow *from=scene.grid->addRow(nullptr, "Width", "float");
        controls::PropertyRow *to=scene.grid->addRow(nullptr, "Height", "float");
        EditLog log;

        scene.grid->onEdit.add(&log, &EditLog::edited);
        REQUIRE(from->setValueText("2.5"));
        REQUIRE(to->setValueText("7"));
        to->setDefaultValueText("7");
        scene.frame();

        scene.choose(from, "Copy");
        CHECK(platform::getClipboardText() == "2.5");
        CHECK(log.entries.empty());
        CHECK((scene.canvas->shownContextMenu() == nullptr));

        scene.choose(to, "Paste");
        CHECK(to->getValueText() == "2.5");
        REQUIRE(log.entries.size() == 3);
        CHECK((log.entries[0].first == to));
        CHECK(log.entries[2].second == size_t(controls::EditPhase::Commit));
        CHECK(to->isResetShown());
        CHECK(from->getValueText() == "2.5");

        // one menu for both rows
        CHECK((from->getContextMenu() == to->getContextMenu()));

        // with a default, Reset to default is in it
        log.entries.clear();
        scene.choose(to, "Reset to default");
        CHECK(to->getValueText() == "7");
        CHECK(log.entries.size() == 3);
    }
    CHECK(controls::liveControlCount() == controlsBefore);
}

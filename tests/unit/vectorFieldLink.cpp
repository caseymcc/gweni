/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  VectorField's linked components and its per-component reset, on a real
 *  Canvas with the real (un-init()'d) textured skin on a StubRenderer, dragged,
 *  clicked and keyed through the canvas's input calls.
 *
 *  The link arithmetic (VectorField::linkedValues): the other components scale
 *  in proportion, a zero one staying 0; from a zero edited component every
 *  other takes its value, unless it is back at 0; components past the count,
 *  and an edited index out of range, change nothing. Linked, a drag of one
 *  component sets the others from the values its Begin found, at every
 *  frame, as one lifecycle on the row (Begin, Updates, Commit, the dragged
 *  field the part throughout), and Escape mid-drag puts every component back;
 *  a key step (whose Begin comes after its change) scales from the value the
 *  field stepped from (DragNumber::discreteStart()), even when the app wrote
 *  its values back from onChanged before that Begin, as a paste does from the
 *  value it replaced, and one that changes no
 *  value (a mixed component at its limit unmixed, one the app's setRange()
 *  clamped) from the values it found, never from an older change;
 *  typed entry from 0 gives every component the typed value, and a key step
 *  or a drag from a float residue the field shows as 0 links as from 0 (the
 *  others taking its value, and their starts back at that shown 0);
 *  the app's setValue() links nothing, and unlinked a drag moves its own
 *  component alone. The link toggle sits before the fields, widens the row's
 *  preferred width by LinkWidth and a Gap, follows setLinked() firing
 *  nothing, and a click on it links and unlinks, firing onLinkedChanged with
 *  the new state; the textured renderer draws its links overlapping while
 *  linked and apart while not. setDefault() gives a right press on the row a
 *  menu of "Reset <axis>" (the component under the press) and "Reset all",
 *  each a discrete edit on the row (the field, or the row, its part) that
 *  links nothing; an item is disabled while what it resets is at its default,
 *  both while read-only, and clearDefault() takes the menu away.
 */
#include "headlessFixture.h"

#include <gweni/controls/dragNumber.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/vectorField.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <map>
#include <utility>
#include <vector>

using namespace gweni;
using controls::DragNumber;
using controls::EditPhase;
using controls::VectorField;

namespace
{

//! Records each slot's last rounded rect.
class RectRecorder: public test::StubRenderer
{
public:
    void drawRoundedRect(size_t primitiveId, Rect rect, float, float, Color, Color, Color, int) override
    {
        rects[primitiveId]=rect;
    }

    std::map<size_t, Rect> rects;
};

struct Scene
{
    RectRecorder renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    float clock=nextClock();

    static float nextClock()
    {
        static float start=500000.0f;

        start+=1000.0f;
        return start;
    }

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        input::onMouseClicked(canvas, 0, false);
        input::onMouseClicked(canvas, 1, false);
        for(int key : {keys::Shift, keys::Alt, keys::Control, keys::Escape, keys::Return})
            input::onKeyEvent(canvas, key, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
        input::resetPointerState();
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    VectorField *row(int components=3)
    {
        VectorField *field=canvas->newChild<VectorField>();

        field->setComponentCount(components);
        field->setPos(20, 20);
        field->setSize(300, 20);
        frame();
        return field;
    }

    Point centreOf(controls::Base *control) const
    {
        return control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));
    }

    void move(int x, int y)
    {
        canvas->inputMouseMoved(x, y, 0, 0);
    }

    Point press(controls::Base *control, int button=0)
    {
        const Point at=centreOf(control);

        clock+=1.0f;
        move(at.x, at.y);
        input::onMouseClicked(canvas, button, true);
        return at;
    }

    void release(int button=0)
    {
        input::onMouseClicked(canvas, button, false);
    }

    void click(controls::Base *control, int button=0)
    {
        press(control, button);
        release(button);
        frame();
    }

    void doubleClick(controls::Base *control)
    {
        press(control);
        release();
        input::onMouseClicked(canvas, 0, true);
        release();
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
            canvas->inputCharacter(static_cast<UnicodeChar>(*c));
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

//! Records the row's onEdit phases and parts.
struct EditLog: event::Handler
{
    std::vector<std::pair<EditPhase, controls::Base *>> entries;

    void edited(event::Info info)
    {
        entries.push_back({static_cast<EditPhase>(info.integer), info.control});
    }
};

//! Records onLinkedChanged's states.
struct LinkLog: event::Handler
{
    std::vector<size_t> states;

    void changed(event::Info info)
    {
        states.push_back(info.integer);
    }
};

using Values=std::array<double, 4>;

void checkValues(const VectorField *row, const Values &expected)
{
    for(int i=0; i < row->getComponentCount(); ++i)
    {
        CAPTURE(i);
        CHECK(row->getValue(i) == doctest::Approx(expected[size_t(i)]));
    }
}

}//namespace

TEST_CASE("VectorField link: the others scale in proportion and a zero stays 0")
{
    CHECK((VectorField::linkedValues({1.0, 2.0, 4.0, 9.0}, 3, 0, 3.0) == Values{3.0, 6.0, 12.0, 9.0}));
    CHECK((VectorField::linkedValues({2.0, 0.0, -4.0, 0.0}, 3, 0, 1.0) == Values{1.0, 0.0, -2.0, 0.0}));
    // to 0: every other goes to 0
    CHECK((VectorField::linkedValues({2.0, 3.0, 5.0, 0.0}, 3, 1, 0.0) == Values{0.0, 0.0, 0.0, 0.0}));
    // a negative value flips the signs
    CHECK((VectorField::linkedValues({1.0, 2.0, 0.0, 0.0}, 2, 1, -4.0) == Values{-2.0, -4.0, 0.0, 0.0}));
}

TEST_CASE("VectorField link: from a zero component every other takes its value")
{
    CHECK((VectorField::linkedValues({0.0, 3.0, 5.0, 7.0}, 4, 0, 2.0) == Values{2.0, 2.0, 2.0, 2.0}));
    CHECK((VectorField::linkedValues({1.0, 0.0, 0.0, 7.0}, 3, 2, -1.5) == Values{-1.5, -1.5, -1.5, 7.0}));
    // back at 0: the start
    CHECK((VectorField::linkedValues({0.0, 3.0, 5.0, 0.0}, 3, 0, 0.0) == Values{0.0, 3.0, 5.0, 0.0}));
    // an index out of range changes nothing
    CHECK((VectorField::linkedValues({1.0, 2.0, 3.0, 0.0}, 3, 3, 9.0) == Values{1.0, 2.0, 3.0, 0.0}));
    CHECK((VectorField::linkedValues({1.0, 2.0, 3.0, 0.0}, 3, -1, 9.0) == Values{1.0, 2.0, 3.0, 0.0}));
}

TEST_CASE("VectorField link: a linked drag sets the others as one edit, and Escape puts them back")
{
    Scene scene;
    VectorField *row=scene.row(3);
    EditLog log;

    row->asValueEditor()->onEdit.add(&log, &EditLog::edited);
    row->setValues({1.0, 2.0, 0.0, 0.0});
    row->setLinked(true);
    scene.frame();

    DragNumber *x=row->getField(0);
    Point at=scene.press(x);

    // ten units at 0.1 a unit: x from 1 to 2, every frame from the start
    for(int step=1; step <= 10; ++step)
    {
        scene.move(at.x+step, at.y);
        scene.frame();
        checkValues(row, {1.0+0.1*step, 2.0+0.2*step, 0.0});
    }
    scene.release();
    scene.frame();
    checkValues(row, {2.0, 4.0, 0.0});

    REQUIRE(log.entries.size() == 12);
    CHECK((log.entries.front() == std::make_pair(EditPhase::Begin, static_cast<controls::Base *>(x))));
    CHECK((log.entries.back() == std::make_pair(EditPhase::Commit, static_cast<controls::Base *>(x))));
    for(size_t i=1; i < 11; ++i)
        CHECK((log.entries[i] == std::make_pair(EditPhase::Update, static_cast<controls::Base *>(x))));

    // a drag Escape cancels: every component back
    log.entries.clear();
    at=scene.press(row->getField(1));
    scene.move(at.x+5, at.y);
    scene.frame();
    checkValues(row, {2.25, 4.5, 0.0});
    scene.key(keys::Escape);
    scene.release();
    scene.frame();
    checkValues(row, {2.0, 4.0, 0.0});
    REQUIRE(!log.entries.empty());
    CHECK(log.entries.back().first == EditPhase::Cancel);
}

TEST_CASE("VectorField link: a key step and typed entry link, the app's sets and an unlinked row do not")
{
    Scene scene;
    VectorField *row=scene.row(3);

    row->setValues({1.0, 2.0, 4.0, 0.0});
    row->setLinked(true);
    scene.frame();

    // a key step: 2 to 2.1 scales by 1.05 from the values before it
    scene.click(row->getField(1));
    REQUIRE(KeyboardFocus == row->getField(1));
    scene.key(keys::Up);
    checkValues(row, {1.05, 2.1, 4.2});

    // typed into a zero component: every one takes the value
    row->setValues({0.0, 3.0, 5.0, 0.0});
    scene.frame();
    checkValues(row, {0.0, 3.0, 5.0});
    scene.doubleClick(row->getField(0));
    REQUIRE(row->getField(0)->isEditing());
    scene.type("2");
    scene.key(keys::Return);
    checkValues(row, {2.0, 2.0, 2.0});

    // the app's set links nothing
    row->setValue(0, 4.0);
    checkValues(row, {4.0, 2.0, 2.0});

    // unlinked, a drag moves its own component alone
    row->setLinked(false);
    const Point at=scene.press(row->getField(2));
    scene.move(at.x+10, at.y);
    scene.release();
    scene.frame();
    checkValues(row, {4.0, 2.0, 3.0});
}

TEST_CASE("VectorField link: a key step that changes no value links from the values it found")
{
    Scene scene;
    VectorField *row=scene.row(3);

    row->setValues({1.0, 2.0, 4.0, 0.0});
    row->setLinked(true);
    scene.frame();

    // a step that changes Y: its change is seen, and its Begin reads it
    scene.click(row->getField(1));
    scene.key(keys::Up);
    checkValues(row, {1.05, 2.1, 4.2});

    // Z mixed at its range's top: Up unmixes it (a discrete edit) and changes
    // no value, so there is no change of its own to take a start from
    row->setValues({1.0, 2.0, 5.0, 0.0}, false);
    row->setRange(2, 0.0, 5.0);
    row->setComponentMixed(2, true);
    scene.frame();
    scene.click(row->getField(2));
    REQUIRE(KeyboardFocus == row->getField(2));
    scene.key(keys::Up);
    CHECK_FALSE(row->isComponentMixed(2));
    checkValues(row, {1.0, 2.0, 5.0});
}

TEST_CASE("VectorField link: a key step links from the value the field stepped from, whatever the app set meanwhile")
{
    Scene scene;
    VectorField *row=scene.row(3);
    struct Echo: event::Handler {} echo;

    row->setValues({1.0, 2.0, 4.0, 0.0});
    row->setLinked(true);
    scene.frame();

    // the app writes its model back from onChanged, between the step's change
    // and its Begin
    row->onChanged.addCallback(&echo, [row](event::Handler &, event::Info) { row->setValues(row->getValues(), false); });
    scene.click(row->getField(1));
    REQUIRE(KeyboardFocus == row->getField(1));
    scene.key(keys::Up);
    checkValues(row, {1.05, 2.1, 4.2});

    // a paste is a change before its Begin too: it links from the value it replaced
    row->setValues({1.0, 3.0, 6.0, 0.0}, false);
    scene.frame();
    platform::setClipboardText("6");
    input::onKeyEvent(scene.canvas, keys::Control, true);
    scene.canvas->inputCharacter(static_cast<UnicodeChar>('v'));
    input::onKeyEvent(scene.canvas, keys::Control, false);
    scene.frame();
    checkValues(row, {2.0, 6.0, 12.0});
    row->onChanged.removeHandler(&echo);

    // a component the app's setRange() clamped (no edit), then mixed: Up
    // unmixes it and changes no value, and so links nothing
    row->setValues({1.0, 2.0, 6.0, 0.0}, false);
    row->setRange(2, 0.0, 5.0);
    CHECK(row->getValue(2) == 5.0);
    row->setComponentMixed(2, true);
    scene.frame();
    scene.click(row->getField(2));
    REQUIRE(KeyboardFocus == row->getField(2));
    scene.key(keys::Up);
    CHECK_FALSE(row->isComponentMixed(2));
    checkValues(row, {1.0, 2.0, 5.0});
}

TEST_CASE("VectorField link: a component its field shows as 0 links as one that began at 0")
{
    Scene scene;
    VectorField *row=scene.row(3);

    // unlinked, three Downs of 0.1 from 0.3 leave X a float residue the
    // field shows as 0
    row->setValues({0.3, 2.0, 4.0, 0.0});
    scene.frame();
    scene.click(row->getField(0));
    REQUIRE(KeyboardFocus == row->getField(0));
    for(int i=0; i < 3; ++i)
        scene.key(keys::Down);
    REQUIRE(row->getValue(0) != 0.0);
    REQUIRE(row->getField(0)->formatNumber(row->getValue(0)) == "-0.000");
    checkValues(row, {0.0, 2.0, 4.0});

    // linked, Up from that shown 0: the others take its value
    row->setLinked(true);
    scene.key(keys::Up);
    checkValues(row, {0.1, 0.1, 0.1});

    // the drag version: seven units at 0.1 left of 0.7, then linked, two right
    row->setLinked(false);
    row->setValues({0.7, 2.0, 4.0, 0.0});
    scene.frame();
    Point at=scene.press(row->getField(0));
    scene.move(at.x-7, at.y);
    scene.frame();
    scene.release();
    scene.frame();
    REQUIRE(row->getValue(0) != 0.0);
    checkValues(row, {0.0, 2.0, 4.0});
    row->setLinked(true);
    at=scene.press(row->getField(0));
    scene.move(at.x+2, at.y);
    scene.frame();
    checkValues(row, {0.2, 0.2, 0.2});
    // back to the shown 0 in the same drag: the others keep their starts
    scene.move(at.x, at.y);
    scene.frame();
    checkValues(row, {0.0, 2.0, 4.0});
    scene.move(at.x+2, at.y);
    scene.frame();
    scene.release();
    scene.frame();
    checkValues(row, {0.2, 0.2, 0.2});
}

TEST_CASE("VectorField link: the toggle sits before the fields, follows setLinked and links on a click")
{
    Scene scene;
    VectorField *row=scene.row(3);

    row->setSizeFlags({SizeFlag::Elastic, SizeFlag::Fixed});
    scene.frame();

    const int without=row->getPreferredSize().width;
    const int fieldX=row->getField(0)->getX();

    CHECK(row->getLinkToggle() == nullptr);
    row->setShowLinkToggle(true);
    scene.frame();

    controls::internal::VectorFieldLinkToggle *toggle=row->getLinkToggle();

    REQUIRE(toggle != nullptr);
    CHECK(row->getPreferredSize().width == without+VectorField::LinkWidth+VectorField::Gap);
    CHECK(toggle->getX() == fieldX);
    CHECK(toggle->getWidth() == VectorField::LinkWidth);
    CHECK(row->getField(0)->getX() == fieldX+VectorField::LinkWidth+VectorField::Gap);
    CHECK_FALSE(toggle->isTabable());

    LinkLog links;

    row->onLinkedChanged.add(&links, &LinkLog::changed);
    row->setLinked(true);
    CHECK(toggle->getToggleState());
    row->setLinked(false);
    CHECK_FALSE(toggle->getToggleState());
    CHECK(links.states.empty());

    scene.click(toggle);
    CHECK(row->isLinked());
    scene.click(toggle);
    CHECK_FALSE(row->isLinked());
    CHECK(links.states == std::vector<size_t>{1, 0});

    // the links: apart while off, overlapping while on
    const std::vector<size_t> ids=toggle->getSkinControl()->getPrimitives();

    REQUIRE(ids.size() == 3);
    {
        const Rect upper=scene.renderer.rects[ids[1]];
        const Rect lower=scene.renderer.rects[ids[2]];

        CHECK(upper.y+upper.h < lower.y);
    }
    scene.click(toggle);
    {
        const Rect upper=scene.renderer.rects[ids[1]];
        const Rect lower=scene.renderer.rects[ids[2]];

        CHECK(upper.y+upper.h > lower.y);
    }

    row->setShowLinkToggle(false);
    scene.frame();
    CHECK(row->getLinkToggle() == nullptr);
    CHECK(row->getField(0)->getX() == fieldX);
}

TEST_CASE("VectorField reset: the context menu resets a component and all, each a discrete edit")
{
    Scene scene;
    VectorField *row=scene.row(3);
    EditLog log;

    row->asValueEditor()->onEdit.add(&log, &EditLog::edited);

    // no default: no menu
    scene.click(row->getField(2), 1);
    CHECK(scene.canvas->shownContextMenu() == nullptr);

    row->setDefault({1.0, 2.0, 3.0, 0.0});
    row->setValues({5.0, 6.0, 7.0, 0.0});
    row->setLinked(true);
    scene.frame();
    CHECK(log.entries.empty());

    scene.click(row->getField(2), 1);

    controls::Menu *menu=scene.canvas->shownContextMenu();

    REQUIRE(menu != nullptr);
    CHECK(Scene::findItem(menu, "Reset X") == nullptr);

    controls::MenuItem *reset=Scene::findItem(menu, "Reset Z");

    REQUIRE(reset != nullptr);
    REQUIRE(Scene::findItem(menu, "Reset all") != nullptr);
    CHECK_FALSE(reset->isDisabled());
    scene.frame();
    scene.click(reset);
    // Z alone: a reset links nothing
    checkValues(row, {5.0, 6.0, 3.0});
    REQUIRE(log.entries.size() == 3);
    CHECK((log.entries[0] == std::make_pair(EditPhase::Begin, static_cast<controls::Base *>(row->getField(2)))));
    CHECK((log.entries[1] == std::make_pair(EditPhase::Update, static_cast<controls::Base *>(row->getField(2)))));
    CHECK(log.entries[2].first == EditPhase::Commit);

    // Z at its default: its item disabled
    scene.click(row->getField(2), 1);
    menu=scene.canvas->shownContextMenu();
    REQUIRE(menu != nullptr);
    CHECK(Scene::findItem(menu, "Reset Z")->isDisabled());
    CHECK_FALSE(Scene::findItem(menu, "Reset all")->isDisabled());
    scene.frame();
    log.entries.clear();
    scene.click(Scene::findItem(menu, "Reset all"));
    checkValues(row, {1.0, 2.0, 3.0});
    REQUIRE(log.entries.size() == 3);
    CHECK((log.entries[0] == std::make_pair(EditPhase::Begin, static_cast<controls::Base *>(row))));
    CHECK(log.entries[2].first == EditPhase::Commit);

    // nothing left to reset
    log.entries.clear();
    CHECK_FALSE(row->resetAll());
    CHECK_FALSE(row->resetComponent(0));
    CHECK(log.entries.empty());

    // read-only: both items disabled, the calls refused
    row->setValue(0, 9.0);
    row->asValueEditor()->setReadOnly(true);
    scene.frame();
    scene.click(row->getField(0), 1);
    menu=scene.canvas->shownContextMenu();
    REQUIRE(menu != nullptr);
    CHECK(Scene::findItem(menu, "Reset X")->isDisabled());
    CHECK(Scene::findItem(menu, "Reset all")->isDisabled());
    CHECK_FALSE(row->resetComponent(0));
    CHECK(row->getValue(0) == 9.0);
    scene.key(keys::Escape);
    row->asValueEditor()->setReadOnly(false);

    // no default: the menu goes
    row->clearDefault();
    scene.frame();
    scene.click(row->getField(0), 1);
    CHECK(scene.canvas->shownContextMenu() == nullptr);
    CHECK(row->getContextMenu() == nullptr);
}

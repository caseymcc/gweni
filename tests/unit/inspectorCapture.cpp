/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Inspector's temporary capture on a real, headless Canvas: deferred arming
 *  after mouse/keyboard activation, pending translated/raw Escape cancellation;
 *  refusal of application presses, drags,
 *  touch and another capture; complete event interception; cancellation and
 *  draining through Escape, hiding, queued/immediate deletion and reparenting;
 *  canvas teardown and replacement-owner safety. No GL context is used.
 *  Visible picking/highlight/selection integration is tested separately.
 */
#include "headlessFixture.h"
#include "mirrorOnlyRenderer.h"
#include <gweni/tools/depthView.h>

#include <gweni/controls/button.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/slider.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>
#include <gweni/tools/inspector.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{
struct Scene: event::Handler
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=new controls::Canvas(&skin);
    tools::Inspector *inspector;
    controls::Button *button;
    controls::TextBox *text;
    controls::Button *activate;
    int presses=0;

    Scene()
    {
        input::resetPointerState();
        canvas->setSize(1024, 768);
        button=add<controls::Button>(canvas, Rect(10, 10, 100, 25));
        button->setText("Application");
        button->onPressCaller.add(this, &Scene::pressed);
        text=add<controls::TextBox>(canvas, Rect(10, 60, 100, 25));
        text->setText("original");
        inspector=tools::Inspector::open(canvas);
        activate=add<controls::Button>(inspector, Rect(0, 0, 70, 25));
        activate->onPressCaller.add(this, &Scene::arm);
        frame(); frame();
    }
    ~Scene()
    {
        delete canvas;
        input::resetPointerState();
    }
    template<class T> T *add(controls::Base *parent, Rect rect)
    {
        auto *control=parent->newChild<T>();
        control->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        control->setBounds(rect.x, rect.y, rect.w, rect.h);
        return control;
    }
    void frame() { canvas->updateCanvas(); canvas->renderCanvas(); }
    void pressed(event::Info) { ++presses; }
    void arm(event::Info) { CHECK(inspector->beginPicking()); }
    void move(int x=20, int y=20) { canvas->inputMouseMoved(x, y, 0, 0); }
    void click()
    {
        move(); canvas->inputMouseButton(0, true); canvas->inputMouseButton(0, false);
    }
    void start()
    {
        REQUIRE(inspector->beginPicking());
        REQUIRE(inspector->pickingPending());
        REQUIRE_FALSE(inspector->picking());
        frame();
        REQUIRE(inspector->picking());
        REQUIRE(canvas->inputCapture() != nullptr);
    }
};
class OtherCapture: public controls::InputCapture {};
class RawKeyControl: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(RawKeyControl, controls::Base) {}
    GWENI_DRAWS_NOTHING
    bool wantsRawKeys() const override { return true; }
    bool onRawKey(const RawKeyEvent &) override { return true; }
};
}

TEST_CASE("Inspector capture: activation waits for the whole inspector gesture")
{
    Scene s;
    const Point at=s.activate->localPosToCanvas(Point(5, 5));
    s.move(at.x, at.y);
    REQUIRE(HoveredControl == s.activate);
    s.canvas->inputMouseButton(0, true);
    REQUIRE(input::isLeftMouseDown());
    CHECK(s.inspector->beginPicking());
    s.frame();
    CHECK(s.inspector->pickingPending());
    CHECK(s.canvas->inputCapture() == nullptr);
    s.canvas->inputMouseButton(0, false); // activation button's callback runs
    CHECK_FALSE(input::isLeftMouseDown());
    CHECK(s.canvas->inputCapture() == nullptr);
    s.frame();
    CHECK(s.inspector->picking());
    s.inspector->cancelPicking();
    s.frame();
    // Keyboard activation waits too; its release belongs to the old focus.
    s.activate->focus();
    s.canvas->inputModifierKey(keys::Space, true);
    CHECK(s.inspector->beginPicking());
    s.frame();
    CHECK(s.canvas->inputCapture() == nullptr);
    s.canvas->inputModifierKey(keys::Space, false);
    s.frame();
    CHECK(s.inspector->picking());
}

TEST_CASE("Inspector capture: Escape cancels activation before capture is armed")
{
    Scene s;
    s.inspector->select(s.button);
    s.activate->focus();
    s.canvas->inputModifierKey(keys::Space, true);
    REQUIRE(s.inspector->pickingPending());
    s.frame();
    REQUIRE(s.canvas->inputCapture() == nullptr);
    bool raw=false;
    bool held=false;
    SUBCASE("held Escape") { held=true; }
    SUBCASE("Escape tap between updates") {}
    SUBCASE("raw Escape taken before translation") { raw=true; }
    if(raw)
    {
        // A keyboard-disabled Pick button can leave focus on an application's
        // raw-key consumer. Its accepted Escape has no translated key event.
        auto *focus=s.add<RawKeyControl>(s.canvas, Rect(10, 120, 100, 25));
        focus->focus();
        REQUIRE(s.canvas->inputRawKey(rawkeys::Escape, 0, true));
        s.canvas->inputRawKey(rawkeys::Escape, 0, false);
    }
    else
    {
        s.canvas->inputModifierKey(keys::Escape, true);
        if(held) s.frame();
        s.canvas->inputModifierKey(keys::Escape, false);
    }
    s.canvas->inputModifierKey(keys::Space, false);
    s.frame();
    CHECK_FALSE(s.inspector->pickingPending());
    CHECK_FALSE(s.inspector->picking());
    CHECK(s.canvas->inputCapture() == nullptr);
    CHECK(s.inspector->selected() == s.button);
    CHECK_FALSE(input::isKeyDown(keys::Space));
    CHECK_FALSE(input::isKeyDown(keys::Escape));
    s.click();
    CHECK(s.presses == 1);
}

TEST_CASE("Inspector capture: application holds drag touch and other capture refuse activation")
{
    Scene s;
    SUBCASE("application mouse press")
    {
        s.move(); s.canvas->inputMouseButton(0, true);
        CHECK_FALSE(s.inspector->beginPicking());
        s.frame(); CHECK(s.canvas->inputCapture() == nullptr);
        s.canvas->inputMouseButton(0, false);
        CHECK(s.presses == 1);
    }
    SUBCASE("application keyboard press")
    {
        s.text->focus();
        s.canvas->inputModifierKey(keys::Backspace, true);
        CHECK_FALSE(s.inspector->beginPicking());
        s.canvas->inputModifierKey(keys::Backspace, false);
    }
    SUBCASE("live drag")
    {
        draganddrop::Package package;
        REQUIRE(draganddrop::start(s.button, &package));
        CHECK_FALSE(s.inspector->beginPicking());
        draganddrop::cancel();
        s.canvas->inputMouseButton(0, false);
    }
    SUBCASE("finger gesture")
    {
        s.canvas->inputTouch(1, TouchPhase::Down, 20, 20);
        CHECK_FALSE(s.inspector->beginPicking());
        s.canvas->inputTouch(1, TouchPhase::Up, 20, 20);
    }
    SUBCASE("mouse-routed finger with inspector keyboard focus")
    {
        s.activate->focus();
        auto *slider=s.add<controls::Slider>(s.canvas, Rect(10, 120, 100, 25));
        s.frame();
        s.canvas->inputTouch(1, TouchPhase::Down, 30, 130);
        REQUIRE(s.canvas->touchInProgress());
        CHECK_FALSE(s.inspector->beginPicking());
        s.canvas->inputTouch(1, TouchPhase::Cancel, 30, 130);
        (void)slider;
    }
#ifdef GWENI_TEST_SLOT_RENDERER
    SUBCASE("DepthView owns capture")
    {
        test::MirrorOnlyRenderer slots;
        auto *view=tools::DepthView::open(s.canvas, &slots);
        REQUIRE(view != nullptr);
        CHECK_FALSE(s.inspector->beginPicking());
        s.inspector->cancelPicking();
        CHECK(s.canvas->inputCapture() == view);
        tools::DepthView::close(s.canvas);
    }
#endif
    SUBCASE("other tool capture")
    {
        OtherCapture other; s.canvas->setInputCapture(&other);
        CHECK_FALSE(s.inspector->beginPicking());
        s.inspector->cancelPicking();
        CHECK(s.canvas->inputCapture() == &other);
        s.canvas->setInputCapture(nullptr);
    }
    SUBCASE("capture acquired while activation pending")
    {
        REQUIRE(s.inspector->beginPicking());
        OtherCapture other; s.canvas->setInputCapture(&other); s.frame();
        CHECK_FALSE(s.inspector->pickingPending());
        CHECK_FALSE(s.inspector->picking());
        CHECK(s.canvas->inputCapture() == &other);
        s.canvas->setInputCapture(nullptr);
    }
}

TEST_CASE("Inspector capture: empty clicks and events never dispatch application input")
{
    Scene s;
    s.text->focus();
    s.inspector->select(s.button);
    s.start();
    const auto visits=input::hitTestVisits();
    s.move(300, 700); // empty target
    for(int button: {0, 1, 2})
    {
        CHECK(s.canvas->inputMouseButton(button, true));
        CHECK(s.canvas->inputMouseButton(button, false));
    }
    CHECK(s.canvas->inputMouseWheel(-120));
    CHECK(s.canvas->inputMouseWheelH(120));
    CHECK(s.canvas->inputModifierKey(keys::Backspace, true));
    CHECK(s.canvas->inputCharacter('X'));
    CHECK(s.canvas->inputModifierKey(keys::Backspace, false));
    CHECK(s.canvas->inputMouseLeave());
    s.canvas->inputTouch(2, TouchPhase::Down, 20, 20);
    s.canvas->inputTouch(2, TouchPhase::Move, 30, 20);
    s.canvas->inputTouch(2, TouchPhase::Up, 30, 20);
    CHECK(s.inspector->picking());
    for(int i=0; i < 8; ++i) s.frame();
    const auto lookups=s.inspector->targetLookupVisits();
    for(int i=0; i < 4; ++i) s.frame();
    CHECK(s.inspector->targetLookupVisits() == lookups);
    CHECK(s.renderer.frameStats().primitiveSlotsWritten == 0);
    CHECK(s.renderer.frameStats().textSlotsWritten == 0);
    CHECK(s.inspector->selected() == s.button);
    CHECK(s.text->getText() == "original");
    CHECK(s.presses == 0);
    CHECK(MouseFocus == nullptr);
    CHECK_FALSE(input::isLeftMouseDown());
    CHECK_FALSE(input::isKeyDown(keys::Backspace));
    CHECK(input::hitTestVisits() == visits);
    s.inspector->cancelPicking(); s.frame();
    s.click(); CHECK(s.presses == 1);
}

TEST_CASE("Inspector capture: Escape drains held buttons keys and touches before releasing")
{
    Scene s;
    s.inspector->select(s.text);
    s.start(); s.move();
    s.canvas->inputMouseButton(1, true);
    s.canvas->inputModifierKey(keys::Shift, true);
    s.canvas->inputTouch(9, TouchPhase::Down, 20, 20);
    s.canvas->inputModifierKey(keys::Escape, true);
    CHECK_FALSE(s.inspector->picking());
    CHECK(s.inspector->selected() == s.text);
    REQUIRE(s.canvas->inputCapture() != nullptr);
    s.canvas->inputModifierKey(keys::Escape, false);
    s.canvas->inputMouseButton(1, false);
    CHECK(s.canvas->inputCapture() != nullptr);
    s.canvas->inputModifierKey(keys::Shift, false);
    CHECK(s.canvas->inputCapture() != nullptr);
    s.canvas->inputTouch(9, TouchPhase::Up, 20, 20);
    CHECK(s.canvas->inputCapture() == nullptr);
    CHECK_FALSE(s.canvas->inputInProgress());
    CHECK(s.presses == 0);
    s.frame(); s.click(); CHECK(s.presses == 1);
}

TEST_CASE("Inspector capture: hiding closing and deletion retain a held release sink")
{
    Scene s;
    s.start(); s.move(300, 700); s.canvas->inputMouseButton(0, true);
    SUBCASE("hide") { s.inspector->hide(); }
    SUBCASE("hide ancestor of embedded inspector")
    {
        auto *parent=s.add<controls::Base>(s.canvas, Rect(0, 0, 1024, 768));
        s.inspector->setParent(parent); // moving cancels and drains this gesture
        s.canvas->inputMouseButton(0, false); s.frame();
        s.start(); s.move(300, 700); s.canvas->inputMouseButton(0, true);
        parent->hide();
    }
    SUBCASE("static close") { tools::Inspector::close(s.canvas); }
    SUBCASE("delayed deletion") { s.inspector->delayedDelete(); s.frame(); }
    SUBCASE("immediate deletion") { delete s.inspector; }
    REQUIRE(s.canvas->inputCapture() != nullptr);
    s.canvas->inputMouseButton(0, false);
    CHECK(s.canvas->inputCapture() == nullptr);
    CHECK(s.presses == 0);
    CHECK_FALSE(input::isLeftMouseDown());
    s.frame(); s.click(); CHECK(s.presses == 1);
}

TEST_CASE("Inspector capture: detach reparent and canvas teardown retire ownership safely")
{
    Scene s;
    SUBCASE("detached ancestor")
    {
        auto *parent=s.add<controls::Base>(s.canvas, Rect(0, 0, 1024, 768));
        s.inspector->setParent(parent);
        s.start(); parent->setParent(nullptr); s.frame();
        CHECK(s.canvas->inputCapture() == nullptr);
        CHECK_FALSE(s.inspector->picking());
        s.frame(); // retires the old canvas's update notification
        delete parent;
    }
    SUBCASE("detached inspector")
    {
        s.start(); s.inspector->setParent(nullptr); s.frame();
        CHECK(s.canvas->inputCapture() == nullptr);
        CHECK_FALSE(s.inspector->picking());
        delete s.inspector;
    }
    SUBCASE("reparent to another canvas")
    {
        controls::Canvas other(&s.skin); other.setSize(1024, 768);
        s.start(); s.move(300, 700); s.canvas->inputMouseButton(0, true);
        s.inspector->setParent(&other); s.frame();
        REQUIRE(s.canvas->inputCapture() != nullptr);
        s.canvas->inputMouseButton(0, false);
        CHECK(s.canvas->inputCapture() == nullptr);
        CHECK(other.inputCapture() == nullptr);
        CHECK_FALSE(s.inspector->picking());
    }
    SUBCASE("canvas deleted with held input")
    {
        s.start(); s.canvas->inputMouseButton(0, true);
        s.canvas->inputModifierKey(keys::Escape, true);
        delete s.canvas; s.canvas=nullptr;
        CHECK(s.skin.liveControls == 0);
        CHECK(s.renderer.livePrimitives.empty());
    }
}

TEST_CASE("Inspector capture: cancellation never clears a replacement owner")
{
    Scene s;
    const size_t children=s.canvas->getActualChildren().size();
    s.start();
    SUBCASE("without held gesture") {}
    SUBCASE("with held gesture") { s.canvas->inputMouseButton(0, true); }
    OtherCapture other;
    s.canvas->setInputCapture(&other);
    s.inspector->cancelPicking();
    s.frame();
    CHECK(s.canvas->inputCapture() == &other);
    CHECK_FALSE(s.inspector->picking());
    s.frame();
    CHECK(s.canvas->getActualChildren().size() == children);
    s.canvas->inputMouseButton(0, false);
    delete s.inspector;
    CHECK(s.canvas->inputCapture() == &other);
    s.canvas->setInputCapture(nullptr);
    s.click(); CHECK(s.presses == 1);
}

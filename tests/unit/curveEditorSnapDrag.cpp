/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Key-drag snapping through the canvas input, without a GL context:
 *  time/value ticks and other curves' key times, one guide at the nearer
 *  target, Alt and setSnapping(false), Shift keeping its locked coordinate,
 *  a group anchored on its pressed key through a reorder, Escape restoring
 *  every original key, and a gesture's end clearing the guide.
 */
#include "headlessFixture.h"
#include "curveEditorFixture.h"

#include <gweni/gweni.h>
#include <gweni/controls/curveEditor.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{

Curve::Key key(double time, double value)
{
    Curve::Key result;

    result.time=time;
    result.value=value;
    return result;
}

struct Scene
{
    Scene()
    {
        platform::setTimeSource([]() { return test::curveEditorClock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(800, 600);
        editor=canvas->newChild<controls::CurveEditor>();
        editor->setBounds(20, 30, 400, 224);
        editor->addCurve(&curve);
        editor->addCurve(&other);
        editor->setView(0, 4, 0, 2);
        editor->onChanged.add(&events, &Events::changed);
        frame();
    }

    ~Scene()
    {
        canvas->inputModifierKey(keys::Alt, false);
        canvas->inputModifierKey(keys::Shift, false);
        HoveredControl=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    Point at(int x, int y) const { return editor->getPlot()->localPosToCanvas(Point(x, y)); }
    void move(int x, int y)
    {
        const Point p=at(x, y);

        canvas->inputMouseMoved(p.x, p.y, 0, 0);
        frame();
    }
    void press(int x, int y)
    {
        test::curveEditorClock+=1.0;
        move(x, y);
        canvas->inputMouseButton(0, true);
        frame();
    }
    void modifier(int code, bool down)
    {
        canvas->inputModifierKey(code, down);
        frame();
    }
    void escape()
    {
        modifier(keys::Escape, true);
        modifier(keys::Escape, false);
    }
    void release()
    {
        canvas->inputMouseButton(0, false);
        frame();
    }

    struct Events: event::Handler
    {
        void changed(event::Info) { ++changes; }
        int changes=0;
    } events;

    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    Curve curve{{key(0, 0.5), key(1, 1.5), key(2, 0.5), key(3, 1.5)}};
    Curve other{{key(2.33, 100), key(3.33, 100)}};
    controls::Canvas *canvas=nullptr;
    controls::CurveEditor *editor=nullptr;
};

}//namespace

TEST_CASE("CurveEditor snap drag: ticks and other key times show the nearer guide")
{
    Scene s;
    Dim dim=Dim::Y;
    double guide=0.0;

    CHECK(s.editor->getSnapping());
    s.press(200, 150);
    CHECK_FALSE(s.editor->getSnapGuide(dim, guide));
    s.move(244, 150);
    CHECK(s.curve.key(2).time == doctest::Approx(2.4));
    CHECK(s.editor->getSnapGuide(dim, guide));
    CHECK((dim == Dim::X));
    CHECK(guide == doctest::Approx(2.4));

    s.move(231, 150);
    CHECK(s.curve.key(2).time == 2.33);
    CHECK(s.editor->getSnapGuide(dim, guide));
    CHECK((dim == Dim::X));
    CHECK(guide == 2.33);
    const int changes=s.events.changes;

    s.move(232, 150);
    CHECK(s.events.changes == changes);
    CHECK(s.curve.key(2).time == 2.33);

    // Both axes snap: the value tick is nearer (one plot unit, time four).
    s.move(244, 141);
    CHECK(s.curve.key(2).time == doctest::Approx(2.4));
    CHECK(s.curve.key(2).value == doctest::Approx(0.6));
    CHECK(s.editor->getSnapGuide(dim, guide));
    CHECK((dim == Dim::Y));
    CHECK(guide == doctest::Approx(0.6));
    s.release();
    CHECK_FALSE(s.editor->getSnapGuide(dim, guide));
}

TEST_CASE("CurveEditor snap drag: Alt and the snapping switch allow free motion")
{
    for(bool alt : {false, true})
    {
        Scene s;
        Dim dim=Dim::X;
        double guide=0.0;

        s.press(200, 150);
        s.move(244, 150);
        CHECK(s.curve.key(2).time == doctest::Approx(2.4));
        CHECK(s.editor->getSnapGuide(dim, guide));
        if(alt)
            s.modifier(keys::Alt, true);
        else
        {
            s.editor->setSnapping(false);
            CHECK_FALSE(s.editor->getSnapping());
            CHECK_FALSE(s.editor->getSnapGuide(dim, guide));
        }
        s.move(243, 143);
        CHECK(s.curve.key(2).time == doctest::Approx(2.43));
        CHECK(s.curve.key(2).value == doctest::Approx(0.57));
        CHECK_FALSE(s.editor->getSnapGuide(dim, guide));
        if(alt)
            s.modifier(keys::Alt, false);
        else
            s.editor->setSnapping(true);
        s.move(244, 143);
        CHECK(s.curve.key(2).time == doctest::Approx(2.4));
        CHECK(s.curve.key(2).value == doctest::Approx(0.6));
        CHECK(s.editor->getSnapGuide(dim, guide));
        s.escape();
    }
}

TEST_CASE("CurveEditor snap drag: Shift locks an axis and Escape restores reordered groups")
{
    Scene s;
    s.curve.moveKey(2, 2.03, 0.55);
    s.editor->curveChanged(0);
    const auto original=s.curve.keys();
    s.editor->setSelection({{0, 1}, {0, 2}});
    s.press(203, 145); // pressed key is not the group's first key
    Dim dim=Dim::Y;
    double guide=0.0;

    SUBCASE("horizontal lock")
    {
        s.modifier(keys::Shift, true);
        s.move(244, 139);
        CHECK(s.curve.key(2).time == doctest::Approx(2.4));
        CHECK(s.curve.key(1).time == doctest::Approx(1.37));
        CHECK(s.curve.key(2).value == 0.55);
        CHECK(s.curve.key(1).value == 1.5);
        CHECK(s.editor->getSnapGuide(dim, guide));
        CHECK((dim == Dim::X));
    }
    SUBCASE("vertical lock")
    {
        s.modifier(keys::Shift, true);
        s.move(206, 136);
        CHECK(s.curve.key(2).time == 2.03);
        CHECK(s.curve.key(1).time == 1.0);
        CHECK(s.curve.key(2).value == doctest::Approx(0.6));
        CHECK(s.curve.key(1).value == doctest::Approx(1.55));
        CHECK(s.editor->getSnapGuide(dim, guide));
        CHECK((dim == Dim::Y));
    }
    SUBCASE("reorder")
    {
        s.move(334, 145);
        CHECK(s.curve.key(3).time == 3.33);
        CHECK(s.curve.key(1).time == doctest::Approx(2.3));
        CHECK((s.editor->getSelection() == std::vector<controls::CurveKeyRef>{{0, 1}, {0, 3}}));
        CHECK(s.editor->getSnapGuide(dim, guide));
        CHECK(guide == 3.33);
    }
    s.escape();
    CHECK((s.curve.keys() == original));
    CHECK_FALSE(s.editor->getSnapGuide(dim, guide));
    CHECK_FALSE(s.editor->draggingKeys());
    s.release();
    CHECK((s.curve.keys() == original));
}

TEST_CASE("CurveEditor snap drag: interrupted gestures clear the guide")
{
    enum class Stop { Disable, Hide, AppEdit, Clear, MouseTaken };

    for(Stop stop : {Stop::Disable, Stop::Hide, Stop::AppEdit, Stop::Clear, Stop::MouseTaken})
    {
        Scene s;
        Dim dim=Dim::X;
        double guide=0.0;

        s.press(200, 150);
        s.move(244, 150);
        CHECK(s.editor->getSnapGuide(dim, guide));
        switch(stop)
        {
        case Stop::Disable: s.editor->setDisabled(true); break;
        case Stop::Hide: s.editor->hide(); break;
        case Stop::AppEdit: s.editor->curveChanged(1); break;
        case Stop::Clear: s.editor->clearCurves(); break;
        case Stop::MouseTaken:
            MouseFocus=nullptr;
            s.move(244, 150);
            break;
        }
        s.frame();
        CHECK_FALSE(s.editor->getSnapGuide(dim, guide));
        CHECK_FALSE(s.editor->draggingKeys());
    }
}

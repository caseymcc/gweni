/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  CurveEditor's snap search, without input or a GL context. It pins:
 *  - the minor ticks of both axes at the renderer's niceStep spacing,
 *    including negative and panned ranges, major ticks and view edges;
 *  - other keys' times on every curve, excluding every selected key, and
 *    no snapping to keys' values;
 *  - a six-plot-unit radius on both axes and for keys at two zooms, keeping
 *    the raw coordinate when no candidate is close enough;
 *  - the nearest tick or key winning, regardless of search order, with
 *    ticks winning an exact tie;
 *  - a search leaving the curves, pending edits and view unchanged.
 */
#include "headlessFixture.h"

#include <gweni/controls/chartAxis.h>
#include <gweni/controls/curveEditor.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{

class SnapEditor: public controls::CurveEditor
{
public:
    explicit SnapEditor(const String &name=""): CurveEditor(name) {}
    static SnapEditor *newInstance(const String &name) { return new SnapEditor(name); }

    using CurveEditor::snapAxis;
};

struct Scene
{
    Scene()
    {
        canvas.setSize(800, 600);
        editor=canvas.newChild<SnapEditor>();
        editor->setBounds(20, 30, 400, 224);
        editor->setView(0, 4, 0, 2);
        canvas.updateCanvas();
        canvas.renderCanvas();
    }

    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas canvas{&skin};
    SnapEditor *editor=nullptr;
};

Curve::Key key(double time, double value=0.275)
{
    Curve::Key result;

    result.time=time;
    result.value=value;
    return result;
}

}//namespace

TEST_CASE("CurveEditor snap: minor ticks on both axes follow the drawn grid")
{
    Scene s;
    double target=0.0;

    CHECK(s.editor->minorStep(Dim::X) == doctest::Approx(0.2));
    CHECK(s.editor->minorStep(Dim::Y) == doctest::Approx(0.2));
    for(Dim dim : {Dim::X, Dim::Y})
    {
        INFO("axis ", (dim == Dim::X?"time":"value"));
        for(double tick : {0.0, 0.2, 0.8, 1.0, 2.0})
        {
            CHECK(s.editor->snapAxis(tick+0.025, dim, target));
            CHECK(target == doctest::Approx(tick));
        }
    }

    s.editor->setView(-2.13, 1.87, -1.17, 0.83);
    for(Dim dim : {Dim::X, Dim::Y})
    {
        const double lo=dim == Dim::X?-2.13:-1.17;
        const double hi=dim == Dim::X?1.87:0.83;
        const int length=dim == Dim::X?400:200;
        const double step=controls::axis::niceStep(hi-lo, length/12);

        CHECK(s.editor->minorStep(dim) == step);
        for(double tick : controls::axis::valueTicks(lo, hi, step))
        {
            CHECK(s.editor->snapAxis(tick+0.025, dim, target));
            CHECK(target == tick);
        }
        // The nearest multiple beyond the view is not a drawn tick.
        const double outside=dim == Dim::X?2.0:-1.2;

        CHECK_FALSE(s.editor->snapAxis(outside, dim, target));
        CHECK(target == outside);
    }
}

TEST_CASE("CurveEditor snap: other keys supply times and selected keys are excluded")
{
    Curve a({key(0.29), key(0.73)});
    Curve b({key(0.31), key(0.75)});
    Scene s;
    double target=0.0;

    s.editor->addCurve(&a);
    s.editor->addCurve(&b);
    CHECK(s.editor->snapAxis(0.275, Dim::X, target));
    CHECK(target == 0.29);

    s.editor->select(0, 0);
    CHECK(s.editor->snapAxis(0.275, Dim::X, target));
    CHECK(target == 0.31);

    s.editor->select(1, 0);
    CHECK_FALSE(s.editor->snapAxis(0.275, Dim::X, target));
    CHECK(target == 0.275);
    CHECK_FALSE(s.editor->snapAxis(0.275, Dim::Y, target));
    CHECK(target == 0.275);

    // A key on a different curve remains a time target even if its value
    // lies well outside the visible value range.
    b.moveKey(1, 0.75, 100.0);
    s.editor->curveChanged(1);
    CHECK(s.editor->snapAxis(0.745, Dim::X, target));
    CHECK(target == 0.75);
}

TEST_CASE("CurveEditor snap: the grid radius is in plot units at two zooms")
{
    Scene s;

    for(double zoom : {1.0, 2.0})
    {
        s.editor->setView(-2.0/zoom, 2.0/zoom, -1.0/zoom, 1.0/zoom);
        for(Dim dim : {Dim::X, Dim::Y})
        {
            const double scale=dim == Dim::X?s.editor->scaleX():s.editor->scaleY();

            INFO("zoom ", zoom, ", axis ", (dim == Dim::X?"time":"value"));
            for(double direction : {-1.0, 1.0})
            {
                double target=1.0;

                CHECK(s.editor->snapAxis(direction*5.5/scale, dim, target));
                CHECK(target == 0.0);
                CHECK(s.editor->snapAxis(direction*6.0/scale, dim, target));
                CHECK(target == 0.0);

                const double raw=direction*6.5/scale;

                CHECK_FALSE(s.editor->snapAxis(raw, dim, target));
                CHECK(target == raw);
            }
        }
    }
}

TEST_CASE("CurveEditor snap: the key radius is in plot units at two zooms")
{
    Curve curve;
    Scene s;

    s.editor->addCurve(&curve);
    for(double zoom : {1.0, 2.0})
    {
        s.editor->setView(0, 4.0/zoom, 0, 2.0/zoom);
        const double step=s.editor->minorStep(Dim::X);
        const double time=0.3*step;

        curve=Curve({key(time)});
        s.editor->curveChanged(0);
        double target=0.0;

        INFO("zoom ", zoom);
        CHECK(s.editor->snapAxis(time+5.5/s.editor->scaleX(), Dim::X, target));
        CHECK(target == time);
        // Just outside the key's radius neither a key nor a tick is near.
        const double raw=time+6.5/s.editor->scaleX();

        CHECK_FALSE(s.editor->snapAxis(raw, Dim::X, target));
        CHECK(target == raw);
    }
}

TEST_CASE("CurveEditor snap: the nearest candidate wins without changing the model")
{
    // Binary-exact coordinates make the tie independent of roundoff.
    Curve a({key(0.0625), key(0.3125), key(0.34375)});
    Curve b({key(0.328125), key(0.415625)});
    Scene s;
    double target=0.0;

    s.editor->addCurve(&a);
    s.editor->addCurve(&b);
    s.editor->clearPendingEdits();
    const auto aBefore=a.keys();
    const auto bBefore=b.keys();
    const uint64_t viewBefore=s.editor->viewSerial();

    CHECK(s.editor->snapAxis(0.333, Dim::X, target));
    CHECK(target == 0.328125); // later curve beats the earlier curve's keys
    CHECK(s.editor->snapAxis(0.36, Dim::X, target));
    CHECK(target == 0.34375); // key beats the grid
    CHECK(s.editor->snapAxis(0.405, Dim::X, target));
    CHECK(target == doctest::Approx(0.4)); // grid beats a nearby key
    CHECK(s.editor->snapAxis(0.03125, Dim::X, target));
    CHECK(target == 0.0); // tick and key at 0.0625 are equally distant
    CHECK(s.editor->snapAxis(0.56, Dim::Y, target));
    CHECK(target == doctest::Approx(0.6)); // nearer upper tick
    CHECK(s.editor->snapAxis(0.45, Dim::Y, target));
    CHECK(target == doctest::Approx(0.4)); // nearer lower tick

    CHECK((a.keys() == aBefore));
    CHECK((b.keys() == bBefore));
    CHECK(s.editor->viewSerial() == viewBefore);
    for(size_t i=0; i<2; ++i)
    {
        CHECK_FALSE(s.editor->pendingAll(i));
        CHECK(s.editor->pendingEdits(i).empty());
    }
}

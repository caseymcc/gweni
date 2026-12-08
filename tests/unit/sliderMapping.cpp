/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
// Pins internal::SliderMapping, the one value/position mapping of every
// Slider path: linear and signed values and logarithmic ones across decades
// round trip and pin to the track's ends, soft and hard limits are refused
// whole when invalid and a constant track stays finite; and on both axes the
// track drag, track presses, keys, notches and value text go through it, a
// value outside the soft range keeping its text with the thumb pinned.
#include "headlessFixture.h"

#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/verticalSlider.h>
#include <gweni/controls/sliderMapping.h>

#include <doctest/doctest.h>

#include <limits>

using namespace gweni;
using controls::internal::SliderMapping;
using Scale=controls::SliderScale;

TEST_CASE("Slider mapping: linear signed values round trip and pin to endpoints")
{
    SliderMapping mapping;
    REQUIRE(mapping.setRange(-20, 80));
    CHECK(mapping.valueForPosition(0.25f) == 5);
    CHECK(mapping.positionForValue(5) == 0.25f);
    CHECK(mapping.positionForValue(-40) == 0);
    CHECK(mapping.positionForValue(100) == 1);
    CHECK(mapping.valueForPosition(-1) == -20);
    CHECK(mapping.valueForPosition(2) == 80);
    for(int i=0; i<=1000; ++i)
    {
        const float position=i/1000.0f;
        CHECK(mapping.positionForValue(mapping.valueForPosition(position))
            == doctest::Approx(position).epsilon(0.00001));
    }
    const float largest=std::numeric_limits<float>::max();
    REQUIRE(mapping.setRange(-largest, largest));
    CHECK(mapping.valueForPosition(0.5f) == 0);
    CHECK(mapping.positionForValue(0) == 0.5f);
}

TEST_CASE("Slider mapping: logarithmic values round trip across decades")
{
    SliderMapping mapping;
    REQUIRE(mapping.setRange(1, 10000));
    REQUIRE(mapping.setScale(Scale::Log));
    CHECK(mapping.valueForPosition(0.5f) == doctest::Approx(100));
    CHECK(mapping.positionForValue(10) == doctest::Approx(0.25));
    CHECK(mapping.positionForValue(-1) == 0);
    CHECK(mapping.positionForValue(20000) == 1);
    for(int i=0; i<=1000; ++i)
    {
        const float position=i/1000.0f;
        CHECK(mapping.positionForValue(mapping.valueForPosition(position))
            == doctest::Approx(position).epsilon(0.00001));
    }
    REQUIRE(mapping.setRange(std::numeric_limits<float>::min(), std::numeric_limits<float>::max()));
    CHECK(mapping.valueForPosition(0.5f) == doctest::Approx(2).epsilon(0.00001));
    CHECK(mapping.positionForValue(mapping.valueForPosition(0.75f)) == doctest::Approx(0.75));
}

TEST_CASE("Slider mapping: soft and hard limits validate atomically and keep constant tracks finite")
{
    SliderMapping mapping;
    REQUIRE(mapping.setRange(10, 1)); // reversed endpoints are ordered
    CHECK(mapping.clampHard(20) == 10);
    REQUIRE(mapping.setHardRange(-10, 100));
    CHECK(mapping.clampHard(20) == 20);
    CHECK(mapping.clampHard(200) == 100);
    CHECK(mapping.clampSoft(20) == 10);
    CHECK_FALSE(mapping.setHardRange(2, 9));
    CHECK(mapping.hardMin() == -10);
    CHECK(mapping.hardMax() == 100);
    CHECK_FALSE(mapping.setRange(-20, 10));
    CHECK(mapping.min() == 1);
    CHECK_FALSE(mapping.setRange(1, std::numeric_limits<float>::infinity()));
    CHECK(mapping.max() == 10);
    REQUIRE(mapping.setScale(Scale::Log));
    CHECK_FALSE(mapping.setRange(0, 10));
    CHECK(mapping.min() == 1);
    CHECK(mapping.scale() == Scale::Log);
    mapping.clearHardRange();
    CHECK(mapping.clampHard(20) == 10);
    REQUIRE(mapping.setRange(4, 4));
    CHECK(mapping.positionForValue(4) == 0);
    CHECK(mapping.valueForPosition(0.8f) == 4);
    CHECK(mapping.valueForPosition(std::numeric_limits<float>::quiet_NaN()) == 4);
    REQUIRE(mapping.setScale(Scale::Linear));
    REQUIRE(mapping.setRange(-1, 1));
    CHECK_FALSE(mapping.setScale(Scale::Log));
    CHECK(mapping.scale() == Scale::Linear);
    CHECK(SliderMapping::snapPosition(0.36f, 4) == 0.25f);
    CHECK(SliderMapping::snapPosition(0.35f, 10) == 0.4f);
    CHECK(SliderMapping::snapPosition(0.36f, 0) == 0.36f);
}

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas canvas{&skin};
    controls::Slider *slider;

    explicit Scene(bool horizontal)
    {
        canvas.setSize(400, 400);
        slider=horizontal?static_cast<controls::Slider *>(canvas.newChild<controls::HorizontalSlider>())
            :canvas.newChild<controls::VerticalSlider>();
        slider->setSize(horizontal?215:20, horizontal?20:215);
        slider->setRange(1, 10000);
        slider->setScale(Scale::Log);
        canvas.updateCanvas();
    }

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
    }
};

}//namespace

TEST_CASE("Slider mapping paths: both axes use log positions for track drags keys notches and text")
{
    for(bool horizontal : {true, false})
    {
        CAPTURE(horizontal);
        Scene scene(horizontal);
        auto *slider=scene.slider;
        auto *thumb=slider->getSliderBar();
        slider->setValueFormat("%.1f");
        slider->setFloatValue(12.345f);
        CHECK(slider->getFloatValue() == 12.345f);
        slider->setFloatValue(100);
        CHECK((horizontal?thumb->getX():thumb->getY()) == 100);
        CHECK(slider->getValueText() == "100.0");

        // Move the real thumb as Dragger does, then let Slider read it.
        thumb->setPos(horizontal?50:0, horizontal?0:150);
        slider->onMoved(thumb);
        CHECK(slider->getFloatValue() == doctest::Approx(10));
        CHECK(slider->getValueText() == "10.0");

        slider->setNotchCount(4);
        slider->setClampToNotches(true);
        slider->setFloatValue(30);
        CHECK(slider->getFloatValue() == doctest::Approx(10));
        slider->onKeyRight(true);
        CHECK(slider->getFloatValue() == doctest::Approx(100));
        slider->onKeyLeft(true);
        CHECK(slider->getFloatValue() == doctest::Approx(10));
        const Point at=slider->localPosToCanvas(Point(horizontal?157:10, horizontal?10:57));
        slider->onMouseClickLeft(at.x, at.y, true);
        CHECK(slider->getFloatValue() == doctest::Approx(1000));
        slider->onMouseClickLeft(at.x, at.y, false);

        // Tracks shorter than the thumb never divide by zero.
        slider->setSize(15, 15);
        scene.canvas.updateCanvas();
        CHECK(std::isfinite(slider->calculateValue()));
    }
}

TEST_CASE("Slider mapping paths: hard values keep their text with a pinned thumb and cancel restores them")
{
    for(bool horizontal : {true, false})
    {
        CAPTURE(horizontal);
        Scene scene(horizontal);
        auto *slider=scene.slider;
        slider->setValueFormat("%.0f");
        slider->setHardRange(-100, 20000);
        REQUIRE(slider->asValueEditor()->setValueText("15000"));
        CHECK(slider->getFloatValue() == 15000);
        CHECK(slider->getValueText() == "15000");
        CHECK((horizontal?slider->getSliderBar()->getX():slider->getSliderBar()->getY())
            == (horizontal?200:0));
        slider->setRange(10, 1000);
        CHECK(slider->getFloatValue() == 15000);
        slider->setRange(1, 10000);
        CHECK(slider->getFloatValue() == 15000);
        slider->setFloatValue(90000);
        CHECK(slider->getFloatValue() == 20000);
        slider->setHardRange(-100, 16000);
        CHECK(slider->getFloatValue() == 16000);
        slider->setFloatValue(-200);
        CHECK(slider->getFloatValue() == -100);
        CHECK(slider->getValueText() == "-100");
        CHECK((horizontal?slider->getSliderBar()->getX():slider->getSliderBar()->getY())
            == (horizontal?0:200));

        auto *thumb=slider->getSliderBar();
        const Point at=thumb->localPosToCanvas(Point(7, 7));
        thumb->onMouseClickLeft(at.x, at.y, true);
        thumb->setPos(horizontal?100:0, horizontal?0:100);
        slider->onMoved(thumb);
        CHECK(slider->getFloatValue() == doctest::Approx(100));
        CHECK(slider->onKeyEscape(true));
        CHECK(slider->getFloatValue() == -100);

        slider->clearHardRange();
        CHECK(slider->getFloatValue() == 1);
        slider->setFloatValue(100);
        slider->setRange(1, 100);
        // The legacy range setter keeps the thumb's position (halfway).
        CHECK(slider->getFloatValue() == doctest::Approx(10));
        CHECK_FALSE(slider->setScale(static_cast<Scale>(99)));
        CHECK(slider->getScale() == Scale::Log);
    }
}

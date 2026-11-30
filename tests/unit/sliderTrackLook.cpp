/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A Slider's track look follows a value format set at run time (#932). The
 *  textured renderer draws a horizontal slider's track as a field the thumb's
 *  height while it has a value text, as the thin track between the thumb's
 *  centres without one, and a vertical one's centred in getTrackBounds(), the
 *  column left of the text; it reads these only when the slider is marked.
 *  So, on a settled slider whose bounds stay the same:
 *  - a horizontal 200x20 slider given a format draws its track as the field
 *    in the next frame, and the thin track again once the format is cleared;
 *  - a format change that keeps the text ("%.1f" to "%.2f") draws no track,
 *    and a settled frame draws nothing;
 *  - a vertical slider docked Center (filling it) in a fixed panel draws its track centred
 *    in the new column in the frame after a format is set, after a range that
 *    widens the column and after a format that widens it.
 *
 *  It runs the textured skin's real Slider, SliderBar and Text renderers on a
 *  StubRenderer that records each rounded rect it is given.
 */
#include "headlessFixture.h"

#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/verticalSlider.h>
#include <gweni/inputHandler.h>
#include <gweni/skins/textured/texturedControls.h>

#include <doctest/doctest.h>

#include <optional>

using namespace gweni;

namespace
{

using TexturedSlider=skin::textured::Slider;

//! A rect as text, so a failed comparison shows both.
std::string str(const gweni::Rect &r)
{
    return gweni::format("%d,%d %dx%d", r.x, r.y, r.w, r.h);
}

std::string str(const std::optional<gweni::Rect> &r)
{
    return r?str(*r):std::string("not drawn");
}

//! Records the id and rect of each rounded rect drawn.
class TrackRecorder: public test::StubRenderer
{
public:
    struct Draw
    {
        size_t id;
        gweni::Rect rect;
    };

    void drawRoundedRect(size_t primitiveId, gweni::Rect rect, float, float, Color, Color, Color, int) override
    {
        draws.push_back({primitiveId, rect});
    }

    //! The rect `id` was last drawn with since the draws were cleared.
    std::optional<gweni::Rect> drawn(size_t id) const
    {
        for(auto it=draws.rbegin(); it != draws.rend(); ++it)
            if(it->id == id)
                return it->rect;
        return std::nullopt;
    }

    std::vector<Draw> draws;
};

class TrackSkin: public test::StubSkin
{
public:
    explicit TrackSkin(test::StubRenderer *renderer): StubSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        if(typeName == "Slider")
            return std::make_unique<skin::textured::Slider>();
        if(typeName == "SliderBar")
            return std::make_unique<skin::textured::SliderBar>();
        if(typeName == "Text")
            return std::make_unique<skin::textured::Text>();
        if(typeName == "HorizontalSlider" || typeName == "VerticalSlider")
            return nullptr;
        return StubSkin::getControlRenderer(typeName);
    }
};

template<typename SliderType>
struct Scene
{
    //! A slider of a requested size on the canvas, or docked Center in a fixed
    //! panel of that size with `inPanel`.
    Scene(int w, int h, bool inPanel)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);

        if(inPanel)
        {
            controls::Base *panel=canvas->newChild<controls::Base>();
            panel->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
            panel->setBounds(10, 10, w, h);
            slider=panel->newChild<SliderType>();
            slider->setDock(DockPosition::Center);
        }
        else
        {
            slider=canvas->newChild<SliderType>();
            slider->setPos(10, 10);
            slider->setSize(w, h);
        }
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        // the hovered control, the focus and the button state are process-global
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
    }

    void frame()
    {
        renderer.draws.clear();
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    size_t trackSlot() const
    {
        return slider->getSkinControl()->getPrimitives().at(0);
    }

    TrackRecorder renderer;
    TrackSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::Slider *slider=nullptr;
};

//! The field: the track bounds' whole width, the thumb's height, centred.
gweni::Rect fieldTrack(const gweni::Rect &r)
{
    const int h=std::min(r.h, TexturedSlider::ThumbThickness);
    return gweni::Rect(r.x, r.y+(r.h-h)/2, r.w, h);
}

//! The thin horizontal track, between the thumb's centres at either end.
gweni::Rect thinTrack(const gweni::Rect &r, const gweni::Rect &bar)
{
    return gweni::Rect(r.x+bar.w/2, r.y+(r.h-TexturedSlider::TrackThickness)/2, r.w-bar.w,
        TexturedSlider::TrackThickness);
}

//! The vertical track, centred in the track column.
gweni::Rect verticalTrack(const gweni::Rect &r, const gweni::Rect &bar)
{
    return gweni::Rect(r.x+(r.w-TexturedSlider::TrackThickness)/2, r.y+bar.h/2,
        TexturedSlider::TrackThickness, r.h-bar.h);
}

}//namespace

TEST_CASE("Slider track look: a horizontal slider's field follows a format set and cleared at run time")
{
    Scene<controls::HorizontalSlider> scene(200, 20, false);
    controls::Slider *slider=scene.slider;

    scene.frame();
    scene.frame();
    const size_t track=scene.trackSlot();
    const gweni::Rect bar=slider->getSliderBar()->getBounds();
    REQUIRE(str(slider->getBounds()) == "10,10 200x20");

    REQUIRE(slider->setValueFormat("value %.2f"));
    scene.frame();
    CHECK(str(slider->getBounds()) == "10,10 200x20");
    CHECK(str(scene.renderer.drawn(track)) == str(fieldTrack(slider->getTrackBounds())));

    scene.frame();
    CHECK(scene.renderer.draws.empty());

    REQUIRE(slider->setValueFormat(""));
    scene.frame();
    CHECK(str(slider->getBounds()) == "10,10 200x20");
    CHECK(str(scene.renderer.drawn(track)) == str(thinTrack(slider->getTrackBounds(), bar)));

    scene.frame();
    CHECK(scene.renderer.draws.empty());
}

TEST_CASE("Slider track look: a format change that keeps the text draws no track")
{
    Scene<controls::HorizontalSlider> scene(200, 20, false);
    controls::Slider *slider=scene.slider;

    REQUIRE(slider->setValueFormat("%.1f"));
    scene.frame();
    scene.frame();
    const size_t track=scene.trackSlot();
    CHECK(scene.renderer.draws.empty());

    REQUIRE(slider->setValueFormat("%.2f"));
    scene.frame();
    CHECK(str(scene.renderer.drawn(track)) == "not drawn");

    scene.frame();
    CHECK(scene.renderer.draws.empty());
}

TEST_CASE("Slider track look: a vertical slider of fixed bounds draws its track in the new column")
{
    Scene<controls::VerticalSlider> scene(80, 200, true);
    controls::Slider *slider=scene.slider;
    slider->setRange(0, 10);

    scene.frame();
    scene.frame();
    const size_t track=scene.trackSlot();
    const gweni::Rect bounds=slider->getBounds();
    REQUIRE(str(bounds) == "0,0 80x200");

    auto checkTrack=[&]() {
        CHECK(str(slider->getBounds()) == str(bounds));
        CHECK(slider->getTrackBounds().w == bounds.w-controls::Slider::ValueTextGap
            -slider->getValueTextColumn());
        CHECK(str(scene.renderer.drawn(track))
            == str(verticalTrack(slider->getTrackBounds(), slider->getSliderBar()->getBounds())));
        scene.frame();
        CHECK(scene.renderer.draws.empty());
    };

    SUBCASE("a format set at run time")
    {
        REQUIRE(slider->setValueFormat("%.0f"));
        scene.frame();
        CHECK(slider->getValueTextColumn() > 0);
        checkTrack();
    }

    SUBCASE("a range that widens the column")
    {
        REQUIRE(slider->setValueFormat("%.0f"));
        scene.frame();
        scene.frame();
        const int column=slider->getValueTextColumn();
        slider->setRange(0, 10000);
        scene.frame();
        CHECK(slider->getValueTextColumn() > column);
        checkTrack();
    }

    SUBCASE("a format that widens the column")
    {
        REQUIRE(slider->setValueFormat("%.0f"));
        scene.frame();
        scene.frame();
        const int column=slider->getValueTextColumn();
        REQUIRE(slider->setValueFormat("%.2f"));
        scene.frame();
        CHECK(slider->getValueTextColumn() > column);
        checkTrack();
    }
}

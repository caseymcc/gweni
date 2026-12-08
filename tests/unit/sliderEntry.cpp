/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
// Pins Slider's typed entry and default marker: Ctrl+click and a double-click
// on the thumb or the track open the shared DragNumberTextBox on both axes,
// Return and a lost focus commit within the hard limits while Escape and text
// that is no number keep the value, opening and closing lay out in one pass
// without resizing siblings and reuse the box's ids, and setDefaultValue()
// draws one mapped slot that a drag leaves untouched and clearing gives back.
#include "headlessFixture.h"

#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/verticalSlider.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedControls.h>

#include <doctest/doctest.h>

#include <limits>

using namespace gweni;
using controls::EditPhase;

namespace
{
struct Recorder: test::StubRenderer
{
    std::map<size_t, Rect> rects;
    std::set<size_t> texts;
    void drawRoundedRect(size_t id, Rect rect, float, float, Color, Color, Color, int) override
    {
        rects[id]=rect;
    }
    void renderText(size_t id, const Font &, Point, int, const String &) override { texts.insert(id); }
};

struct Skin: test::StubSkin
{
    using StubSkin::StubSkin;
    std::unique_ptr<skin::Control> getControlRenderer(std::string name) override
    {
        if(name == "Slider") return std::make_unique<skin::textured::Slider>();
        if(name == "SliderBar") return std::make_unique<skin::textured::SliderBar>();
        if(name == "Text") return std::make_unique<skin::textured::Text>();
        if(name == "HorizontalSlider" || name == "VerticalSlider") return nullptr;
        return StubSkin::getControlRenderer(name);
    }
};

struct Edits: event::Handler
{
    std::vector<EditPhase> phases;
    std::vector<float> values;
    controls::Slider *slider=nullptr;
    void edited(event::Info info)
    {
        CHECK(info.control == slider);
        CHECK(info.controlCaller == slider);
        phases.push_back(EditPhase(info.integer));
        values.push_back(slider->getFloatValue());
    }
};

class Sibling: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Sibling, controls::Base) { setKeyboardInputEnabled(true); }
    void calculateSize(skin::Base *skin, Dim dim) override
    {
        ++entries;
        ParentClass::calculateSize(skin, dim);
    }
    void arrange(skin::Base *skin, Dim dim) override
    {
        ++entries;
        ParentClass::arrange(skin, dim);
    }
    int entries=0;
};

struct Scene
{
    explicit Scene(bool horizontal)
    {
        input::resetPointerState();
        platform::setTimeSource([]() { return now; });
        now+=100;
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 400);
        slider=horizontal?static_cast<controls::Slider *>(canvas->newChild<controls::HorizontalSlider>()):
            static_cast<controls::Slider *>(canvas->newChild<controls::VerticalSlider>());
        slider->setBounds(10, 10, horizontal?200:20, horizontal?30:200);
        slider->setRange(1, 100);
        slider->setHardRange(-100, 200);
        slider->setFloatValue(25);
        slider->setValueFormat("%.1f units");
        other=canvas->newChild<Sibling>();
        other->setBounds(400, 300, 100, 20);
        edits.slider=slider;
        slider->asValueEditor()->onEdit.add(&edits, &Edits::edited);
        frame();
    }
    ~Scene()
    {
        canvas->inputMouseButton(0, false);
        input::onKeyEvent(canvas, keys::Control, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }
    void frame()
    {
        renderer.rects.clear();
        renderer.texts.clear();
        canvas->updateCanvas();
        canvas->renderCanvas();
    }
    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        frame();
    }
    Point centre(controls::Base *control)
    {
        return control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));
    }
    void click(Point at, bool advance=true)
    {
        if(advance) now+=1;
        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        frame();
    }
    void open()
    {
        slider->beginEdit();
        frame();
        REQUIRE(slider->isEditing());
        REQUIRE(KeyboardFocus == slider->getEditBox());
    }
    inline static double now=1000;
    Recorder renderer;
    Skin skin{&renderer};
    controls::Canvas *canvas;
    controls::Slider *slider;
    Sibling *other;
    Edits edits;
};
}

TEST_CASE("Slider typed entry: Ctrl and double clicks on either part open the shared box on both axes")
{
    for(bool horizontal : {true, false})
    {
        Scene s(horizontal);
        auto *slider=s.slider;
        for(bool thumb : {true, false})
        {
            const Point at=thumb?s.centre(slider->getSliderBar()):slider->localPosToCanvas(Point(3, 3));
            const float before=slider->getFloatValue();
            input::onKeyEvent(s.canvas, keys::Control, true);
            s.click(at);
            input::onKeyEvent(s.canvas, keys::Control, false);
            REQUIRE(slider->isEditing());
            CHECK(slider->getEditBox()->getOwner() == slider);
            CHECK(slider->getFloatValue() == before);
            CHECK_FALSE(slider->getSliderBar()->isDepressed());
            CHECK(MouseFocus == nullptr);
            CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin});
            s.key(keys::Escape);
            CHECK(s.edits.phases.back() == EditPhase::Cancel);
            s.edits.phases.clear();

            // Dispatch the real double-click sequence, including its release.
            s.click(at);
            s.click(at, false);
            REQUIRE(slider->isEditing());
            CHECK_FALSE(slider->getSliderBar()->isDepressed());
            s.key(keys::Escape);
            s.edits.phases.clear();
        }
        slider->setDisabled(true);
        slider->onMouseDoubleClickLeft(0, 0);
        slider->beginEdit();
        CHECK_FALSE(slider->isEditing());
    }
}

TEST_CASE("Slider typed entry: commits hard values and focus loss while Escape and invalid text keep the value")
{
    for(bool horizontal : {true, false})
    {
        Scene s(horizontal);
        auto *slider=s.slider;
        s.open();
        auto *box=slider->getEditBox();
        // Its initial number is independent of the displayed units.
        CHECK(box->getText() == "25");
        box->setText("150", false);
        s.key(keys::Return);
        CHECK(slider->getFloatValue() == 150);
        CHECK(slider->getValueText() == "150.0 units");
        CHECK(slider->calculateValue() == doctest::Approx(1));
        CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Commit});
        CHECK(s.edits.values.front() == 25);
        CHECK(KeyboardFocus == slider);
        s.edits.phases.clear();
        s.open();
        box->setText("900", false);
        s.other->focus();
        s.frame();
        CHECK(slider->getFloatValue() == 200);
        CHECK(KeyboardFocus == s.other);
        CHECK_FALSE(slider->isEditing());
        CHECK(s.edits.phases.back() == EditPhase::Commit);

        s.edits.phases.clear();
        s.open();
        box->setText("-70", false);
        s.key(keys::Escape);
        CHECK(slider->getFloatValue() == 200);
        CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Cancel});

        s.open();
        box->setText("invalid", false);
        s.key(keys::Return);
        CHECK(slider->getFloatValue() == 200);
        slider->setFloatValue(25.12345f);
        const float unrounded=slider->getFloatValue();
        s.open();
        s.key(keys::Return);
        CHECK(slider->getFloatValue() == unrounded);
        s.open();
        box->setText("50", false);
        slider->setDisabled(true);
        s.frame();
        CHECK_FALSE(slider->isEditing());
        CHECK(slider->getFloatValue() == unrounded);
        CHECK(s.edits.phases.back() == EditPhase::Cancel);
        slider->setDisabled(false);
        s.open();
        box->setText("75", false);
        slider->setHidden(true);
        s.frame();
        CHECK_FALSE(slider->isEditing());
        CHECK(slider->getFloatValue() == 75);
        CHECK(s.edits.phases.back() == EditPhase::Commit);
        slider->setHidden(false);
        s.frame();
        s.edits.phases.clear();
        slider->focus();
        auto *bar=slider->getSliderBar();
        bar->onMouseClickLeft(0, 0, true);
        bar->onMouseMoved(15, 15, 15, 15);
        const float dragged=slider->getFloatValue();
        s.open();
        CHECK(s.edits.phases == std::vector<EditPhase>{
            EditPhase::Begin, EditPhase::Update, EditPhase::Commit, EditPhase::Begin});
        CHECK_FALSE(bar->isDepressed());
        CHECK(MouseFocus == nullptr);
        s.key(keys::Escape);
        CHECK(slider->getFloatValue() == dragged);
    }
}

TEST_CASE("Slider typed entry: owner layout converges once without resizing siblings and reuses its ids")
{
    for(bool horizontal : {true, false})
    {
        const auto baseline=test::IdBankCounts::now();
        {
            Scene s(horizontal);
            const Rect bounds=s.slider->getBounds();
            const Rect sibling=s.other->getBounds();
            s.other->entries=0;
            s.open();
            CHECK(s.canvas->getLayoutStats().passes == 1);
            CHECK_FALSE(s.canvas->getLayoutStats().renderLayout);
            CHECK(s.canvas->getLayoutStats().requests == 0);
            CHECK((s.slider->getBounds() == bounds));
            CHECK((s.other->getBounds() == sibling));
            CHECK(s.other->entries == 0);
            auto *box=s.slider->getEditBox();
            CHECK(box->getWidth() == s.slider->getWidth());
            CHECK(box->getY() >= 0);
            CHECK(box->getY()+box->getHeight() <= s.slider->getHeight());
            const auto first=test::IdBankCounts::now();
            s.key(keys::Escape);
            CHECK(s.canvas->getLayoutStats().passes == 1);
            CHECK_FALSE(s.canvas->getLayoutStats().renderLayout);
            s.open();
            CHECK(s.slider->getEditBox() == box);
            CHECK(test::IdBankCounts::now().primitives == first.primitives);
            CHECK(test::IdBankCounts::now().texts == first.texts);
            s.key(keys::Escape);
            s.frame();
            CHECK(s.renderer.rects.empty());
            CHECK(s.renderer.texts.empty());
            CHECK(s.canvas->getLayoutStats().passes == 0);
            CHECK(s.other->entries == 0);
        }
        CHECK(test::IdBankCounts::now().livePrimitives() == baseline.livePrimitives());
        CHECK(test::IdBankCounts::now().liveTexts() == baseline.liveTexts());
    }
}

TEST_CASE("Slider default marker: one mapped slot stays untouched during a drag and returns on clearing")
{
    for(bool horizontal : {true, false})
    {
        Scene s(horizontal);
        auto *slider=s.slider;
        const auto track=slider->getSkinControl()->getPrimitives()[0];
        const auto baseline=test::IdBankCounts::now();
        slider->setDefaultValue(10);
        slider->setRange(1, 100);
        REQUIRE(slider->setScale(controls::Slider::Scale::Log));
        s.frame();
        auto ids=slider->getSkinControl()->getPrimitives();
        REQUIRE(ids.size() == 2);
        CHECK(ids[0] == track);
        CHECK(test::IdBankCounts::now().livePrimitives() == baseline.livePrimitives()+1);
        const size_t marker=ids[1];
        const auto bar=slider->getSliderBar()->getBounds();
        const auto r=slider->getTrackBounds();
        const int span=horizontal?r.w-bar.w:r.h-bar.h;
        const int expected=controls::Slider::thumbOffset(span, 0.5f);
        const auto tick=s.renderer.rects.at(marker);
        const auto origin=slider->localPosToCanvas();
        CHECK((horizontal?tick.x-origin.x+1-bar.w/2:tick.y-origin.y+1-bar.h/2) == expected);
        CHECK((horizontal?tick.w:tick.h) == 2);
        CHECK((horizontal?tick.h:tick.w) == skin::textured::Slider::TickLength);

        s.frame();
        CHECK(s.renderer.rects.empty());
        CHECK(s.renderer.texts.empty());
        slider->focus();
        slider->getSliderBar()->onMouseClickLeft(0, 0, true);
        s.frame();
        slider->getSliderBar()->onMouseMoved(40, 40, 40, 40);
        s.frame();
        const auto thumbId=slider->getSliderBar()->getSkinControl()->getPrimitives()[0];
        CHECK(s.renderer.rects.size() == 1);
        CHECK(s.renderer.rects.count(thumbId) == 1);
        CHECK(s.renderer.rects.count(marker) == 0);
        CHECK_FALSE(s.renderer.texts.empty());
        s.key(keys::Escape);
        CHECK(slider->getFloatValue() == 25);
        slider->setDefaultValue(200);
        s.frame();
        const auto end=s.renderer.rects.at(marker);
        CHECK((horizontal?end.x-origin.x+1-bar.w/2:end.y-origin.y+1-bar.h/2) == (horizontal?span:0));
        slider->setDefaultValue(std::numeric_limits<float>::quiet_NaN());
        CHECK(slider->getDefaultValue() == 200);
        slider->setClampToNotches(true);
        slider->setNotchCount(4);
        s.frame();
        CHECK(slider->getSkinControl()->getPrimitives().size() == 1+5+1);
        slider->clearDefaultValue();
        s.frame();
        CHECK(slider->getSkinControl()->getPrimitives().size() == 1+5);
        slider->setClampToNotches(false);
        s.frame();
        CHECK(slider->getSkinControl()->getPrimitives() == std::vector<size_t>{track});
        CHECK(test::IdBankCounts::now().livePrimitives() == baseline.livePrimitives());
    }
}

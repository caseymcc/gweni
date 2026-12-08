/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
// Pins DragNumber's soft and hard limits (a scrub stays inside the soft
// range, typing reaches the hard one, at double precision) and its log scale,
// and PropertySlider: the range, scale, format and units shared by its Slider
// and DragNumber with silent setters, one onEdit lifecycle naming its part
// (Escape cancelling back to the shared value), a paste through its own
// editor firing onValueChanged once, owner-placed parts and typed entry
// laying out locally, and a drag frame writing the thumb's slot and the
// field's glyphs alone.
#include "headlessFixture.h"

#include <gweni/controls/propertySlider.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <limits>

using namespace gweni;
using controls::EditPhase;
using controls::SliderScale;

namespace
{
struct Recorder: test::StubRenderer
{
    std::set<size_t> rects, texts;
    void drawRoundedRect(size_t id, Rect, float, float, Color, Color, Color, int) override { rects.insert(id); }
    void renderText(size_t id, const Font &, Point, int, const String &) override { texts.insert(id); }
};

class Sibling: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Sibling, controls::Base) { setKeyboardInputEnabled(true); }
    GWENI_DRAWS_NOTHING
    void calculateSize(skin::Base *skin, Dim dim) override { ++entries; ParentClass::calculateSize(skin, dim); }
    void arrange(skin::Base *skin, Dim dim) override { ++entries; ParentClass::arrange(skin, dim); }
    int entries=0;
};

struct Edits: event::Handler
{
    controls::PropertySlider *row=nullptr;
    int changes=0;
    std::vector<EditPhase> phases;
    std::vector<controls::Base *> parts;
    std::vector<float> values;
    void changed(event::Info) { ++changes; }
    void edited(event::Info info)
    {
        CHECK(info.controlCaller == row);
        phases.push_back(EditPhase(info.integer));
        parts.push_back(info.control);
        values.push_back(row->getFloatValue());
    }
    void clear() { phases.clear(); parts.clear(); values.clear(); changes=0; }
};

struct Scene
{
    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([]() { return 5000.0; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(700, 400);
        sibling=canvas->newChild<Sibling>();
        sibling->setBounds(500, 300, 100, 20);
    }
    ~Scene()
    {
        MouseFocus=nullptr;
        KeyboardFocus=nullptr;
        HoveredControl=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }
    controls::PropertySlider *property()
    {
        auto *row=canvas->newChild<controls::PropertySlider>();
        row->setBounds(10, 10, 360, 24);
        edits.row=row;
        row->onValueChanged.add(&edits, &Edits::changed);
        row->asValueEditor()->onEdit.add(&edits, &Edits::edited);
        return row;
    }
    controls::DragNumber *field()
    {
        auto *field=canvas->newChild<controls::DragNumber>();
        field->setBounds(10, 100, 100, 24);
        return field;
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
    Recorder renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas;
    Sibling *sibling;
    Edits edits;
};
}

TEST_CASE("DragNumber property limits: scrubs stay soft and typing reaches hard limits at double precision")
{
    Scene s;
    auto *field=s.field();
    CHECK_FALSE(field->hasRange());
    field->setRange(-10, 10);
    field->setHardRange(-100, 100);
    field->setNumber(30.1234567890123);
    CHECK(field->getNumber() == 30.1234567890123);
    field->setRange(-5, 5);
    CHECK(field->getNumber() == 30.1234567890123);
    field->setRange(-200, 5);
    CHECK(field->getMin() == -5);
    field->setHardRange(-2, 2);
    CHECK(field->getHardMin() == -100);
    field->setRange(std::numeric_limits<double>::quiet_NaN(), 5);
    CHECK(field->getMin() == -5);
    s.frame();
    field->focus();
    field->onMouseClickLeft(0, 0, true);
    field->onMouseMoved(10, 0, 10, 0);
    CHECK(field->getNumber() == 5);
    field->onMouseMoved(9, 0, -1, 0);
    CHECK(field->getNumber() == doctest::Approx(4.9));
    s.key(keys::Escape);
    CHECK(field->getNumber() == 30.1234567890123);
    field->beginEdit();
    field->getEditBox()->setText("80", false);
    s.key(keys::Return);
    CHECK(field->getNumber() == 80);
    field->beginEdit();
    field->getEditBox()->setText("800", false);
    s.key(keys::Return);
    CHECK(field->getNumber() == 100);
    field->onKeyDown(true);
    CHECK(field->getNumber() == 5);
    field->clearHardRange();
    CHECK(field->getNumber() == 5);
    CHECK_FALSE(field->hasHardRange());
    field->clearRange();
    field->setHardRange(200, -200);
    field->setNumber(300);
    CHECK(field->getNumber() == 200);
    field->clearRange();
    CHECK(field->getHardMax() == 200);
    field->clearHardRange();
    field->setNumber(1e100);
    CHECK(field->getNumber() == 1e100);
    field->setRange(0.5, 2.5);
    field->setHardRange(-10, 10);
    field->setInteger(true);
    field->setNumber(1);
    field->onMouseClickLeft(0, 0, true);
    field->onMouseMoved(10, 0, 10, 0);
    CHECK(field->getNumber() == 2);
    field->onMouseClickLeft(10, 0, false);
    field->setNumber(1);
    field->onKeyUp(true);
    field->onKeyUp(true);
    CHECK(field->getNumber() == 2);
    field->beginEdit();
    field->getEditBox()->setText("8", false);
    s.key(keys::Return);
    CHECK(field->getNumber() == 8);
}

TEST_CASE("DragNumber property scale: logarithmic scrubs and key steps use the shared double mapping")
{
    controls::internal::NumberMapping mapping;
    REQUIRE(mapping.setRange(1, 1e12));
    CHECK(mapping.valueForPosition(0.5) == doctest::Approx(5e11+0.5));
    REQUIRE(mapping.setScale(SliderScale::Log));
    CHECK(mapping.valueForPosition(0.5) == doctest::Approx(1e6));
    for(int i=0; i<=100; ++i)
        CHECK(mapping.positionForValue(mapping.valueForPosition(i/100.0))
            == doctest::Approx(i/100.0).epsilon(1e-12));

    Scene s;
    auto *field=s.field();
    CHECK_FALSE(field->setScale(SliderScale::Log));
    field->setRange(1, 10000);
    field->setHardRange(-100, 20000);
    REQUIRE(field->setScale(SliderScale::Log));
    field->setNumber(100);
    s.frame();
    field->onMouseClickLeft(0, 0, true);
    field->onMouseMoved(25, 0, 25, 0);
    CHECK(field->getNumber() == doctest::Approx(1000));
    field->onMouseMoved(0, 0, -25, 0);
    CHECK(field->getNumber() == doctest::Approx(100));
    field->onMouseClickLeft(0, 0, false);
    field->onKeyRight(true);
    CHECK(field->getNumber() == doctest::Approx(100*std::pow(10000, 0.01)));
    field->setRange(-1, 10000);
    CHECK(field->getMin() == 1);
    field->setNumber(-50);
    CHECK(field->getNumber() == -50);
    field->beginEdit();
    field->getEditBox()->setText("15000", false);
    s.key(keys::Return);
    CHECK(field->getNumber() == 15000);
    field->clearHardRange();
    CHECK(field->getNumber() == 10000);
    field->clearRange();
    CHECK(field->getScale() == SliderScale::Linear);
}

TEST_CASE("PropertySlider configuration: shared limits scale format and literal units stay synchronized with silent setters")
{
    Scene s;
    auto *row=s.property();
    row->setRange(1, 10000);
    row->setHardRange(-100, 20000);
    REQUIRE(row->setScale(SliderScale::Log));
    CHECK(row->setFormat("%.1f"));
    row->setUnits("m/s %");
    row->setDefaultValue(100);
    row->setFloatValue(15000);
    s.frame();
    CHECK(row->getFloatValue() == 15000);
    CHECK(row->getField()->getNumber() == 15000);
    CHECK(row->getSlider()->getFloatValue() == 15000);
    CHECK(row->getField()->getText() == "15000.0 m/s %");
    CHECK(row->getField()->getScale() == SliderScale::Log);
    CHECK(row->getSlider()->getValueTextControl() == nullptr);
    CHECK(row->getSlider()->calculateValue() == 1);
    CHECK(row->getSlider()->getSkinControl()->getPrimitives().size() == 2);
    CHECK_FALSE(row->setFormat("%s"));
    CHECK(row->getFormat() == "%.1f");
    row->setFloatValue(99999);
    CHECK(row->getFloatValue() == 20000);
    row->setRange(-1, 100);
    CHECK(row->getMin() == 1);
    CHECK(row->getMax() == 10000);
    row->setHardRange(-1, 20);
    CHECK(row->getHardMax() == 20000);
    row->setRange(10, 1000);
    CHECK(row->getFloatValue() == 20000);
    CHECK(row->getField()->getMax() == 1000);
    row->clearHardRange();
    CHECK(row->getFloatValue() == 1000);
    CHECK(row->getField()->getNumber() == 1000);
    CHECK_FALSE(row->getField()->hasHardRange());
    REQUIRE(row->asValueEditor()->setValueText("250"));
    CHECK(row->getFloatValue() == 250);
    CHECK(row->getField()->getNumber() == 250);
    row->clearDefaultValue();
    row->setUnits("");
    CHECK(row->setFormat(""));
    CHECK(row->getField()->getText() == "250.000");
    CHECK(s.edits.changes == 0);
    CHECK(s.edits.phases.empty());
}

TEST_CASE("PropertySlider lifecycle: both parts forward one edit with their part and cancel back to the shared value")
{
    Scene s;
    auto *row=s.property();
    row->setRange(0, 100);
    row->setHardRange(-100, 200);
    row->setFloatValue(25);
    s.frame();
    auto *slider=row->getSlider();
    auto *field=row->getField();
    auto *bar=slider->getSliderBar();
    slider->focus();
    bar->onMouseClickLeft(0, 0, true);
    bar->onMouseMoved(20, 0, 20, 0);
    s.frame();
    CHECK(row->getFloatValue() == slider->getFloatValue());
    CHECK(field->getNumber() == row->getFloatValue());
    s.key(keys::Escape);
    CHECK(row->getFloatValue() == 25);
    CHECK(field->getNumber() == 25);
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Cancel});
    CHECK(s.edits.parts == std::vector<controls::Base *>{slider, slider, slider});
    CHECK(s.edits.values.front() == 25);
    s.edits.clear();
    field->focus();
    field->onMouseClickLeft(0, 0, true);
    field->onMouseMoved(20, 0, 20, 0);
    field->onMouseClickLeft(20, 0, false);
    CHECK(row->getFloatValue() == doctest::Approx(27));
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Commit});
    CHECK(s.edits.parts == std::vector<controls::Base *>{field, field, field});
    s.edits.clear();
    field->onKeyUp(true);
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Commit});
    s.edits.clear();
    field->beginEdit();
    s.frame();
    field->getEditBox()->setText("150", false);
    s.key(keys::Return);
    CHECK(row->getFloatValue() == 150);
    CHECK(field->getNumber() == 150);
    CHECK(slider->calculateValue() == 1);
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Commit});
    s.edits.clear();
    slider->beginEdit();
    s.frame();
    slider->getEditBox()->setText("60", false);
    s.key(keys::Escape);
    CHECK(row->getFloatValue() == 150);
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Cancel});
    CHECK(s.edits.parts == std::vector<controls::Base *>{slider, slider});
    s.edits.clear();
    field->beginEdit();
    s.frame();
    field->getEditBox()->setText("250", false);
    s.sibling->focus();
    s.frame();
    CHECK(row->getFloatValue() == 200);
    CHECK(slider->getFloatValue() == 200);
    CHECK(s.edits.changes == 1);
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Commit});
}

TEST_CASE("PropertySlider paste: its own editor fires onValueChanged once and setValueText none")
{
    Scene s;
    auto *row=s.property();
    row->setRange(0, 100);
    row->setFloatValue(25);
    s.frame();
    platform::setClipboardText("42");
    row->asValueEditor()->pasteValue();
    CHECK(row->getFloatValue() == 42);
    CHECK(row->getField()->getNumber() == 42);
    CHECK(s.edits.changes == 1);
    CHECK(s.edits.phases == std::vector<EditPhase>{EditPhase::Begin, EditPhase::Update, EditPhase::Commit});
    s.edits.clear();
    // the value already shown changes nothing and fires nothing
    row->asValueEditor()->pasteValue();
    CHECK(s.edits.changes == 0);
    CHECK(s.edits.phases.empty());
    // the app's text is no user change
    CHECK(row->asValueEditor()->setValueText("60"));
    CHECK(row->getFloatValue() == doctest::Approx(60));
    CHECK(s.edits.changes == 0);
    CHECK(s.edits.phases.empty());
    platform::setClipboardText("");
}

TEST_CASE("PropertySlider layout and cost: owner parts and typed entry stay local and drag frames write only thumb and field glyphs")
{
    const auto baseline=test::IdBankCounts::now();
    {
        Scene s;
        auto *row=s.property();
        row->setRange(1, 10000);
        row->setHardRange(-100, 20000);
        row->setScale(SliderScale::Log);
        row->setFormat("%.1f");
        row->setUnits("Hz");
        row->setDefaultValue(100);
        row->setFloatValue(100);
        s.frame();
        auto *slider=row->getSlider();
        auto *field=row->getField();
        CHECK(slider->getWidth()+controls::PropertySlider::Gap+field->getWidth() == row->getWidth());
        CHECK(field->getX() == slider->getWidth()+controls::PropertySlider::Gap);
        const int column=field->getWidth();
        const auto thumb=slider->getSliderBar()->getSkinControl()->getPrimitives()[0];
        const auto glyph=field->getTextControl()->getSkinControl()->getPrimitives()[0];
        s.sibling->entries=0;
        for(bool track : {true, false})
        {
            if(track) slider->beginEdit(); else field->beginEdit();
            s.frame();
            CHECK(s.canvas->getLayoutStats().passes == 1);
            CHECK_FALSE(s.canvas->getLayoutStats().renderLayout);
            CHECK(s.sibling->entries == 0);
            CHECK(field->getWidth() == column);
            s.key(keys::Escape);
            CHECK(s.canvas->getLayoutStats().passes == 1);
        }
        slider->focus();
        auto *bar=slider->getSliderBar();
        bar->onMouseClickLeft(0, 0, true);
        s.frame();
        bar->onMouseMoved(10, 0, 10, 0);
        s.frame();
        CHECK(s.renderer.rects == std::set<size_t>{thumb});
        CHECK(s.renderer.texts == std::set<size_t>{glyph});
        CHECK(field->getWidth() == column);
        s.key(keys::Escape);
        field->focus();
        field->onMouseClickLeft(0, 0, true);
        s.frame();
        field->onMouseMoved(5, 0, 5, 0);
        s.frame();
        CHECK(s.renderer.rects == std::set<size_t>{thumb});
        CHECK(s.renderer.texts == std::set<size_t>{glyph});
        field->onMouseClickLeft(5, 0, false);
        s.frame();
        s.frame();
        CHECK(s.renderer.rects.empty());
        CHECK(s.renderer.texts.empty());
        CHECK(s.canvas->getLayoutStats().passes == 0);
        CHECK(s.sibling->entries == 0);
    }
    CHECK(test::IdBankCounts::now().livePrimitives() == baseline.livePrimitives());
    CHECK(test::IdBankCounts::now().liveTexts() == baseline.liveTexts());
}

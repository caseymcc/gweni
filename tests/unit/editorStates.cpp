/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The value editors' states (controls::ValueEditor::setMixed, setReadOnly,
 *  setInherited; docs/architecture.md -> "Editor states"), on a real Canvas
 *  with the real (un-init()'d) textured skin on a StubRenderer, driven through
 *  the canvas's mouse, keys and typing.
 *
 *  ValueEditor itself: each setter changes its flag, calls the editor's state
 *  handler once per change (none for the same state again) and fires no
 *  onEdit; valueText() is empty while mixed and copyValue() copies nothing;
 *  a read-only editor takes no paste.
 *
 *  Mixed, per editor (DragNumber, Knob, HorizontalSlider, VectorField):
 *  it shows ValueEditor::MixedText and an app's set meanwhile keeps it,
 *  setting the value beneath; a drag starts from that value, clears mixed
 *  and is one Begin, Update(s), Commit (an Update even when the value
 *  stays); Escape cancelling the drag puts the mixed state back with the
 *  value; a key step clears it as one discrete edit, at the range's end too;
 *  typed entry opens empty, committed untouched keeps it mixed and the value
 *  beneath, and a typed number clears it; a paste clears it, the value
 *  beneath pasted again included. The Knob draws no value arc while mixed and
 *  draws it again once cleared; the Slider's thumb is hidden and its typed
 *  entry opens empty. A PropertySlider is mixed on both parts, a key step
 *  or a drag of either clears the row's, and the field's typed entry
 *  committed untouched leaves it mixed; read-only and inherited reach both
 *  parts; the value beneath typed into either part's entry is one edit with
 *  its Update, as a ColorEdit's field typed to the colour beneath is. A VectorField
 *  is mixed as a whole when every component is: the row's setMixed sets
 *  every component, a component's own edit clears that one alone, a row's
 *  paste clears them all, a component added to a mixed row is mixed, and
 *  the row's setMixed(false) clears the components with only some mixed.
 *
 *  A mixed CheckBox draws a dash in place of its tick (a second rounded
 *  rect, the tick an icon) whatever it holds beneath, and a click checks it
 *  and clears mixed, one Begin, Update, Commit, also when it was checked
 *  beneath; a CheckBoxWithLabel's row and box are mixed together, a click on
 *  the label clearing both. A mixed Switch's thumb goes to the track's centre
 *  on the off look, setOn() beneath moving no thumb, and a click turns it on
 *  and clears mixed, one edit, the thumb at its end once the slide is over;
 *  the app's clear puts the thumb back at the state's end.
 *
 *  A mixed TextBox shows no text and the dash as its hint, focused too, the
 *  app's setText going beneath (clearing the undo history when it changes
 *  the text, as unmixed) and its own hint back once cleared; the app's
 *  clear shows the text beneath, typing clears it keeping what was typed
 *  (Begin, Update, Commit with Return), and Escape cancelling that edit makes
 *  it mixed again with the text beneath kept; a paste into it fires
 *  onTextChanged once, as unmixed, the text beneath pasted included. A mixed PasswordTextBox shows no mask, the
 *  app's set going beneath, and its clear shows the set's mask, never the
 *  password in plain text. A mixed NumericUpDown's value
 *  is the one beneath and a key step starts from it. A mixed ComboBox shows
 *  the dash, selectItem() moving the selection beneath, and Down from the
 *  last item gives it that item, one edit; a mixed SearchComboBox shows the
 *  dash, Down picks the next option from the one beneath, and a multi-select
 *  box hides its chips. A mixed free-text SearchComboBox (single and
 *  multi-select) takes its field's dash for no typed text: Return and a focus
 *  pass commit nothing, and Escape is left to its parents; typed text it takes
 *  clears mixed in one Begin, Update, Commit: a custom value (the Add row,
 *  Return, a focus pass), shown, and the label of the option beneath. A mixed ColorEdit has a neutral swatch (its tooltip
 *  the dash) and dashed fields, typing in a field clears every part, a drag
 *  in its picker Escape cancels makes it mixed again, and a
 *  disabled ColorEdit disables its swatch, labels and fields and opens no
 *  picker (#724).
 *
 *  Read-only, per editor (DragNumber, Knob, HorizontalSlider, RangeSlider,
 *  VectorField, TextBox, NumericUpDown, DateEdit, TimeEdit, CheckBox,
 *  CheckBoxWithLabel, Switch, SegmentedButtons, ComboBox, SearchComboBox,
 *  ColorEdit, HSVColorPicker, ColorPicker, GradientEditor, CurveEditor): a
 *  click, a drag, a double-click, the arrow, page, Home, End, Space, Delete
 *  and Backspace keys, typing with Return and a paste change nothing and fire
 *  no onEdit, a press still focuses it (or its part) and Ctrl+C copies its
 *  value; writable again, the same attempts edit it. A composite's
 *  read-only reaches its parts; a TextBox's is setEditable(false), and a
 *  DateEdit's too, typed text not yet read reverted and the value's edit
 *  cancelled as it is set; an open ComboBox list or ColorEdit picker closes; a
 *  DragNumber's drag in progress ends keeping its value and its cursor is
 *  the arrow while read-only (a Slider's, Knob's, RangeSlider's and an
 *  HSVColorPicker's box's and hue strip's drag ends committed too, Escape
 *  after it putting nothing back); a read-only Slider's Ctrl+click opens no typed
 *  entry.
 *
 *  Inherited, per editor family: the text of a DragNumber (a VectorField's
 *  components with it), a Knob's and a Slider's value text, a RangeSlider's
 *  texts, a ComboBox and a SearchComboBox (its field too), the TextBox family
 *  (NumericUpDown, DateEdit, TimeEdit, a ColorEdit's fields, a GradientEditor's
 *  and a CurveEditor's fields through their parts) is its family's
 *  <Family>InheritedText colour, and cleared it is the colour it had; a
 *  CheckBox's tick (and a CheckBoxWithLabel's) is CheckInherited's colour, a
 *  Switch's on track SwitchInherited's and a selected segment at rest
 *  SegmentInherited's, each its own look again once cleared. Setting or
 *  clearing it lays nothing out and edits nothing (no onEdit).
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/chip.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/colorControls.h>
#include <gweni/controls/colorPicker.h>
#include <gweni/controls/curveEditor.h>
#include <gweni/controls/dateEdit.h>
#include <gweni/controls/gradientEditor.h>
#include <gweni/controls/hsvColorPicker.h>
#include <gweni/controls/rangeSlider.h>
#include <gweni/controls/segmentedButtons.h>
#include <gweni/controls/timeEdit.h>
#include <gweni/curve.h>
#include <gweni/date.h>
#include <gweni/controls/comboBox.h>
#include <gweni/controls/menuItem.h>
#include <gweni/controls/numericUpDown.h>
#include <gweni/controls/propertySlider.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/knob.h>
#include <gweni/controls/switch.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/vectorField.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/inputEvent.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <doctest/doctest.h>

#include <cmath>
#include <functional>
#include <map>
#include <vector>

using namespace gweni;
using controls::Base;
using controls::DragNumber;
using controls::EditPhase;
using controls::ValueEditor;

namespace
{

//! The StubRenderer, recording the fill of each rounded rect and the colour
//! of each icon by primitive id (the inherited surfaces' checks).
struct RecordingRenderer: public test::StubRenderer
{
    using test::StubRenderer::drawRoundedRect;

    std::map<size_t, Color> fills;
    std::map<size_t, Color> icons;

    void drawRoundedRect(size_t primitiveId, Rect rect, float radius, float border, Color fillTop,
        Color fillBottom, Color borderColor, int zIndex) override
    {
        fills[primitiveId]=fillTop;
        test::StubRenderer::drawRoundedRect(primitiveId, rect, radius, border, fillTop, fillBottom,
            borderColor, zIndex);
    }
    void drawIcon(size_t primitiveId, Rect rect, int kind, int direction, Color color, int zIndex) override
    {
        icons[primitiveId]=color;
        test::StubRenderer::drawIcon(primitiveId, rect, kind, direction, color, zIndex);
    }
};

struct Scene
{
    RecordingRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::Button *other=nullptr;

    static double &clock()
    {
        static double now=9000.0;
        return now;
    }

    Scene()
    {
        input::resetPointerState();
        clock()+=100.0;
        platform::setTimeSource([]() { return clock(); });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(800, 600);
        other=canvas->newChild<controls::Button>("other");
        other->setBounds(700, 560, 60, 20);
        platform::setClipboardText("");
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        canvas->inputMouseButton(0, false);
        for(int key : {keys::Shift, keys::Alt, keys::Control})
            input::onKeyEvent(canvas, key, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    static Point centreOf(Base *control)
    {
        const Point at=control->localPosToCanvas();

        return Point(at.x+control->getWidth()/2, at.y+control->getHeight()/2);
    }

    void move(Point to) { canvas->inputMouseMoved(to.x, to.y, 0, 0); }

    void press(Point at)
    {
        clock()+=1.0;
        move(at);
        canvas->inputMouseButton(0, true);
        frame();
    }

    void release()
    {
        canvas->inputMouseButton(0, false);
        frame();
    }

    //! A press at \p from, \p steps moves of \p step, and the release.
    void drag(Point from, Point step, int steps, bool escape=false)
    {
        press(from);
        for(int i=1; i <= steps; ++i)
        {
            move(Point(from.x+step.x*i, from.y+step.y*i));
            frame();
        }
        if(escape)
            key(keys::Escape);
        release();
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
        frame();
    }

    void ctrl(char letter)
    {
        input::onKeyEvent(canvas, keys::Control, true);
        canvas->inputCharacter(static_cast<UnicodeChar>(letter));
        input::onKeyEvent(canvas, keys::Control, false);
        frame();
    }

    void paste(const char *text)
    {
        platform::setClipboardText(text);
        ctrl('v');
    }
};

struct Recorder: public event::Handler
{
    std::vector<EditPhase> phases;
    std::vector<Base *> parts;

    void edited(event::Info info)
    {
        phases.push_back(static_cast<EditPhase>(info.integer));
        parts.push_back(info.control);
    }
};

struct Counter: public event::Handler
{
    int count=0;
    void changed(event::Info) { ++count; }
};

String phasesText(const std::vector<EditPhase> &phases)
{
    static const char *const names[]={"Begin", "Update", "Commit", "Cancel"};
    String text;

    for(EditPhase phase : phases)
    {
        if(!text.empty())
            text+=" ";
        // a run of Updates is one: a drag's count of changes is geometry's
        if(phase == EditPhase::Update && text.size() >= 7 && text.compare(text.size()-7, 6, "Update") == 0)
        {
            text.pop_back();
            continue;
        }
        text+=names[static_cast<size_t>(phase)];
    }
    return text.empty()?String("(none)"):text;
}

const String Dash(ValueEditor::MixedText);

}//namespace

TEST_CASE("Editor states: the setters change the flags, tell the handler once per change and fire no onEdit")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    ValueEditor *edits=field->asValueEditor();
    Recorder recorder;

    edits->onEdit.add(&recorder, &Recorder::edited);
    CHECK_FALSE(edits->isMixed());
    CHECK_FALSE(edits->isReadOnly());
    CHECK_FALSE(edits->isInherited());

    // a handler of its own: DragNumber's is replaced for this case alone
    std::vector<ValueEditor::State> told;

    edits->setStateHandler([&told](ValueEditor::State state) { told.push_back(state); });
    edits->setMixed(true);
    edits->setMixed(true);
    edits->setReadOnly(true);
    edits->setReadOnly(true);
    edits->setInherited(true);
    edits->setInherited(false);
    edits->setReadOnly(false);
    edits->setMixed(false);
    CHECK(told == std::vector<ValueEditor::State>{ValueEditor::State::Mixed, ValueEditor::State::ReadOnly,
        ValueEditor::State::Inherited, ValueEditor::State::Inherited, ValueEditor::State::ReadOnly,
        ValueEditor::State::Mixed});
    CHECK(phasesText(recorder.phases) == "(none)");
}

TEST_CASE("Editor states: mixed, valueText() is empty and Ctrl+C copies nothing, and read-only takes no paste")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    ValueEditor *edits=field->asValueEditor();
    Recorder recorder;

    field->setPos(20, 20);
    field->setNumber(4, false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    field->focus();
    scene.frame();

    edits->setMixed(true);
    CHECK(edits->valueText().empty());
    platform::setClipboardText("kept");
    scene.ctrl('c');
    CHECK(platform::getClipboardText() == "kept");
    edits->setMixed(false);
    CHECK(edits->valueText() == "4");
    scene.ctrl('c');
    CHECK(platform::getClipboardText() == "4");

    edits->setReadOnly(true);
    scene.paste("9");
    CHECK(field->getNumber() == 4.0);
    CHECK(phasesText(recorder.phases) == "(none)");
    edits->setReadOnly(false);
    scene.paste("9");
    CHECK(field->getNumber() == 9.0);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed DragNumber shows the dash, keeps an app's set beneath it and takes a drag from there")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    ValueEditor *edits=field->asValueEditor();
    Recorder recorder;
    Counter changes;

    field->setPos(20, 20);
    field->setRange(0, 100);
    field->setInteger(true);
    field->setNumber(10, false);
    field->onValueChanged.add(&changes, &Counter::changed);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    REQUIRE(field->getText() == "10");

    edits->setMixed(true);
    CHECK(field->getText() == Dash);
    // the app's set is the value beneath: it does not show
    field->setNumber(20);
    CHECK(changes.count == 1);
    CHECK(field->getNumber() == 20.0);
    CHECK(field->getText() == Dash);
    CHECK(edits->isMixed());
    scene.frame();

    // a drag starts from it and clears mixed, in the drag's own lifecycle
    const Point at=Scene::centreOf(field);

    scene.drag(at, Point(1, 0), 3);
    CHECK_FALSE(edits->isMixed());
    CHECK(field->getNumber() == 23.0);
    CHECK(field->getText() == "23");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // Escape puts the mixed state back with the value
    recorder.phases.clear();
    edits->setMixed(true);
    scene.frame();
    scene.drag(at, Point(1, 0), 3, true);
    CHECK(edits->isMixed());
    CHECK(field->getNumber() == 23.0);
    CHECK(field->getText() == Dash);
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");

    // a press with no motion is no edit and keeps it
    recorder.phases.clear();
    scene.press(at);
    scene.release();
    CHECK(edits->isMixed());
    CHECK(phasesText(recorder.phases) == "(none)");
}

TEST_CASE("Editor states: a mixed DragNumber's key step, typed entry and paste clear it, each one edit")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    ValueEditor *edits=field->asValueEditor();
    Recorder recorder;

    field->setPos(20, 20);
    field->setRange(0, 100);
    field->setInteger(true);
    field->setNumber(100, false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    field->focus();
    scene.frame();

    // a key step at the range's end: the value stays, the dash goes
    edits->setMixed(true);
    scene.key(keys::Up);
    CHECK_FALSE(edits->isMixed());
    CHECK(field->getNumber() == 100.0);
    CHECK(field->getText() == "100");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // typed entry opens empty; untouched, it keeps the field mixed
    recorder.phases.clear();
    edits->setMixed(true);
    field->beginEdit();
    scene.frame();
    REQUIRE(field->isEditing());
    CHECK(field->getEditBox()->getText().empty());
    scene.key(keys::Return);
    CHECK(edits->isMixed());
    CHECK(field->getNumber() == 100.0);
    CHECK(phasesText(recorder.phases) == "Begin Commit");

    // a typed number clears it, the value beneath typed again included
    recorder.phases.clear();
    field->beginEdit();
    scene.frame();
    scene.type("100");
    scene.key(keys::Return);
    CHECK_FALSE(edits->isMixed());
    CHECK(field->getText() == "100");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // a paste of the value beneath shows it: a change, one edit
    recorder.phases.clear();
    edits->setMixed(true);
    field->focus();
    scene.frame();
    scene.paste("100");
    CHECK_FALSE(edits->isMixed());
    CHECK(field->getText() == "100");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    // text that is no number keeps it mixed
    recorder.phases.clear();
    edits->setMixed(true);
    scene.paste("abc");
    CHECK(edits->isMixed());
    CHECK(phasesText(recorder.phases) == "(none)");
}

TEST_CASE("Editor states: a mixed Knob draws no value arc and shows the dash until a key step gives it a value")
{
    using controls::Knob;
    Scene scene;
    Knob *knob=scene.canvas->newChild<Knob>();
    ValueEditor *edits=knob->asValueEditor();
    Recorder recorder;

    knob->setPos(20, 20);
    knob->setNumber(0.5, false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    REQUIRE(knob->getValueText() == "0.50");

    auto valueArcs=[&scene]() {
        int count=0;

        for(const test::StubRenderer::ArcDraw &arc : scene.renderer.arcs)
            count+=(arc.color == skin::textured::tokyonight::KnobValue.top)?1:0;
        return count;
    };

    edits->setMixed(true);
    scene.renderer.arcs.clear();
    scene.frame();
    CHECK(knob->getValueText() == Dash);
    CHECK(valueArcs() == 0);

    // the value beneath moves with the app's set, unseen
    knob->setNumber(0.25, false);
    scene.frame();
    CHECK(valueArcs() == 0);
    CHECK(knob->getValueText() == Dash);

    knob->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK_FALSE(edits->isMixed());
    CHECK(knob->getNumber() == doctest::Approx(0.26));
    CHECK(knob->getValueText() == "0.26");
    CHECK(valueArcs() >= 1);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // a vertical drag Escape cancels puts it back
    recorder.phases.clear();
    edits->setMixed(true);
    scene.frame();

    const Rect dial=knob->getDialRect();
    const Point origin=knob->localPosToCanvas();
    const Point at(origin.x+dial.x+dial.w/2, origin.y+dial.y+dial.h/2);

    scene.drag(at, Point(0, -2), 3, true);
    CHECK(edits->isMixed());
    CHECK(knob->getNumber() == doctest::Approx(0.26));
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
}

TEST_CASE("Editor states: a mixed Slider hides its thumb and shows the dash, and a key step and a drag clear it")
{
    Scene scene;
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();
    ValueEditor *edits=slider->asValueEditor();
    Recorder recorder;

    slider->setBounds(20, 20, 200, 20);
    slider->setRange(0, 100);
    slider->setFloatValue(50);
    slider->setValueFormat("%.0f");
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    REQUIRE(slider->getValueText() == "50");

    edits->setMixed(true);
    scene.frame();
    CHECK(slider->getValueText() == Dash);

    slider->focus();
    scene.frame();
    scene.key(keys::Right);
    CHECK_FALSE(edits->isMixed());
    CHECK(slider->getFloatValue() == doctest::Approx(51.0f));
    CHECK(slider->getValueText() == "51");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // a thumb drag Escape cancels puts it back; one released keeps the value
    recorder.phases.clear();
    edits->setMixed(true);
    scene.frame();

    const Point thumb=Scene::centreOf(slider->getSliderBar());

    scene.drag(thumb, Point(2, 0), 3, true);
    CHECK(edits->isMixed());
    CHECK(slider->getFloatValue() == doctest::Approx(51.0f));
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");

    recorder.phases.clear();
    scene.drag(thumb, Point(2, 0), 3);
    CHECK_FALSE(edits->isMixed());
    CHECK(slider->getFloatValue() > 51.0f);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed Slider's typed entry opens empty, and a typed number clears it")
{
    Scene scene;
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();
    ValueEditor *edits=slider->asValueEditor();
    Recorder recorder;

    slider->setBounds(20, 20, 200, 20);
    slider->setRange(0, 100);
    slider->setFloatValue(50);
    edits->onEdit.add(&recorder, &Recorder::edited);
    edits->setMixed(true);
    scene.frame();

    // committed untouched, it stays mixed with the value beneath
    slider->beginEdit();
    scene.frame();
    REQUIRE(slider->isEditing());
    CHECK(slider->getEditBox()->getText().empty());
    scene.key(keys::Return);
    CHECK_FALSE(slider->isEditing());
    CHECK(edits->isMixed());
    CHECK(slider->getFloatValue() == doctest::Approx(50.0f));
    CHECK(phasesText(recorder.phases) == "Begin Commit");

    recorder.phases.clear();
    slider->beginEdit();
    scene.frame();
    REQUIRE(slider->isEditing());
    CHECK(slider->getEditBox()->getText().empty());
    scene.type("30");
    scene.key(keys::Return);
    CHECK_FALSE(edits->isMixed());
    CHECK(slider->getFloatValue() == doctest::Approx(30.0f));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a PropertySlider's states reach its slider and field")
{
    Scene scene;
    controls::PropertySlider *row=scene.canvas->newChild<controls::PropertySlider>();
    ValueEditor *edits=row->asValueEditor();
    Recorder recorder;

    row->setPos(20, 20);
    row->setRange(0, 100);
    row->setFormat("%.0f");
    row->setFloatValue(40);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    // mixed: both parts show the dash, an app's set going beneath
    edits->setMixed(true);
    scene.frame();
    CHECK(row->getSlider()->asValueEditor()->isMixed());
    CHECK(row->getField()->asValueEditor()->isMixed());
    CHECK(row->getField()->getText() == Dash);
    CHECK(edits->valueText().empty());
    row->setFloatValue(50);
    scene.frame();
    CHECK(edits->isMixed());
    CHECK(row->getField()->getText() == Dash);

    // a key step on the slider gives the row the value beneath, one edit
    row->getSlider()->focus();
    scene.frame();
    scene.key(keys::Right);
    CHECK_FALSE(edits->isMixed());
    CHECK_FALSE(row->getSlider()->asValueEditor()->isMixed());
    CHECK_FALSE(row->getField()->asValueEditor()->isMixed());
    CHECK(row->getFloatValue() == doctest::Approx(51.0f));
    CHECK(row->getField()->getText() == "51");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // a drag of the field from mixed is one edit too
    recorder.phases.clear();
    edits->setMixed(true);
    scene.frame();
    scene.drag(Scene::centreOf(row->getField()), Point(3, 0), 3);
    CHECK_FALSE(edits->isMixed());
    CHECK_FALSE(row->getSlider()->asValueEditor()->isMixed());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // the field's typed entry committed untouched leaves the row mixed
    recorder.phases.clear();
    edits->setMixed(true);
    scene.frame();
    row->getField()->beginEdit();
    scene.frame();
    scene.key(keys::Return);
    CHECK(edits->isMixed());
    CHECK(row->getSlider()->asValueEditor()->isMixed());
    CHECK(row->getField()->asValueEditor()->isMixed());
    CHECK(phasesText(recorder.phases) == "Begin Commit");
    edits->setMixed(false);

    // read-only and inherited reach both parts
    edits->setReadOnly(true);
    CHECK(row->getSlider()->asValueEditor()->isReadOnly());
    CHECK(row->getField()->asValueEditor()->isReadOnly());
    edits->setReadOnly(false);
    CHECK_FALSE(row->getField()->asValueEditor()->isReadOnly());
    edits->setInherited(true);
    CHECK(row->getSlider()->asValueEditor()->isInherited());
    CHECK(row->getField()->asValueEditor()->isInherited());
    edits->setInherited(false);
    CHECK_FALSE(row->getSlider()->asValueEditor()->isInherited());
}

TEST_CASE("Editor states: a mixed PropertySlider's typed entry of the value beneath reports its Update")
{
    Scene scene;
    controls::PropertySlider *row=scene.canvas->newChild<controls::PropertySlider>();
    ValueEditor *edits=row->asValueEditor();
    Recorder recorder;

    row->setPos(20, 20);
    row->setRange(0, 100);
    row->setFormat("%.0f");
    row->setFloatValue(50);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    // the value beneath typed into the field's entry, then the slider's: each
    // the user's edit giving the row a value, its Update reported as a
    // standalone DragNumber's and Slider's are
    for(int part=0; part < 2; ++part)
    {
        INFO((part == 0?"field":"slider"));
        recorder.phases.clear();
        edits->setMixed(true);
        scene.frame();
        if(part == 0)
            row->getField()->beginEdit();
        else
            row->getSlider()->beginEdit();
        scene.frame();
        scene.type("50");
        scene.key(keys::Return);
        CHECK_FALSE(edits->isMixed());
        CHECK(row->getFloatValue() == doctest::Approx(50.0f));
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    }
}

TEST_CASE("Editor states: a VectorField is mixed when every component is, and a component's edit clears it alone")
{
    using controls::VectorField;
    Scene scene;
    VectorField *row=scene.canvas->newChild<VectorField>();
    ValueEditor *edits=row->asValueEditor();
    Recorder recorder;

    row->setComponentCount(2);
    row->setBounds(20, 20, 300, 20);
    row->setValues({1.0, 2.0, 0.0, 0.0}, false);
    row->setInteger(true);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    // the row's setMixed reaches every component, and one added later
    edits->setMixed(true);
    CHECK(row->isComponentMixed(0));
    CHECK(row->isComponentMixed(1));
    CHECK(row->getField(0)->getText() == Dash);
    row->setComponentCount(3);
    CHECK(row->isComponentMixed(2));
    CHECK(edits->isMixed());
    CHECK(edits->valueText().empty());
    scene.frame();

    // a component's key step clears that component alone
    row->getField(1)->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK_FALSE(row->isComponentMixed(1));
    CHECK(row->isComponentMixed(0));
    CHECK(row->isComponentMixed(2));
    CHECK_FALSE(edits->isMixed());
    CHECK(row->getValue(1) == 3.0);
    CHECK(edits->valueText() == ", 3, ");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(recorder.parts.front() == row->getField(1));

    // one component's own state
    row->setComponentMixed(1, true);
    CHECK(edits->isMixed());
    row->setComponentMixed(0, false);
    CHECK_FALSE(edits->isMixed());
    CHECK(row->getField(0)->getText() == "1");

    // a drag Escape cancels puts the component's mixed state back
    recorder.phases.clear();
    row->setComponentMixed(0, true);
    REQUIRE(edits->isMixed());
    scene.frame();
    scene.drag(Scene::centreOf(row->getField(2)), Point(1, 0), 3, true);
    CHECK(row->isComponentMixed(2));
    CHECK(edits->isMixed());
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");

    // the row's setMixed(false) shows every component again
    edits->setMixed(false);
    CHECK_FALSE(row->isComponentMixed(0));
    CHECK_FALSE(row->isComponentMixed(1));
    CHECK_FALSE(row->isComponentMixed(2));
    CHECK(edits->valueText() == "1, 3, 0");

    // and so does it with only some components mixed (the row itself not)
    row->setComponentMixed(1, true);
    REQUIRE_FALSE(edits->isMixed());
    edits->setMixed(false);
    CHECK_FALSE(row->isComponentMixed(1));
    CHECK(edits->valueText() == "1, 3, 0");
}

TEST_CASE("Editor states: a paste into a mixed VectorField gives every component its value")
{
    using controls::VectorField;
    Scene scene;
    VectorField *row=scene.canvas->newChild<VectorField>();
    ValueEditor *edits=row->asValueEditor();
    Recorder recorder;

    row->setComponentCount(3);
    row->setBounds(20, 20, 300, 20);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    row->setComponentMixed(1, true);
    platform::setClipboardText("4, 0, 6");
    edits->pasteValue();
    CHECK_FALSE(row->isComponentMixed(1));
    CHECK(edits->valueText() == "4, 0, 6");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed CheckBox draws a dash and a click checks it, one edit")
{
    Scene scene;
    controls::CheckBox *box=scene.canvas->newChild<controls::CheckBox>();
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;
    Counter changes;

    box->setPos(20, 20);
    box->setChecked(true, false);
    box->onCheckChanged.add(&changes, &Counter::changed);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    // checked: the frame a rounded rect, the tick an icon
    edits->setMixed(true);
    scene.renderer.roundedEdges.clear();
    scene.frame();
    CHECK(scene.renderer.roundedEdges.size() == 2);
    CHECK(edits->valueText().empty());
    // the app's set beneath it changes no look
    box->setChecked(false);
    CHECK(changes.count == 1);
    CHECK(edits->isMixed());

    scene.press(Scene::centreOf(box));
    scene.release();
    CHECK_FALSE(edits->isMixed());
    CHECK(box->isChecked());
    CHECK(changes.count == 2);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    scene.renderer.roundedEdges.clear();
    box->addStateChange(controls::StateChange_Background);
    scene.frame();
    CHECK(scene.renderer.roundedEdges.size() == 1);

    // checked beneath: the click still clears mixed in one edit, checked
    recorder.phases.clear();
    edits->setMixed(true);
    scene.frame();
    scene.press(Scene::centreOf(box));
    scene.release();
    CHECK_FALSE(edits->isMixed());
    CHECK(box->isChecked());
    CHECK(changes.count == 2);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a CheckBoxWithLabel's row and box are mixed together")
{
    Scene scene;
    controls::CheckBoxWithLabel *row=scene.canvas->newChild<controls::CheckBoxWithLabel>();
    ValueEditor *edits=row->asValueEditor();
    Recorder recorder;

    row->setPos(20, 20);
    row->label()->setText("Visible");
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    edits->setMixed(true);
    CHECK(row->checkBox()->asValueEditor()->isMixed());
    scene.frame();
    scene.press(Scene::centreOf(row->label()));
    scene.release();
    CHECK_FALSE(row->checkBox()->asValueEditor()->isMixed());
    CHECK_FALSE(edits->isMixed());
    CHECK(row->checkBox()->isChecked());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(recorder.parts.front() == row->checkBox());
}

TEST_CASE("Editor states: a mixed Switch's thumb rests at the centre and a click turns it on, one edit")
{
    Scene scene;
    controls::Switch *toggle=scene.canvas->newChild<controls::Switch>();
    ValueEditor *edits=toggle->asValueEditor();
    Recorder recorder;

    toggle->setPos(20, 20);
    toggle->setText("Snap");
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    REQUIRE(toggle->getThumbPosition() == 0.0f);

    // the slides run on the clock
    auto settle=[&scene]() {
        for(int i=0; i < 4; ++i)
        {
            Scene::clock()+=0.1;
            scene.frame();
        }
    };

    edits->setMixed(true);
    settle();
    CHECK(toggle->getThumbPosition() == 0.5f);
    CHECK(edits->valueText().empty());
    // the app's set beneath moves no thumb
    toggle->setOn(true);
    settle();
    CHECK(toggle->getThumbPosition() == 0.5f);
    // the app's clear shows the state beneath
    edits->setMixed(false);
    settle();
    CHECK(toggle->getThumbPosition() == 1.0f);

    // a click on a mixed switch, off beneath, turns it on
    toggle->setOn(false, false);
    edits->setMixed(true);
    settle();
    scene.press(Scene::centreOf(toggle));
    scene.release();
    CHECK_FALSE(edits->isMixed());
    CHECK(toggle->isOn());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    settle();
    CHECK(toggle->getThumbPosition() == 1.0f);

    // and on beneath: still one edit, still on
    recorder.phases.clear();
    edits->setMixed(true);
    settle();
    scene.press(Scene::centreOf(toggle));
    scene.release();
    CHECK_FALSE(edits->isMixed());
    CHECK(toggle->isOn());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    settle();
    CHECK(toggle->getThumbPosition() == 1.0f);
}

namespace
{

controls::TextBox *makeBox(Scene &scene)
{
    controls::TextBox *box=scene.canvas->newChild<controls::TextBox>();

    box->setBounds(20, 20, 150, 20);
    return box;
}

}//namespace

TEST_CASE("Editor states: a mixed TextBox shows the dash as its hint and keeps its text beneath")
{
    Scene scene;
    controls::TextBox *box=makeBox(scene);
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;

    box->setText("first");
    box->setPlaceholder("Name");
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    edits->setMixed(true);
    scene.frame();
    CHECK(box->getText().empty());
    REQUIRE(box->getPlaceholderText() != nullptr);
    CHECK(box->getPlaceholderText()->getText() == Dash);
    CHECK(box->isPlaceholderShown());
    CHECK(box->getPlaceholder() == "Name");
    // focused, the dash still shows
    box->focus();
    scene.frame();
    CHECK(box->isPlaceholderShown());
    // the app's text goes beneath
    box->setText("second");
    CHECK(box->getText().empty());
    CHECK(phasesText(recorder.phases) == "(none)");

    edits->setMixed(false);
    scene.frame();
    CHECK(box->getText() == "second");
    CHECK(box->getPlaceholderText()->getText() == "Name");
    CHECK_FALSE(box->isPlaceholderShown());
}

TEST_CASE("Editor states: the app's setText while mixed clears the undo history")
{
    Scene scene;
    controls::TextBox *box=makeBox(scene);
    ValueEditor *edits=box->asValueEditor();

    box->focus();
    scene.frame();
    scene.type("abc");
    edits->setMixed(true);
    box->setText("abcdef");
    edits->setMixed(false);
    scene.frame();
    CHECK(box->getText() == "abcdef");
    CHECK_FALSE(box->getUndoStack().canUndo());
    scene.ctrl('z');
    CHECK(box->getText() == "abcdef");
}

TEST_CASE("Editor states: a mixed TextBox takes no undo or redo, its history kept beneath")
{
    Scene scene;
    controls::TextBox *box=makeBox(scene);
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;

    box->focus();
    scene.frame();
    // two steps: "abcdef" typed, then "abc" deleted; the app's same text
    // keeps the history
    scene.type("abcdef");
    scene.key(keys::Home);
    scene.key(keys::Delete);
    scene.key(keys::Delete);
    scene.key(keys::Delete);
    scene.key(keys::Return);
    REQUIRE(box->getText() == "def");
    box->setText("def");
    REQUIRE(box->getUndoStack().canUndo());
    edits->onEdit.add(&recorder, &Recorder::edited);

    edits->setMixed(true);
    box->focus();
    scene.frame();
    REQUIRE(box->isFocussed());
    scene.ctrl('z');
    CHECK(edits->isMixed());
    CHECK(box->getText().empty());
    input::onKeyEvent(scene.canvas, keys::Control, true);
    input::onKeyEvent(scene.canvas, keys::Shift, true);
    scene.canvas->inputCharacter(static_cast<UnicodeChar>('z'));
    input::onKeyEvent(scene.canvas, keys::Shift, false);
    input::onKeyEvent(scene.canvas, keys::Control, false);
    scene.frame();
    scene.ctrl('y');
    CHECK(edits->isMixed());
    CHECK(box->getText().empty());
    scene.key(keys::Return);
    CHECK(phasesText(recorder.phases) == "(none)");

    // the app's clear gives the text and its history back
    edits->setMixed(false);
    CHECK(box->getText() == "def");
    box->focus();
    scene.frame();
    scene.ctrl('z');
    CHECK(box->getText() == "abcdef");
}

TEST_CASE("Editor states: typing into a mixed TextBox drops the history beneath")
{
    Scene scene;
    controls::TextBox *box=makeBox(scene);
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;

    box->focus();
    scene.frame();
    // "abcdef" typed and "abc" deleted, the app's same text keeping the
    // history; then mixed, and "x" typed into its ""
    scene.type("abcdef");
    scene.key(keys::Home);
    scene.key(keys::Delete);
    scene.key(keys::Delete);
    scene.key(keys::Delete);
    scene.key(keys::Return);
    box->setText("def");
    REQUIRE(box->getUndoStack().canUndo());
    edits->setMixed(true);
    edits->onEdit.add(&recorder, &Recorder::edited);
    box->focus();
    scene.frame();
    scene.type("x");
    REQUIRE_FALSE(edits->isMixed());
    REQUIRE(box->getText() == "x");

    // undo gives back the "" the typing replaced, and nothing beneath it
    scene.ctrl('z');
    CHECK(box->getText().empty());
    scene.ctrl('z');
    CHECK(box->getText().empty());
    scene.ctrl('z');
    CHECK(box->getText().empty());
    CHECK_FALSE(box->getUndoStack().canUndo());
    scene.key(keys::Return);
    CHECK(box->getText().empty());
}

TEST_CASE("Editor states: a paste into a mixed TextBox fires onTextChanged once, as unmixed")
{
    Scene scene;
    controls::TextBox *box=makeBox(scene);
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;
    Counter changes;

    box->setText("beneath");
    edits->onEdit.add(&recorder, &Recorder::edited);
    box->onTextChangedCaller.add(&changes, &Counter::changed);
    scene.frame();

    edits->setMixed(true);
    platform::setClipboardText("pasted");
    edits->pasteValue();
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getText() == "pasted");
    CHECK(changes.count == 1);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // the text beneath pasted: still a change of the shown text
    changes.count=0;
    recorder.phases.clear();
    box->setText("same");
    changes.count=0;
    edits->setMixed(true);
    platform::setClipboardText("same");
    edits->pasteValue();
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getText() == "same");
    CHECK(changes.count == 1);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed PasswordTextBox keeps its mask and the app's set beneath")
{
    Scene scene;
    controls::PasswordTextBox *box=scene.canvas->newChild<controls::PasswordTextBox>();
    ValueEditor *edits=box->asValueEditor();

    box->setBounds(20, 20, 150, 20);
    box->setText("hunter2");
    scene.frame();
    CHECK(box->getTextControl()->getText() == "*******");

    edits->setMixed(true);
    scene.frame();
    CHECK(box->getText().empty());
    CHECK(box->getTextControl()->getText().empty());
    REQUIRE(box->getPlaceholderText() != nullptr);
    CHECK(box->getPlaceholderText()->getText() == Dash);
    CHECK(box->isPlaceholderShown());

    // the app's set goes beneath, unshown
    box->setText("secret");
    CHECK(box->getText().empty());
    CHECK(box->getTextControl()->getText().empty());

    // the clear shows the set's mask, never the password
    edits->setMixed(false);
    scene.frame();
    CHECK(box->getText() == "secret");
    CHECK(box->getTextControl()->getText() == "******");
}

TEST_CASE("Editor states: typing into a mixed TextBox clears it keeping the typed text, Escape makes it mixed again")
{
    Scene scene;
    controls::TextBox *box=makeBox(scene);
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;

    box->setText("beneath");
    box->setEscapeCancelsEdit(true);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    box->focus();
    scene.frame();

    edits->setMixed(true);
    scene.type("ab");
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getText() == "ab");
    CHECK(phasesText(recorder.phases) == "Begin Update");

    // Escape gives back the start, mixed again with the text beneath
    scene.key(keys::Escape);
    CHECK(edits->isMixed());
    CHECK(box->getText().empty());
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
    edits->setMixed(false);
    CHECK(box->getText() == "beneath");

    // typed and committed with Return
    recorder.phases.clear();
    edits->setMixed(true);
    scene.type("z");
    scene.key(keys::Return);
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getText() == "z");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed NumericUpDown steps from the value beneath")
{
    Scene scene;
    controls::NumericUpDown *box=scene.canvas->newChild<controls::NumericUpDown>();
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;

    box->setBounds(20, 20, 80, 20);
    box->setIntValue(5);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    edits->setMixed(true);
    CHECK(box->getText().empty());
    box->setIntValue(7);
    CHECK(box->getIntValue() == 7);
    CHECK(box->getText().empty());

    box->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getIntValue() == 8);
    CHECK(box->getText() == "8");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // at the maximum the step keeps the value and still clears mixed
    recorder.phases.clear();
    box->setIntValue(100);
    edits->setMixed(true);
    scene.key(keys::Up);
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getText() == "100");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed ComboBox shows the dash and Down gives it the item beneath")
{
    Scene scene;
    controls::ComboBox *combo=scene.canvas->newChild<controls::ComboBox>();
    ValueEditor *edits=combo->asValueEditor();
    Recorder recorder;

    combo->setBounds(20, 20, 150, 20);
    combo->addItem("Linear", "linear");
    combo->addItem("Smooth", "smooth");
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    REQUIRE(combo->getText() == "Linear");

    edits->setMixed(true);
    CHECK(combo->getText() == Dash);
    CHECK(edits->valueText().empty());
    combo->selectItemByName("smooth", false);
    CHECK(combo->getText() == Dash);
    CHECK(combo->getSelectedItem()->getText() == "Smooth");

    // Down from the last item: no next one, the item beneath shown
    combo->focus();
    scene.frame();
    scene.key(keys::Down);
    CHECK_FALSE(edits->isMixed());
    CHECK(combo->getText() == "Smooth");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // the app's clear shows the selection
    edits->setMixed(true);
    edits->setMixed(false);
    CHECK(combo->getText() == "Smooth");
}

TEST_CASE("Editor states: a mixed SearchComboBox shows the dash and a pick clears it")
{
    using controls::SearchComboBox;
    Scene scene;
    SearchComboBox *box=scene.canvas->newChild<SearchComboBox>();
    ValueEditor *edits=box->asValueEditor();
    Recorder recorder;

    box->setBounds(20, 20, 150, 20);
    box->addOption("Alpha");
    box->addOption("Beta");
    box->addOption("Gamma");
    box->setSelectedIndex(0);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    edits->setMixed(true);
    scene.frame();
    CHECK(box->getText() == Dash);
    CHECK(edits->valueText().empty());

    box->focus();
    scene.frame();
    scene.key(keys::Down);
    CHECK_FALSE(edits->isMixed());
    CHECK(box->getSelectedIndex() == 1);
    CHECK(box->getText() == "Beta");
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a mixed multi-select SearchComboBox hides its chips")
{
    using controls::SearchComboBox;
    Scene scene;
    SearchComboBox *box=scene.canvas->newChild<SearchComboBox>();
    ValueEditor *edits=box->asValueEditor();

    box->setBounds(20, 20, 200, 20);
    box->addOption("Alpha");
    box->addOption("Beta");
    box->setMultiSelect(true);
    box->setSelectedIndices({0, 1});
    scene.frame();
    REQUIRE(box->getChips().size() == 2);
    REQUIRE(box->getChips()[0]->visible());

    edits->setMixed(true);
    scene.frame();
    CHECK_FALSE(box->getChips()[0]->visible());
    CHECK_FALSE(box->getChips()[1]->visible());
    CHECK(box->getText() == Dash);
    edits->setMixed(false);
    scene.frame();
    CHECK(box->getChips()[0]->visible());
    CHECK(box->getText().empty());
}

TEST_CASE("Editor states: a mixed free-text SearchComboBox takes its field's dash for no typed text")
{
    using controls::SearchComboBox;

    for(const bool multi : {false, true})
    {
        CAPTURE(multi);
        Scene scene;
        SearchComboBox *box=scene.canvas->newChild<SearchComboBox>();
        controls::Button *other=scene.canvas->newChild<controls::Button>();
        ValueEditor *edits=box->asValueEditor();
        Recorder recorder;
        Counter customs;

        box->setBounds(20, 20, 200, 20);
        other->setBounds(20, 60, 80, 20);
        box->setAllowCustomValue(true);
        box->addOption("Alpha");
        box->addOption("Beta");
        box->setMultiSelect(multi);
        if(multi)
            box->setSelectedIndices({0});
        else
            box->setSelectedIndex(0);
        edits->onEdit.add(&recorder, &Recorder::edited);
        box->onCustomValue.add(&customs, &Counter::changed);
        scene.frame();

        edits->setMixed(true);
        scene.frame();
        REQUIRE(box->getField() != nullptr);
        box->getField()->focus();
        scene.frame();

        // Return with the list closed and a focus pass commit nothing
        if(!multi)
            CHECK_FALSE(box->onKeyReturn(true));
        other->focus();
        scene.frame();
        CHECK(edits->isMixed());
        CHECK(customs.count == 0);
        CHECK(phasesText(recorder.phases) == "(none)");
        CHECK_FALSE(box->hasCustomValue());
        CHECK(box->getSelectedValues().size() == (multi?1u:0u));

        // Escape is left to the box's parents
        box->getField()->focus();
        scene.frame();
        CHECK_FALSE(box->onKeyEscape(true));
        CHECK(edits->isMixed());
    }
}

TEST_CASE("Editor states: a mixed free-text SearchComboBox takes a typed value as the user's edit, clearing mixed")
{
    using controls::SearchComboBox;

    // Gamma: a custom value, from the Add row, Return with the list closed
    // and a focus pass; Alpha: the option beneath, by Return and a focus pass
    struct Way { const char *text; bool multi; int how; };
    const Way ways[]={
        {"Gamma", false, 0}, {"Gamma", false, 1}, {"Gamma", false, 2},
        {"Alpha", false, 1}, {"Alpha", false, 2}, {"Alpha", true, 2},
    };

    for(const Way &way : ways)
    {
        CAPTURE(way.text);
        CAPTURE(way.multi);
        CAPTURE(way.how);
        Scene scene;
        SearchComboBox *box=scene.canvas->newChild<SearchComboBox>();
        controls::Button *other=scene.canvas->newChild<controls::Button>();
        ValueEditor *edits=box->asValueEditor();
        Recorder recorder;

        box->setBounds(20, 20, 200, 20);
        other->setBounds(20, 260, 80, 20);
        box->setAllowCustomValue(true);
        box->addOption("Alpha");
        box->addOption("Beta");
        box->setMultiSelect(way.multi);
        if(way.multi)
            box->setSelectedIndices({0});
        else
            box->setSelectedIndex(0);
        scene.frame();

        edits->setMixed(true);
        scene.frame();
        REQUIRE(box->getField() != nullptr);
        box->getField()->focus();
        scene.frame();
        edits->onEdit.add(&recorder, &Recorder::edited);
        scene.ctrl('a');
        scene.type(way.text);

        if(way.how == 0)
        {
            REQUIRE(box->isAddRowHighlighted());
            scene.key(keys::Return);
        }
        else if(way.how == 1)
        {
            box->closeList();
            scene.key(keys::Return);
        }
        else
        {
            other->focus();
            scene.frame();
        }

        CHECK_FALSE(edits->isMixed());
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
        if(way.multi)
            CHECK(box->getSelectedValues().size() == 1u);
        else
        {
            CHECK(edits->valueText() == way.text);
            CHECK(box->getField()->getText() == way.text);
        }
    }
}

TEST_CASE("Editor states: a mixed multi-select SearchComboBox takes its custom pick typed again as the user's edit")
{
    using controls::SearchComboBox;

    // Gamma, a custom pick beneath: by the Add row, Return with the list
    // closed and a focus pass
    for(const int how : {0, 1, 2})
    {
        CAPTURE(how);
        Scene scene;
        SearchComboBox *box=scene.canvas->newChild<SearchComboBox>();
        controls::Button *other=scene.canvas->newChild<controls::Button>();
        ValueEditor *edits=box->asValueEditor();
        Recorder recorder;
        Counter customs;

        box->setBounds(20, 20, 200, 20);
        other->setBounds(20, 260, 80, 20);
        box->setAllowCustomValue(true);
        box->addOption("Alpha");
        box->addOption("Beta");
        box->setMultiSelect(true);
        scene.frame();
        REQUIRE(box->getField() != nullptr);
        box->getField()->focus();
        scene.frame();
        scene.type("Gamma");
        other->focus();
        scene.frame();
        REQUIRE(box->getSelectedValues().size() == 1u);

        edits->setMixed(true);
        scene.frame();
        box->getField()->focus();
        scene.frame();
        edits->onEdit.add(&recorder, &Recorder::edited);
        box->onCustomValue.add(&customs, &Counter::changed);
        scene.ctrl('a');
        scene.type("Gamma");

        if(how == 0)
        {
            REQUIRE(box->isAddRowHighlighted());
            scene.key(keys::Return);
        }
        else if(how == 1)
        {
            box->closeList();
            scene.key(keys::Return);
        }
        else
        {
            other->focus();
            scene.frame();
        }

        CHECK(customs.count == 1);
        CHECK_FALSE(edits->isMixed());
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
        CHECK(box->getSelectedValues().size() == 1u);
        REQUIRE(box->getChips().size() == 1u);
        CHECK(box->getChips()[0]->visible());
    }
}

TEST_CASE("Editor states: a mixed ColorEdit shows a neutral swatch and dashed fields, typing clears every part")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();
    ValueEditor *edits=edit->asValueEditor();
    Recorder recorder;

    edit->setPos(20, 20);
    edit->setColor(Color(10, 20, 30, 255), false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    edits->setMixed(true);
    scene.frame();
    CHECK(edit->getSwatch()->isMixed());
    CHECK(edit->getSwatch()->getToolTipText() == Dash);
    for(int i=0; i < 4; ++i)
    {
        CHECK(edit->getField(i)->getText().empty());
        CHECK(edit->getField(i)->asValueEditor()->isMixed());
    }
    CHECK(edits->valueText().empty());
    // the colour beneath moves unshown
    edit->setColor(Color(40, 50, 60, 255), false);
    CHECK(edit->getField(0)->getText().empty());

    // typing into G clears every part, the others showing the colour beneath
    edit->getField(1)->focus();
    scene.frame();
    scene.type("9");
    CHECK_FALSE(edits->isMixed());
    CHECK_FALSE(edit->getSwatch()->isMixed());
    CHECK(edit->getField(0)->getText() == "40");
    CHECK(edit->getField(1)->getText() == "9");
    CHECK((edit->getColor() == Color(40, 9, 60, 255)));
    CHECK(phasesText(recorder.phases) == "Begin Update");
    scene.key(keys::Return);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: typing into a mixed ColorEdit's field drops the field's history beneath")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();
    ValueEditor *edits=edit->asValueEditor();
    Recorder recorder;

    edit->setPos(20, 20);
    edit->setColor(Color(10, 20, 30, 255), false);
    scene.frame();

    // R given a history ("123", then its "1" deleted: 23), then mixed
    controls::TextBox *red=edit->getField(0);
    red->focus();
    scene.frame();
    scene.ctrl('a');
    scene.type("123");
    scene.key(keys::Home);
    scene.key(keys::Delete);
    scene.key(keys::Return);
    REQUIRE(red->getText() == "23");
    REQUIRE(red->getUndoStack().canUndo());
    edits->setMixed(true);
    edits->onEdit.add(&recorder, &Recorder::edited);
    red->focus();
    scene.frame();
    scene.type("5");
    REQUIRE_FALSE(edits->isMixed());
    REQUIRE(red->getText() == "5");

    // undo gives back the "" the typing replaced, and nothing beneath it
    scene.ctrl('z');
    CHECK(red->getText().empty());
    scene.ctrl('z');
    CHECK(red->getText().empty());
    CHECK_FALSE(red->getUndoStack().canUndo());
    // an empty field reverts to the colour, whose R is the typed 5, never
    // the 1 of the history beneath
    scene.key(keys::Return);
    CHECK(red->getText() == "5");
    CHECK((edit->getColor() == Color(5, 20, 30, 255)));
}

TEST_CASE("Editor states: a mixed ColorEdit's picker drag Escape cancels puts the mixed state back")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();
    ValueEditor *edits=edit->asValueEditor();
    Recorder recorder;

    edit->setPos(20, 20);
    edit->setColor(Color(10, 20, 30, 255), false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    edits->setMixed(true);
    scene.frame();

    scene.press(Scene::centreOf(edit->getSwatch()));
    scene.release();
    REQUIRE(edit->isPickerOpen());
    controls::ColorLerpBox *box=nullptr;
    test::forEachControl(edit->getPicker(), [&](Base *control) {
        if(!box)
            box=gweni_cast<controls::ColorLerpBox>(control);
    });
    REQUIRE(box != nullptr);
    scene.drag(Scene::centreOf(box), Point(-8, 8), 2, true);
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
    CHECK((edit->getColor() == Color(10, 20, 30, 255)));
    CHECK(edits->isMixed());
    CHECK(edit->getSwatch()->isMixed());
    CHECK(edit->getField(0)->getText().empty());

    // kept, the drag commits and the colour shows
    recorder.phases.clear();
    scene.drag(Scene::centreOf(box), Point(-8, 8), 2);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK_FALSE(edits->isMixed());
    CHECK_FALSE(edit->getSwatch()->isMixed());
}

TEST_CASE("Editor states: a mixed ColorEdit's field typed to the colour beneath reports its Update")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();
    ValueEditor *edits=edit->asValueEditor();
    Recorder recorder;

    edit->setPos(20, 20);
    edit->setColor(Color(5, 20, 30, 255), false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    // R typed as the 5 beneath: the user's edit gives the colour, one edit
    edits->setMixed(true);
    edit->getField(0)->focus();
    scene.frame();
    scene.type("5");
    scene.key(keys::Return);
    CHECK_FALSE(edits->isMixed());
    CHECK((edit->getColor() == Color(5, 20, 30, 255)));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // the hex field typed whole as the colour beneath, the same
    edit->setMode(controls::ColorEditMode::Hex);
    edit->setColor(Color(10, 20, 30, 255), false);
    scene.frame();
    recorder.phases.clear();
    edits->setMixed(true);
    edit->getField(0)->focus();
    scene.frame();
    scene.type("#0A141E");
    scene.key(keys::Return);
    CHECK_FALSE(edits->isMixed());
    CHECK((edit->getColor() == Color(10, 20, 30, 255)));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Editor states: a disabled ColorEdit disables its swatch, labels and fields and opens no picker (#724)")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();

    edit->setPos(20, 20);
    scene.frame();
    edit->togglePicker();
    scene.frame();
    REQUIRE(edit->isPickerOpen());

    edit->setDisabled(true);
    scene.frame();
    CHECK_FALSE(edit->isPickerOpen());
    CHECK(edit->getSwatch()->isDisabled());
    for(int i=0; i < 4; ++i)
        CHECK(edit->getField(i)->isDisabled());
    edit->togglePicker();
    scene.frame();
    CHECK_FALSE(edit->isPickerOpen());
    scene.press(Scene::centreOf(edit->getSwatch()));
    scene.release();
    CHECK_FALSE(edit->isPickerOpen());

    // a new mode's fields are disabled too
    edit->setMode(controls::ColorEditMode::Hex);
    CHECK(edit->getField(0)->isDisabled());

    edit->setDisabled(false);
    CHECK_FALSE(edit->getSwatch()->isDisabled());
    CHECK_FALSE(edit->getField(0)->isDisabled());
    edit->togglePicker();
    scene.frame();
    CHECK(edit->isPickerOpen());
}

namespace
{

bool inside(Base *control, Base *editor)
{
    for(Base *at=control; at; at=at->getParent())
    {
        if(at == editor)
            return true;
    }
    return false;
}

// Every kind of edit a user can try at \p at: a click, a drag, a double-click,
// the arrow, page, Home, End, Space, Delete and Backspace keys, typing with
// Return, and a paste; whatever it opened is closed after it, and the focus
// taken away.
void tryEdits(Scene &scene, Point at)
{
    scene.press(at);
    scene.release();
    scene.drag(at, Point(6, -4), 5);
    // a double-click: two presses at one time
    scene.move(at);
    scene.canvas->inputMouseButton(0, true);
    scene.canvas->inputMouseButton(0, false);
    scene.canvas->inputMouseButton(0, true);
    scene.canvas->inputMouseButton(0, false);
    scene.frame();
    for(int key : {keys::Up, keys::Down, keys::Left, keys::Right, keys::PageUp, keys::PageDown, keys::Home,
        keys::End, keys::Space, keys::Delete, keys::Backspace})
        scene.key(key);
    scene.press(at);
    scene.release();
    scene.paste("7");
    scene.press(at);
    scene.release();
    scene.type("5");
    scene.key(keys::Return);
    scene.canvas->closeMenus();
    scene.canvas->closePopup();
    scene.frame();
    // with no list open, Down steps a combo box's choice
    scene.key(keys::Down);
    // the focus leaves (a Return may have moved it on), ending what is open
    scene.press(Scene::centreOf(scene.other));
    scene.release();
}

struct ReadOnlyTry
{
    //! The editor (asValueEditor()) and where the attempts go.
    Base *editor=nullptr;
    Point at;
    //! The control pressed (at its centre) for Ctrl+C, null for none; with
    //! selectAll a Ctrl+A first (a text box copies its selection).
    Base *copyFrom=nullptr;
    bool selectAll=false;
    //! What Ctrl+C copies when it is not the editor's value: a composite's
    //! part copies its own.
    String copied;
    //! False for an editor a press does not focus (a CheckBox): it is
    //! focused by hand for Ctrl+C.
    bool pressFocuses=true;
};

// Read-only, every attempt changes nothing and fires no onEdit, a press
// focuses the editor (or a part of it) and Ctrl+C copies its value; writable
// again, the same attempts edit it, so each was a real edit refused.
void checkReadOnly(Scene &scene, const ReadOnlyTry &t)
{
    ValueEditor *edits=t.editor->asValueEditor();
    Recorder recorder;

    INFO(String(t.editor->getTypeName()));
    REQUIRE(edits);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    const String before=edits->valueText();

    edits->setReadOnly(true);
    scene.frame();
    tryEdits(scene, t.at);
    CHECK(edits->valueText() == before);
    CHECK(phasesText(recorder.phases) == "(none)");

    if(t.copyFrom)
    {
        scene.press(Scene::centreOf(t.copyFrom));
        scene.release();
        if(t.pressFocuses)
            CHECK(inside(KeyboardFocus, t.editor));
        else
            t.copyFrom->focus();
        platform::setClipboardText("");
        if(t.selectAll)
            scene.ctrl('a');
        scene.ctrl('c');
        CHECK(platform::getClipboardText() == (t.copied.empty()?before:t.copied));
        CHECK(edits->valueText() == before);
        CHECK(phasesText(recorder.phases) == "(none)");
    }

    edits->setReadOnly(false);
    scene.frame();
    tryEdits(scene, t.at);
    CHECK(phasesText(recorder.phases) != "(none)");
    edits->onEdit.removeHandler(&recorder);
}

template<typename T>
T *findChild(Base *control)
{
    for(Base *child : control->getChildren())
    {
        if(T *found=gweni_cast<T>(child))
            return found;
        if(T *found=findChild<T>(child))
            return found;
    }
    return nullptr;
}

}//namespace

TEST_CASE("Editor states: a read-only DragNumber, Knob and Slider take no drag, step or typed entry")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    controls::Knob *knob=scene.canvas->newChild<controls::Knob>();
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();

    field->setBounds(20, 20, 80, 20);
    field->setRange(0, 100);
    field->setNumber(40, false);
    knob->setPos(20, 60);
    knob->setRange(0, 100);
    knob->setNumber(40, false);
    slider->setBounds(20, 200, 200, 20);
    slider->setRange(0, 100);
    slider->setFloatValue(40);
    scene.frame();

    checkReadOnly(scene, {field, Scene::centreOf(field), field});
    CHECK_FALSE(field->isEditing());

    const Rect dial=knob->getDialRect();
    const Point dialCentre=knob->localPosToCanvas(Point(dial.x+dial.w/2, dial.y+dial.h/2));

    checkReadOnly(scene, {knob, dialCentre, knob});
    checkReadOnly(scene, {slider, Scene::centreOf(slider), slider});

    // nor a Ctrl+click's typed entry, on the thumb or the track
    slider->asValueEditor()->setReadOnly(true);
    scene.frame();
    for(Point at : {Scene::centreOf(slider->getSliderBar()), Point(30, 210)})
    {
        input::onKeyEvent(scene.canvas, keys::Control, true);
        scene.press(at);
        scene.release();
        input::onKeyEvent(scene.canvas, keys::Control, false);
        CHECK_FALSE(slider->isEditing());
    }
}

TEST_CASE("Editor states: a read-only DragNumber's cursor is the arrow and a drag it ends keeps its value")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    ValueEditor *edits=field->asValueEditor();
    Recorder recorder;

    field->setBounds(20, 20, 80, 20);
    field->setInteger(true);
    field->setNumber(10, false);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    const Point at=Scene::centreOf(field);

    scene.press(at);
    scene.move(Point(at.x+5, at.y));
    scene.frame();
    REQUIRE(field->isDepressed());
    edits->setReadOnly(true);
    CHECK_FALSE(field->isDepressed());
    CHECK(field->getNumber() == 15.0);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(field->getCursor() == cursor::Normal);
    scene.release();
    edits->setReadOnly(false);
    CHECK(field->getCursor() == cursor::SizeWE);
}

TEST_CASE("Editor states: a read-only RangeSlider and VectorField take no edit on any part")
{
    Scene scene;
    controls::RangeSlider *range=scene.canvas->newChild<controls::RangeSlider>();
    controls::VectorField *vector=scene.canvas->newChild<controls::VectorField>();

    range->setBounds(20, 20, 240, 30);
    range->setRange(0, 100);
    range->setValues(20, 80);
    vector->setBounds(20, 100, 300, 20);
    vector->setValues({1.0, 2.0, 3.0, 0.0});
    scene.frame();

    checkReadOnly(scene, {range, Scene::centreOf(range), nullptr});
    vector->asValueEditor()->setReadOnly(true);
    for(int i=0; i < vector->getComponentCount(); ++i)
        CHECK(vector->getField(i)->asValueEditor()->isReadOnly());
    vector->asValueEditor()->setReadOnly(false);
    checkReadOnly(scene, {vector, Scene::centreOf(vector->getField(0)), vector->getField(0), false, "1"});
}

TEST_CASE("Editor states: a read-only TextBox is setEditable(false), selects and copies but takes no typing")
{
    Scene scene;
    controls::TextBox *box=scene.canvas->newChild<controls::TextBox>();
    controls::NumericUpDown *number=scene.canvas->newChild<controls::NumericUpDown>();

    box->setBounds(20, 20, 160, 24);
    box->setText("hello");
    number->setBounds(20, 60, 100, 20);
    number->setIntValue(12);
    scene.frame();

    // one state, set from either side
    box->setEditable(false);
    CHECK(box->asValueEditor()->isReadOnly());
    box->asValueEditor()->setReadOnly(false);
    CHECK(box->isEditable());

    // a typing edit open as it is made read-only is committed
    Recorder recorder;

    box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    box->focus();
    scene.frame();
    scene.type("!");
    CHECK(phasesText(recorder.phases) == "Begin Update");
    box->setEditable(false);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    box->setEditable(true);
    box->asValueEditor()->onEdit.removeHandler(&recorder);

    checkReadOnly(scene, {box, Scene::centreOf(box), box, true});
    checkReadOnly(scene, {number, Scene::centreOf(number), number, true});
}

TEST_CASE("Editor states: a read-only DateEdit and TimeEdit take no typing or step")
{
    Scene scene;
    controls::DateEdit *date=scene.canvas->newChild<controls::DateEdit>();
    controls::TimeEdit *time=scene.canvas->newChild<controls::TimeEdit>();

    date->setBounds(20, 20, 140, 24);
    date->setDate(Date(2026, 10, 15));
    time->setBounds(20, 60, 100, 24);
    time->setTime(TimeOfDay(14, 30));
    scene.frame();

    date->asValueEditor()->setReadOnly(true);
    CHECK_FALSE(date->isEditable());
    date->setEditable(true);
    CHECK_FALSE(date->asValueEditor()->isReadOnly());

    checkReadOnly(scene, {date, Scene::centreOf(date), date, true});
    checkReadOnly(scene, {time, Scene::centreOf(time), time, true});
}

TEST_CASE("Editor states: a DateEdit and TimeEdit made read-only mid-entry give back the value, the entry cancelled")
{
    Scene scene;
    controls::DateEdit *date=scene.canvas->newChild<controls::DateEdit>();
    controls::TimeEdit *time=scene.canvas->newChild<controls::TimeEdit>();
    controls::Button *other=scene.canvas->newChild<controls::Button>();

    date->setBounds(20, 20, 140, 24);
    date->setDate(Date(2026, 10, 15));
    time->setBounds(20, 60, 100, 24);
    time->setTime(TimeOfDay(14, 30));
    other->setBounds(20, 100, 80, 20);
    scene.frame();

    struct Entry { controls::TextBox *box; const char *typed; };
    for(const Entry &entry : {Entry{date, "2027-01-02"}, Entry{time, "09:15"}})
    {
        CAPTURE(entry.typed);
        Recorder recorder;
        Counter changes;
        const String before=entry.box->getText();

        entry.box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
        if(entry.box == date)
            date->onValueChanged.add(&changes, &Counter::changed);
        else
            time->onValueChanged.add(&changes, &Counter::changed);
        entry.box->focus();
        scene.frame();
        scene.ctrl('a');
        scene.type(entry.typed);
        CHECK(phasesText(recorder.phases) == "Begin");

        entry.box->asValueEditor()->setReadOnly(true);
        other->focus();
        scene.frame();
        CHECK(entry.box->getText() == before);
        CHECK(changes.count == 0);
        CHECK(phasesText(recorder.phases) == "Begin Cancel");
    }
    CHECK((date->getDate() == Date(2026, 10, 15)));
}

TEST_CASE("Editor states: a read-only CheckBox, CheckBoxWithLabel and Switch take no toggle")
{
    Scene scene;
    controls::CheckBox *box=scene.canvas->newChild<controls::CheckBox>();
    controls::CheckBoxWithLabel *row=scene.canvas->newChild<controls::CheckBoxWithLabel>();
    controls::Switch *toggle=scene.canvas->newChild<controls::Switch>();

    box->setPos(20, 20);
    row->setBounds(20, 60, 160, 20);
    row->label()->setText("Label");
    toggle->setPos(20, 100);
    toggle->setText("Switch");
    scene.frame();

    // a press does not focus a check box (Tab does)
    checkReadOnly(scene, {box, Scene::centreOf(box), box, false, "", false});
    checkReadOnly(scene, {row, Scene::centreOf(row->label()), row->checkBox(), false, "", false});
    CHECK_FALSE(row->checkBox()->asValueEditor()->isReadOnly());
    checkReadOnly(scene, {toggle, Scene::centreOf(toggle), toggle});
}

TEST_CASE("Editor states: a read-only SegmentedButtons row moves the focus but selects nothing")
{
    Scene scene;
    controls::SegmentedButtons *segments=scene.canvas->newChild<controls::SegmentedButtons>();

    segments->setPos(20, 20);
    segments->addSegment("Day");
    segments->addSegment("Week");
    segments->addSegment("Month");
    segments->setSelected(0, true);
    scene.frame();

    checkReadOnly(scene, {segments, Scene::centreOf(segments->getSegment(1)), segments->getSegment(1)});
}

TEST_CASE("Editor states: Backspace in a read-only multi-select SearchComboBox's field removes no pick")
{
    Scene scene;
    controls::SearchComboBox *search=scene.canvas->newChild<controls::SearchComboBox>();
    Recorder recorder;
    Counter changes;

    search->setBounds(20, 20, 200, 20);
    for(const char *option : {"Alpha", "Beta", "Gamma"})
        search->addOption(option);
    search->setFilterable(true);
    search->setMultiSelect(true);
    search->setSelectedIndices({0, 2});
    scene.frame();
    search->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    search->onSelectionChange.add(&changes, &Counter::changed);

    search->asValueEditor()->setReadOnly(true);
    REQUIRE(search->getField());
    search->getField()->focus();
    scene.frame();
    REQUIRE(search->getField()->isFocussed());
    scene.key(keys::Backspace);
    CHECK(search->getSelectedIndices().size() == 2);
    CHECK(changes.count == 0);
    CHECK(phasesText(recorder.phases) == "(none)");

    // editable again, Backspace removes the last pick
    search->asValueEditor()->setReadOnly(false);
    search->getField()->focus();
    scene.frame();
    scene.key(keys::Backspace);
    CHECK(search->getSelectedIndices().size() == 1);
}

TEST_CASE("Editor states: a read-only ComboBox and SearchComboBox open no list and pick nothing")
{
    Scene scene;
    controls::ComboBox *combo=scene.canvas->newChild<controls::ComboBox>();
    controls::SearchComboBox *search=scene.canvas->newChild<controls::SearchComboBox>();

    combo->setBounds(20, 20, 140, 20);
    combo->addItem("Linear");
    combo->selectItem(combo->addItem("Smooth"), false);
    combo->addItem("Step");
    search->setBounds(20, 300, 140, 20);
    for(const char *option : {"Alpha", "Beta", "Gamma"})
        search->addOption(option);
    search->setSelectedIndex(1);
    scene.frame();

    combo->getCanvas()->closeMenus();
    combo->onPress(event::Info(combo));
    scene.frame();
    REQUIRE(combo->isMenuOpen());
    combo->asValueEditor()->setReadOnly(true);
    CHECK_FALSE(combo->isMenuOpen());
    combo->asValueEditor()->setReadOnly(false);
    scene.canvas->closeMenus();
    scene.frame();
    checkReadOnly(scene, {combo, Scene::centreOf(combo), combo});
    // read-only, a click opens no list
    combo->asValueEditor()->setReadOnly(true);
    scene.press(Scene::centreOf(combo));
    scene.release();
    CHECK_FALSE(combo->isMenuOpen());
    combo->asValueEditor()->setReadOnly(false);
    scene.press(Scene::centreOf(combo));
    scene.release();
    CHECK(combo->isMenuOpen());
    scene.canvas->closeMenus();

    checkReadOnly(scene, {search, Scene::centreOf(search), search});
    // an open list closes as it is made read-only
    search->openList();
    scene.frame();
    REQUIRE(search->isListOpen());
    search->asValueEditor()->setReadOnly(true);
    CHECK_FALSE(search->isListOpen());
    search->asValueEditor()->setReadOnly(false);
    // a filterable box's field takes no typing
    search->setFilterable(true);
    search->asValueEditor()->setReadOnly(true);
    REQUIRE(search->getField());
    CHECK_FALSE(search->getField()->isEditable());
    search->asValueEditor()->setReadOnly(false);
    CHECK(search->getField()->isEditable());

    // a multi-select box's chips show no x while it is read-only
    search->setMultiSelect(true);
    search->setSelectedIndices({0, 2});
    scene.frame();
    REQUIRE(search->getChips().size() == 2);
    search->asValueEditor()->setReadOnly(true);
    for(controls::Chip *chip : search->getChips())
        CHECK_FALSE(chip->isRemovable());
    search->asValueEditor()->setReadOnly(false);
    for(controls::Chip *chip : search->getChips())
        CHECK(chip->isRemovable());
}

TEST_CASE("Editor states: a read-only ColorEdit's fields take no typing and its swatch opens no picker")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();

    edit->setPos(20, 20);
    edit->setColor(Color(10, 20, 30, 255), false);
    scene.frame();
    edit->togglePicker();
    scene.frame();
    REQUIRE(edit->isPickerOpen());
    edit->asValueEditor()->setReadOnly(true);
    CHECK_FALSE(edit->isPickerOpen());
    for(int i=0; i < 4; ++i)
        CHECK_FALSE(edit->getField(i)->isEditable());
    scene.press(Scene::centreOf(edit->getSwatch()));
    scene.release();
    CHECK_FALSE(edit->isPickerOpen());
    edit->asValueEditor()->setReadOnly(false);
    CHECK(edit->getField(0)->isEditable());

    checkReadOnly(scene, {edit, Scene::centreOf(edit->getField(0)), edit->getSwatch()});
}

TEST_CASE("Editor states: a read-only HSVColorPicker and ColorPicker take no drag or typing on their parts")
{
    Scene scene;
    controls::HSVColorPicker *hsv=scene.canvas->newChild<controls::HSVColorPicker>();
    controls::ColorPicker *rgb=scene.canvas->newChild<controls::ColorPicker>();

    hsv->setBounds(20, 20, 250, 130);
    hsv->setColor(Color(200, 100, 50, 255));
    rgb->setBounds(20, 200, 300, 200);
    scene.frame();

    controls::ColorLerpBox *box=findChild<controls::ColorLerpBox>(hsv);
    controls::HorizontalSlider *slider=findChild<controls::HorizontalSlider>(rgb);

    REQUIRE(box);
    REQUIRE(slider);
    checkReadOnly(scene, {hsv, Scene::centreOf(box), box});
    rgb->asValueEditor()->setReadOnly(true);
    CHECK(slider->asValueEditor()->isReadOnly());
    rgb->asValueEditor()->setReadOnly(false);
    checkReadOnly(scene, {rgb, Scene::centreOf(slider), nullptr});
}

TEST_CASE("Editor states: a read-only GradientEditor and CurveEditor take no stop or key edit")
{
    Scene scene;
    controls::GradientEditor *gradient=scene.canvas->newChild<controls::GradientEditor>();
    controls::CurveEditor *curves=scene.canvas->newChild<controls::CurveEditor>();
    Curve curve;

    curve.addKey(0.0, 0.0);
    curve.addKey(1.0, 1.0);
    curve.addKey(2.0, 0.5);
    gradient->setBounds(20, 20, 300, 80);
    curves->setBounds(20, 140, 400, 300);
    curves->addCurve(&curve);
    scene.frame();
    curves->frameAll();
    scene.frame();

    checkReadOnly(scene, {gradient, Scene::centreOf(gradient->getStrip()), gradient->getHandle(0)});
    gradient->asValueEditor()->setReadOnly(true);
    CHECK(gradient->getColorEdit()->asValueEditor()->isReadOnly());
    CHECK(gradient->getPositionField()->asValueEditor()->isReadOnly());
    gradient->asValueEditor()->setReadOnly(false);

    // the attempts on the key at (1, 1): a drag moves it, Delete deletes it
    const PointF key=curves->curveToLocal(CurvePoint{1.0, 1.0});
    const Point keyAt=curves->getPlot()->localPosToCanvas(Point(int(std::lround(key.x)), int(std::lround(key.y))));

    checkReadOnly(scene, {curves, keyAt, curves->getPlot()});
    curves->asValueEditor()->setReadOnly(true);
    CHECK(curves->getTimeField()->asValueEditor()->isReadOnly());
    curves->asValueEditor()->setReadOnly(false);
}

TEST_CASE("Editor states: made read-only mid-drag, a Slider, Knob and RangeSlider keep what the drag reached")
{
    Scene scene;
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();
    controls::Knob *knob=scene.canvas->newChild<controls::Knob>();
    controls::RangeSlider *range=scene.canvas->newChild<controls::RangeSlider>();

    slider->setBounds(20, 20, 200, 20);
    slider->setRange(0, 100);
    slider->setFloatValue(50);
    knob->setPos(20, 60);
    knob->setRange(0, 100);
    knob->setNumber(50, false);
    range->setBounds(20, 200, 240, 30);
    range->setRange(0, 100);
    range->setValues(20, 80);
    scene.frame();

    const Rect dial=knob->getDialRect();
    const Rect thumb=range->getThumbRect(0);

    struct Drag
    {
        Base *editor;
        Point from;
        Point step;
    };

    for(const Drag &drag : {Drag{slider, Scene::centreOf(slider), Point(5, 0)},
        Drag{knob, knob->localPosToCanvas(Point(dial.x+dial.w/2, dial.y+dial.h/2)), Point(0, -5)},
        Drag{range, range->localPosToCanvas(Point(thumb.x+thumb.w/2, thumb.y+thumb.h/2)), Point(5, 0)}})
    {
        ValueEditor *edits=drag.editor->asValueEditor();
        Recorder recorder;

        INFO(String(drag.editor->getTypeName()));
        edits->onEdit.add(&recorder, &Recorder::edited);
        scene.press(drag.from);
        scene.move(Point(drag.from.x+drag.step.x, drag.from.y+drag.step.y));
        scene.frame();

        const String reached=edits->valueText();

        CHECK(phasesText(recorder.phases) == "Begin Update");
        edits->setReadOnly(true);
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
        scene.move(Point(drag.from.x+drag.step.x*4, drag.from.y+drag.step.y*4));
        scene.frame();
        scene.release();
        CHECK(edits->valueText() == reached);
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
        edits->setReadOnly(false);
        edits->onEdit.removeHandler(&recorder);
    }
}

TEST_CASE("Editor states: made read-only mid-drag, an HSVColorPicker's box and hue strip keep what the drag reached")
{
    Scene scene;
    controls::HSVColorPicker *hsv=scene.canvas->newChild<controls::HSVColorPicker>();
    ValueEditor *edits=hsv->asValueEditor();

    hsv->setBounds(20, 20, 250, 130);
    hsv->setColor(Color(200, 100, 50, 255));
    scene.frame();

    controls::ColorLerpBox *box=findChild<controls::ColorLerpBox>(hsv);
    controls::ColorSlider *strip=findChild<controls::ColorSlider>(hsv);

    REQUIRE(box);
    REQUIRE(strip);
    for(Base *part : {static_cast<Base *>(box), static_cast<Base *>(strip)})
    {
        Recorder recorder;
        const Point from=Scene::centreOf(part);

        INFO(String(part->getTypeName()));
        edits->onEdit.add(&recorder, &Recorder::edited);
        scene.press(from);
        scene.move(Point(from.x-8, from.y+8));
        scene.frame();

        const Color reached=hsv->getColor();

        CHECK(phasesText(recorder.phases) == "Begin Update");
        edits->setReadOnly(true);
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
        // Escape and the release after it put nothing back and edit nothing
        scene.key(keys::Escape);
        scene.release();
        CHECK((hsv->getColor() == reached));
        CHECK(phasesText(recorder.phases) == "Begin Update Commit");
        edits->setReadOnly(false);
        edits->onEdit.removeHandler(&recorder);
    }
}

namespace
{

// Inherited set, the colour \p read gives is \p inherited and the frame lays
// nothing out and fires no onEdit; cleared, it is what it was.
void checkInherited(Scene &scene, Base *editor, const std::function<Color()> &read, Color inherited)
{
    ValueEditor *edits=editor->asValueEditor();
    Recorder recorder;

    INFO(String(editor->getTypeName()));
    REQUIRE(edits);
    edits->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    const Color before=read();

    CHECK_FALSE((before == inherited));
    edits->setInherited(true);
    scene.frame();
    CHECK((read() == inherited));
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    edits->setInherited(false);
    scene.frame();
    CHECK((read() == before));
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    CHECK(phasesText(recorder.phases) == "(none)");
    edits->onEdit.removeHandler(&recorder);
}

}//namespace

TEST_CASE("Editor states: inherited, a DragNumber, VectorField, Knob, Slider and RangeSlider show their family's text colour")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    controls::VectorField *vector=scene.canvas->newChild<controls::VectorField>();
    controls::Knob *knob=scene.canvas->newChild<controls::Knob>();
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();
    controls::RangeSlider *range=scene.canvas->newChild<controls::RangeSlider>();

    field->setBounds(20, 20, 80, 20);
    vector->setBounds(20, 60, 300, 20);
    knob->setPos(20, 100);
    slider->setBounds(20, 200, 200, 24);
    slider->setValueFormat("%.0f");
    range->setBounds(20, 260, 240, 30);
    range->setValueFormat("%.0f");
    scene.frame();

    const auto &skinColors=scene.skin.Colors;

    checkInherited(scene, field, [field]() { return field->getTextColor(); }, skinColors.DragNumberInheritedText);
    checkInherited(scene, vector, [vector]() { return vector->getField(1)->getTextColor(); },
        skinColors.DragNumberInheritedText);
    REQUIRE(knob->getValueTextControl());
    checkInherited(scene, knob, [knob]() { return knob->getValueTextControl()->getTextColor(); },
        skinColors.KnobInheritedText);
    REQUIRE(slider->getValueTextControl());
    checkInherited(scene, slider, [slider]() { return slider->getValueTextControl()->getTextColor(); },
        skinColors.SliderInheritedText);
    REQUIRE(range->getValueTextControl(0));
    checkInherited(scene, range, [range]() { return range->getValueTextControl(0)->getTextColor(); },
        skinColors.SliderInheritedText);
}

TEST_CASE("Editor states: inherited, the TextBox family, ComboBox and SearchComboBox show their family's text colour")
{
    Scene scene;
    controls::TextBox *box=scene.canvas->newChild<controls::TextBox>();
    controls::NumericUpDown *number=scene.canvas->newChild<controls::NumericUpDown>();
    controls::DateEdit *date=scene.canvas->newChild<controls::DateEdit>();
    controls::ComboBox *combo=scene.canvas->newChild<controls::ComboBox>();
    controls::SearchComboBox *search=scene.canvas->newChild<controls::SearchComboBox>();

    box->setBounds(20, 20, 160, 24);
    box->setText("hello");
    number->setBounds(20, 60, 100, 20);
    date->setBounds(20, 100, 140, 24);
    date->setDate(Date(2026, 10, 15));
    combo->setBounds(20, 140, 140, 20);
    combo->addItem("Linear");
    search->setBounds(20, 180, 140, 20);
    search->addOption("Alpha");
    search->setSelectedIndex(0);
    search->setFilterable(true);
    scene.frame();

    const auto &colors=scene.skin.Colors;

    checkInherited(scene, box, [box]() { return box->getTextColor(); }, colors.TextBoxInheritedText);
    checkInherited(scene, number, [number]() { return number->getTextColor(); }, colors.TextBoxInheritedText);
    checkInherited(scene, date, [date]() { return date->getTextColor(); }, colors.TextBoxInheritedText);
    checkInherited(scene, combo, [combo]() { return combo->getTextColor(); }, colors.ComboBoxInheritedText);
    REQUIRE(search->getField());
    checkInherited(scene, search, [search]() { return search->getField()->getTextColor(); },
        colors.TextBoxInheritedText);
}

TEST_CASE("Editor states: inherited, a ColorEdit's, GradientEditor's and CurveEditor's fields take the TextBox and DragNumber colours")
{
    Scene scene;
    controls::ColorEdit *edit=scene.canvas->newChild<controls::ColorEdit>();
    controls::GradientEditor *gradient=scene.canvas->newChild<controls::GradientEditor>();
    controls::CurveEditor *curves=scene.canvas->newChild<controls::CurveEditor>();
    controls::HSVColorPicker *hsv=scene.canvas->newChild<controls::HSVColorPicker>();
    Curve curve;

    curve.addKey(0.0, 0.0);
    edit->setPos(20, 20);
    gradient->setBounds(20, 60, 300, 80);
    curves->setBounds(20, 160, 400, 300);
    curves->addCurve(&curve);
    hsv->setBounds(450, 20, 250, 130);
    // one key selected, so the footer fields are enabled
    curves->select(0, 0);
    scene.frame();

    const auto &colors=scene.skin.Colors;
    controls::TextBox *hsvField=findChild<controls::TextBox>(hsv);

    REQUIRE(hsvField);
    checkInherited(scene, edit, [edit]() { return edit->getField(0)->getTextColor(); },
        colors.TextBoxInheritedText);
    checkInherited(scene, gradient, [gradient]() { return gradient->getPositionField()->getTextColor(); },
        colors.DragNumberInheritedText);
    checkInherited(scene, curves, [curves]() { return curves->getTimeField()->getTextColor(); },
        colors.DragNumberInheritedText);
    checkInherited(scene, hsv, [hsvField]() { return hsvField->getTextColor(); }, colors.TextBoxInheritedText);
}

TEST_CASE("Editor states: inherited, a CheckBox's tick, a Switch's on track and a selected segment take their Inherited surfaces")
{
    namespace tn=skin::textured::tokyonight;
    Scene scene;
    controls::CheckBox *box=scene.canvas->newChild<controls::CheckBox>();
    controls::CheckBoxWithLabel *row=scene.canvas->newChild<controls::CheckBoxWithLabel>();
    controls::Switch *toggle=scene.canvas->newChild<controls::Switch>();
    controls::SegmentedButtons *segments=scene.canvas->newChild<controls::SegmentedButtons>();

    box->setPos(20, 20);
    box->setChecked(true);
    row->setBounds(20, 60, 160, 20);
    row->checkBox()->setChecked(true);
    toggle->setPos(20, 100);
    toggle->setOn(true);
    segments->setPos(20, 140);
    segments->addSegment("Day");
    segments->addSegment("Week");
    segments->setSelected(1, true);
    scene.frame();

    RecordingRenderer &renderer=scene.renderer;
    // a control's first primitive slot is its fill, a check box's second its tick
    auto slot=[](Base *control, size_t i) {
        std::vector<size_t> primitives, texts;

        control->getSkinControl()->appendIds(primitives, texts);
        return primitives.at(i);
    };

    checkInherited(scene, box, [&]() { return renderer.icons[slot(box, 1)]; }, tn::CheckInherited.top);
    checkInherited(scene, row, [&]() { return renderer.icons[slot(row->checkBox(), 1)]; }, tn::CheckInherited.top);
    checkInherited(scene, toggle, [&]() { return renderer.fills[slot(toggle, 0)]; }, tn::SwitchInherited.top);
    checkInherited(scene, segments, [&]() { return renderer.fills[slot(segments->getSegment(1), 0)]; },
        tn::SegmentInherited.top);
    // the unselected segment keeps its look
    segments->asValueEditor()->setInherited(true);
    scene.frame();
    CHECK((renderer.fills[slot(segments->getSegment(0), 0)] == tn::Segment.top));
    segments->asValueEditor()->setInherited(false);
}

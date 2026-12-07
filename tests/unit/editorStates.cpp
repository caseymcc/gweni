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
 *  draws it again once cleared; the Slider's thumb is hidden. A VectorField
 *  is mixed as a whole when every component is: the row's setMixed sets
 *  every component, a component's own edit clears that one alone, a row's
 *  paste clears them all, and a component added to a mixed row is mixed.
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
 *  app's setText going beneath and its own hint back once cleared; the app's
 *  clear shows the text beneath, typing clears it keeping what was typed
 *  (Begin, Update, Commit with Return), and Escape cancelling that edit makes
 *  it mixed again with the text beneath kept. A mixed NumericUpDown's value
 *  is the one beneath and a key step starts from it. A mixed ComboBox shows
 *  the dash, selectItem() moving the selection beneath, and Down from the
 *  last item gives it that item, one edit; a mixed SearchComboBox shows the
 *  dash, Down picks the next option from the one beneath, and a multi-select
 *  box hides its chips. A mixed ColorEdit has a neutral swatch (its tooltip
 *  the dash) and dashed fields, typing in a field clears every part, and a
 *  disabled ColorEdit disables its swatch, labels and fields and opens no
 *  picker (#724).
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/comboBox.h>
#include <gweni/controls/menuItem.h>
#include <gweni/controls/numericUpDown.h>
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

#include <doctest/doctest.h>

#include <vector>

using namespace gweni;
using controls::Base;
using controls::DragNumber;
using controls::EditPhase;
using controls::ValueEditor;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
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

TEST_CASE("Editor states: mixed, valueText() is empty and Ctrl+C copies nothing; read-only takes no paste")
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

TEST_CASE("Editor states: a mixed Slider hides its thumb and shows the dash; a key step and a drag clear it")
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

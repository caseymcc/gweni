/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The user-edit lifecycle (controls::ValueEditor, docs/architecture.md ->
 *  "The edit lifecycle"), on a real Canvas with the real (un-init()'d)
 *  textured skin on a StubRenderer, driven through the canvas's mouse, keys
 *  (input::onKeyEvent) and typing (Canvas::inputCharacter).
 *
 *  ValueEditor itself: begin() fires Begin once, update() begins first,
 *  commit() and cancel() end an edit and do nothing with none in progress,
 *  discrete() is all three, the phase is in info.integer, the part (or the
 *  editor) in info.control and the editor in info.controlCaller, and
 *  setValueText() goes through the parser, firing no onEdit.
 *
 *  The setters an app calls keep their events: CheckBox::setChecked and
 *  Switch::setOn fire their change events unless doEvents is false, and
 *  property::CheckBox::setPropertyValue(v, false) reaches no
 *  onPropertyValueChanged handler.
 *
 *  Then one table, a row per value editor (DragNumber, HorizontalSlider,
 *  VerticalSlider, RangeSlider, Knob, VectorField, NumericUpDown, TextBox,
 *  TextBoxMultiline, TextBoxNumeric, PasswordTextBox, Switch, MultiStateButton,
 *  CheckBox,
 *  CheckBoxWithLabel, SegmentedButtons, ComboBox, SearchComboBox, ColorEdit,
 *  HSVColorPicker, ColorPicker, GradientEditor, CurveEditor, DateEdit,
 *  TimeEdit, KeyBindingEditor). Each row's scripts are what a user does to
 *  it (a press with no motion, a drag, a drag Escape cancels, a key step, typed entry, a paste, a
 *  click), each on a fresh canvas, with the phases they must give (Begin, one
 *  Update per real change of the value, Commit or Cancel; a press with no
 *  motion none), the part they are on for a composite, whether the value
 *  (valueText()) must have changed or be the one from before, and the value
 *  they must leave. Each row's setters (setNumber, setText, setChecked,
 *  setValueText, ...) must fire no onEdit and the editor's change event as
 *  many times as they always have.
 *
 *  A row's pastes (Ctrl+V on the focused editor: one discrete edit, text
 *  that is no value changing nothing) are cases of their own.
 *
 *  A DragNumber's own cases: Escape during a drag inside a Popup cancels the
 *  drag (the value from the press back, a Cancel, the release and the mouse
 *  doing nothing more) and leaves the popup open, and with no drag the field
 *  passes Escape on, so the canvas closes the popup; typed entry committed
 *  with the text it opened with, by Return or a lost focus, keeps the value
 *  as it was, unrounded (Begin, Commit; #721), while another text of the same
 *  number is applied; a disable mid-drag and typed entry opened mid-drag
 *  commit the drag's edit, and a key step during a drag is one more Update.
 *
 *  A Slider's own cases: a key step is a hundredth of the range (a notch
 *  while clamped to the notches), ten times that with Shift and a tenth with
 *  Alt, each a discrete edit, and one at the range's end no edit at all;
 *  after Escape cancels a thumb drag, the release over the track moves
 *  nothing; a disable mid-drag commits. A RangeSlider's: Escape during a
 *  thumb drag puts both values back as the press found them, the thumb in
 *  every phase, and the release moves nothing; the focused thumb's keys step
 *  by a hundredth, ten with Shift, a tenth with Alt, and End is a pick (none
 *  at the limit already).
 *
 *  ValueEditor::numberText, a numeric editor's valueText(): the shortest text
 *  that reads back as the value (a float's as a float), in fixed notation
 *  but for the very large and the very small, "-0" as "0".
 *
 *  A Knob's own cases: Home and End are picks (none at the end already),
 *  typed entry committed untouched keeps the value as it was, and a disable
 *  mid-drag commits.
 *
 *  A VectorField's own: its value as text is every component's, and text
 *  with another count of numbers, or no number, sets nothing; a component
 *  removed mid-drag commits the row's edit. A NumericUpDown's: the buttons
 *  and the keys step it by one, ten with Shift, each a pick, none at a
 *  limit; its value as text is the whole number, and no other text sets it.
 *
 *  The TextBox family's own: a plain box passes Escape on and its edit goes
 *  on; with setEscapeCancelsEdit(true) Escape puts back the text the edit
 *  began from (one onTextChanged, the focus kept) and cancels it, and with no
 *  edit passes it on; a keystroke over a selection is one Update; Return's
 *  press goes on up to the parents and its release commits; a multiline
 *  box's Return is one more change, a lost focus its commit; a
 *  NumericUpDown's clamp at Return is one more Update before the Commit.
 *
 *  Copy and paste: the focused editor's Ctrl+C copies valueText() (at full
 *  precision), and unfocused none takes Ctrl+C or Ctrl+V; a RangeSlider's
 *  focused thumb copies and pastes the pair, a pick on the slider itself,
 *  the same pair or no pair changing nothing; a VectorField's field pastes
 *  its own component, the row's pick with the field as its part; a paste
 *  answered later is a pick if its editor is still there and nothing once
 *  it was deleted.
 *
 *  The pickers': ValueEditor::parseBool takes the words for on and off; a
 *  Switch whose onToggled turns it back makes no edit; a CheckBoxWithLabel's
 *  own Space is its box's pick, the box its part; a multi SegmentedButtons'
 *  segment Space is a pick on that segment, its value as text every
 *  selected segment's (an unknown one setting nothing), an exclusive row's
 *  one segment alone; a ComboBox's Down is a pick, none at the end; a
 *  multi-select SearchComboBox's pick from the open list is one, its
 *  setSelectedIndices none.
 *
 *  The composites' own: a ColorEdit's number clamped as its field loses the
 *  focus is one more Update inside the field's edit, its swatch (focused by
 *  a press) copies the colour, and a drag in its open picker's box is the
 *  picker's edit, Escape putting the colour back with the picker left open;
 *  the HSV picker's hue strip and R box and the RGB picker's G box are their
 *  parts, a hue dragged over a grey colour is no Update, and Escape gives a
 *  colour back exactly, alpha included; a GradientEditor's Right and Delete
 *  on a handle, and a press on the strip adding a stop, are picks (the
 *  handle, the editor), its ColorEdit's typing is its part's edit, a paste on
 *  a handle sets the stops and fires onChanged once, and its setters fire no
 *  onEdit (a paste of the stops it has fires nothing). A CurveEditor's Free key's tangent drag is an edit on the plot,
 *  Escape putting the tangent back; the plot's arrows are picks of a plot
 *  unit, a tenth with Alt; the time field's step is its part's pick; a
 *  marquee is no edit; its value as text is every key, set back with
 *  onChanged; its setters fire no onEdit. A DateEdit's and a TimeEdit's
 *  edits are the value's, not the text's: text that is no date at Return,
 *  and Escape, cancel; typed text then a step is the typed edit committed
 *  and the step's pick; a calendar's pick is one (the same day again none);
 *  P in the AM/PM section is one; the value as text is ISO.
 *
 *  Review regressions: SearchComboBox custom picks on blur, Return and the
 *  Add row; clipboard on every picker and its non-text parts, with invalid
 *  and unchanged pastes and focus isolation; GradientEditor Alt nudges in
 *  both directions; self/ancestor hides and change callbacks ending drags
 *  (including a range track pick and a replaced gradient) cannot leave an
 *  edit open; NumericUpDown reports a step after typing even when it reaches
 *  the last value its setter remembered; every row's discrete script whose
 *  change a change handler turns back reports no edit; a CurveEditor refuses
 *  a blank paste (an empty clipboard) and keeps its keys.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/colorPicker.h>
#include <gweni/controls/comboBox.h>
#include <gweni/controls/curveEditor.h>
#include <gweni/controls/dateEdit.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/gradientEditor.h>
#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/hsvColorPicker.h>
#include <gweni/controls/keyBindingEditor.h>
#include <gweni/controls/knob.h>
#include <gweni/controls/menuItem.h>
#include <gweni/controls/numericUpDown.h>
#include <gweni/controls/popup.h>
#include <gweni/controls/property/checkBox.h>
#include <gweni/controls/rangeSlider.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/segmentedButtons.h>
#include <gweni/controls/multiStateButton.h>
#include <gweni/controls/switch.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/timeEdit.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/vectorField.h>
#include <gweni/controls/verticalSlider.h>
#include <gweni/curve.h>
#include <gweni/date.h>
#include <gweni/gradient.h>
#include <gweni/inputHandler.h>
#include <gweni/keyBinding.h>
#include <gweni/platforms/inputEvent.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <cstdlib>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace gweni;
using controls::Base;
using controls::EditPhase;
using controls::ValueEditor;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    //! A control to give the focus to, so the one edited loses it.
    controls::Button *other=nullptr;
    //! What a row's editor needs kept alive beside it (a Gradient, a Curve).
    std::vector<std::shared_ptr<void>> owned;

    //! The clock only moves on, and every press is a second after the last,
    //! so two presses are a double-click only when a script makes them one.
    static double &clock()
    {
        static double now=5000.0;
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
        // the button and key state, the hover and the focus are process-global
        canvas->inputMouseButton(0, false);
        for(int key : {keys::Shift, keys::Alt, keys::Control})
            input::onKeyEvent(canvas, key, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    template<typename T>
    T *own(T value)
    {
        auto kept=std::make_shared<T>(std::move(value));

        owned.push_back(kept);
        return kept.get();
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

    //! The canvas point of \p local in \p control.
    static Point in(Base *control, Point local)
    {
        const Point at=control->localPosToCanvas();

        return Point(at.x+local.x, at.y+local.y);
    }

    void move(Point to)
    {
        canvas->inputMouseMoved(to.x, to.y, 0, 0);
    }

    void press(Point at)
    {
        clock()+=1.0;
        pressNow(at);
    }

    //! A press with the clock where it is: a double-click's second press.
    void pressNow(Point at)
    {
        move(at);
        canvas->inputMouseButton(0, true);
    }

    void release()
    {
        canvas->inputMouseButton(0, false);
        frame();
    }

    void click(Point at)
    {
        press(at);
        release();
    }

    void doubleClick(Point at)
    {
        press(at);
        canvas->inputMouseButton(0, false);
        pressNow(at);
        release();
    }

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        frame();
    }

    void hold(int key, bool down)
    {
        input::onKeyEvent(canvas, key, down);
    }

    void type(const char *text)
    {
        for(const char *c=text; *c; ++c)
            canvas->inputCharacter(static_cast<UnicodeChar>(*c));
        frame();
    }

    //! Ctrl+\p letter, the way an accelerator arrives: Control held through
    //! the character.
    void ctrl(char letter)
    {
        hold(keys::Control, true);
        canvas->inputCharacter(static_cast<UnicodeChar>(letter));
        hold(keys::Control, false);
        frame();
    }

    void paste(const char *text)
    {
        platform::setClipboardText(text);
        ctrl('v');
    }

    //! Gives the focus away, so \p control loses it.
    void blur()
    {
        click(centreOf(other));
    }
};

//! Each phase onEdit fired, and the part it named.
struct Recorder: public event::Handler
{
    std::vector<EditPhase> phases;
    std::vector<Base *> parts;
    std::vector<Base *> callers;

    void edited(event::Info info)
    {
        phases.push_back(static_cast<EditPhase>(info.integer));
        parts.push_back(info.control);
        callers.push_back(info.controlCaller);
    }
};

struct Counter: public event::Handler
{
    int count=0;
    void changed(event::Info) { ++count; }
};

const char *phaseName(EditPhase phase)
{
    switch(phase)
    {
    case EditPhase::Begin: return "Begin";
    case EditPhase::Update: return "Update";
    case EditPhase::Commit: return "Commit";
    case EditPhase::Cancel: return "Cancel";
    }
    return "?";
}

String phasesText(const std::vector<EditPhase> &phases)
{
    String text;

    for(EditPhase phase : phases)
    {
        if(!text.empty())
            text+=" ";
        text+=phaseName(phase);
    }
    return text.empty()?String("(none)"):text;
}

//! The phases with each run of Updates as one: for a drag whose count of real
//! changes depends on the control's geometry.
std::vector<EditPhase> compressed(const std::vector<EditPhase> &phases)
{
    std::vector<EditPhase> out;

    for(EditPhase phase : phases)
    {
        if(phase == EditPhase::Update && !out.empty() && out.back() == EditPhase::Update)
            continue;
        out.push_back(phase);
    }
    return out;
}

const std::vector<EditPhase> None;
const std::vector<EditPhase> Discrete{EditPhase::Begin, EditPhase::Update, EditPhase::Commit};
const std::vector<EditPhase> Cancelled{EditPhase::Begin, EditPhase::Update, EditPhase::Cancel};

//! What a script leaves the value as.
enum class Outcome
{
    Unchanged,  //!< valueText() is the one from before
    Changed     //!< valueText() is not
};

struct Script
{
    const char *name;
    std::function<void(Scene &, Base *)> run;
    std::vector<EditPhase> phases;
    Outcome outcome;
    //! Each run of Updates counted as one (a drag's count of real changes).
    bool anyUpdates=false;
    //! The part every phase must name; null: the editor itself.
    std::function<Base *(Base *)> part=nullptr;
    //! Checks the value it left, through the editor's own getter.
    std::function<void(Base *)> check=nullptr;
};

struct Setter
{
    const char *name;
    std::function<void(Base *)> set;
    //! The change event's calls it makes (as it always has).
    int changes;
};

struct Row
{
    std::function<Base *(Scene &)> make;
    //! The editor's change event (onValueChanged, onToggled, ...).
    std::function<event::Caller &(Base *)> changed;
    std::vector<Script> scripts;
    //! Ctrl+V on the focused editor, which a row's paste case runs.
    std::vector<Script> pastes;
    std::vector<Setter> setters;
};

//! With \p countChanges, the row's change event must fire for a script that
//! changes the value and not for one that does not (a paste is the user's
//! change, whatever its setter fires).
void runScript(const Row &row, const Script &script, bool countChanges=false)
{
    const std::string scriptName=script.name;
    CAPTURE(scriptName);
    Scene scene;
    Base *editor=row.make(scene);

    scene.frame();
    scene.frame();

    ValueEditor *value=editor->asValueEditor();

    // Not REQUIRE: an editor not wired yet still runs its script and the
    // checks of the value it leaves, which hold today.
    CHECK_MESSAGE(value != nullptr, "asValueEditor() is null");

    Recorder recorder;
    Counter changes;
    String before;

    if(countChanges)
        row.changed(editor).add(&changes, &Counter::changed);
    if(value)
    {
        CHECK(value->owner() == editor);
        value->onEdit.add(&recorder, &Recorder::edited);
        before=value->valueText();
    }

    script.run(scene, editor);
    scene.frame();

    if(script.check)
        script.check(editor);

    if(!value)
        return;

    const std::vector<EditPhase> got=script.anyUpdates?compressed(recorder.phases):recorder.phases;

    CHECK(phasesText(got) == phasesText(script.phases));
    CHECK_FALSE(value->isEditing());
    CHECK(value->editPart() == nullptr);

    Base *part=script.part?script.part(editor):editor;

    for(size_t i=0; i < recorder.parts.size(); ++i)
    {
        CAPTURE(i);
        CHECK(recorder.parts[i] == part);
        CHECK(recorder.callers[i] == editor);
    }

    if(script.outcome == Outcome::Unchanged)
        CHECK(value->valueText() == before);
    else
        CHECK(value->valueText() != before);

    if(countChanges)
    {
        if(script.outcome == Outcome::Unchanged)
            CHECK(changes.count == 0);
        else
            CHECK(changes.count > 0);
    }
}

void runSetters(const Row &row)
{
    Scene scene;
    Base *editor=row.make(scene);

    scene.frame();
    scene.frame();

    ValueEditor *value=editor->asValueEditor();

    CHECK_MESSAGE(value != nullptr, "asValueEditor() is null");

    Recorder recorder;
    Counter changes;

    if(value)
        value->onEdit.add(&recorder, &Recorder::edited);
    row.changed(editor).add(&changes, &Counter::changed);

    for(const Setter &setter : row.setters)
    {
        const std::string setterName=setter.name;
        CAPTURE(setterName);
        changes.count=0;
        setter.set(editor);
        scene.frame();
        CHECK(changes.count == setter.changes);
        CHECK(phasesText(recorder.phases) == "(none)");
        if(value)
            CHECK_FALSE(value->isEditing());
    }
}

void runRow(const Row &row)
{
    for(const Script &script : row.scripts)
        runScript(row, script);
    runSetters(row);
}

void runPastes(const Row &row)
{
    REQUIRE_FALSE(row.pastes.empty());
    for(const Script &script : row.pastes)
        runScript(row, script, true);
}

template<typename T>
T *as(Base *control)
{
    return gweni_cast<T>(control);
}

template<typename T>
T *find(Base *root)
{
    T *found=nullptr;

    test::forEachControl(root, [&](Base *control) {
        if(!found)
            found=gweni_cast<T>(control);
    });
    return found;
}

//! A drag from \p from by \p steps moves of \p step each, then the release;
//! \p modifier (keys::Shift, keys::Alt) held from after the press, once the
//! press has given the focus (a key held across a focus change is let go).
void drag(Scene &scene, Point from, Point step, int steps, int modifier=keys::Invalid)
{
    scene.press(from);
    scene.frame();
    if(modifier != keys::Invalid)
        scene.hold(modifier, true);
    for(int i=1; i <= steps; ++i)
    {
        scene.move(Point(from.x+step.x*i, from.y+step.y*i));
        scene.frame();
    }
    scene.release();
    if(modifier != keys::Invalid)
        scene.hold(modifier, false);
}

//! The same drag, Escape pressed before the release.
void dragEscaped(Scene &scene, Point from, Point step, int steps)
{
    scene.press(from);
    scene.frame();
    for(int i=1; i <= steps; ++i)
    {
        scene.move(Point(from.x+step.x*i, from.y+step.y*i));
        scene.frame();
    }
    scene.key(keys::Escape);
    // the mouse moves nothing more, and the release commits nothing
    scene.move(Point(from.x+step.x*(steps+3), from.y+step.y*(steps+3)));
    scene.frame();
    scene.release();
}

void pressStill(Scene &scene, Point at)
{
    scene.press(at);
    scene.frame();
    scene.release();
}

void focusAndKey(Scene &scene, Base *control, int key)
{
    control->focus();
    scene.frame();
    scene.key(key);
}

//! Selects all of \p box's text and types \p text over it.
void typeOver(Scene &scene, controls::TextBox *box, const char *text)
{
    box->focus();
    box->onSelectAll(box);
    scene.frame();
    scene.type(text);
}

//! ValueEditor::setValueText on \p editor; false for no value editor.
bool setText(Base *editor, const char *text)
{
    ValueEditor *value=editor->asValueEditor();

    return value && value->setValueText(text);
}

// --- the rows ---------------------------------------------------------------

using controls::DragNumber;

Row dragNumberRow()
{
    Row row;

    row.make=[](Scene &scene) -> Base * {
        DragNumber *field=scene.canvas->newChild<DragNumber>();

        field->setPos(20, 20);
        return field;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<DragNumber>(e)->onValueChanged; };
    auto number=[](Base *e) { return as<DragNumber>(e)->getNumber(); };
    row.scripts={
        {"a press with no motion", [](Scene &s, Base *e) { pressStill(s, Scene::centreOf(e)); }, None,
            Outcome::Unchanged},
        {"a drag of two moves", [](Scene &s, Base *e) { drag(s, Scene::centreOf(e), Point(10, 0), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(2.0)); }},
        {"a drag Escape cancels", [](Scene &s, Base *e) { dragEscaped(s, Scene::centreOf(e), Point(10, 0), 1); },
            Cancelled, Outcome::Unchanged, false, nullptr, [=](Base *e) { CHECK(number(e) == 0.0); }},
        {"a drag with Shift is coarse", [](Scene &s, Base *e) {
                drag(s, Scene::centreOf(e), Point(1, 0), 1, keys::Shift);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(1.0)); }},
        {"a drag with Alt is fine", [](Scene &s, Base *e) {
                drag(s, Scene::centreOf(e), Point(10, 0), 1, keys::Alt);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(0.1)); }},
        {"a key step", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Up); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(0.1)); }},
        {"typed entry committed by Return", [](Scene &s, Base *e) {
                s.doubleClick(Scene::centreOf(e));
                s.type("7");
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == 7.0); }},
        {"typed entry committed by a lost focus", [](Scene &s, Base *e) {
                s.doubleClick(Scene::centreOf(e));
                s.type("4");
                s.blur();
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == 4.0); }},
        {"typed entry Escape cancels", [](Scene &s, Base *e) {
                s.doubleClick(Scene::centreOf(e));
                s.type("7");
                s.key(keys::Escape);
            }, {EditPhase::Begin, EditPhase::Cancel}, Outcome::Unchanged, false, nullptr,
            [=](Base *e) { CHECK(number(e) == 0.0); }},
        {"typed entry committed unchanged", [](Scene &s, Base *e) {
                s.doubleClick(Scene::centreOf(e));
                s.key(keys::Return);
            }, {EditPhase::Begin, EditPhase::Commit}, Outcome::Unchanged},
    };
    // Ctrl+V (step 7 of #991 wires it): its own cases below
    row.pastes={
        {"a paste", [](Scene &s, Base *e) {
                e->focus();
                s.paste("3.5");
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == 3.5); }},
        {"a paste of no number", [](Scene &s, Base *e) {
                e->focus();
                s.paste("abc");
            }, None, Outcome::Unchanged},
    };
    row.setters={
        {"setNumber", [](Base *e) { as<DragNumber>(e)->setNumber(5.0); }, 1},
        {"setNumber without events", [](Base *e) { as<DragNumber>(e)->setNumber(6.0, false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "4")); }, 1},
        {"setValueText of no number", [](Base *e) { CHECK_FALSE(setText(e, "x")); }, 0},
    };
    return row;
}

template<typename SliderT>
Row sliderRow(bool horizontal)
{
    Row row;

    row.make=[horizontal](Scene &scene) -> Base * {
        SliderT *slider=scene.canvas->newChild<SliderT>();

        if(horizontal)
            slider->setBounds(20, 20, 200, 20);
        else
            slider->setBounds(20, 20, 20, 200);
        slider->setRange(0, 100);
        slider->setFloatValue(50, false);
        return slider;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<controls::Slider>(e)->onValueChanged; };
    auto thumb=[](Base *e) { return Scene::centreOf(as<controls::Slider>(e)->getSliderBar()); };
    auto value=[](Base *e) { return as<controls::Slider>(e)->getFloatValue(); };
    const Point step=horizontal?Point(20, 0):Point(0, -20);
    // the track's far end, away from the thumb
    auto track=[horizontal](Base *e) {
        return horizontal?Scene::in(e, Point(e->getWidth()-4, e->getHeight()/2)):Scene::in(e, Point(e->getWidth()/2, 4));
    };
    row.scripts={
        {"a press on the thumb with no motion", [=](Scene &s, Base *e) { pressStill(s, thumb(e)); }, None,
            Outcome::Unchanged},
        {"a thumb drag", [=](Scene &s, Base *e) { drag(s, thumb(e), step, 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(value(e) > 50.0f); }},
        {"a thumb drag Escape cancels", [=](Scene &s, Base *e) { dragEscaped(s, thumb(e), step, 1); },
            Cancelled, Outcome::Unchanged, false, nullptr, [=](Base *e) { CHECK(value(e) == 50.0f); }},
        {"a track press", [=](Scene &s, Base *e) { pressStill(s, track(e)); }, Discrete, Outcome::Changed,
            false, nullptr, [=](Base *e) { CHECK(value(e) > 50.0f); }},
        {"a key step", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Right); }, Discrete, Outcome::Changed,
            false, nullptr, [=](Base *e) { CHECK(value(e) == 51.0f); }},
    };
    // Ctrl+V (step 7 of #991 wires it): its own cases below
    row.pastes={
        {"a paste", [](Scene &s, Base *e) {
                e->focus();
                s.paste("25");
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(value(e) == 25.0f); }},
    };
    row.setters={
        {"setFloatValue", [](Base *e) { as<controls::Slider>(e)->setFloatValue(10); }, 1},
        {"setValueText", [](Base *e) { CHECK(setText(e, "20")); }, 1},
    };
    return row;
}

Row rangeSliderRow()
{
    using controls::RangeSlider;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        RangeSlider *slider=scene.canvas->newChild<RangeSlider>();

        slider->setBounds(20, 20, 220, 30);
        slider->setRange(0, 100);
        slider->setValues(30, 70);
        return slider;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<RangeSlider>(e)->onValueChanged; };
    auto lowThumb=[](Base *e) {
        const Rect r=as<RangeSlider>(e)->getThumbRect(0);
        return Scene::in(e, Point(r.x+r.w/2, r.y+r.h/2));
    };
    auto low=[](Base *e) { return as<RangeSlider>(e)->getLow(); };
    auto thumb0=[](Base *e) -> Base * { return as<RangeSlider>(e)->getThumb(0); };
    row.scripts={
        {"a press on a thumb with no motion", [=](Scene &s, Base *e) { pressStill(s, lowThumb(e)); }, None,
            Outcome::Unchanged},
        {"a thumb drag", [=](Scene &s, Base *e) { drag(s, lowThumb(e), Point(10, 0), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            thumb0, [=](Base *e) { CHECK(low(e) > 30.0); }},
        {"a thumb drag Escape cancels", [=](Scene &s, Base *e) { dragEscaped(s, lowThumb(e), Point(10, 0), 1); },
            Cancelled, Outcome::Unchanged, false, thumb0, [=](Base *e) { CHECK(low(e) == 30.0); }},
        {"a track press", [](Scene &s, Base *e) { pressStill(s, Scene::in(e, Point(6, e->getHeight()/2))); },
            Discrete, Outcome::Changed, false, thumb0, [=](Base *e) { CHECK(low(e) < 30.0); }},
        {"a key step", [](Scene &s, Base *e) { focusAndKey(s, as<RangeSlider>(e)->getThumb(0), keys::Right); },
            Discrete, Outcome::Changed, false, thumb0, [=](Base *e) { CHECK(low(e) > 30.0); }},
    };
    row.setters={
        {"setValues", [](Base *e) { as<RangeSlider>(e)->setValues(10, 90); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "20, 80")); }, 0},
    };
    return row;
}

Row knobRow()
{
    using controls::Knob;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        Knob *knob=scene.canvas->newChild<Knob>();

        knob->setPos(20, 20);
        knob->setNumber(0.5, false);
        return knob;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<Knob>(e)->onValueChanged; };
    auto dial=[](Base *e) {
        const Rect r=as<Knob>(e)->getDialRect();
        return Scene::in(e, Point(r.x+r.w/2, r.y+r.h/2));
    };
    auto number=[](Base *e) { return as<Knob>(e)->getNumber(); };
    auto shifted=[](int key, int modifier) {
        return [=](Scene &s, Base *e) {
            e->focus();
            s.frame();
            s.hold(modifier, true);
            s.key(key);
            s.hold(modifier, false);
        };
    };
    row.scripts={
        {"a press with no motion", [=](Scene &s, Base *e) { pressStill(s, dial(e)); }, None, Outcome::Unchanged},
        {"a drag up of two moves", [=](Scene &s, Base *e) { drag(s, dial(e), Point(0, -10), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(0.5+20.0/Knob::DragRange)); }},
        {"a drag Escape cancels", [=](Scene &s, Base *e) { dragEscaped(s, dial(e), Point(0, -10), 1); },
            Cancelled, Outcome::Unchanged, false, nullptr, [=](Base *e) { CHECK(number(e) == 0.5); }},
        {"a key step", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Up); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(0.51)); }},
        {"a key step with Shift is coarse", shifted(keys::Up, keys::Shift), Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(0.6)); }},
        {"a key step with Alt is fine", shifted(keys::Up, keys::Alt), Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(number(e) == doctest::Approx(0.501)); }},
        {"typed entry committed by Return", [=](Scene &s, Base *e) {
                s.doubleClick(dial(e));
                s.type("0.25");
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == 0.25); }},
        {"typed entry Escape cancels", [=](Scene &s, Base *e) {
                s.doubleClick(dial(e));
                s.type("0.25");
                s.key(keys::Escape);
            }, {EditPhase::Begin, EditPhase::Cancel}, Outcome::Unchanged, false, nullptr,
            [=](Base *e) { CHECK(number(e) == 0.5); }},
    };
    // Ctrl+V (step 7 of #991 wires it): its own cases below
    row.pastes={
        {"a paste", [](Scene &s, Base *e) {
                e->focus();
                s.paste("0.75");
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(number(e) == 0.75); }},
    };
    row.setters={
        {"setNumber", [](Base *e) { as<Knob>(e)->setNumber(0.2); }, 1},
        {"setNumber without events", [](Base *e) { as<Knob>(e)->setNumber(0.3, false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "0.4")); }, 1},
    };
    return row;
}

Row vectorFieldRow()
{
    using controls::VectorField;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        VectorField *field=scene.canvas->newChild<VectorField>();

        field->setComponentCount(3);
        field->setBounds(20, 20, 300, 20);
        return field;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<VectorField>(e)->onChanged; };
    auto field=[](int i) { return [=](Base *e) -> Base * { return as<VectorField>(e)->getField(i); }; };
    auto value=[](Base *e, int i) { return as<VectorField>(e)->getValue(i); };
    row.scripts={
        {"a drag of a component", [=](Scene &s, Base *e) { drag(s, Scene::centreOf(field(1)(e)), Point(1, 0), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            field(1), [=](Base *e) { CHECK(value(e, 1) == doctest::Approx(0.2)); }},
        {"a drag of a component Escape cancels",
            [=](Scene &s, Base *e) { dragEscaped(s, Scene::centreOf(field(2)(e)), Point(1, 0), 1); },
            Cancelled, Outcome::Unchanged, false, field(2), [=](Base *e) { CHECK(value(e, 2) == 0.0); }},
        {"typed entry in a component", [=](Scene &s, Base *e) {
                s.doubleClick(Scene::centreOf(field(0)(e)));
                s.type("5");
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, field(0), [=](Base *e) { CHECK(value(e, 0) == 5.0); }},
        {"a key step in a component", [=](Scene &s, Base *e) { focusAndKey(s, field(2)(e), keys::Up); },
            Discrete, Outcome::Changed, false, field(2), [=](Base *e) { CHECK(value(e, 2) == doctest::Approx(0.1)); }},
    };
    row.setters={
        {"setValue", [](Base *e) { as<VectorField>(e)->setValue(0, 1.0); }, 1},
        {"setValue without events", [](Base *e) { as<VectorField>(e)->setValue(0, 2.0, false); }, 0},
        {"setValues", [](Base *e) { as<VectorField>(e)->setValues({3.0, 4.0, 0.0, 0.0}); }, 2},
        {"setValueText", [](Base *e) { CHECK(setText(e, "3, 4, 5")); }, 1},
    };
    return row;
}

Row numericUpDownRow()
{
    using controls::NumericUpDown;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        NumericUpDown *box=scene.canvas->newChild<NumericUpDown>();

        box->setBounds(20, 20, 80, 20);
        box->setMin(0);
        box->setMax(100);
        box->setIntValue(10);
        return box;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<NumericUpDown>(e)->onChanged; };
    auto value=[](Base *e) { return as<NumericUpDown>(e)->getIntValue(); };
    row.scripts={
        {"a key step", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Up); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(value(e) == 11); }},
        {"a press of the up button", [](Scene &s, Base *e) {
                s.click(Scene::centreOf(find<controls::NumericUpDownButton_Up>(e)));
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(value(e) == 11); }},
        {"typed text committed by Return", [](Scene &s, Base *e) {
                typeOver(s, as<controls::TextBox>(e), "42");
                s.key(keys::Return);
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(value(e) == 42); }},
    };
    row.setters={
        {"setIntValue", [](Base *e) { as<NumericUpDown>(e)->setIntValue(20); }, 1},
        {"setValueText", [](Base *e) { CHECK(setText(e, "30")); }, 1},
    };
    return row;
}

//! A TextBox family member: typing begins, Return (single-line) or a lost
//! focus commits; a plain box's Escape cancels nothing.
template<typename BoxT>
Row textBoxRow(bool multiline, const char *typed)
{
    Row row;

    row.make=[multiline](Scene &scene) -> Base * {
        BoxT *box=scene.canvas->newChild<BoxT>();

        box->setBounds(20, 20, 200, multiline?80:20);
        box->setText("1");
        return box;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<controls::TextBox>(e)->onTextChangedCaller; };
    const String expected=String(typed);
    row.scripts={
        {"typing committed by a lost focus", [=](Scene &s, Base *e) {
                typeOver(s, as<controls::TextBox>(e), typed);
                s.blur();
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(as<controls::TextBox>(e)->getText() == expected); }},
        {"a plain box's Escape cancels nothing", [=](Scene &s, Base *e) {
                typeOver(s, as<controls::TextBox>(e), typed);
                s.key(keys::Escape);
                s.blur();
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(as<controls::TextBox>(e)->getText() == expected); }},
        {"focus lost with nothing typed", [](Scene &s, Base *e) {
                e->focus();
                s.frame();
                s.blur();
            }, None, Outcome::Unchanged},
    };
    if(!multiline)
    {
        row.scripts.push_back({"typing committed by Return", [=](Scene &s, Base *e) {
                typeOver(s, as<controls::TextBox>(e), typed);
                s.key(keys::Return);
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(as<controls::TextBox>(e)->getText() == expected); }});
    }
    row.setters={
        {"setText", [](Base *e) { as<controls::TextBox>(e)->setText("2"); }, 1},
        {"setText without events", [](Base *e) { as<controls::TextBox>(e)->setText("3", false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "4")); }, 1},
    };
    return row;
}

Row switchRow()
{
    using controls::Switch;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        Switch *control=scene.canvas->newChild<Switch>();

        control->setText("Wi-Fi");
        control->setPos(20, 20);
        return control;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<Switch>(e)->onToggled; };
    auto on=[](Base *e) { return as<Switch>(e)->isOn(); };
    row.scripts={
        {"a click", [](Scene &s, Base *e) { s.click(Scene::centreOf(e)); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(on(e)); }},
        {"Space", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Space); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(on(e)); }},
    };
    // Ctrl+V (step 7 of #991 wires it): its own cases below
    row.pastes={
        {"a paste", [](Scene &s, Base *e) {
                e->focus();
                s.paste("1");
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(on(e)); }},
    };
    row.setters={
        {"setOn", [](Base *e) { as<Switch>(e)->setOn(true); }, 1},
        {"setOn without events", [](Base *e) { as<Switch>(e)->setOn(false, false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "1")); }, 1},
    };
    return row;
}

Row multiStateRow()
{
    using controls::MultiStateButton;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        MultiStateButton *control=scene.canvas->newChild<MultiStateButton>();

        control->addState({"Shown", "", "", ""});
        control->addState({"Hidden", "", "", ""});
        control->addState({"Locked", "", "", ""});
        control->setPos(20, 20);
        return control;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<MultiStateButton>(e)->onStateChanged; };
    auto state=[](Base *e) { return as<MultiStateButton>(e)->getState(); };
    row.scripts={
        {"a click", [](Scene &s, Base *e) { s.click(Scene::centreOf(e)); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(state(e) == 1); }},
        {"a Shift+click", [](Scene &s, Base *e) {
                s.hold(keys::Shift, true);
                s.click(Scene::centreOf(e));
                s.hold(keys::Shift, false);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(state(e) == 2); }},
        {"Space", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Space); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(state(e) == 1); }},
    };
    row.pastes={
        {"a paste", [](Scene &s, Base *e) {
                e->focus();
                s.paste("Locked");
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(state(e) == 2); }},
        {"a paste of no state's text", [](Scene &s, Base *e) {
                e->focus();
                s.paste("Gone");
            }, None, Outcome::Unchanged},
    };
    // a newer control's setters fire nothing
    row.setters={
        {"setState", [](Base *e) { as<MultiStateButton>(e)->setState(2); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "Hidden")); }, 0},
    };
    return row;
}

Row checkBoxRow()
{
    using controls::CheckBox;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        CheckBox *box=scene.canvas->newChild<CheckBox>();

        box->setPos(20, 20);
        return box;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<CheckBox>(e)->onCheckChanged; };
    auto checked=[](Base *e) { return as<CheckBox>(e)->isChecked(); };
    row.scripts={
        {"a click", [](Scene &s, Base *e) { s.click(Scene::centreOf(e)); }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(checked(e)); }},
        // a plain CheckBox takes no keys; one made to (a property row's) toggles on Space
        {"Space on a box that takes keys", [](Scene &s, Base *e) {
                e->setKeyboardInputEnabled(true);
                focusAndKey(s, e, keys::Space);
            }, Discrete, Outcome::Changed, false,
            nullptr, [=](Base *e) { CHECK(checked(e)); }},
    };
    row.setters={
        {"setChecked", [](Base *e) { as<CheckBox>(e)->setChecked(true); }, 1},
        {"setChecked without events", [](Base *e) { as<CheckBox>(e)->setChecked(false, false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "1")); }, 1},
    };
    return row;
}

Row checkBoxWithLabelRow()
{
    using controls::CheckBoxWithLabel;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        CheckBoxWithLabel *box=scene.canvas->newChild<CheckBoxWithLabel>();

        box->label()->setText("Visible");
        box->setBounds(20, 20, 200, 20);
        return box;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<CheckBoxWithLabel>(e)->checkBox()->onCheckChanged; };
    auto box=[](Base *e) -> Base * { return as<CheckBoxWithLabel>(e)->checkBox(); };
    auto checked=[](Base *e) { return as<CheckBoxWithLabel>(e)->checkBox()->isChecked(); };
    row.scripts={
        {"a click on the box", [=](Scene &s, Base *e) { s.click(Scene::centreOf(box(e))); }, Discrete,
            Outcome::Changed, false, box, [=](Base *e) { CHECK(checked(e)); }},
        {"a click on the label", [](Scene &s, Base *e) {
                s.click(Scene::centreOf(as<CheckBoxWithLabel>(e)->label()));
            }, Discrete, Outcome::Changed, false, box, [=](Base *e) { CHECK(checked(e)); }},
    };
    row.setters={
        {"setChecked", [](Base *e) { as<CheckBoxWithLabel>(e)->checkBox()->setChecked(true); }, 1},
    };
    return row;
}

Row segmentedRow()
{
    using controls::SegmentedButtons;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        SegmentedButtons *buttons=scene.canvas->newChild<SegmentedButtons>();

        buttons->addSegment("Day");
        buttons->addSegment("Week");
        buttons->addSegment("Month");
        buttons->setPos(20, 20);
        return buttons;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<SegmentedButtons>(e)->onSelectionChange; };
    auto segment=[](int i) { return [=](Base *e) -> Base * { return as<SegmentedButtons>(e)->getSegment(i); }; };
    auto selected=[](Base *e) { return as<SegmentedButtons>(e)->getSelectedIndex(); };
    row.scripts={
        {"a click on a segment", [=](Scene &s, Base *e) { s.click(Scene::centreOf(segment(2)(e))); }, Discrete,
            Outcome::Changed, false, segment(2), [=](Base *e) { CHECK(selected(e) == 2); }},
        {"a click on the selected segment", [=](Scene &s, Base *e) { s.click(Scene::centreOf(segment(0)(e))); },
            None, Outcome::Unchanged},
        {"Right on the focused segment", [=](Scene &s, Base *e) { focusAndKey(s, segment(0)(e), keys::Right); },
            Discrete, Outcome::Changed, false, segment(1), [=](Base *e) { CHECK(selected(e) == 1); }},
    };
    row.setters={
        {"setSelected", [](Base *e) { as<SegmentedButtons>(e)->setSelected(1, true); }, 1},
        {"setValueText", [](Base *e) { CHECK(setText(e, "Month")); }, 1},
    };
    return row;
}

Row comboBoxRow()
{
    using controls::ComboBox;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        ComboBox *combo=scene.canvas->newChild<ComboBox>();

        combo->setBounds(20, 20, 150, 20);
        combo->addItem("Linear", "linear");
        combo->addItem("Smooth", "smooth");
        combo->addItem("Constant", "constant");
        return combo;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<ComboBox>(e)->onSelection; };
    auto selectedText=[](Base *e) { return as<ComboBox>(e)->getSelectedItem()->getText(); };
    row.scripts={
        {"an item picked from the list", [](Scene &s, Base *e) {
                ComboBox *combo=as<ComboBox>(e);
                controls::MenuItem *item=nullptr;

                s.click(Scene::centreOf(combo));
                s.frame();
                test::forEachControl(s.canvas, [&](Base *control) {
                    auto *candidate=gweni_cast<controls::MenuItem>(control);
                    if(candidate && candidate->visible() && candidate->getText() == "Constant")
                        item=candidate;
                });
                REQUIRE(item != nullptr);
                s.click(Scene::centreOf(item));
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(selectedText(e) == "Constant"); }},
    };
    row.setters={
        {"selectItemByName", [](Base *e) { as<ComboBox>(e)->selectItemByName("smooth"); }, 1},
        {"selectItemByName without events", [](Base *e) { as<ComboBox>(e)->selectItemByName("constant", false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "Linear")); }, 1},
    };
    return row;
}

Row searchComboRow()
{
    using controls::SearchComboBox;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        SearchComboBox *box=scene.canvas->newChild<SearchComboBox>();

        box->setBounds(20, 20, 150, 20);
        box->addOption("Alpha");
        box->addOption("Beta");
        box->addOption("Gamma");
        return box;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<SearchComboBox>(e)->onSelection; };
    auto selected=[](Base *e) { return as<SearchComboBox>(e)->getSelectedIndex(); };
    row.scripts={
        {"Down on the closed box", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Down); }, Discrete,
            Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(selected(e) == 1); }},
        {"a custom value on blur", [](Scene &s, Base *e) {
                auto *box=as<SearchComboBox>(e);
                box->setAllowCustomValue(true);
                typeOver(s, box->getField(), "Zeta");
                s.blur();
            }, Discrete, Outcome::Changed, false, nullptr,
            [](Base *e) { CHECK(e->asValueEditor()->valueText() == "Zeta"); }},
        {"a custom value on Return with the list closed", [](Scene &s, Base *e) {
                auto *box=as<SearchComboBox>(e);
                box->setAllowCustomValue(true);
                typeOver(s, box->getField(), "Zeta");
                box->closeList();
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, nullptr,
            [](Base *e) { CHECK(e->asValueEditor()->valueText() == "Zeta"); }},
        {"a custom value from the Add row", [](Scene &s, Base *e) {
                auto *box=as<SearchComboBox>(e);
                box->setAllowCustomValue(true);
                typeOver(s, box->getField(), "Zeta");
                s.frame();
                auto *row=find<controls::internal::SearchComboBoxRow>(s.canvas);
                REQUIRE(row != nullptr);
                s.click(Scene::centreOf(row));
            }, Discrete, Outcome::Changed, false, nullptr,
            [](Base *e) { CHECK(e->asValueEditor()->valueText() == "Zeta"); }},
    };
    row.setters={
        {"setSelectedIndex", [](Base *e) { as<SearchComboBox>(e)->setSelectedIndex(2); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "Beta")); }, 0},
    };
    return row;
}

//! Multi-select (the tag editor): Alpha picked, free text allowed.
Row searchComboMultiRow()
{
    using controls::SearchComboBox;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        auto *box=as<SearchComboBox>(searchComboRow().make(scene));

        box->setMultiSelect(true);
        box->setAllowCustomValue(true);
        box->setSelectedIndices({0});
        return box;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<SearchComboBox>(e)->onSelectionChange; };
    auto indices=[](Base *e) { return as<SearchComboBox>(e)->getSelectedIndices(); };
    row.scripts={
        {"a pick from the list", [](Scene &s, Base *e) {
                auto *box=as<SearchComboBox>(e);
                box->getField()->focus();
                s.frame();
                s.key(keys::Down);
                REQUIRE(box->isListOpen());
                s.key(keys::Down);
                s.key(keys::Down);
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, nullptr,
            [=](Base *e) { CHECK(indices(e) == std::vector<int>{0, 1}); }},
        {"Backspace in the empty field", [](Scene &s, Base *e) {
                as<SearchComboBox>(e)->getField()->focus();
                s.frame();
                s.key(keys::Backspace);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(indices(e).empty()); }},
    };
    row.setters={
        {"setSelectedIndices", [](Base *e) { as<SearchComboBox>(e)->setSelectedIndices({1, 2}); }, 0},
    };
    return row;
}

Row colorEditRow()
{
    using controls::ColorEdit;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        ColorEdit *edit=scene.canvas->newChild<ColorEdit>();

        edit->setPos(20, 20);
        edit->setColor(Color(224, 175, 104, 200), false);
        return edit;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<ColorEdit>(e)->onColorChanged; };
    auto field0=[](Base *e) -> Base * { return as<ColorEdit>(e)->getField(0); };
    row.scripts={
        {"typing into the R field, committed by Return", [=](Scene &s, Base *e) {
                typeOver(s, as<ColorEdit>(e)->getField(0), "90");
                s.key(keys::Return);
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, false,
            field0, [](Base *e) { CHECK(as<ColorEdit>(e)->getColor().r == 90); }},
    };
    // Ctrl+V (step 7 of #991 wires it): its own cases below
    row.pastes={
        {"a paste on the swatch", [](Scene &s, Base *e) {
                as<ColorEdit>(e)->getSwatch()->focus();
                s.paste("#102030FF");
            }, Discrete, Outcome::Changed, false, nullptr, [](Base *e) { CHECK(as<ColorEdit>(e)->getColor().g == 0x20); }},
    };
    row.setters={
        {"setColor", [](Base *e) { as<ColorEdit>(e)->setColor(Color(1, 2, 3, 4)); }, 1},
        {"setColor without events", [](Base *e) { as<ColorEdit>(e)->setColor(Color(5, 6, 7, 8), false); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "#0A0B0CFF")); }, 1},
    };
    return row;
}

Row hsvPickerRow()
{
    using controls::HSVColorPicker;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        HSVColorPicker *picker=scene.canvas->newChild<HSVColorPicker>();

        picker->setPos(20, 20);
        return picker;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<HSVColorPicker>(e)->onColorChanged; };
    auto box=[](Base *e) -> Base * { return find<controls::ColorLerpBox>(e); };
    // the picker's colour against its default, the colour it was made with
    auto unmoved=[](bool same) {
        return [=](Base *e) {
            HSVColorPicker *picker=as<HSVColorPicker>(e);
            CHECK((picker->getColor() == picker->getDefaultColor()) == same);
        };
    };
    row.scripts={
        {"a drag in the box", [=](Scene &s, Base *e) { drag(s, Scene::centreOf(box(e)), Point(-8, 8), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, true, box, unmoved(false)},
        {"a drag in the box Escape cancels", [=](Scene &s, Base *e) {
                dragEscaped(s, Scene::centreOf(box(e)), Point(-8, 8), 2);
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Cancel}, Outcome::Unchanged, true, box, unmoved(true)},
    };
    row.setters={
        // it fires nothing, and so it stays
        {"setColor", [](Base *e) { as<HSVColorPicker>(e)->setColor(Color(10, 20, 30, 255)); }, 0},
    };
    return row;
}

Row colorPickerRow()
{
    using controls::ColorPicker;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        ColorPicker *picker=scene.canvas->newChild<ColorPicker>();

        picker->setPos(20, 20);
        picker->setColor(Color(128, 128, 128, 255));
        return picker;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<ColorPicker>(e)->onColorChanged; };
    auto slider=[](Base *e) -> Base * { return find<controls::HorizontalSlider>(e); };
    row.scripts={
        {"a drag of a channel's slider", [=](Scene &s, Base *e) {
                drag(s, Scene::centreOf(as<controls::Slider>(slider(e))->getSliderBar()), Point(10, 0), 2);
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, true, slider,
            [](Base *e) {
                const Color color=as<ColorPicker>(e)->getColor();
                CHECK_FALSE((color.r == 128 && color.g == 128 && color.b == 128));
            }},
    };
    row.setters={
        // once per channel it moves and once more for each row it sets: as it
        // always has
        {"setColor", [](Base *e) { as<ColorPicker>(e)->setColor(Color(10, 20, 30, 255)); }, 7},
    };
    return row;
}

Row gradientEditorRow()
{
    using controls::GradientEditor;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        Gradient *gradient=scene.own(Gradient({{0.0f, Color(10, 0, 0, 255)}, {0.5f, Color(20, 0, 0, 255)},
            {0.8f, Color(30, 0, 0, 255)}}));
        GradientEditor *editor=scene.canvas->newChild<GradientEditor>();

        editor->setPos(20, 20);
        editor->setGradient(gradient);
        return editor;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<GradientEditor>(e)->onChanged; };
    auto handle=[](Base *e) -> Base * { return as<GradientEditor>(e)->getHandle(1); };
    auto position=[](Base *e) { return as<GradientEditor>(e)->getGradient()->stop(1).position; };
    row.scripts={
        {"a stop's handle dragged", [=](Scene &s, Base *e) { drag(s, Scene::centreOf(handle(e)), Point(10, 0), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, true, handle,
            [=](Base *e) { CHECK(position(e) > 0.5f); }},
        {"a stop's handle dragged, Escape cancels", [=](Scene &s, Base *e) {
                dragEscaped(s, Scene::centreOf(handle(e)), Point(10, 0), 2);
            }, {EditPhase::Begin, EditPhase::Update, EditPhase::Cancel}, Outcome::Unchanged, true, handle,
            [=](Base *e) { CHECK(position(e) == 0.5f); }},
    };
    row.setters={
        {"gradientChanged", [](Base *e) { as<GradientEditor>(e)->gradientChanged(); }, 0},
    };
    return row;
}

Row curveEditorRow()
{
    using controls::CurveEditor;
    Row row;

    // the plot is 400x200 over 0..4 x 0..2: the key (1, 1.5) at (100, 50)
    row.make=[](Scene &scene) -> Base * {
        Curve::Key a, b, c;

        a.time=0; a.value=0.5;
        b.time=1; b.value=1.5;
        c.time=2; c.value=0.5;

        Curve *curve=scene.own(Curve({a, b, c}));
        CurveEditor *editor=scene.canvas->newChild<CurveEditor>();

        editor->setBounds(20, 30, 400, 224);
        editor->addCurve(curve);
        editor->setView(0, 4, 0, 2);
        return editor;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<CurveEditor>(e)->onChanged; };
    auto key=[](Base *e) { return Scene::in(as<CurveEditor>(e)->getPlot(), Point(100, 50)); };
    auto plot=[](Base *e) -> Base * { return as<CurveEditor>(e)->getPlot(); };
    auto time=[](Base *e) { return as<CurveEditor>(e)->getCurve(0)->key(1).time; };
    row.scripts={
        {"a key dragged", [=](Scene &s, Base *e) { drag(s, key(e), Point(10, 5), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Commit}, Outcome::Changed, true, plot,
            [=](Base *e) { CHECK(time(e) > 1.0); }},
        {"a key dragged, Escape cancels", [=](Scene &s, Base *e) { dragEscaped(s, key(e), Point(10, 5), 2); },
            {EditPhase::Begin, EditPhase::Update, EditPhase::Cancel}, Outcome::Unchanged, true, plot,
            [=](Base *e) { CHECK(time(e) == 1.0); }},
    };
    row.setters={
        {"curveChanged", [](Base *e) { as<CurveEditor>(e)->curveChanged(0); }, 0},
    };
    return row;
}

Row dateEditRow()
{
    using controls::DateEdit;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        DateEdit *edit=scene.canvas->newChild<DateEdit>();

        edit->setPos(20, 20);
        edit->setDate(Date(2026, 10, 15));
        return edit;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<DateEdit>(e)->onValueChanged; };
    auto date=[](Base *e) { return as<DateEdit>(e)->getDate()?as<DateEdit>(e)->getDate()->toIso():String("none"); };
    row.scripts={
        {"Up in the day", [](Scene &s, Base *e) {
                DateEdit *edit=as<DateEdit>(e);
                edit->focus();
                edit->setCursorPos(9);
                edit->setCursorend(9);
                s.key(keys::Up);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(date(e) == "2026-10-16"); }},
        {"a date typed, committed by Return", [](Scene &s, Base *e) {
                typeOver(s, as<DateEdit>(e), "2027-01-02");
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(date(e) == "2027-01-02"); }},
    };
    row.setters={
        {"setDate", [](Base *e) { as<DateEdit>(e)->setDate(Date(2026, 1, 1)); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "2026-02-03")); }, 0},
    };
    return row;
}

Row timeEditRow()
{
    using controls::TimeEdit;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        TimeEdit *edit=scene.canvas->newChild<TimeEdit>();

        edit->setPos(20, 20);
        edit->setTime(TimeOfDay(14, 30));
        return edit;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<TimeEdit>(e)->onValueChanged; };
    auto minute=[](Base *e) { return as<TimeEdit>(e)->getTime()?as<TimeEdit>(e)->getTime()->minute:-1; };
    row.scripts={
        {"Up in the minute", [](Scene &s, Base *e) {
                TimeEdit *edit=as<TimeEdit>(e);
                edit->focus();
                edit->setCursorPos(4);
                edit->setCursorend(4);
                s.key(keys::Up);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(minute(e) == 31); }},
        {"a time typed, committed by Return", [](Scene &s, Base *e) {
                typeOver(s, as<TimeEdit>(e), "09:15");
                s.key(keys::Return);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(minute(e) == 15); }},
    };
    row.setters={
        {"setTime", [](Base *e) { as<TimeEdit>(e)->setTime(TimeOfDay(8, 0)); }, 0},
    };
    return row;
}

//! A raw key's press and release, as the GLFW translator offers them.
void rawKey(Scene &scene, int key)
{
    scene.canvas->inputRawKey(key, 0, true);
    scene.canvas->inputRawKey(key, 0, false);
    scene.frame();
}

Row keyBindingRow()
{
    using controls::KeyBindingEditor;
    Row row;

    row.make=[](Scene &scene) -> Base * {
        KeyBindingEditor *field=scene.canvas->newChild<KeyBindingEditor>();

        field->setBounds(20, 20, 200, 20);
        field->setBinding(KeyBinding::ofKey(rawkeys::F5));
        return field;
    };
    row.changed=[](Base *e) -> event::Caller & { return as<KeyBindingEditor>(e)->onBindingChanged; };
    auto text=[](Base *e) { return as<KeyBindingEditor>(e)->getBinding().toText(); };
    row.scripts={
        {"a click, then F6", [](Scene &s, Base *e) {
                s.click(Scene::centreOf(e));
                rawKey(s, rawkeys::F6);
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(text(e) == "F6"); }},
        {"Backspace", [](Scene &s, Base *e) { focusAndKey(s, e, keys::Backspace); }, Discrete, Outcome::Changed,
            false, nullptr, [=](Base *e) { CHECK(text(e) == "None"); }},
        {"a click, then Escape", [](Scene &s, Base *e) {
                s.click(Scene::centreOf(e));
                rawKey(s, rawkeys::Escape);
            }, None, Outcome::Unchanged, false, nullptr, [=](Base *e) { CHECK(text(e) == "F5"); }},
    };
    row.pastes={
        {"a paste", [](Scene &s, Base *e) {
                e->focus();
                s.paste("Ctrl+Shift+P");
            }, Discrete, Outcome::Changed, false, nullptr, [=](Base *e) { CHECK(text(e) == "Ctrl+Shift+P"); }},
        {"a paste of no binding", [](Scene &s, Base *e) {
                e->focus();
                s.paste("Ctrl+");
            }, None, Outcome::Unchanged},
    };
    // a newer control's setters fire nothing
    row.setters={
        {"setBinding", [](Base *e) { as<KeyBindingEditor>(e)->setBinding(KeyBinding::ofKey(rawkeys::F7)); }, 0},
        {"setValueText", [](Base *e) { CHECK(setText(e, "Alt+X")); }, 0},
    };
    return row;
}

}//namespace

TEST_CASE("ValueEditor: begin, update, commit, cancel and discrete fire the phases once each, in order")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas canvas(&skin);
    controls::Base *editor=canvas.newChild<controls::Base>();
    controls::Base *part=editor->newChild<controls::Base>();
    String value="1";
    ValueEditor edits(editor, [&]() { return value; }, [&](const String &text) {
        if(text.empty())
            return false;
        value=text;
        return true;
    });
    Recorder recorder;

    edits.onEdit.add(&recorder, &Recorder::edited);
    CHECK(edits.owner() == editor);
    CHECK_FALSE(edits.isEditing());

    // nothing to end
    edits.commit();
    edits.cancel();
    CHECK(recorder.phases.empty());

    // Begin once, however often it is asked for
    edits.begin(part);
    edits.begin();
    CHECK(edits.isEditing());
    CHECK(edits.editPart() == part);
    edits.update();
    edits.update();
    edits.commit();
    CHECK_FALSE(edits.isEditing());
    CHECK(edits.editPart() == nullptr);
    CHECK(phasesText(recorder.phases) == "Begin Update Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(4, part));
    CHECK(recorder.callers == std::vector<Base *>(4, editor));

    // an update with no edit in progress begins one; no part is the editor
    recorder.phases.clear();
    recorder.parts.clear();
    edits.update();
    edits.cancel();
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
    CHECK(recorder.parts == std::vector<Base *>(3, editor));

    recorder.phases.clear();
    edits.discrete();
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // the value as text, through the formatter and the parser, firing nothing
    recorder.phases.clear();
    CHECK(edits.valueText() == "1");
    CHECK(edits.setValueText("2"));
    CHECK(edits.valueText() == "2");
    CHECK_FALSE(edits.setValueText(""));
    CHECK(edits.valueText() == "2");
    CHECK(recorder.phases.empty());

    // with neither: no text, nothing parsed
    ValueEditor bare(editor);
    CHECK(bare.valueText().empty());
    CHECK_FALSE(bare.setValueText("3"));

    // every other control is no value editor
    CHECK(editor->asValueEditor() == nullptr);
}

TEST_CASE("CheckBox::setChecked and Switch::setOn fire their change events unless doEvents is false")
{
    Scene scene;
    controls::CheckBox *box=scene.canvas->newChild<controls::CheckBox>();
    controls::Switch *toggle=scene.canvas->newChild<controls::Switch>();
    Counter checkChanged, checked, unchecked, toggled, toggledOn, buttonToggle;

    box->onCheckChanged.add(&checkChanged, &Counter::changed);
    box->onChecked.add(&checked, &Counter::changed);
    box->onUnChecked.add(&unchecked, &Counter::changed);
    toggle->onToggled.add(&toggled, &Counter::changed);
    toggle->onToggledOn.add(&toggledOn, &Counter::changed);
    toggle->onToggleCaller.add(&buttonToggle, &Counter::changed);
    scene.frame();

    box->setChecked(true);
    CHECK(box->isChecked());
    CHECK(checkChanged.count == 1);
    CHECK(checked.count == 1);
    box->setChecked(false, false);
    CHECK_FALSE(box->isChecked());
    CHECK(checkChanged.count == 1);
    CHECK(unchecked.count == 0);
    box->setChecked(true, false);
    CHECK(box->isChecked());
    CHECK(checked.count == 1);

    toggle->setOn(true);
    CHECK(toggle->isOn());
    CHECK(toggled.count == 1);
    CHECK(toggledOn.count == 1);
    CHECK(buttonToggle.count == 1);
    toggle->setOn(false, false);
    CHECK_FALSE(toggle->isOn());
    toggle->setOn(true, false);
    CHECK(toggle->isOn());
    CHECK(toggled.count == 1);
    CHECK(toggledOn.count == 1);
    CHECK(buttonToggle.count == 1);
    // the events come back for the next set that wants them
    toggle->setOn(false);
    CHECK(toggled.count == 2);
    CHECK(buttonToggle.count == 2);
}

TEST_CASE("property::CheckBox::setPropertyValue honours fireChangeEvents")
{
    Scene scene;
    auto *property=scene.canvas->newChild<controls::property::CheckBox>();
    Counter changed;

    property->onChange.add(&changed, &Counter::changed);
    scene.frame();

    property->setPropertyValue("1", false);
    CHECK(property->getPropertyValue() == "1");
    CHECK(changed.count == 0);
    property->setPropertyValue("0", true);
    CHECK(property->getPropertyValue() == "0");
    CHECK(changed.count == 1);
}

TEST_CASE("Edit lifecycle of DragNumber: Escape cancels a drag inside a Popup, which stays open, and is passed on otherwise")
{
    Scene scene;
    controls::Base *anchor=scene.canvas->newChild<controls::Base>();
    controls::Popup *popup=scene.canvas->newChild<controls::Popup>();
    DragNumber *field=popup->newChild<DragNumber>();
    Recorder recorder;

    anchor->setBounds(10, 10, 60, 20);
    field->setBounds(0, 0, 80, 20);
    field->setNumber(3, false);
    field->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    popup->open(anchor);
    scene.frame();
    scene.frame();
    REQUIRE(popup->isOpen());

    const Point at=Scene::centreOf(field);

    scene.press(at);
    scene.frame();
    scene.move(Point(at.x+20, at.y));
    scene.frame();
    REQUIRE(field->getNumber() == doctest::Approx(5.0));
    scene.key(keys::Escape);
    CHECK(field->getNumber() == 3.0);
    CHECK_FALSE(field->isDepressed());
    CHECK(popup->isOpen());
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
    // the release does nothing more, and the mouse moves nothing
    scene.move(Point(at.x+40, at.y));
    scene.release();
    CHECK(field->getNumber() == 3.0);
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");

    // no drag: the field passes it on, and the canvas closes the popup
    REQUIRE(KeyboardFocus == field);
    CHECK_FALSE(field->onKeyEscape(true));
    scene.key(keys::Escape);
    CHECK_FALSE(popup->isOpen());
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
}

TEST_CASE("Edit lifecycle of DragNumber: typed entry committed with the text it opened with keeps the value unrounded (#721)")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    Counter changes;
    Recorder recorder;

    field->setPos(20, 20);
    field->setNumber(0.123456, false);
    field->onValueChanged.add(&changes, &Counter::changed);
    field->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    REQUIRE(field->getFormat() == "%.3f");

    field->beginEdit();
    scene.frame();
    REQUIRE(field->getEditBox()->getText() == "0.123");
    scene.key(keys::Return);
    CHECK(field->getNumber() == 0.123456);
    CHECK(changes.count == 0);
    CHECK(phasesText(recorder.phases) == "Begin Commit");

    // and a lost focus likewise
    recorder.phases.clear();
    field->beginEdit();
    scene.frame();
    scene.blur();
    CHECK(field->getNumber() == 0.123456);
    CHECK(phasesText(recorder.phases) == "Begin Commit");

    // the same number typed in another way is a new text: it is applied
    recorder.phases.clear();
    field->beginEdit();
    scene.frame();
    scene.type("0.1230");
    scene.key(keys::Return);
    CHECK(field->getNumber() == 0.123);
    CHECK(changes.count == 1);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle of DragNumber: a drag stopped by a disable or by typed entry is committed, a key step inside it is an Update")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    Recorder recorder;

    field->setPos(20, 20);
    field->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    const Point at=Scene::centreOf(field);

    // a key step while the drag lasts is one more change of it
    scene.press(at);
    scene.frame();
    scene.move(Point(at.x+10, at.y));
    scene.frame();
    scene.key(keys::Up);
    CHECK(field->getNumber() == doctest::Approx(1.1));
    CHECK(phasesText(recorder.phases) == "Begin Update Update");
    CHECK(field->asValueEditor()->isEditing());

    // a disable keeps what it reached
    field->setDisabled(true);
    CHECK_FALSE(field->isDepressed());
    CHECK(field->getNumber() == doctest::Approx(1.1));
    CHECK(phasesText(recorder.phases) == "Begin Update Update Commit");
    scene.release();
    field->setDisabled(false);
    scene.frame();

    // typed entry opened mid-drag (Ctrl+click is a press, Return a key) ends
    // the drag's edit first
    recorder.phases.clear();
    scene.press(at);
    scene.frame();
    scene.move(Point(at.x+10, at.y));
    scene.frame();
    field->beginEdit();
    CHECK(field->isEditing());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin");
    scene.release();
    scene.key(keys::Escape);
    CHECK_FALSE(field->isEditing());
    CHECK(field->getNumber() == doctest::Approx(2.1));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin Cancel");
}

TEST_CASE("Edit lifecycle of Slider: a key step is a hundredth of the range or a notch, ten times with Shift, a tenth with Alt")
{
    Scene scene;
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();
    Recorder recorder;

    slider->setBounds(20, 20, 200, 20);
    slider->setRange(0, 200);
    slider->setFloatValue(100);
    slider->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    slider->focus();
    scene.frame();
    REQUIRE(KeyboardFocus == slider);

    scene.key(keys::Right);
    CHECK(slider->getFloatValue() == doctest::Approx(102.0f));
    scene.key(keys::Down);
    CHECK(slider->getFloatValue() == doctest::Approx(100.0f));
    scene.hold(keys::Shift, true);
    scene.key(keys::Up);
    scene.hold(keys::Shift, false);
    CHECK(slider->getFloatValue() == doctest::Approx(120.0f));
    scene.hold(keys::Alt, true);
    scene.key(keys::Left);
    scene.hold(keys::Alt, false);
    CHECK(slider->getFloatValue() == doctest::Approx(119.8f));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin Update Commit Begin Update Commit Begin Update Commit");

    // at the end of the range: no change, no edit
    slider->setFloatValue(200);
    recorder.phases.clear();
    scene.key(keys::Right);
    CHECK(phasesText(recorder.phases) == "(none)");

    // clamped to the notches: a notch a step
    slider->setNotchCount(4);
    slider->setClampToNotches(true);
    slider->setFloatValue(100);
    scene.key(keys::Left);
    CHECK(slider->getFloatValue() == doctest::Approx(50.0f));
}

TEST_CASE("Edit lifecycle of Slider: after Escape the release moves nothing, and a disable mid-drag commits")
{
    Scene scene;
    controls::HorizontalSlider *slider=scene.canvas->newChild<controls::HorizontalSlider>();
    Recorder recorder;
    Counter changes;

    slider->setBounds(20, 20, 200, 20);
    slider->setRange(0, 100);
    slider->setFloatValue(50);
    slider->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    slider->onValueChanged.add(&changes, &Counter::changed);
    scene.frame();

    const Point thumb=Scene::centreOf(slider->getSliderBar());

    scene.press(thumb);
    scene.frame();
    scene.move(Point(thumb.x+30, thumb.y));
    scene.frame();
    REQUIRE(slider->getFloatValue() > 50.0f);
    scene.key(keys::Escape);
    CHECK(slider->getFloatValue() == 50.0f);
    CHECK_FALSE(slider->getSliderBar()->isDepressed());
    CHECK(changes.count == 2);
    // the release, over the track far from the thumb, moves nothing
    scene.move(Point(thumb.x+60, thumb.y));
    scene.release();
    CHECK(slider->getFloatValue() == 50.0f);
    CHECK(changes.count == 2);
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");

    // with no drag, Escape is passed on
    CHECK_FALSE(slider->onKeyEscape(true));

    recorder.phases.clear();
    scene.press(Scene::centreOf(slider->getSliderBar()));
    scene.frame();
    scene.move(Point(thumb.x+20, thumb.y));
    scene.frame();
    slider->setDisabled(true);
    CHECK_FALSE(slider->getSliderBar()->isDepressed());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    scene.release();
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle of RangeSlider: Escape puts the dragged thumb back, key steps take Shift and Alt, End is a pick")
{
    Scene scene;
    controls::RangeSlider *slider=scene.canvas->newChild<controls::RangeSlider>();
    Recorder recorder;
    Counter changes;

    slider->setBounds(20, 20, 220, 30);
    slider->setRange(0, 100);
    slider->setValues(30, 70);
    slider->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    slider->onValueChanged.add(&changes, &Counter::changed);
    scene.frame();

    const Rect r=slider->getThumbRect(1);
    const Point high=Scene::in(slider, Point(r.x+r.w/2, r.y+r.h/2));

    scene.press(high);
    scene.frame();
    scene.move(Point(high.x+15, high.y));
    scene.frame();
    REQUIRE(slider->getHigh() > 70.0);
    scene.key(keys::Escape);
    CHECK(slider->getHigh() == 70.0);
    CHECK(slider->getLow() == 30.0);
    CHECK(slider->getDraggedThumb() == -1);
    CHECK(changes.count == 2);
    scene.move(Point(high.x+40, high.y));
    scene.release();
    CHECK(slider->getHigh() == 70.0);
    CHECK(phasesText(recorder.phases) == "Begin Update Cancel");
    CHECK(recorder.parts == std::vector<Base *>(3, slider->getThumb(1)));
    CHECK_FALSE(slider->getThumb(1)->onKeyEscape(true));

    // the focused high thumb's keys: a hundredth, ten with Shift, a tenth with Alt
    recorder.phases.clear();
    recorder.parts.clear();
    REQUIRE(KeyboardFocus == slider->getThumb(1));
    scene.key(keys::Right);
    CHECK(slider->getHigh() == doctest::Approx(71.0));
    scene.hold(keys::Shift, true);
    scene.key(keys::Right);
    scene.hold(keys::Shift, false);
    CHECK(slider->getHigh() == doctest::Approx(81.0));
    scene.hold(keys::Alt, true);
    scene.key(keys::Left);
    scene.hold(keys::Alt, false);
    CHECK(slider->getHigh() == doctest::Approx(80.9));
    scene.key(keys::End);
    CHECK(slider->getHigh() == 100.0);
    scene.key(keys::End);
    CHECK(phasesText(recorder.phases)
        == "Begin Update Commit Begin Update Commit Begin Update Commit Begin Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(12, slider->getThumb(1)));
}

TEST_CASE("ValueEditor::numberText: the shortest text that reads back as the value, fixed where it reads well")
{
    CHECK(ValueEditor::numberText(0.0) == "0");
    CHECK(ValueEditor::numberText(-0.0) == "0");
    CHECK(ValueEditor::numberText(5.0) == "5");
    CHECK(ValueEditor::numberText(-2.5) == "-2.5");
    CHECK(ValueEditor::numberText(0.1) == "0.1");
    CHECK(ValueEditor::numberText(0.123456) == "0.123456");
    CHECK(ValueEditor::numberText(1.0/3.0) == "0.3333333333333333");
    CHECK(ValueEditor::numberText(1e6) == "1000000");
    CHECK(ValueEditor::numberText(1e20) == "1e+20");
    CHECK(ValueEditor::numberText(1.5e-9) == "1.5e-09");
    // a float's own shortest text, not its widened double's
    CHECK(ValueEditor::numberText(51.2f) == "51.2");
    CHECK(ValueEditor::numberText(0.1f) == "0.1");
    for(double value : {0.1, 1.0/3.0, 123.456, -7e-7, 3e17, 0.000123})
    {
        CAPTURE(value);
        CHECK(std::strtod(ValueEditor::numberText(value).c_str(), nullptr) == value);
    }
}

TEST_CASE("Edit lifecycle of Knob: Home and End are picks, an untouched typed entry keeps the value, a disable mid-drag commits")
{
    using controls::Knob;
    Scene scene;
    Knob *knob=scene.canvas->newChild<Knob>();
    Recorder recorder;

    knob->setPos(20, 20);
    knob->setNumber(0.123456, false);
    knob->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    CHECK(knob->asValueEditor()->valueText() == "0.123456");

    // typed entry opened and committed untouched: the value as it was
    knob->beginEdit();
    scene.frame();
    REQUIRE(knob->isEditing());
    scene.key(keys::Return);
    CHECK(knob->getNumber() == 0.123456);
    CHECK(phasesText(recorder.phases) == "Begin Commit");

    recorder.phases.clear();
    scene.key(keys::End);
    CHECK(knob->getNumber() == 1.0);
    scene.key(keys::End);
    scene.key(keys::Home);
    CHECK(knob->getNumber() == 0.0);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin Update Commit");

    recorder.phases.clear();
    const Rect dial=knob->getDialRect();
    const Point at=Scene::in(knob, Point(dial.x+dial.w/2, dial.y+dial.h/2));

    scene.press(at);
    scene.frame();
    scene.move(Point(at.x, at.y-10));
    scene.frame();
    knob->setDisabled(true);
    CHECK_FALSE(knob->isDepressed());
    CHECK(knob->getNumber() == doctest::Approx(10.0/Knob::DragRange));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    scene.release();
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle of VectorField: its value as text is every component, a removed one's edit committed")
{
    using controls::VectorField;
    Scene scene;
    VectorField *row=scene.canvas->newChild<VectorField>();
    Recorder recorder;

    row->setComponentCount(3);
    row->setBounds(20, 20, 300, 20);
    row->setValues({1.5, -2.0, 0.25, 0.0}, false);
    row->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    ValueEditor *value=row->asValueEditor();

    CHECK(value->valueText() == "1.5, -2, 0.25");
    // as many numbers as components, each a number
    CHECK_FALSE(value->setValueText("1, 2"));
    CHECK_FALSE(value->setValueText("1, 2, 3, 4"));
    CHECK_FALSE(value->setValueText("1, x, 3"));
    CHECK(value->valueText() == "1.5, -2, 0.25");
    CHECK(value->setValueText(" 4 , 5,6"));
    CHECK(row->getValues() == std::array<double, 4>{4.0, 5.0, 6.0, 0.0});
    CHECK(phasesText(recorder.phases) == "(none)");

    // the component its edit is on removed mid-drag: the row's edit committed
    const Point at=Scene::centreOf(row->getField(2));

    scene.press(at);
    scene.frame();
    scene.move(Point(at.x+3, at.y));
    scene.frame();
    REQUIRE(value->isEditing());
    CHECK(value->editPart() == row->getField(2));
    row->setComponentCount(2);
    CHECK_FALSE(value->isEditing());
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    scene.release();
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle of NumericUpDown: the buttons and the keys step by one, ten with Shift, each a pick")
{
    using controls::NumericUpDown;
    Scene scene;
    NumericUpDown *box=scene.canvas->newChild<NumericUpDown>();
    Recorder recorder;

    box->setBounds(20, 20, 80, 20);
    box->setMin(0);
    box->setMax(100);
    box->setIntValue(50);
    box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();

    box->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK(box->getIntValue() == 51);
    scene.hold(keys::Shift, true);
    scene.key(keys::Down);
    scene.hold(keys::Shift, false);
    CHECK(box->getIntValue() == 41);
    scene.click(Scene::centreOf(find<controls::NumericUpDownButton_Down>(box)));
    CHECK(box->getIntValue() == 40);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin Update Commit Begin Update Commit");

    // at the limit: no change, no edit
    recorder.phases.clear();
    box->setIntValue(100);
    box->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK(box->getIntValue() == 100);
    CHECK(phasesText(recorder.phases) == "(none)");

    // its value as text, a whole number, set back
    CHECK(box->asValueEditor()->valueText() == "100");
    CHECK(box->asValueEditor()->setValueText("7"));
    CHECK(box->getIntValue() == 7);
    CHECK_FALSE(box->asValueEditor()->setValueText("7.5"));
    CHECK_FALSE(box->asValueEditor()->setValueText("x"));
    CHECK(box->getIntValue() == 7);
    CHECK(phasesText(recorder.phases) == "(none)");
}

TEST_CASE("Edit lifecycle of TextBox: Escape puts the text back only when asked, a keystroke over a selection is one Update")
{
    Scene scene;
    controls::TextBox *box=scene.canvas->newChild<controls::TextBox>();
    Recorder recorder;
    Counter changes;

    box->setBounds(20, 20, 200, 20);
    box->setText("abc");
    box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    box->onTextChangedCaller.add(&changes, &Counter::changed);
    scene.frame();

    // a plain box: Escape is passed on, the edit goes on
    typeOver(scene, box, "x");
    CHECK_FALSE(box->getEscapeCancelsEdit());
    CHECK_FALSE(box->onKeyEscape(true));
    CHECK(box->asValueEditor()->isEditing());
    CHECK(box->getText() == "x");
    box->unfocus();
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // asked: Escape puts back the text the edit began from, the focus kept
    recorder.phases.clear();
    box->setEscapeCancelsEdit(true);
    typeOver(scene, box, "yz");
    REQUIRE(box->getText() == "yz");
    changes.count=0;
    scene.key(keys::Escape);
    CHECK(box->getText() == "x");
    CHECK(changes.count == 1);
    CHECK(box->isFocussed());
    CHECK(phasesText(recorder.phases) == "Begin Update Update Cancel");
    // with no edit in progress it is passed on
    CHECK_FALSE(box->onKeyEscape(true));
    box->unfocus();
    CHECK(phasesText(recorder.phases) == "Begin Update Update Cancel");

    // the Return press goes on up to the parents, its release commits
    recorder.phases.clear();
    typeOver(scene, box, "q");
    CHECK_FALSE(box->onKeyReturn(true));
    CHECK(phasesText(recorder.phases) == "Begin Update");
    CHECK(box->onKeyReturn(false));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle of TextBox: a multiline box's Return is a change, a NumericUpDown's clamp one more Update")
{
    Scene scene;
    controls::TextBoxMultiline *lines=scene.canvas->newChild<controls::TextBoxMultiline>();
    controls::NumericUpDown *number=scene.canvas->newChild<controls::NumericUpDown>();
    Recorder lineEdits, numberEdits;

    lines->setBounds(20, 20, 200, 80);
    number->setBounds(20, 120, 80, 20);
    number->setMax(100);
    lines->asValueEditor()->onEdit.add(&lineEdits, &Recorder::edited);
    number->asValueEditor()->onEdit.add(&numberEdits, &Recorder::edited);
    scene.frame();

    lines->focus();
    scene.frame();
    scene.type("a");
    scene.key(keys::Return);
    CHECK(lines->getText() == "a\n");
    CHECK(phasesText(lineEdits.phases) == "Begin Update Update");
    scene.blur();
    CHECK(phasesText(lineEdits.phases) == "Begin Update Update Commit");

    typeOver(scene, number, "142");
    scene.key(keys::Return);
    CHECK(number->getIntValue() == 100);
    CHECK(number->getText() == "100");
    CHECK(phasesText(numberEdits.phases) == "Begin Update Update Update Update Commit");
}

TEST_CASE("Edit lifecycle copy and paste: Ctrl+C copies the value only while focused, a paste on a part or the pair is a pick")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    controls::RangeSlider *range=scene.canvas->newChild<controls::RangeSlider>();
    controls::VectorField *row=scene.canvas->newChild<controls::VectorField>();
    Recorder rangeEdits, rowEdits;
    Counter rangeChanges, lowChanges, highChanges;

    field->setPos(20, 20);
    field->setNumber(2.125, false);
    range->setBounds(20, 60, 220, 30);
    range->setRange(0, 100);
    range->setValues(30, 70);
    row->setComponentCount(3);
    row->setBounds(20, 120, 300, 20);
    range->asValueEditor()->onEdit.add(&rangeEdits, &Recorder::edited);
    row->asValueEditor()->onEdit.add(&rowEdits, &Recorder::edited);
    range->onValueChanged.add(&rangeChanges, &Counter::changed);
    range->onLowChanged.add(&lowChanges, &Counter::changed);
    range->onHighChanged.add(&highChanges, &Counter::changed);
    scene.frame();

    // the focused field copies its value at full precision
    field->focus();
    scene.frame();
    scene.ctrl('c');
    CHECK(platform::getClipboardText() == "2.125");

    // unfocused, none of them takes Ctrl+C or Ctrl+V
    scene.other->focus();
    scene.frame();
    platform::setClipboardText("untouched");
    scene.ctrl('c');
    CHECK(platform::getClipboardText() == "untouched");
    platform::setClipboardText("9");
    scene.ctrl('v');
    CHECK(field->getNumber() == 2.125);
    CHECK(range->getLow() == 30.0);

    // a thumb focused: the pair copied and pasted, on the slider itself
    range->getThumb(1)->focus();
    scene.frame();
    scene.ctrl('c');
    CHECK(platform::getClipboardText() == "30, 70");
    scene.paste("10, 90");
    CHECK(range->getLow() == 10.0);
    CHECK(range->getHigh() == 90.0);
    CHECK(phasesText(rangeEdits.phases) == "Begin Update Commit");
    CHECK(rangeEdits.parts == std::vector<Base *>(3, range));
    // the user's change: each thumb's events, as a drag of each fires them
    CHECK(rangeChanges.count == 2);
    CHECK(lowChanges.count == 1);
    CHECK(highChanges.count == 1);
    // the same pair again, or no pair: nothing
    scene.paste("10, 90");
    scene.paste("10");
    CHECK(phasesText(rangeEdits.phases) == "Begin Update Commit");
    CHECK(rangeChanges.count == 2);

    // a component's field: its own number, the row's pick with the field
    row->getField(1)->focus();
    scene.frame();
    scene.paste("7");
    CHECK(row->getValue(1) == 7.0);
    CHECK(phasesText(rowEdits.phases) == "Begin Update Commit");
    CHECK(rowEdits.parts == std::vector<Base *>(3, row->getField(1)));
}

TEST_CASE("Edit lifecycle copy and paste: a paste answered after its editor was deleted does nothing")
{
    Scene scene;
    DragNumber *field=scene.canvas->newChild<DragNumber>();
    platform::ClipboardReply held;

    platform::setClipboardBackend(nullptr, nullptr, [&](platform::ClipboardReply reply) { held=reply; });
    field->setPos(20, 20);
    scene.frame();
    field->focus();
    scene.frame();
    scene.ctrl('v');
    REQUIRE(held);

    // still there: the answer is a pick
    Recorder recorder;
    field->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    held("4");
    CHECK(field->getNumber() == 4.0);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // deleted before the answer: nothing, and nothing touched
    held=nullptr;
    scene.ctrl('v');
    REQUIRE(held);
    delete field;
    held("5");
    platform::setClipboardBackend(nullptr, nullptr);
}

TEST_CASE("ValueEditor::parseBool: the words for on and off, any case, spaces around")
{
    bool value=false;

    for(const char *on : {"1", "true", "ON", " yes ", "True"})
    {
        CAPTURE(std::string(on));
        value=false;
        CHECK(ValueEditor::parseBool(on, value));
        CHECK(value);
    }
    for(const char *off : {"0", "false", "Off", "no "})
    {
        CAPTURE(std::string(off));
        value=true;
        CHECK(ValueEditor::parseBool(off, value));
        CHECK_FALSE(value);
    }
    value=true;
    CHECK_FALSE(ValueEditor::parseBool("", value));
    CHECK_FALSE(ValueEditor::parseBool("2", value));
    CHECK_FALSE(ValueEditor::parseBool("maybe", value));
    CHECK(value);
    CHECK(ValueEditor::boolText(true) == "1");
    CHECK(ValueEditor::boolText(false) == "0");
}

TEST_CASE("Edit lifecycle of the pickers: a pick turned back is none, a row's Space is its box's, keys and chips are picks")
{
    using controls::SegmentedButtons;
    Scene scene;

    // a Switch whose onToggled turns it back: no change, no edit
    controls::Switch *toggle=scene.canvas->newChild<controls::Switch>();
    Recorder toggleEdits;
    struct TurnBack: public event::Handler
    {
        controls::Switch *control=nullptr;
        void toggled(event::Info) { if(control->isOn()) control->setOn(false); }
    } turnBack;

    toggle->setPos(20, 20);
    turnBack.control=toggle;
    toggle->onToggled.add(&turnBack, &TurnBack::toggled);
    toggle->asValueEditor()->onEdit.add(&toggleEdits, &Recorder::edited);
    scene.frame();
    scene.click(Scene::centreOf(toggle));
    CHECK_FALSE(toggle->isOn());
    CHECK(phasesText(toggleEdits.phases) == "(none)");

    // a CheckBoxWithLabel's own Space (the row focused): the box's pick
    controls::CheckBoxWithLabel *row=scene.canvas->newChild<controls::CheckBoxWithLabel>();
    Recorder rowEdits;

    row->label()->setText("Visible");
    row->setBounds(20, 60, 200, 20);
    row->checkBox()->setChecked(false, false);
    row->asValueEditor()->onEdit.add(&rowEdits, &Recorder::edited);
    scene.frame();
    CHECK(row->onKeySpace(false));
    CHECK(row->checkBox()->isChecked());
    CHECK(phasesText(rowEdits.phases) == "Begin Update Commit");
    CHECK(rowEdits.parts == std::vector<Base *>(3, row->checkBox()));
    CHECK(row->asValueEditor()->valueText() == "1");

    // a multi row: a segment's Space toggles it, a pick on it
    SegmentedButtons *multi=scene.canvas->newChild<SegmentedButtons>();
    Recorder multiEdits;

    multi->setMode(SegmentedButtons::Mode::Multi);
    multi->addSegment("B");
    multi->addSegment("I");
    multi->addSegment("U");
    multi->setPos(20, 100);
    multi->asValueEditor()->onEdit.add(&multiEdits, &Recorder::edited);
    scene.frame();
    focusAndKey(scene, multi->getSegment(1), keys::Space);
    CHECK(multi->isSelected(1));
    CHECK(phasesText(multiEdits.phases) == "Begin Update Commit");
    CHECK(multiEdits.parts == std::vector<Base *>(3, multi->getSegment(1)));
    CHECK(multi->asValueEditor()->valueText() == "I");
    // its value as text: every selected segment, each a segment's text
    CHECK(multi->asValueEditor()->setValueText("B, U"));
    CHECK(multi->getSelectedIndices() == std::vector<int>{0, 2});
    CHECK_FALSE(multi->asValueEditor()->setValueText("B, X"));
    CHECK(multi->getSelectedIndices() == std::vector<int>{0, 2});

    // an exclusive row takes one segment alone
    SegmentedButtons *exclusive=scene.canvas->newChild<SegmentedButtons>();

    exclusive->addSegment("Day");
    exclusive->addSegment("Week");
    exclusive->setPos(20, 140);
    scene.frame();
    CHECK_FALSE(exclusive->asValueEditor()->setValueText("Day, Week"));
    CHECK_FALSE(exclusive->asValueEditor()->setValueText(""));
    CHECK(exclusive->asValueEditor()->setValueText("Week"));
    CHECK(exclusive->getSelectedIndex() == 1);

    // a ComboBox's Down on the box: a pick
    controls::ComboBox *combo=scene.canvas->newChild<controls::ComboBox>();
    Recorder comboEdits;

    combo->setBounds(300, 20, 150, 20);
    combo->addItem("Linear");
    combo->addItem("Smooth");
    combo->asValueEditor()->onEdit.add(&comboEdits, &Recorder::edited);
    scene.frame();
    focusAndKey(scene, combo, keys::Down);
    CHECK(combo->getSelectedItem()->getText() == "Smooth");
    CHECK(phasesText(comboEdits.phases) == "Begin Update Commit");
    // at the end: nothing
    scene.key(keys::Down);
    CHECK(phasesText(comboEdits.phases) == "Begin Update Commit");

    // a multi-select SearchComboBox: each pick from the open list is one
    controls::SearchComboBox *search=scene.canvas->newChild<controls::SearchComboBox>();
    Recorder searchEdits;

    search->setBounds(300, 100, 200, 20);
    search->setMultiSelect(true);
    search->addOption("Alpha");
    search->addOption("Beta");
    search->asValueEditor()->onEdit.add(&searchEdits, &Recorder::edited);
    scene.frame();
    search->setSelectedIndices({0});
    CHECK(phasesText(searchEdits.phases) == "(none)");
    CHECK(search->asValueEditor()->valueText() == "Alpha");
    search->focus();
    scene.frame();
    scene.key(keys::Down);
    REQUIRE(search->isListOpen());
    // the first Down highlights Alpha, the second Beta
    scene.key(keys::Down);
    scene.key(keys::Down);
    scene.key(keys::Return);
    CHECK(search->getSelectedIndices() == std::vector<int>{0, 1});
    CHECK(phasesText(searchEdits.phases) == "Begin Update Commit");
    CHECK(search->asValueEditor()->setValueText("Alpha, Beta"));
    CHECK(search->getSelectedIndices() == std::vector<int>{0, 1});
    CHECK(search->asValueEditor()->valueText() == "Alpha, Beta");
    CHECK(search->asValueEditor()->setValueText("Beta"));
    CHECK(search->getSelectedIndices() == std::vector<int>{1});
    CHECK(phasesText(searchEdits.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle of ColorEdit: a lost focus's clamp is an Update inside the field's edit and the picker's drag is the picker's")
{
    using controls::ColorEdit;
    Scene scene;
    ColorEdit *edit=scene.canvas->newChild<ColorEdit>();
    Recorder recorder;

    edit->setPos(20, 20);
    edit->setColor(Color(224, 175, 104, 200), false);
    edit->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.frame();
    CHECK(edit->asValueEditor()->valueText() == "#E0AF68C8");

    // "300" is no value until the lost focus clamps it to 255, inside the edit
    typeOver(scene, edit->getField(0), "300");
    scene.blur();
    CHECK(edit->getColor().r == 255);
    CHECK(phasesText(recorder.phases) == "Begin Update Update Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(5, edit->getField(0)));

    // the swatch's press focuses it, and its Ctrl+C copies the value
    scene.click(Scene::centreOf(edit->getSwatch()));
    CHECK(edit->getSwatch()->isFocussed());
    REQUIRE(edit->isPickerOpen());
    scene.ctrl('c');
    CHECK(platform::getClipboardText() == "#FFAF68C8");

    // a drag in the picker's box is the picker's; Escape puts the colour back
    // and leaves the picker open
    recorder=Recorder();
    controls::ColorLerpBox *box=find<controls::ColorLerpBox>(edit->getPicker());
    REQUIRE(box != nullptr);
    dragEscaped(scene, Scene::centreOf(box), Point(-8, 8), 2);
    CHECK((edit->getColor() == Color(255, 175, 104, 200)));
    CHECK(edit->isPickerOpen());
    CHECK(compressed(recorder.phases) == Cancelled);
    CHECK(recorder.parts == std::vector<Base *>(recorder.parts.size(), edit->getPicker()));

    // and kept, it commits on the release
    recorder=Recorder();
    drag(scene, Scene::centreOf(box), Point(-8, 8), 2);
    CHECK_FALSE((edit->getColor() == Color(255, 175, 104, 200)));
    CHECK(edit->getColor().a == 200);
    CHECK(compressed(recorder.phases) == Discrete);
}

TEST_CASE("Edit lifecycle of the colour pickers: the hue strip and the number fields are parts and a part moved with the colour kept is no Update")
{
    Scene scene;
    controls::HSVColorPicker *hsv=scene.canvas->newChild<controls::HSVColorPicker>();
    controls::ColorPicker *rgb=scene.canvas->newChild<controls::ColorPicker>();
    Recorder hsvEdits, rgbEdits;

    hsv->setPos(20, 20);
    rgb->setPos(20, 200);
    rgb->setColor(Color(128, 128, 128, 255));
    hsv->asValueEditor()->onEdit.add(&hsvEdits, &Recorder::edited);
    rgb->asValueEditor()->onEdit.add(&rgbEdits, &Recorder::edited);
    scene.frame();

    // the hue strip: its own lifecycle, Escape putting the hue back
    controls::ColorSlider *strip=find<controls::ColorSlider>(hsv);
    REQUIRE(strip != nullptr);
    const float hue=strip->getHue();
    const Color before=hsv->getColor();

    dragEscaped(scene, Scene::centreOf(strip), Point(0, 10), 2);
    CHECK(strip->getHue() == hue);
    CHECK((hsv->getColor() == before));
    CHECK(compressed(hsvEdits.phases) == Cancelled);
    CHECK(hsvEdits.parts == std::vector<Base *>(hsvEdits.parts.size(), strip));
    CHECK(strip->asValueEditor()->valueText() == ValueEditor::numberText(hue));

    // a number typed into the HSV picker's R box, its part
    hsvEdits=Recorder();
    controls::TextBox *red=gweni_cast<controls::TextBox>(hsv->findChildByName("RedBox", false));
    REQUIRE(red != nullptr);
    typeOver(scene, red, "12");
    scene.key(keys::Return);
    CHECK(hsv->getColor().r == 12);
    CHECK(phasesText(hsvEdits.phases) == "Begin Update Update Commit");
    CHECK(hsvEdits.parts == std::vector<Base *>(4, red));

    // the RGB picker: a channel's number typed, one Update per change
    controls::TextBox *green=gweni_cast<controls::TextBox>(rgb->findChildByName("GreenBox", true));
    REQUIRE(green != nullptr);
    typeOver(scene, green, "200");
    scene.key(keys::Return);
    CHECK(rgb->getColor().g == 200);
    CHECK(phasesText(rgbEdits.phases) == "Begin Update Update Update Commit");
    CHECK(rgbEdits.parts == std::vector<Base *>(5, green));

    // the hue strip dragged over a grey picker: the strip's hue moves, the
    // picker's colour does not, so no Update
    hsv->setColor(Color(128, 128, 128, 255));
    scene.frame();
    hsvEdits=Recorder();
    drag(scene, Scene::centreOf(strip), Point(0, 10), 3);
    CHECK(strip->getHue() != hue);
    CHECK((hsv->getColor() == Color(128, 128, 128, 255)));
    CHECK(phasesText(hsvEdits.phases) == "Begin Commit");

    // the RGB picker's slider: an Update per new number, Escape putting it
    // back
    controls::Slider *redSlider=gweni_cast<controls::Slider>(rgb->findChildByName("RedSlider", true));
    REQUIRE(redSlider != nullptr);
    const Point thumb=Scene::centreOf(redSlider->getSliderBar());

    // its key step, a pick whose change comes before its Begin
    rgbEdits=Recorder();
    redSlider->focus();
    scene.frame();
    scene.key(keys::Right);
    CHECK(rgb->getColor().r != 128);
    CHECK(phasesText(rgbEdits.phases) == "Begin Update Commit");
    CHECK(rgbEdits.parts == std::vector<Base *>(3, redSlider));
    rgb->setColor(Color(128, 200, 128, 255));
    scene.frame();

    rgbEdits=Recorder();
    dragEscaped(scene, thumb, Point(10, 0), 2);
    CHECK((rgb->getColor() == Color(128, 200, 128, 255)));
    CHECK(compressed(rgbEdits.phases) == Cancelled);
    CHECK(rgb->asValueEditor()->valueText() == "#80C880FF");
    CHECK(rgb->asValueEditor()->setValueText("#01020304"));
    CHECK((rgb->getColor() == Color(1, 2, 3, 4)));

    // Escape gives back the colour the drag began with exactly, alpha
    // included (onColorChanged telling of it)
    Counter hsvChanges;
    const Color odd(201, 37, 88, 120);

    hsv->setColor(odd);
    hsv->onColorChanged.add(&hsvChanges, &Counter::changed);
    scene.frame();
    controls::ColorLerpBox *box=find<controls::ColorLerpBox>(hsv);
    dragEscaped(scene, Scene::centreOf(box), Point(-8, 8), 2);
    CHECK((hsv->getColor() == odd));
    CHECK(hsv->asValueEditor()->valueText() == "#C92558" "78");
    CHECK(hsvChanges.count >= 3);
}

TEST_CASE("Edit lifecycle of GradientEditor: a nudge or a delete or an add is a pick and the row's edits are its parts while setters fire none")
{
    using controls::GradientEditor;
    Scene scene;
    Gradient gradient({{0.0f, Color(10, 0, 0, 255)}, {0.5f, Color(20, 0, 0, 255)}, {0.8f, Color(30, 0, 0, 255)}});
    GradientEditor *editor=scene.canvas->newChild<GradientEditor>();
    Recorder recorder;
    Counter changes;

    editor->setPos(20, 20);
    editor->setGradient(&gradient);
    editor->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    editor->onChanged.add(&changes, &Counter::changed);
    scene.frame();
    CHECK(editor->asValueEditor()->valueText() == "0 #0A0000FF, 0.5 #140000FF, 0.8 #1E0000FF");

    // Right on a focused handle: a pick on that handle
    Base *handle=editor->getHandle(1);
    handle->focus();
    scene.frame();
    recorder=Recorder();
    scene.key(keys::Right);
    CHECK(gradient.stop(1).position > 0.5f);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(3, handle));

    // Delete: a pick on the editor, the handle going with its stop
    recorder=Recorder();
    scene.key(keys::Delete);
    CHECK(gradient.stopCount() == 2);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(3, editor));

    // a press on the strip adds a stop, a pick; let go with no move, no drag
    recorder=Recorder();
    controls::Base *strip=find<controls::internal::GradientStopStrip>(editor);
    REQUIRE(strip != nullptr);
    scene.click(Scene::in(strip, Point(strip->getWidth()/4, strip->getHeight()/2)));
    CHECK(gradient.stopCount() == 3);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // the ColorEdit's typing recolours the selected stop, its field the part
    recorder=Recorder();
    controls::ColorEdit *colorEdit=editor->getColorEdit();
    const size_t selected=editor->getSelectedStop();
    typeOver(scene, colorEdit->getField(0), "90");
    scene.key(keys::Return);
    CHECK(gradient.stop(selected).color.r == 90);
    CHECK(phasesText(recorder.phases) == "Begin Update Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(4, colorEdit));

    // the position field's key step, a pick whose change comes before its
    // Begin: the editor's pick, the field its part
    recorder=Recorder();
    controls::DragNumber *position=editor->getPositionField();
    const float at=gradient.stop(editor->getSelectedStop()).position;
    position->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK(gradient.stop(editor->getSelectedStop()).position > at);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(3, position));

    // Ctrl+V on a focused handle sets the stops: a pick, onChanged once
    recorder=Recorder();
    changes.count=0;
    editor->getHandle(0)->focus();
    scene.frame();
    scene.paste("0 #010203FF, 1 #040506FF");
    CHECK(gradient.stopCount() == 2);
    CHECK((gradient.stop(1).color == Color(4, 5, 6, 255)));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(changes.count == 1);
    // the stops it has again change and fire nothing
    recorder=Recorder();
    changes.count=0;
    scene.paste(editor->asValueEditor()->valueText().c_str());
    CHECK(gradient.stopCount() == 2);
    CHECK(changes.count == 0);
    CHECK(phasesText(recorder.phases) == "(none)");
    // text that is no gradient changes nothing
    CHECK_FALSE(editor->asValueEditor()->setValueText("0 #010203FF, 2 #040506FF"));
    CHECK_FALSE(editor->asValueEditor()->setValueText(""));
    CHECK_FALSE(editor->asValueEditor()->setValueText("0.5"));
    CHECK(gradient.stopCount() == 2);

    // the app's own edits fire onChanged as they always have, and no onEdit
    recorder=Recorder();
    changes.count=0;
    editor->moveSelectedTo(0.25f);
    editor->nudgeStop(0, 0.01f);
    editor->addStopAt(0.6f);
    editor->deleteStop(1);
    editor->setSelectedColor(Color(7, 8, 9, 255));
    CHECK(changes.count == 5);
    CHECK(phasesText(recorder.phases) == "(none)");
}

TEST_CASE("Edit lifecycle of CurveEditor: a tangent drag and its Escape and the plot's keys and fields are its edits while a marquee is none")
{
    using controls::CurveEditor;
    Scene scene;
    Curve::Key a, b, c;

    a.time=0; a.value=0.5;
    b.time=1; b.value=1.5; b.mode=Curve::TangentMode::Free; b.inTangent=0.0; b.outTangent=0.0;
    c.time=2; c.value=0.5;

    Curve curve({a, b, c});
    CurveEditor *editor=scene.canvas->newChild<CurveEditor>();
    Recorder recorder;
    Counter changes;

    // the plot is 400x200 over 0..4 x 0..2: the key (1, 1.5) at (100, 50)
    editor->setBounds(20, 30, 400, 224);
    editor->addCurve(&curve);
    editor->setView(0, 4, 0, 2);
    editor->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    editor->onChanged.add(&changes, &Counter::changed);
    scene.frame();

    ValueEditor *value=editor->asValueEditor();
    Base *plot=editor->getPlot();
    const String start=value->valueText();

    CHECK(start == "0 0.5 smooth, 1 1.5 free 0 0, 2 0.5 smooth");

    // a click selects the Free key: no edit; its out handle dragged and
    // Escape puts the tangent back
    scene.click(Scene::in(plot, Point(100, 50)));
    CHECK(recorder.phases.empty());
    scene.frame();
    REQUIRE(editor->showsHandles(0, 1));

    PointF in, out;
    editor->handlePositions(0, 1, in, out);
    const Point handle=Scene::in(plot, Point(int(std::lround(out.x)), int(std::lround(out.y))));

    dragEscaped(scene, handle, Point(0, -6), 2);
    CHECK(curve.key(1).outTangent == 0.0);
    CHECK(value->valueText() == start);
    CHECK(compressed(recorder.phases) == Cancelled);
    CHECK(recorder.parts == std::vector<Base *>(recorder.parts.size(), plot));

    recorder=Recorder();
    drag(scene, handle, Point(0, -6), 2);
    CHECK(curve.key(1).outTangent > 0.0);
    CHECK(compressed(recorder.phases) == Discrete);

    // the arrows: a pick on the plot, a plot unit, a tenth with Alt
    recorder=Recorder();
    plot->focus();
    scene.frame();
    scene.key(keys::Right);
    CHECK(curve.key(1).time == doctest::Approx(1.01));
    scene.hold(keys::Alt, true);
    scene.key(keys::Right);
    scene.hold(keys::Alt, false);
    CHECK(curve.key(1).time == doctest::Approx(1.011));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(6, plot));

    // the time field's key step: its part, one pick
    recorder=Recorder();
    controls::DragNumber *timeField=find<controls::DragNumber>(editor);
    REQUIRE(timeField != nullptr);
    timeField->focus();
    scene.frame();
    scene.key(keys::Up);
    CHECK(curve.key(1).time > 1.011);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    CHECK(recorder.parts == std::vector<Base *>(3, timeField));

    // a marquee over empty space selects and changes no key: no edit
    recorder=Recorder();
    drag(scene, Scene::in(plot, Point(300, 150)), Point(20, 10), 3);
    CHECK(recorder.phases.empty());

    // the keys as text: set back, with onChanged; text that is no curve none
    changes.count=0;
    CHECK_FALSE(value->setValueText("0 0, 3 1 linear"));
    CHECK_FALSE(value->setValueText("0 0 smooth, 3 1"));
    CHECK_FALSE(value->setValueText("0 0 smooth\n1 1 smooth"));
    CHECK_FALSE(value->setValueText("0 0 free 1"));
    CHECK(value->setValueText("0 0 smooth, 3 1 linear"));
    CHECK(curve.keyCount() == 2);
    CHECK(curve.key(1).time == 3.0);
    CHECK(changes.count == 1);

    // the app's own edits fire onChanged and no onEdit
    changes.count=0;
    editor->setSelection({controls::CurveKeyRef{0, 1}});
    editor->nudgeSelection(0.5, 0.0);
    editor->setSelectedValue(0.25);
    editor->addKeyAt(0, 1.0);
    CHECK(changes.count == 3);
    CHECK(recorder.phases.empty());
}

TEST_CASE("Edit lifecycle of DateEdit and TimeEdit: the value's edits not the text's with a calendar pick and an AM or PM each a pick")
{
    using controls::DateEdit;
    using controls::TimeEdit;
    Scene scene;
    DateEdit *date=scene.canvas->newChild<DateEdit>();
    TimeEdit *time=scene.canvas->newChild<TimeEdit>();
    Recorder dateEdits, timeEdits;

    date->setPos(20, 20);
    date->setFormat("DD/MM/YYYY");
    date->setDate(Date(2026, 10, 15));
    time->setPos(20, 300);
    time->setTwelveHour(true);
    time->setTime(TimeOfDay(14, 30));
    date->asValueEditor()->onEdit.add(&dateEdits, &Recorder::edited);
    time->asValueEditor()->onEdit.add(&timeEdits, &Recorder::edited);
    scene.frame();

    // the value as text is ISO whatever the format
    CHECK(date->asValueEditor()->valueText() == "2026-10-15");
    CHECK(time->asValueEditor()->valueText() == "14:30");
    CHECK_FALSE(date->asValueEditor()->setValueText("15/10/2026"));
    CHECK_FALSE(time->asValueEditor()->setValueText("noon"));

    // text that is no date, then Return: the edit cancelled, the date kept
    typeOver(scene, date, "31/02/2026");
    scene.key(keys::Return);
    CHECK(date->getDate()->toIso() == "2026-10-15");
    CHECK(phasesText(dateEdits.phases) == "Begin Cancel");

    // typed text and Escape: cancelled, the text back
    dateEdits=Recorder();
    typeOver(scene, date, "01/01/20");
    scene.key(keys::Escape);
    CHECK(date->getText() == "15/10/2026");
    CHECK(phasesText(dateEdits.phases) == "Begin Cancel");

    // a typed date, then Up: the text's edit committed with its date, then the
    // step a pick of its own
    dateEdits=Recorder();
    typeOver(scene, date, "02/03/2027");
    date->setCursorPos(1);
    date->setCursorend(1);
    scene.key(keys::Up);
    CHECK(date->getDate()->toIso() == "2027-03-03");
    CHECK(phasesText(dateEdits.phases) == "Begin Update Commit Begin Update Commit");

    // a day picked in the calendar: a pick
    dateEdits=Recorder();
    date->openCalendar();
    scene.frame();
    REQUIRE(date->isCalendarOpen());
    const int cell=date->getCalendar()->cellIndex(Date(2027, 3, 20));
    REQUIRE(cell >= 0);
    scene.click(Scene::centreOf(date->getCalendar()->getCell(cell)));
    CHECK(date->getDate()->toIso() == "2027-03-20");
    CHECK(phasesText(dateEdits.phases) == "Begin Update Commit");

    // the same day picked again: no change, no edit
    dateEdits=Recorder();
    date->openCalendar();
    scene.frame();
    scene.click(Scene::centreOf(date->getCalendar()->getCell(date->getCalendar()->cellIndex(Date(2027, 3, 20)))));
    CHECK(phasesText(dateEdits.phases) == "(none)");

    // P in the AM/PM section of a morning time: a pick
    time->setTime(TimeOfDay(9, 5));
    scene.frame();
    time->focus();
    time->setCursorPos(int(time->getText().size()));
    time->setCursorend(int(time->getText().size()));
    scene.frame();
    timeEdits=Recorder();
    scene.type("p");
    CHECK(time->getTime()->hour == 21);
    CHECK(phasesText(timeEdits.phases) == "Begin Update Commit");
    CHECK(time->asValueEditor()->setValueText("07:45"));
    CHECK(time->getTime()->minute == 45);
    CHECK(phasesText(timeEdits.phases) == "Begin Update Commit");
}

// One case per editor.
TEST_CASE("Edit lifecycle: DragNumber") { runRow(dragNumberRow()); }
TEST_CASE("Edit lifecycle: HorizontalSlider") { runRow(sliderRow<controls::HorizontalSlider>(true)); }
TEST_CASE("Edit lifecycle: VerticalSlider") { runRow(sliderRow<controls::VerticalSlider>(false)); }
TEST_CASE("Edit lifecycle: RangeSlider") { runRow(rangeSliderRow()); }
TEST_CASE("Edit lifecycle: Knob") { runRow(knobRow()); }
TEST_CASE("Edit lifecycle: VectorField") { runRow(vectorFieldRow()); }
TEST_CASE("Edit lifecycle: NumericUpDown") { runRow(numericUpDownRow()); }
TEST_CASE("Edit lifecycle: TextBox") { runRow(textBoxRow<controls::TextBox>(false, "ab")); }
TEST_CASE("Edit lifecycle: TextBoxMultiline") { runRow(textBoxRow<controls::TextBoxMultiline>(true, "ab")); }
TEST_CASE("Edit lifecycle: TextBoxNumeric") { runRow(textBoxRow<controls::TextBoxNumeric>(false, "42")); }
TEST_CASE("Edit lifecycle: PasswordTextBox") { runRow(textBoxRow<controls::PasswordTextBox>(false, "ab")); }
TEST_CASE("Edit lifecycle: Switch") { runRow(switchRow()); }
TEST_CASE("Edit lifecycle: MultiStateButton") { runRow(multiStateRow()); }
TEST_CASE("Edit lifecycle: CheckBox") { runRow(checkBoxRow()); }
TEST_CASE("Edit lifecycle: CheckBoxWithLabel") { runRow(checkBoxWithLabelRow()); }
TEST_CASE("Edit lifecycle: SegmentedButtons") { runRow(segmentedRow()); }
TEST_CASE("Edit lifecycle: ComboBox") { runRow(comboBoxRow()); }
TEST_CASE("Edit lifecycle: SearchComboBox") { runRow(searchComboRow()); }
TEST_CASE("Edit lifecycle: SearchComboBox multi-select") { runRow(searchComboMultiRow()); }
TEST_CASE("Edit lifecycle: ColorEdit") { runRow(colorEditRow()); }
TEST_CASE("Edit lifecycle: HSVColorPicker") { runRow(hsvPickerRow()); }
TEST_CASE("Edit lifecycle: ColorPicker") { runRow(colorPickerRow()); }
TEST_CASE("Edit lifecycle: GradientEditor") { runRow(gradientEditorRow()); }
TEST_CASE("Edit lifecycle: CurveEditor") { runRow(curveEditorRow()); }
TEST_CASE("Edit lifecycle: DateEdit") { runRow(dateEditRow()); }
TEST_CASE("Edit lifecycle: TimeEdit") { runRow(timeEditRow()); }
TEST_CASE("Edit lifecycle: KeyBindingEditor") { runRow(keyBindingRow()); }

// Ctrl+V: a paste is one discrete edit, text that is no value changes nothing.
TEST_CASE("Edit lifecycle paste: DragNumber") { runPastes(dragNumberRow()); }
TEST_CASE("Edit lifecycle paste: HorizontalSlider") { runPastes(sliderRow<controls::HorizontalSlider>(true)); }
TEST_CASE("Edit lifecycle paste: VerticalSlider") { runPastes(sliderRow<controls::VerticalSlider>(false)); }
TEST_CASE("Edit lifecycle paste: Knob") { runPastes(knobRow()); }
TEST_CASE("Edit lifecycle paste: Switch") { runPastes(switchRow()); }
TEST_CASE("Edit lifecycle paste: MultiStateButton") { runPastes(multiStateRow()); }
TEST_CASE("Edit lifecycle paste: ColorEdit") { runPastes(colorEditRow()); }
TEST_CASE("Edit lifecycle paste: KeyBindingEditor") { runPastes(keyBindingRow()); }

namespace
{
// Review R2: the value's clipboard on each focused non-text part. Text fields
// retain TextBox's selection clipboard. Every paste also checks invalid text,
// an unchanged value, the part, and focus isolation.
TEST_CASE("Edit lifecycle review R2: picker clipboard copies and pastes only while focused")
{
    struct ClipboardRow
    {
        const char *name;
        std::function<Base *(Scene &)> make;
        std::function<Base *(Base *)> focus;
        const char *paste;
        const char *invalid;
        bool composite;
        //! The editor's change event, which the paste fires as a user's
        //! change does.
        std::function<event::Caller &(Base *)> changed;
    };
    const std::vector<ClipboardRow> rows={
        {"ComboBox", comboBoxRow().make, [](Base *e) { return e; }, "Smooth", "missing", false, comboBoxRow().changed},
        {"SearchComboBox", searchComboRow().make, [](Base *e) { return e; }, "Beta", "missing", false, searchComboRow().changed},
        {"Segments", segmentedRow().make, [](Base *e) -> Base * {
            return as<controls::SegmentedButtons>(e)->getSegment(0);
        }, "Month", "missing", true, segmentedRow().changed},
        {"CheckBox", checkBoxRow().make, [](Base *e) { return e; }, "1", "missing", false, checkBoxRow().changed},
        {"CheckBoxWithLabel box", checkBoxWithLabelRow().make, [](Base *e) -> Base * {
            return as<controls::CheckBoxWithLabel>(e)->checkBox();
        }, "1", "missing", true, checkBoxWithLabelRow().changed},
        {"CheckBoxWithLabel row", checkBoxWithLabelRow().make, [](Base *e) { return e; }, "1", "missing", false,
            checkBoxWithLabelRow().changed},
        {"HSV box", hsvPickerRow().make, [](Base *e) -> Base * { return find<controls::ColorLerpBox>(e); },
            "#204060FF", "missing", true, hsvPickerRow().changed},
        {"HSV strip", hsvPickerRow().make, [](Base *e) -> Base * { return find<controls::ColorSlider>(e); },
            "#204060FF", "missing", true, hsvPickerRow().changed},
        {"ColorPicker", colorPickerRow().make, [](Base *e) { return e; }, "#204060FF", "missing", false, colorPickerRow().changed},
    };
    for(const auto &row : rows)
    {
        const String rowName=row.name;
        CAPTURE(rowName);
        Scene scene;
        Base *editor=row.make(scene);
        Base *part=row.focus(editor);
        part->setKeyboardInputEnabled(true);
        scene.frame(); scene.frame();
        part->focus(); scene.frame();
        REQUIRE(KeyboardFocus == part);
        auto *edits=editor->asValueEditor();
        Recorder recorder;
        Counter changes;
        edits->onEdit.add(&recorder, &Recorder::edited);
        row.changed(editor).add(&changes, &Counter::changed);
        const String before=edits->valueText();
        platform::setClipboardText("untouched");
        scene.ctrl('c');
        CHECK(platform::getClipboardText() == before);
        scene.paste(row.invalid);
        CHECK(edits->valueText() == before);
        CHECK(recorder.phases.empty());
        CHECK(changes.count == 0);
        scene.paste(row.paste);
        CHECK(edits->valueText() == String(row.paste));
        CHECK(phasesText(recorder.phases) == phasesText(Discrete));
        CHECK(changes.count > 0);
        changes.count=0;
        for(Base *reported : recorder.parts)
            CHECK(reported == (row.composite?part:editor));
        CHECK_FALSE(edits->isEditing());
        recorder.phases.clear();
        scene.paste(row.paste);
        CHECK(recorder.phases.empty());
        CHECK(changes.count == 0);
        scene.blur();
        platform::setClipboardText("untouched");
        scene.ctrl('c');
        CHECK(platform::getClipboardText() == "untouched");
        scene.paste(before.c_str());
        CHECK(edits->valueText() == String(row.paste));
        CHECK(recorder.phases.empty());
    }
}

TEST_CASE("Edit lifecycle review R3: GradientEditor Alt nudges are fine in either direction")
{
    Scene scene;
    auto *editor=as<controls::GradientEditor>(gradientEditorRow().make(scene));
    scene.frame(); scene.frame();
    editor->getHandle(1)->focus(); scene.frame();
    Recorder recorder;
    editor->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    scene.hold(keys::Alt, true);
    scene.key(keys::Right);
    CHECK(editor->getGradient()->stop(1).position == doctest::Approx(0.501f));
    scene.key(keys::Left);
    scene.hold(keys::Alt, false);
    CHECK(editor->getGradient()->stop(1).position == doctest::Approx(0.5f));
    CHECK(phasesText(recorder.phases) == "Begin Update Commit Begin Update Commit");
}

// Review R4: a hide (self or ancestor) and an app callback ending the drag
// must leave no edit or mouse capture; later motion/release cannot restart it.
struct InterruptedDrag
{
    const char *name;
    Row row;
    std::function<Base *(Base *)> part;
    Point delta;
};
std::vector<InterruptedDrag> interruptedDrags()
{
    return {
        {"DragNumber", dragNumberRow(), [](Base *e) { return e; }, Point(10, 0)},
        {"Knob", knobRow(), [](Base *e) { return e; }, Point(0, -10)},
        {"Slider", sliderRow<controls::HorizontalSlider>(true), [](Base *e) -> Base * {
            return as<controls::Slider>(e)->getSliderBar();
        }, Point(10, 0)},
        {"RangeSlider", rangeSliderRow(), [](Base *e) -> Base * {
            return as<controls::RangeSlider>(e)->getThumb(0);
        }, Point(10, 0)},
        {"HSV box", hsvPickerRow(), [](Base *e) -> Base * { return find<controls::ColorLerpBox>(e); }, Point(-10, 10)},
        {"HSV strip", hsvPickerRow(), [](Base *e) -> Base * { return find<controls::ColorSlider>(e); }, Point(0, 10)},
        {"GradientEditor", gradientEditorRow(), [](Base *e) -> Base * {
            return as<controls::GradientEditor>(e)->getHandle(1);
        }, Point(10, 0)},
    };
}
TEST_CASE("Edit lifecycle review R4: hiding a drag or its parent commits it")
{
    for(const auto &row : interruptedDrags())
    for(bool ancestor : {false, true})
    {
        const String rowName=row.name;
        CAPTURE(rowName);
        CAPTURE(ancestor);
        Scene scene;
        Base *parent=scene.canvas->newChild<Base>();
        parent->setBounds(0, 0, 600, 500);
        Base *editor=row.row.make(scene);
        editor->setParent(parent);
        scene.frame(); scene.frame();
        Recorder recorder;
        auto *edits=editor->asValueEditor();
        edits->onEdit.add(&recorder, &Recorder::edited);
        const Point at=Scene::centreOf(row.part(editor));
        scene.press(at); scene.frame();
        scene.move(Point(at.x+row.delta.x, at.y+row.delta.y)); scene.frame();
        REQUIRE(edits->isEditing());
        const String reached=edits->valueText();
        (ancestor?parent:editor)->setHidden(true);
        scene.frame();
        CHECK_FALSE(edits->isEditing());
        CHECK(MouseFocus == nullptr);
        CHECK(phasesText(compressed(recorder.phases)) == phasesText(Discrete));
        scene.move(Point(at.x+2*row.delta.x, at.y+2*row.delta.y)); scene.release(); scene.frame();
        (ancestor?parent:editor)->setHidden(false); scene.frame();
        CHECK(edits->valueText() == reached);
        CHECK_FALSE(edits->isEditing());
        CHECK(phasesText(compressed(recorder.phases)) == phasesText(Discrete));
    }
}
TEST_CASE("Edit lifecycle review R4: a change handler ending a drag cannot reopen its edit")
{
    for(const auto &row : interruptedDrags())
    {
        const String rowName=row.name;
        CAPTURE(rowName);
        Scene scene;
        Base *editor=row.row.make(scene);
        scene.frame(); scene.frame();
        Recorder recorder;
        auto *edits=editor->asValueEditor();
        edits->onEdit.add(&recorder, &Recorder::edited);
        Counter handler;
        // The HSV box and strip own their drag; the outer picker forwards it.
        Base *disabled=(find<controls::HSVColorPicker>(editor))?row.part(editor):editor;
        row.row.changed(editor).addCallback(&handler, [disabled](event::Handler &, event::Info) {
            disabled->setDisabled(true);
        });
        const Point at=Scene::centreOf(row.part(editor));
        scene.press(at); scene.frame();
        scene.move(Point(at.x+row.delta.x, at.y+row.delta.y)); scene.frame();
        scene.release(); scene.frame();
        CHECK(disabled->isDisabled());
        CHECK_FALSE(edits->isEditing());
        CHECK(MouseFocus == nullptr);
        // The handler commits before the editor can report Update.
        CHECK(phasesText(recorder.phases) == "Begin Commit");
    }
}
TEST_CASE("Edit lifecycle review R4: RangeSlider track callback and GradientEditor replacement end the edit")
{
    SUBCASE("RangeSlider track press")
    {
        Scene scene;
        auto *editor=as<controls::RangeSlider>(rangeSliderRow().make(scene));
        scene.frame(); scene.frame();
        Recorder recorder;
        editor->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
        Counter handler;
        editor->onValueChanged.addCallback(&handler, [editor](event::Handler &, event::Info) {
            editor->setDisabled(true);
        });
        scene.click(Scene::in(editor, Point(editor->getWidth()-2, editor->getHeight()/2)));
        CHECK(editor->isDisabled());
        CHECK_FALSE(editor->asValueEditor()->isEditing());
        CHECK(phasesText(recorder.phases) == "Begin Commit");
    }
    SUBCASE("GradientEditor gradientChanged or setGradient")
    {
        for(bool replace : {false, true})
        {
            CAPTURE(replace);
            Scene scene;
            auto *editor=as<controls::GradientEditor>(gradientEditorRow().make(scene));
            Gradient other;
            scene.frame(); scene.frame();
            Recorder recorder;
            editor->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
            Counter handler;
            editor->onChanged.addCallback(&handler, [editor, replace, &other](event::Handler &, event::Info) {
                if(replace) editor->setGradient(&other);
                else editor->gradientChanged();
            });
            const Point at=Scene::centreOf(editor->getHandle(1));
            scene.press(at); scene.move(Point(at.x+10, at.y)); scene.release(); scene.frame();
            CHECK_FALSE(editor->asValueEditor()->isEditing());
            CHECK(phasesText(recorder.phases) == "Begin Commit");
        }
    }
}
TEST_CASE("Edit lifecycle review R5: NumericUpDown step after typing reports the value change")
{
    Scene scene;
    auto *numeric=as<controls::NumericUpDown>(numericUpDownRow().make(scene));
    numeric->setIntValue(5);
    scene.frame(); scene.frame();
    Recorder recorder;
    numeric->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    typeOver(scene, numeric, "6");
    scene.key(keys::Down);
    scene.blur(); scene.frame();
    CHECK(numeric->getIntValue() == 5);
    CHECK(phasesText(recorder.phases) == "Begin Update Update Commit");
}
// Review R6: a paste is the user's change and fires the change event a
// user's change fires, also where the parser's setter fires none (a newer
// control's, decision 4); setValueText() still fires nothing (the rows'
// setters).
TEST_CASE("Edit lifecycle review R6: a paste fires the change event where the setter fires none")
{
    SUBCASE("a ColorEdit follows a paste on its open picker's box")
    {
        Scene scene;
        auto *edit=as<controls::ColorEdit>(colorEditRow().make(scene));
        scene.frame(); scene.frame();
        Recorder recorder;
        Counter changes;
        edit->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
        edit->onColorChanged.add(&changes, &Counter::changed);
        scene.click(Scene::centreOf(edit->getSwatch()));
        scene.frame();
        Base *box=find<controls::ColorLerpBox>(scene.canvas);
        REQUIRE(box != nullptr);
        REQUIRE(box->visible());
        box->focus();
        scene.frame();
        REQUIRE(KeyboardFocus == box);
        recorder.phases.clear();
        scene.paste("#204060FF");
        // the picker has no alpha: the ColorEdit keeps its own
        CHECK(edit->asValueEditor()->valueText() == "#204060C8");
        CHECK(changes.count == 1);
        CHECK(phasesText(recorder.phases) == phasesText(Discrete));
    }
    SUBCASE("a multi-select SearchComboBox: one onSelectionChange for the pasted set")
    {
        Scene scene;
        auto *box=as<controls::SearchComboBox>(searchComboRow().make(scene));
        box->setMultiSelect(true);
        scene.frame(); scene.frame();
        Counter changes;
        Recorder recorder;
        box->onSelectionChange.add(&changes, &Counter::changed);
        box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
        platform::setClipboardText("Alpha, Gamma");
        box->asValueEditor()->pasteValue();
        CHECK(box->asValueEditor()->valueText() == "Alpha, Gamma");
        CHECK(changes.count == 1);
        CHECK(phasesText(recorder.phases) == phasesText(Discrete));
        // the same set again: nothing
        box->asValueEditor()->pasteValue();
        CHECK(changes.count == 1);
        CHECK(box->asValueEditor()->setValueText("Beta"));
        CHECK(changes.count == 1);
    }
    SUBCASE("DateEdit and TimeEdit: pasteValue() fires onValueChanged, setValueText() none")
    {
        Scene scene;
        auto *date=as<controls::DateEdit>(dateEditRow().make(scene));
        auto *time=scene.canvas->newChild<controls::TimeEdit>();
        time->setPos(20, 60);
        time->setTime(TimeOfDay(14, 30));
        scene.frame(); scene.frame();
        Counter dateChanges, timeChanges;
        Recorder dateEdits;
        date->onValueChanged.add(&dateChanges, &Counter::changed);
        time->onValueChanged.add(&timeChanges, &Counter::changed);
        date->asValueEditor()->onEdit.add(&dateEdits, &Recorder::edited);

        platform::setClipboardText("2027-03-04");
        date->asValueEditor()->pasteValue();
        CHECK(date->getDate()->toIso() == "2027-03-04");
        CHECK(dateChanges.count == 1);
        CHECK(phasesText(dateEdits.phases) == phasesText(Discrete));
        platform::setClipboardText("09:05");
        time->asValueEditor()->pasteValue();
        CHECK(time->asValueEditor()->valueText() == "09:05");
        CHECK(timeChanges.count == 1);

        CHECK(date->asValueEditor()->setValueText("2028-01-01"));
        CHECK(time->asValueEditor()->setValueText("10:00"));
        CHECK(dateChanges.count == 1);
        CHECK(timeChanges.count == 1);
    }
}
// Review R7: a disabled editor, or a disabled part of one, takes no paste,
// though it may keep the keyboard focus.
TEST_CASE("Edit lifecycle review R7: a disabled editor or part takes no paste")
{
    SUBCASE("a DragNumber disabled while focused")
    {
        Scene scene;
        auto *number=as<DragNumber>(dragNumberRow().make(scene));
        scene.frame(); scene.frame();
        number->focus();
        scene.frame();
        number->setDisabled(true);
        scene.frame();
        const double before=number->getNumber();
        Recorder recorder;
        Counter changes;
        number->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
        number->onValueChanged.add(&changes, &Counter::changed);
        scene.paste("42");
        number->asValueEditor()->pasteValue();
        CHECK(number->getNumber() == before);
        CHECK(recorder.phases.empty());
        CHECK(changes.count == 0);
        // enabled again, the same paste is taken
        number->setDisabled(false);
        number->asValueEditor()->pasteValue();
        CHECK(number->getNumber() == 42.0);
    }
    SUBCASE("an HSV picker's box disabled")
    {
        Scene scene;
        auto *picker=as<controls::HSVColorPicker>(hsvPickerRow().make(scene));
        scene.frame(); scene.frame();
        Base *box=find<controls::ColorLerpBox>(picker);
        box->focus();
        scene.frame();
        REQUIRE(KeyboardFocus == box);
        box->setDisabled(true);
        scene.frame();
        const String before=picker->asValueEditor()->valueText();
        Recorder recorder;
        picker->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
        platform::setClipboardText("#204060FF");
        picker->asValueEditor()->pasteValue(box);
        CHECK(picker->asValueEditor()->valueText() == before);
        CHECK(recorder.phases.empty());
    }
}

TEST_CASE("Edit lifecycle review R9: a step or pick its own change handler turns back is no edit or an empty one")
{
    struct Named { const char *name; Row row; };
    // not ColorPicker: a setColor() from its onColorChanged during a slider
    // drag recurses (#1023)
    const std::vector<Named> rows={
        {"DragNumber", dragNumberRow()}, {"HorizontalSlider", sliderRow<controls::HorizontalSlider>(true)},
        {"VerticalSlider", sliderRow<controls::VerticalSlider>(false)}, {"RangeSlider", rangeSliderRow()},
        {"Knob", knobRow()}, {"VectorField", vectorFieldRow()}, {"NumericUpDown", numericUpDownRow()},
        {"Switch", switchRow()}, {"MultiStateButton", multiStateRow()}, {"CheckBox", checkBoxRow()}, {"CheckBoxWithLabel", checkBoxWithLabelRow()},
        {"SegmentedButtons", segmentedRow()}, {"ComboBox", comboBoxRow()}, {"SearchComboBox", searchComboRow()},
        {"SearchComboBox multi-select", searchComboMultiRow()},
        {"ColorEdit", colorEditRow()}, {"HSVColorPicker", hsvPickerRow()},
        {"GradientEditor", gradientEditorRow()}, {"CurveEditor", curveEditorRow()},
        {"DateEdit", dateEditRow()}, {"TimeEdit", timeEditRow()}, {"KeyBindingEditor", keyBindingRow()},
    };
    // puts the value from before the script back from the change event
    struct TurnBack: public event::Handler
    {
        ValueEditor *edits=nullptr;
        String before;
        bool busy=false;
        void changed(event::Info)
        {
            if(busy || (edits->valueText() == before))
                return;
            busy=true;
            edits->setValueText(before);
            busy=false;
        }
    };
    int turnedBack=0;

    for(const auto &named : rows)
    for(const Script &script : named.row.scripts)
    {
        if((script.phases != Discrete) || (script.outcome != Outcome::Changed))
            continue;
        const std::string label=std::string(named.name)+" / "+script.name;
        CAPTURE(label);
        Scene scene;
        Base *editor=named.row.make(scene);
        scene.frame(); scene.frame();
        ValueEditor *edits=editor->asValueEditor();
        TurnBack turnBack;
        turnBack.edits=edits;
        turnBack.before=edits->valueText();
        named.row.changed(editor).add(&turnBack, &TurnBack::changed);
        Recorder recorder;
        edits->onEdit.add(&recorder, &Recorder::edited);
        script.run(scene, editor);
        scene.frame();
        // a value the handler could not put back (a TextBox's) is no check
        if(edits->valueText() != turnBack.before)
            continue;
        ++turnedBack;
        // a pick reports nothing, a drag or typed entry Begin and Commit:
        // never an Update for a value that did not change
        const String phases=phasesText(recorder.phases);

        CHECK(((phases == "(none)") || (phases == "Begin Commit")));
    }
    // the four the review found among them, and most of the rest
    CHECK(turnedBack >= 32);
}

TEST_CASE("Edit lifecycle review R11: a CurveEditor refuses a blank paste and keeps its keys")
{
    Scene scene;
    auto *editor=as<controls::CurveEditor>(curveEditorRow().make(scene));
    scene.frame(); scene.frame();
    editor->getPlot()->focus();
    scene.frame();
    REQUIRE(KeyboardFocus == editor->getPlot());
    const size_t keys=editor->getCurve(0)->keyCount();
    REQUIRE(keys > 0);
    Recorder recorder;
    editor->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    // an empty clipboard, and blank text
    scene.paste("");
    CHECK(editor->getCurve(0)->keyCount() == keys);
    scene.paste(" \n ");
    CHECK(editor->getCurve(0)->keyCount() == keys);
    CHECK(phasesText(recorder.phases) == "(none)");
    CHECK_FALSE(editor->asValueEditor()->setValueText(""));
    CHECK_FALSE(editor->asValueEditor()->setValueText("  "));
    CHECK(editor->getCurve(0)->keyCount() == keys);
}
}

// R12: the turned-back check compares the selection, not valueText(),
// which lists no free-text pick and is one text for two options of one label.
TEST_CASE("Edit lifecycle review R12: a pick between two options of one label is an edit")
{
    Scene scene;
    auto *box=scene.canvas->newChild<controls::SearchComboBox>();
    box->setBounds(20, 20, 150, 20);
    box->addOption("Paris", "fr");
    box->addOption("Paris", "tx");
    box->setSelectedIndex(0);
    scene.frame(); scene.frame();
    Counter changes;
    Recorder recorder;
    box->onSelection.add(&changes, &Counter::changed);
    box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    focusAndKey(scene, box, keys::Down);
    scene.frame();
    CHECK(box->getSelectedIndex() == 1);
    CHECK(box->getValue() == "tx");
    CHECK(changes.count == 1);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
}

TEST_CASE("Edit lifecycle review R12: a multi-select free-text chip added or removed is an edit, turned back none")
{
    Scene scene;
    auto *box=as<controls::SearchComboBox>(searchComboMultiRow().make(scene));
    scene.frame(); scene.frame();
    Counter changes;
    Recorder recorder;
    box->onSelectionChange.add(&changes, &Counter::changed);
    box->asValueEditor()->onEdit.add(&recorder, &Recorder::edited);
    box->getField()->focus();
    scene.frame();
    scene.type("Zeta");
    box->closeList();
    scene.key(keys::Return);
    scene.frame();
    CHECK(box->getSelectedValues() == std::vector<String>{"Alpha", "Zeta"});
    CHECK(changes.count == 1);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");
    // Backspace takes the free-text chip off again
    recorder=Recorder();
    box->getField()->focus();
    scene.frame();
    scene.key(keys::Backspace);
    scene.frame();
    CHECK(box->getSelectedValues() == std::vector<String>{"Alpha"});
    CHECK(changes.count == 2);
    CHECK(phasesText(recorder.phases) == "Begin Update Commit");

    // a handler putting the picks back (setSelectedIndices() drops the
    // free-text one): no edit
    struct TurnBack: public event::Handler
    {
        controls::SearchComboBox *box=nullptr;
        bool busy=false;
        void changed(event::Info)
        {
            if(busy)
                return;
            busy=true;
            box->setSelectedIndices({0});
            busy=false;
        }
    } turnBack;
    turnBack.box=box;
    box->onSelectionChange.add(&turnBack, &TurnBack::changed);
    recorder=Recorder();
    box->getField()->focus();
    scene.frame();
    scene.type("Omega");
    box->closeList();
    scene.key(keys::Return);
    scene.frame();
    CHECK(box->getSelectedValues() == std::vector<String>{"Alpha"});
    CHECK(phasesText(recorder.phases) == "(none)");
}

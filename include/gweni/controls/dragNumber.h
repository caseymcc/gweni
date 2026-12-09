/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_dragnumber_h_
#define _gweni_controls_dragnumber_h_

#include <gweni/controls/label.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/sliderMapping.h>

namespace gweni
{
namespace controls
{

namespace internal
{

//! What a DragNumberTextBox tells the control it types a value for (a
//! DragNumber, a Knob or a Slider): Return's release commits the edit and Escape's press
//! cancels it, each giving the keyboard focus back to the owner (\p refocus
//! true). A lost focus is the owner's to watch, through the box's
//! onLostFocusCaller.
class GWENI_EXPORT TypedEntryOwner
{
public:

    virtual void commitEdit(bool refocus=true)=0;
    virtual void cancelEdit(bool refocus=true)=0;

protected:

    ~TypedEntryOwner()=default;
};

//! The TextBoxNumeric a DragNumber (or a Knob) swaps in to type a value:
//! Return commits it and gives the focus back to its owner (a TextBox's
//! Return would tab to the next control), Escape cancels it. It draws as a
//! TextBox.
class GWENI_EXPORT DragNumberTextBox: public TextBoxNumeric
{
public:

    GWENI_CONTROL(DragNumberTextBox, TextBoxNumeric);

public:

    bool onKeyReturn(bool down) override;
    bool onKeyEscape(bool down) override;
    //! Up and Down stay in the box: unhandled, they would reach the
    //! owner behind it and step its value.
    bool onKeyUp(bool /*down*/) override { return true; }
    bool onKeyDown(bool /*down*/) override { return true; }

    void setOwner(TypedEntryOwner *owner) { m_owner=owner; }
    TypedEntryOwner *getOwner() const { return m_owner; }

private:

    TypedEntryOwner *m_owner=nullptr;
};

}//namespace internal

//! A number field scrubbed by dragging (imgui's DragFloat/DragInt): it shows
//! its value as text centred in a field, and a horizontal drag changes it by
//! the mouse's motion times getSpeed(), ShiftFactor times as fast with Shift
//! held and AltFactor times with Alt, clamped to its range (none unless
//! setRange()). Motion is summed as it comes, so a slow drag at a low speed
//! still moves the value, and the drag goes back to where it started when the
//! mouse does. A press and release without motion changes nothing.
//! setRange is the soft drag/key range; setHardRange permits typed/set values
//! beyond it. Log uses the shared Slider mapping at double precision.
//!
//! A double-click, a Ctrl+click or Return while it has the focus swaps in a
//! TextBoxNumeric over the field with the value selected (beginEdit()):
//! Return or a lost focus commits it (parsed, clamped, rounded, formatted),
//! Escape cancels it, and text that is no number leaves the value as it was.
//! The box is made by the first edit and only shown or hidden after that, so
//! it keeps its ids. While it has the keyboard focus, Up and Right step the
//! value up by the speed and Down and Left down (Shift and Alt as for a drag,
//! a whole step at least for an integer field).
//!
//! The value is a double: Base already has a virtual getValue() returning a
//! String (the field's text form here), so the number is setNumber()/
//! getNumber(). onValueChanged fires once per real change of it, never for a
//! value that stays (the same number set again, a drag step clamped at the
//! range's end, an integer step of less than one). The shown text is set, and
//! StateChange_Text raised, only when the formatted string changes, so a drag
//! frame that keeps it marks nothing; hover, press, focus and the edit box
//! repaint the field alone (redraw()).
//!
//! The user's edits are reported through asValueEditor()'s onEdit
//! (docs/architecture.md -> "The edit lifecycle"): a drag begins at its first
//! motion, updates once per real change and commits on its release, and
//! Escape while it lasts puts the value from the press back and cancels it (its
//! release then does nothing); typed entry begins as the box opens and commits
//! on Return or a lost focus (an Update first if the value changed: the text
//! it opened with, untouched, keeps the value as it was, unrounded), Escape
//! cancelling it; a key step is Begin, Update and Commit at once. Its value
//! as text is ValueEditor::numberText() of it, parsed back by parseNumber()
//! through setNumber().
//!
//! Mixed (asValueEditor()->setMixed(), a CurveEditor's field with no one key
//! to show) it shows ValueEditor::MixedText; its value, range and events are
//! as they were. A drag or a key step from it starts at the value beneath,
//! typed entry from an empty box, and the edit clears it (an Update even when
//! the value stays); Escape cancelling a drag puts it back.
class GWENI_EXPORT DragNumber: public Label, public internal::TypedEntryOwner
{
public:

    GWENI_CONTROL(DragNumber, Label);

    //! a touch scrubs it as the mouse does (Base::keepsTouchDrag())
    bool keepsTouchDrag() const override { return true; }

public:

    using Scale=SliderScale;

    //! Drag and key-step multipliers while Shift (faster) or Alt (slower) is held.
    static constexpr double ShiftFactor=10.0;
    static constexpr double AltFactor=0.1;

    //! \p value clamped to the hard limits and, for an integer field, rounded to the
    //! nearest whole number. onValueChanged fires with \p doEvents if that is
    //! not the value it had.
    void setNumber(double value, bool doEvents=true);
    double getNumber() const { return m_value; }
    //! The value the discrete edit in progress (a key step, a paste) began
    //! from: its Begin comes after the change, so getNumber() is the new one.
    double discreteStart() const { return m_discreteFrom; }

    //! The soft range for dragging and key steps. Without explicit hard
    //! limits it also bounds typed/set values (the legacy behavior). Finite
    //! reversed endpoints are ordered; invalid changes are refused.
    void setRange(double min, double max);
    //! No soft range: the hard limits, or any finite value without them.
    //! Clears Log (which needs a positive soft range).
    void clearRange();
    bool hasRange() const { return m_hasRange; }
    double getMin() const;
    double getMax() const;
    void setHardRange(double min, double max);
    void clearHardRange();
    bool hasHardRange() const { return m_mapping.hasHardRange(); }
    double getHardMin() const { return m_mapping.hardMin(); }
    double getHardMax() const { return m_mapping.hardMax(); }
    //! Log needs a positive soft range. In Log, speed is track fractions per
    //! mouse unit/key step (default 0.01); Linear keeps value units.
    bool setScale(Scale scale);
    Scale getScale() const { return m_mapping.scale(); }

    //! Value units per unit of motion/key step, or track fractions in Log.
    //! Zero or less restores 0.01 in Log, otherwise 1 for an integer field
    //! and 0.1 for a floating field.
    void setSpeed(double unitsPerUnit);
    double getSpeed() const;

    //! A printf format holding one conversion of a double (Slider::
    //! validValueFormat(): %f, %e, %g or %a with flags, a width and a
    //! precision, "%%" anywhere), e.g. "%.2f" or "%.1f ms"; anything else is
    //! refused with one line on stderr and the format kept. "" gives the
    //! default back: "%.0f" for an integer field, "%.3f" otherwise.
    bool setFormat(const String &format);
    //! The format in use, the default included.
    const String &getFormat() const;

    //! An integer field rounds its value to whole numbers (now and from then
    //! on) and has its own default speed and format.
    void setInteger(bool integer);
    bool isInteger() const { return m_integer; }

    //! \p value as the field shows it (getFormat()).
    String formatNumber(double value) const;
    //! The text the edit box starts with: the value with the format's
    //! precision for %f (6 otherwise), trailing zeros dropped; whole for an
    //! integer field.
    String editText() const;
    //! editText()'s rule for any \p value, \p format and integer flag (a
    //! Knob's edit box starts with it too).
    static String editTextFor(const String &format, bool integer, double value);
    //! \p text as a number: a whole finite strtod() parse, spaces around it
    //! allowed. False, and \p value untouched, for anything else.
    static bool parseNumber(const String &text, double &value);

    //! Shows the edit box over the field, focused, its text selected.
    void beginEdit();
    //! Applies the edit box's text (if it is a number) and hides the box;
    //! \p refocus gives the keyboard focus back to the field, else the box
    //! just drops it. Nothing when not editing.
    void commitEdit(bool refocus=true) override;
    //! Hides the edit box, the value as it was.
    void cancelEdit(bool refocus=true) override;
    bool isEditing() const { return m_editing; }
    //! Null until the first beginEdit().
    internal::DragNumberTextBox *getEditBox() const { return m_editBox; }

    //! The left button is down on the field (a scrub in progress).
    bool isDepressed() const { return m_depressed; }

    //! The field's text form of the value (editText()), and a parse of one.
    String getValue() override;
    void setValue(const String &value) override;

    void setDisabled(bool active) override;

    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseDoubleClickLeft(int x, int y) override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    bool onKeyRight(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyReturn(bool down) override;
    //! Cancels a drag in progress (the value from the press back); passed on
    //! otherwise, so a dialog or a popup around the field still takes it.
    bool onKeyEscape(bool down) override;

    ValueEditor *asValueEditor() override { return &m_edits; }
    //! Ctrl+C and Ctrl+V copy and paste its value (ValueEditor), only while
    //! it has the focus.
    bool AccelOnlyFocus() override { return true; }

    void updateColors() override;
    //! While the edit box is open the field's own Text is hidden, and it is
    //! measured as if it showed, so the field keeps its size.
    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;

    event::Caller onValueChanged;

    //! \p value clamped and rounded as setNumber() would store it.
    double constrainedNumber(double value) const { return constrain(value); }

protected:

    //! The multiplier the held modifiers give a drag or a key step.
    static double modifierFactor();
    //! \p value clamped and rounded as setNumber() stores it.
    double constrain(double value, bool soft=false) const;
    void updateText();
    void step(double direction);
    //! Where the keyboard focus goes when an edit ends with the box focused:
    //! back to the field, nowhere, or (the box losing it) where it is going.
    enum class EditFocus { Field, Drop, Leave };
    void endEdit(bool commit, EditFocus after);
    void onEditLostFocus(event::Info info);
    //! Ends a drag: the mouse let go and the field's look back at rest.
    void onVisibleChanged() override;
    void endDrag();
    void stopEditing();
    void readOnlyChanged();
    //! Neither disabled nor read-only: a drag, a step or typed entry is taken.
    bool takesEdits();

    double m_value=0.0;
    //! What the last key step or paste changed the value from (discreteStart()).
    double m_discreteFrom=0.0;
    internal::NumberMapping m_mapping;
    bool m_hasRange=false;
    double m_speed=0.0;
    String m_format;
    bool m_integer=false;
    //! Whether it was mixed at the press: a drag Escape cancels puts it back.
    bool m_pressMixed=false;

    bool m_depressed=false;
    //! The value at the press, and the motion since then times the modifiers'
    //! factors: the drag's value is m_dragBase+m_dragUnits*speed.
    double m_dragBase=0.0;
    double m_dragUnits=0.0;
    int m_lastMouseX=0;

    bool m_editing=false;
    internal::DragNumberTextBox *m_editBox=nullptr;
    //! The text the edit box opened with: committed untouched, it changes
    //! nothing (the value is kept at its own precision, not the text's).
    String m_editStartText;

    ValueEditor m_edits{this, [this]() { return ValueEditor::numberText(m_value); }, [this](const String &text) {
        double number;

        if(!parseNumber(text, number))
            return false;
        if(m_edits.isPasting())
            m_discreteFrom=m_value;
        setNumber(number);
        return true;
    }};
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_dragnumber_h_

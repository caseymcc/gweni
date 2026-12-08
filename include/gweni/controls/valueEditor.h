/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_valueeditor_h_
#define _gweni_controls_valueeditor_h_

#include <gweni/events.h>
#include <gweni/export.h>
#include <gweni/platforms/platformTypes.h>

#include <cstddef>
#include <functional>

namespace gweni
{
namespace controls
{
class Base;

//! Where a user's edit of a value editor stands (ValueEditor::onEdit, the
//! phase in event::Info::integer).
enum class EditPhase: size_t
{
    //! The user started changing the value: a drag's first move past its
    //! threshold, typed entry opening, the first keystroke of a text edit.
    Begin=0,
    //! The value changed, once per real change while the edit lasts.
    Update=1,
    //! The edit ended and keeps its value: a drag's release, Return, a lost
    //! focus.
    Commit=2,
    //! The edit ended and the value from Begin is back (Escape): the editor
    //! has restored it before Cancel is fired.
    Cancel=3
};

//! The user-edit lifecycle a value editor reports (docs/architecture.md ->
//! "The edit lifecycle"), and its value as text.
//!
//! An editor holds one and returns it from Base::asValueEditor() (null for
//! every other control), so code that edits values without knowing their
//! types (a property grid, a table's cell editing, copy and paste) reaches
//! every editor the same way, with no dynamic_cast and no second control base.
//!
//! onEdit is for the user's edits alone: an edit is a Begin, one Update per
//! real change of the value, then a Commit or a Cancel; a key step, a paste
//! or a discrete pick (a switch, a check, a combo option) is the three in one
//! frame (discrete()). No setter fires it, setValueText() included: an
//! editor's own change event (onValueChanged, onToggled, ...) still fires for
//! the app's sets as it always has, so an app tells its own changes from the
//! user's by listening here. A composite (a VectorField, a ColorEdit) reports
//! one lifecycle on itself, the part being edited in event::Info::control
//! (the editor itself when it has no parts); event::Info::controlCaller is
//! the editor.
class GWENI_EXPORT ValueEditor
{
public:
    //! The value as text, in the editor's own format.
    using Formatter=std::function<String()>;
    //! Sets the value from text through the editor's own setter (so its
    //! change event fires as for any set); false, changing nothing, for text
    //! that is no value.
    using Parser=std::function<bool(const String &)>;

    explicit ValueEditor(Base *owner, Formatter format=Formatter(), Parser parse=Parser());
    ValueEditor(const ValueEditor &)=delete;
    ValueEditor &operator=(const ValueEditor &)=delete;

    //! The editor this belongs to.
    Base *owner() const { return m_owner; }

    //! Fired for each phase of a user's edit: EditPhase in info.integer, the
    //! part edited (or the editor) in info.control.
    event::Caller onEdit;

    //! The value as text (empty without a formatter, or while mixed).
    String valueText() const;
    //! Sets the value from text, through the parser; fires no onEdit. False,
    //! changing nothing, for text that is no value or without a parser.
    bool setValueText(const String &text);

    void setFormatter(Formatter format) { m_format=std::move(format); }

    //! The shortest text that reads back as \p value (fixed notation, no
    //! exponent, unless the value is too large or too small for it; "-0" is
    //! "0"): a numeric editor's valueText(), at full precision rather than
    //! its display format's, so a copy and a paste keep the value.
    static String numberText(double value);
    //! The same for a float: the shortest text that reads back as \p value
    //! once narrowed to a float.
    static String numberText(float value);
    //! An on/off editor's value as text, "1" or "0" (a property row's), and
    //! its parse: "1", "true", "on" and "yes", or "0", "false", "off" and
    //! "no", any case, spaces around; false for anything else.
    static String boolText(bool value) { return value?"1":"0"; }
    static bool parseBool(const String &text, bool &value);
    void setParser(Parser parse) { m_parse=std::move(parse); }

    //! Whether a user's edit has begun and not yet been committed or
    //! cancelled.
    bool isEditing() const { return m_editing; }
    //! The part the edit in progress is on, the editor itself when it has no
    //! parts; null while no edit is in progress.
    Base *editPart() const { return m_editing?m_part:nullptr; }

    //! The editor's side: what its input code calls as the user edits.
    //!
    //! Begin, unless an edit is in progress already (on \p part, or the
    //! editor when null).
    void begin(Base *part=nullptr);
    //! Update, beginning first if no edit is in progress.
    void update(Base *part=nullptr);
    //! Commit, ending the edit; nothing when none is in progress.
    void commit();
    //! Cancel, ending the edit; nothing when none is in progress. The editor
    //! puts the value from Begin back before it calls this.
    void cancel();
    //! A whole edit in one: Begin, Update and Commit (a key step, a paste, a
    //! pick), called once the value has changed. An edit already in progress
    //! gets the Update and the Commit.
    void discrete(Base *part=nullptr);
    //! Whether the phases being fired are a discrete edit's, whose Begin
    //! comes after the change (forward() reads it: the composite's value is
    //! already the new one there).
    bool inDiscrete() const { return m_discrete; }

    //! A composite's side: a part's edits (ColorEdit's fields, a picker's box)
    //! reported as one lifecycle on the composite, the part \p part.
    //!
    //! \p info is the part's onEdit: its Begin begins (the composite's
    //! valueText() kept as the edit's start), its Update is an Update only
    //! when the composite's valueText() moved since the last one reported
    //! (a part's change that is no change of the composite's value, a hue
    //! moved over a grey, reports nothing; a part's discrete edit, its Begin
    //! after the change, reports its Update and is a discrete edit of the
    //! composite's), its Commit commits,
    //! and its Cancel puts the start back (setValueText() of it, when the
    //! part's own restore did not) and cancels.
    //!
    //! \p unmixed, on the Begin, says the composite was mixed and this edit
    //! cleared it: the part's first Update is then reported even when the
    //! value is the one beneath (the user gave it a value), as a standalone
    //! editor reports its unmix.
    void forward(const event::Info &info, Base *part, bool unmixed=false);
    //! The composite's own change of its value inside an edit (a field's
    //! number clamped as it loses the focus): an Update when valueText()
    //! moved, nothing otherwise or with no edit in progress.
    void changed(Base *part);

    //! Copy and paste of the value as text (Ctrl+C and Ctrl+V on a focused
    //! editor, addClipboardAccelerators()).
    //!
    //! valueText() to the clipboard (platform::setClipboardText()); nothing
    //! while mixed.
    void copyValue() const;
    //! The clipboard's text, when it comes (platform::requestClipboardText(),
    //! the editor looked up again by its id, so an answer for one deleted
    //! meanwhile does nothing), set through the parser: a change of the value
    //! is a discrete edit, Begin, Update and Commit after the editor's change
    //! event (an Update of an edit in progress); text that is no value, or the
    //! value already shown, changes nothing and fires nothing. A disabled or
    //! read-only editor (or a disabled \p part) takes no paste. A paste into
    //! a mixed editor clears the mixed state (after the parser's set), so its
    //! value shows: a change even when it is the value beneath.
    //!
    //! The paste is the user's change, so it fires what a user's change of
    //! the value fires: a parser whose setter fires nothing (a newer
    //! control's) fires the editor's change event itself while isPasting().
    void pasteValue(Base *part=nullptr);
    //! Whether the parser is running for a paste (pasteValue()), not for
    //! setValueText().
    bool isPasting() const { return m_pasting; }
    //! The editor's states (docs/architecture.md -> "Editor states"): set by
    //! the app (a property inspector over several objects, a locked or an
    //! inherited value), each mapped by the editor onto its own look through
    //! its state handler. No setter fires onEdit or a change event, and the
    //! same state set again does nothing.
    //!
    //! Mixed: the values the editor stands for differ, so it shows MixedText
    //! (or an indeterminate look) and no value: valueText() is empty and
    //! copyValue() copies nothing. The value the app sets meanwhile is kept
    //! beneath it, unshown (its change event firing as ever, but a TextBox's
    //! setText, whose shown text stays empty, fires no onTextChanged). A
    //! user's edit gives it a value and clears it, in that edit's own
    //! lifecycle (one Begin, Update and Commit): a drag or a key step from
    //! the value beneath (the editor's value, which starts in its range),
    //! typed entry from an empty box, a paste from the pasted value; an edit
    //! cancelled puts the mixed state back with the value.
    void setMixed(bool mixed);
    bool isMixed() const { return m_mixed; }
    //! A composite some of whose parts are mixed (not all, so it is not
    //! mixed itself; VectorField's components): setMixed(false) then still
    //! calls the state handler, which clears those parts. The composite
    //! keeps it; setMixed() clears it.
    void setPartlyMixed(bool partly) { m_partlyMixed=partly; }
    bool isPartlyMixed() const { return m_partlyMixed; }
    //! Read-only: the editor shows its value and takes the focus, a selection
    //! and Ctrl+C, but no drag, key step, typed entry, pick, toggle or paste
    //! (pasteValue() takes nothing), so it fires no onEdit; an edit in
    //! progress when it is set ends keeping what it did (typed entry not yet
    //! applied is cancelled). A composite sets it on its parts
    //! (setPartsState()); a TextBox's is setEditable(false).
    void setReadOnly(bool readOnly);
    bool isReadOnly() const { return m_readOnly; }
    //! Inherited: the value comes from elsewhere (a parent, a prefab), drawn
    //! in its family's Inherited look (docs/architecture.md -> "Editor
    //! states": a dimmer text colour, `<Family>InheritedText`, or a surface,
    //! `<Family>Inherited`); it edits as ever. A composite sets it on its
    //! parts (setPartsState()).
    void setInherited(bool inherited);
    bool isInherited() const { return m_inherited; }

    //! What the state setters say changed.
    enum class State { Mixed, ReadOnly, Inherited };
    //! The editor's: called after a state's flag changed, to show it.
    using StateHandler=std::function<void(State)>;
    void setStateHandler(StateHandler handler) { m_stateHandler=std::move(handler); }

    //! A composite's read-only or inherited state onto its parts: \p state
    //! set on or off on every editor under \p composite (not under those
    //! editors).
    static void setPartsState(Base *composite, State state, bool on);
    //! Whether \p state is set.
    bool hasState(State state) const;

    //! The text a mixed editor shows: an em dash.
    static const char *const MixedText;

    //! Ctrl+C and Ctrl+V on \p on (the owner when null) calling copyValue()
    //! and pasteValue(). \p on must take them only while it has the focus
    //! (AccelOnlyFocus() true): the accelerator walk reaches every control.
    //! Optional \p part identifies a composite's focused part in a paste.
    void addClipboardAccelerators(Base *on=nullptr, Base *part=nullptr);

private:
    void fire(EditPhase phase);
    void setState(State state, bool &flag, bool on);

    Base *m_owner;
    Formatter m_format;
    Parser m_parse;
    //! forward()'s: the value at the Begin, and at the last Update reported.
    String m_startText;
    String m_reportedText;
    Base *m_part=nullptr;
    //! forward()'s: the next Update reported whatever the value reads (an
    //! unmixing edit's first).
    bool m_reportNext=false;
    bool m_editing=false;
    bool m_discrete=false;
    bool m_pasting=false;
    bool m_mixed=false;
    bool m_partlyMixed=false;
    bool m_readOnly=false;
    bool m_inherited=false;
    StateHandler m_stateHandler;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_valueeditor_h_

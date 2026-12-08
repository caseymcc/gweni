/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_multistatebutton_h_
#define _gweni_controls_multistatebutton_h_

#include <gweni/controls/button.h>
#include <gweni/controls/valueEditor.h>

#include <vector>

namespace gweni
{
namespace controls
{

//! One state of a MultiStateButton (MultiStateButton::addState).
struct MultiState
{
    //! What the button shows in this state, and its value as text.
    String text;
    //! An image under the resources (an ImagePanel's setImage()), shown left
    //! of the text; empty for none.
    String icon;
    //! The theme surface the button is drawn in while in this state (a name
    //! in the textured skin's surface registry); empty for the Button's.
    String surface;
    //! The button's tooltip while in this state; empty for none.
    String tooltip;
};

//! A button that cycles through several states (an editor's visibility
//! toggle: shown, hidden, locked; a snapping mode; a pivot mode), where a
//! toggle Button has two.
//!
//! Each state (addState()) has its own text, icon, theme surface and tooltip.
//! A click or Space (on its release, so a held key does not repeat it) goes
//! to the next state and Shift+click or Shift+Space to the previous one,
//! wrapping; each is the user's change: onStateChanged, then one discrete
//! onEdit (docs/architecture.md -> "The edit lifecycle"). setState() is the
//! app's and fires nothing, as a newer control's setters do.
//!
//! Its width is its widest state's (the Text's setSizeStrings()), its icon's
//! room kept while any state has one, so a cycle lays nothing out: it writes
//! the button's slot, its new glyphs and, with icons, its image's slot. The
//! text sits at the left of that width, after the icon's room. Its text
//! colour does not follow the hover or the press, so neither writes a glyph.
//!
//! It takes the keyboard focus and Tab; disabled, it takes no press, key,
//! focus or Tab and gives up the focus it has.
class GWENI_EXPORT MultiStateButton: public Button
{
public:

    GWENI_CONTROL(MultiStateButton, Button);

public:

    //! The icon's side, in units.
    static constexpr int IconSize=16;
    //! Units left of the icon and between it and the text.
    static constexpr int IconGap=3;
    //! Units left of the text (with no icon) and right of it.
    static constexpr int TextPaddingX=6;
    //! The least height, in units.
    static constexpr int MinHeight=20;

    //! Adds a state at the end, returning its index; the first one added is
    //! the state shown. Fires nothing.
    size_t addState(const MultiState &state);
    size_t getStateCount() const { return m_states.size(); }
    //! State \p index (index < getStateCount()).
    const MultiState &getStateInfo(size_t index) const { return m_states[index]; }

    //! Shows state \p index, firing nothing (an index past the last changes
    //! nothing).
    void setState(size_t index);
    //! The state shown (0 with no states).
    size_t getState() const { return m_state; }
    //! The surface of the state shown, empty for the Button's.
    String getStateSurface() const;

    //! Fired once per change of the state by the user: a click, Space, a
    //! paste. Not by setState().
    gweni::event::Caller onStateChanged;

    //! Its value as text is the state's text (valueText()); setValueText() of
    //! a state's text shows that state, firing nothing. Ctrl+C and Ctrl+V copy
    //! and paste it while it has the focus.
    ValueEditor *asValueEditor() override { return &m_edits; }
    bool AccelOnlyFocus() override { return true; }

    //! The next state, or the previous one with Shift held.
    void onPress(event::Info info) override;
    bool onKeySpace(bool down) override;
    void acceleratePressed() override;
    void setDisabled(bool disabled) override;

    //! Colors.Button.Normal, or Colors.Button.Disabled while disabled.
    void updateColors() override;

    void calculateSize(skin::Base *skin, Dim dim) override;

private:
    //! The state at \p index shown: text, icon and tooltip.
    void showState(size_t index);
    //! The user's step to the next (or previous) state.
    void cycle(bool forward);
    //! The text padding: the icon's room while any state has one.
    void updateTextPadding();
    bool parseState(const String &text);

    std::vector<MultiState> m_states;
    size_t m_state=0;
    ValueEditor m_edits{this, [this]() { return m_states.empty()?String():m_states[m_state].text; },
        [this](const String &text) { return parseState(text); }};
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_multistatebutton_h_

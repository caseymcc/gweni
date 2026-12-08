/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_coloredit_h_
#define _gweni_controls_coloredit_h_

#include <gweni/controls/base.h>
#include <gweni/controls/valueEditor.h>

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{

class Button;
class ColorButton;
class DragNumber;
class HSVColorPicker;
class Label;
class Popup;
class TextBox;

namespace internal
{

//! A grid of ColorButtons, at most Columns a row, each Cell units square and
//! Gap apart: a ColorEdit's swatches and its recent colours in its picker
//! popup. It is as large as its shown buttons, which it places itself
//! (Placement::Owner). setColors() keeps the buttons it has (a new colour
//! marks only the buttons whose colour changed), makes those it lacks and
//! hides the ones past the list, so the same list again marks nothing.
class GWENI_EXPORT ColorSwatchRow: public Base
{
public:

    GWENI_CONTROL(ColorSwatchRow, Base);

    //! Its buttons draw themselves.
    GWENI_DRAWS_NOTHING

public:

    static constexpr int Columns=12;
    static constexpr int Cell=16;
    static constexpr int Gap=2;

    void setColors(const std::vector<gweni::Color> &colors);
    //! The colours shown, in order.
    const std::vector<gweni::Color> &getColors() const { return m_colors; }
    //! Button \p i, null past the shown ones.
    ColorButton *getButton(size_t i) const;

    //! Fired by a button's press, the button in event::Info::control.
    gweni::event::Caller onColorPressed;

protected:

    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;
    void onButtonPressed(event::Info info);

    std::vector<gweni::Color> m_colors;
    std::vector<ColorButton *> m_buttons;
};

}//namespace internal

//! How a ColorEdit's fields show its colour.
enum class ColorEditMode
{
    //! Four TextBoxNumeric fields R, G, B and A, 0-255 each.
    Rgba,
    //! One TextBox holding "#RRGGBB", or "#RRGGBBAA" with alpha.
    Hex
};

//! A colour field (imgui's ColorEdit3/ColorEdit4): a ColorButton swatch and,
//! right of it, either four R, G, B, A fields or one hex field (setMode()).
//! A click on the swatch opens an HSVColorPicker in a Popup below it (flipped
//! and kept inside the canvas like any popup); a second click, Escape or a
//! click outside closes it.
//!
//! The swatch and the fields always show the same colour, and the open picker
//! shows it as nearly as its HSV box can (its own R/G/B boxes may read a
//! channel or two off after the round trip):
//! - Typing applies a field as soon as it holds a whole valid value: a number
//!   0-255 in an RGBA field, six hex digits (eight with alpha, the '#'
//!   optional) in the hex field. Until then nothing else changes.
//! - When the field loses the focus (Return moves it on, Tab, a click
//!   elsewhere) an RGBA field's number is clamped into 0-255 and applied, and
//!   every field is shown the colour it holds again: so text that is not a
//!   value (an empty field, "1.5", "#12") is reverted.
//! - A drag in the open picker applies its red, green and blue, keeping the
//!   alpha.
//!
//! An edit marks the swatch's StateChange_Background and sets the text of the
//! other fields (and the picker), so a field whose text stays as it is marks
//! nothing: an RGBA field edit marks the swatch and that field alone.
//! onColorChanged fires once per change of getColor(), never for a no-op (the
//! same colour set again, the same number typed again).
//!
//! HDR (setHdr(true)) adds an intensity field after the colour's, a
//! DragNumber in stops ("EV", -MaxStops..MaxStops): the value is then the
//! 8-bit colour and its intensity, the colour scaled by 2^intensity
//! (getIntensity(), setIntensity()), and the swatch shows its HDR mark
//! (ColorButton::setHdr()). A drag or a typed value in it is an edit of the
//! ColorEdit like any field's (the field its part), and fires
//! onColorChanged, which fires for a change of either.
//!
//! The eyedropper (setSampleHandler()): a "Pick" button after the fields
//! that asks the app for a colour. The app samples where it can (its own
//! framebuffer, the screen, an image) and replies through the SampleReply it
//! was given, at once or later; the reply is a discrete user edit to that
//! colour (the button its part; its alpha only with alpha on, the intensity
//! kept). The reply holds the ColorEdit's control id, not a pointer: one for
//! a ColorEdit deleted meanwhile, a second reply and one superseded by a
//! later click all do nothing.
//!
//! gweni has no eyedropper of its own, in the window or outside it: the
//! library does not own the frame's target (the app clears, renders and
//! presents it; after a swap a window's back buffer is undefined, and a HUD
//! over an app's scene draws only part of it), so only the app knows which
//! pixels a click is on and when they can be read. An app samples its own
//! window by reading its target after a frame (SlotRenderer::readPixels(),
//! what a capture does) at the point of the next click, which it takes with
//! Canvas::setInputCapture(), and of the next tap (the capture's
//! captureTouch(), whose default drops every finger: a phone has no Escape).
//!
//! Below the picker, the popup can show two rows of ColorButtons
//! (internal::ColorSwatchRow): the app's swatches (setSwatches()), and the
//! recent colours (recentColors(): the last RecentCount colours a user's edit
//! of any ColorEdit committed, newest first), each row hidden while it is
//! empty. A click on one is one discrete user edit (Begin, Update, Commit in
//! asValueEditor()->onEdit, the button its part) taking its colour (its
//! alpha only with alpha on), and nothing when it is the colour shown. The
//! popup stays open. The recent row is filled as the popup opens, so it does
//! not reorder under the mouse: a pick moves its colour to the front at the
//! next open.
//!
//! The popup is made on the canvas by the first click and deleted with the
//! ColorEdit, as a Popup's creator does (popup.h).
class GWENI_EXPORT ColorEdit: public Base
{
public:

    GWENI_CONTROL(ColorEdit, Base);

    //! A row of its swatch, labels and fields, which draw themselves.
    GWENI_DRAWS_NOTHING

public:

    //! Shows \p color in the swatch, the fields and the open picker; with
    //! \p doEvents, onColorChanged fires if it is not the colour it had.
    //! Without alpha (setAlphaEnabled(false)) the alpha is taken as 255.
    virtual void setColor(const gweni::Color &color, bool doEvents=true);
    const gweni::Color &getColor() const { return m_color; }

    //! Rgba (the default) or Hex; a new mode replaces the fields.
    virtual void setMode(ColorEditMode mode);
    ColorEditMode getMode() const { return m_mode; }

    //! With alpha off (it is on by default) the A field is hidden, the hex
    //! field takes six digits and the colour's alpha is 255 (onColorChanged
    //! fires if that changed it).
    virtual void setAlphaEnabled(bool enabled);
    bool isAlphaEnabled() const { return m_alpha; }

    ColorButton *getSwatch() const { return m_swatch; }
    //! An RGBA field, 0-3 for R, G, B and A, or the hex field (\p channel 0),
    //! by the mode; null for any other channel.
    TextBox *getField(int channel) const;
    //! The text a field shows for the colour: "122", or "#7AA2F7".
    String fieldText(int channel) const;

    //! The intensity's limits, in stops.
    static constexpr float MaxStops=10.0f;
    //! Adds the intensity field (and the swatch's HDR mark), or takes them
    //! away: off, the intensity is 0 (onColorChanged fires if that changed
    //! it). Off by default.
    virtual void setHdr(bool hdr);
    bool isHdr() const { return m_hdr; }
    //! The intensity in stops, clamped to +-MaxStops; with \p doEvents,
    //! onColorChanged fires if it changed. Without HDR it stays 0.
    virtual void setIntensity(float stops, bool doEvents=true);
    float getIntensity() const { return m_intensity; }
    //! The intensity field, null without HDR.
    DragNumber *getIntensityField() const { return m_intensityField; }

    //! Gives the sampled colour to the ColorEdit that asked (see the class
    //! comment).
    using SampleReply=std::function<void(const gweni::Color &color)>;
    //! Asked by a click on the eyedropper button: \p edit is the ColorEdit,
    //! \p reply the way back.
    using SampleHandler=std::function<void(ColorEdit *edit, SampleReply reply)>;
    //! Shows the eyedropper button (made on the first handler), or hides it
    //! with a null \p handler; replies pending are dropped either way.
    virtual void setSampleHandler(SampleHandler handler);
    //! The eyedropper button, null until the first handler.
    Button *getEyedropper() const { return m_eyedropper; }
    //! What a click on the eyedropper does: asks the handler, if any.
    virtual void requestSample();

    //! The colours of the popup's swatch row, in order; an empty list hides
    //! the row. Marks only what changed in an open popup.
    virtual void setSwatches(const std::vector<gweni::Color> &swatches);
    const std::vector<gweni::Color> &getSwatches() const { return m_swatches; }

    //! How many recent colours are kept.
    static constexpr size_t RecentCount=8;
    //! The last RecentCount colours committed by a user's edit of any
    //! ColorEdit (its lifecycle's Commit after a change), newest first, each
    //! once: shared by every ColorEdit in the process.
    static const std::vector<gweni::Color> &recentColors();
    //! Puts \p color first in recentColors(), taking it out further down and
    //! dropping the oldest past RecentCount (a commit does this).
    static void addRecentColor(const gweni::Color &color);
    static void clearRecentColors();

    //! The popup's rows, null until the first open.
    internal::ColorSwatchRow *getSwatchRow() const { return m_swatchRow; }
    internal::ColorSwatchRow *getRecentRow() const { return m_recentRow; }

    //! Opens the picker below the swatch, or closes it, as a swatch click
    //! does.
    virtual void togglePicker();
    bool isPickerOpen() const;
    //! The popup holding the picker, and the picker; null until the first
    //! open.
    Popup *getPopup() const { return m_popup; }
    HSVColorPicker *getPicker() const { return m_picker; }

    //! Fired once per change of getColor() or getIntensity(), from a field,
    //! the picker, a swatch, setColor() or setIntensity().
    gweni::event::Caller onColorChanged;

    //! The user's edits of a field or the picker as one lifecycle on the
    //! ColorEdit, the field or the picker in event::Info::control
    //! (ValueEditor::forward()): a field's typing and its commit by Return or
    //! a lost focus (its clamp an Update inside it), a picker's drag and its
    //! Escape. Its value as text is "#RRGGBBAA" ("#RRGGBB" without alpha,
    //! ColorButton::toHex()), with HDR followed by a space and the intensity
    //! ("#RRGGBBAA 1.5", ValueEditor::numberText()), set back through
    //! setColor() and setIntensity() (a hex alone keeps the intensity);
    //! Ctrl+C and Ctrl+V
    //! on the swatch, which a press focuses, copy and paste it.
    //!
    //! Mixed (asValueEditor()->setMixed()) the swatch is a neutral fill
    //! (ColorButton::setMixed) and every field shows ValueEditor::MixedText,
    //! the colour kept beneath (setColor() meanwhile changing it, unshown); a
    //! user's edit of a field or the picker clears it at its Begin, showing
    //! the colour beneath, the edit going on from there; a paste on the swatch
    //! sets the colour and shows it.
    ValueEditor *asValueEditor() override { return &m_edits; }

    //! Disabled, the swatch, the labels, the fields, the intensity field and
    //! the eyedropper are too (no press, no typing, no focus, a reply
    //! meanwhile changing nothing), the picker closes and opens no more
    //! (#724). Read-only, the eyedropper is disabled and the picker opens no
    //! more.
    void setDisabled(bool active) override;

protected:

    //! The mixed state onto the swatch and the fields.
    void showMixed();
    void showReadOnly();

    void onSwatchPressed(event::Info info);
    void onFieldTyped(event::Info info);
    void onFieldLostFocus(event::Info info);
    void onPickerChanged(event::Info info);
    void onIntensityChanged(event::Info info);
    void onEyedropperPressed(event::Info info);
    //! A reply for request \p serial: a discrete edit to \p color.
    void takeSample(unsigned serial, gweni::Color color);
    //! Keeps the eyedropper after the fields it follows (docked Left in
    //! child order) when they are made again.
    void keepEyedropperLast();
    void onPartEdit(event::Info info);
    //! Its own onEdit: a commit after a change adds the colour to the recent
    //! colours.
    void onOwnEdit(event::Info info);
    //! A swatch row's button pressed: a discrete edit to its colour.
    void onSwatchChosen(event::Info info);
    //! Neither disabled nor read-only: a pick and the eyedropper act.
    bool takesEdits();
    //! A swatch's, a recent colour's or a sample's \p color: one discrete
    //! edit by \p part, unmixing a mixed ColorEdit; nothing while disabled or
    //! read-only.
    void pickColor(const gweni::Color &color, Base *part);

    //! Takes \p color and shows it everywhere but in \p source (the field
    //! typed in, or the picker), firing onColorChanged with \p doEvents.
    //! Returns false, doing nothing, when it is the colour it has.
    bool applyColor(gweni::Color color, Base *source, bool doEvents);
    //! applyColor() of the colour and the intensity together, one event for
    //! both.
    bool applyValue(gweni::Color color, float stops, Base *source, bool doEvents);
    //! Makes the intensity field (and its label) after the colour's fields,
    //! or deletes them without HDR.
    void buildIntensityField();
    //! The colour field \p channel's text stands for, in \p color; \p
    //! lenient (on losing the focus) clamps a number out of range.
    bool parseField(int channel, const String &text, gweni::Color &color, bool lenient) const;
    //! Deletes the fields and makes those of the mode.
    void buildFields();
    int channelOf(Base *field) const;

    gweni::Color m_color=gweni::Color(0, 0, 0, 255);
    ColorEditMode m_mode=ColorEditMode::Rgba;
    bool m_alpha=true;
    bool m_hdr=false;
    float m_intensity=0.0f;
    //! Set while it gives the picker a colour, whose onColorChanged it ignores.
    bool m_settingPicker=false;
    //! Whether the part's edit in progress cleared mixed (its Cancel puts it
    //! back).
    bool m_editBeganMixed=false;
    //! Whether the edit in progress changed the colour (an Update came).
    bool m_editChanged=false;
    std::vector<gweni::Color> m_swatches;

    ColorButton *m_swatch=nullptr;
    //! R, G, B, A in Rgba mode; the hex field in m_fields[0] in Hex mode.
    TextBox *m_fields[4]={nullptr, nullptr, nullptr, nullptr};
    Label *m_labels[4]={nullptr, nullptr, nullptr, nullptr};
    SampleHandler m_sampleHandler;
    //! The request a reply must name to be taken; 0 for none pending.
    unsigned m_sampleSerial=0;
    unsigned m_lastSampleSerial=0;
    Button *m_eyedropper=nullptr;
    DragNumber *m_intensityField=nullptr;
    Label *m_intensityLabel=nullptr;
    Popup *m_popup=nullptr;
    HSVColorPicker *m_picker=nullptr;
    internal::ColorSwatchRow *m_swatchRow=nullptr;
    internal::ColorSwatchRow *m_recentRow=nullptr;
    ValueEditor m_edits{this};
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_coloredit_h_

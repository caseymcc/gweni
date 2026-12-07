/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_slider_h_
#define _gweni_controls_slider_h_

#include <gweni/controls/base.h>
#include <gweni/controls/button.h>
#include <gweni/controls/dragger.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/text.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/sliderMapping.h>
#include <gweni/gweni.h>
#include <gweni/skin.h>

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace controls
{
namespace internal
{

class GWENI_EXPORT SliderBar: public internal::Dragger
{
    GWENI_CONTROL(SliderBar, internal::Dragger);

public:
    //void render(skin::Base *skin) override;
    virtual void setHorizontal(bool b)
    {
        m_horizontal=b;
    }

    virtual bool isHorizontal()
    {
        return m_horizontal;
    }

    //! Tells its Slider of the press and the release (a drag's start and
    //! end, a track press's too: the track presses its thumb).
    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseDoubleClickLeft(int x, int y) override;
    //! Lets the mouse go without a release (Escape cancelling the drag).
    void cancelDrag();

protected:

    bool m_horizontal=true;
};

}//namespace internal

class GWENI_EXPORT Slider: public Base, public internal::TypedEntryOwner
{
    GWENI_CONTROL(Slider, Base);

public:
    using Scale=SliderScale;

    //void render(skin::Base *skin) override=0;
    //! A slider asks for the size it was asked to be (its constructor's
    //! default, or the app's): its track is drawn by its skin, and its thumb
    //! is placed by it (Placement::Owner).
    bool sizedByRequest(Dim /*dim*/) const override { return true; }
    //! The request, and with a value text (setValueFormat()) the room for it:
    //! a horizontal slider at least the text's line high, a vertical one wider
    //! by ValueTextGap and the text's column (getValueTextColumn()).
    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;
    void arrange(skin::Base *skin, Dim dim) override;

    //! Shows the value as text (imgui's SliderFloat), formatted by `format`
    //! with snprintf: e.g. "%.0f", "%.2f", "%.0f %%". A horizontal slider
    //! draws it centred over its track and thumb, a vertical one in a column
    //! right of its track, vertically centred. The text is a controls::internal::Text child
    //! numbered after the thumb, set (and StateChange_Text raised) only when
    //! the formatted string changes, so a drag that keeps the string writes no
    //! glyph. An empty format, the default, shows no text and takes no text id.
    //! `format` must hold exactly one conversion of a double (one of
    //! f F e E g G a A, with optional flags "-+ #0", a width and a precision of
    //! at most 2 digits each, no '*' and no length modifier), plus any text and
    //! "%%": anything else is refused (validValueFormat()), with one line on
    //! stderr, and the format is left as it was. Returns whether it was taken.
    bool setValueFormat(const String &format);
    const String &getValueFormat() const { return m_valueFormat; }
    //! The string shown, empty with no format.
    String getValueText() const;
    //! The Text child showing the value, null with no format.
    internal::Text *getValueTextControl() { return m_valueText; }
    //! Whether setValueFormat() takes `format`.
    static bool validValueFormat(const String &format);
    //! `value` formatted by a valid `format` (validValueFormat()), else "".
    static String formatValue(const String &format, double value);

    //! Shared value-text sizing for Slider and RangeSlider. `measure` goes
    //! through the owner's Base::measureText so the work stays counted.
    //! A joined range reserves two copies of its widest endpoint plus the
    //! separator; a drag cannot resize the vertical column.
    template<class Measure>
    static int valueTextSize(Dim dim, bool horizontal, const internal::Text *text,
        const String &format, double min, double max, int request, int &column, Measure measure,
        const char *separator=nullptr)
    {
        if(!text || horizontal)
            column=0;
        if(!text)
            return request;
        if(horizontal)
            return dim == Dim::Y?std::max(request, text->getPreferredSize().height+2):request;
        if(dim != Dim::X)
            return request;

        const Font &font=text->getFont();
        const String low=formatValue(format, min);
        const String high=formatValue(format, max);
        const int lowWidth=measure(font, low).x;
        const int highWidth=measure(font, high).x;

        if(separator)
        {
            const String &widest=(lowWidth >= highWidth)?low:high;
            column=measure(font, widest+separator+widest).x;
        }
        else
            column=std::max(lowWidth, highWidth);
        return request+ValueTextGap+column;
    }

    //! The render bounds minus a vertical value-text column.
    static Rect valueTextTrackBounds(Rect bounds, bool horizontal, bool hasText, int column);
    //! Centred over a horizontal field, or vertically in the right column.
    static Rect valueTextBounds(int width, int height, int trackWidth, bool horizontal, const Size &size);
    //! Label text, or disabled button text; follows live theme changes.
    static void updateValueTextColor(internal::Text *text, Base *owner);

    //! Where the track and thumb are, in this control's own coordinates: the
    //! whole control, but for a vertical slider with a value text the column
    //! left of the text (getWidth() less ValueTextGap and the text's column).
    gweni::Rect getTrackBounds();
    //! The width of a vertical slider's text column: the wider of the
    //! formatted hard min and max (so the slider does not change width while it is
    //! dragged), 0 with no value text or for a horizontal slider.
    int getValueTextColumn() const { return m_valueColumn; }

    //! The gap between a vertical slider's track column and its text column.
    static constexpr int ValueTextGap=4;

    //! A thumb's offset along a travel of `travel` units at `fraction` (0..1) of
    //! it: rounded, so a thumb the mouse put at an offset, read back as
    //! offset/travel, lands there again (#466). A Slider's and a RangeSlider's.
    template<class T>
    static int thumbOffset(int travel, T fraction)
    {
        return std::clamp(static_cast<int>(std::lround(travel*fraction)), 0, std::max(0, travel));
    }

    //! The notches are drawn only while the value is clamped to them.
    virtual void setClampToNotches(bool bClamp)
    {
        if(m_clampToNotches == bClamp)
            return;

        m_clampToNotches=bClamp;
        redraw();
    }

    virtual bool getClampToNotches()
    {
        return m_clampToNotches;
    }

    virtual void setNotchCount(int num)
    {
        if(m_numNotches == num)
            return;

        m_numNotches=num;
        redraw();
    }

    virtual int getNotchCount()
    {
        return m_numNotches;
    }

    //! Disables the thumb too, so it looks (and drags) disabled with the track,
    //! and draws the value text in the disabled text colour.
    void setDisabled(bool active) override;
    void onVisibleChanged() override;

    virtual bool isHorizontal()
    {
        return m_sliderBar->isHorizontal();
    }

    //! The thumb, whose size along the axis insets the track.
    virtual internal::SliderBar *getSliderBar()
    {
        return m_sliderBar;
    }

    //! The soft range covered by the track, with reversed endpoints ordered.
    //! Without explicit hard limits it is also the value's limit, and a new
    //! range keeps the thumb's position (the legacy behaviour). With explicit
    //! hard limits it keeps the value. Invalid ranges are refused: endpoints
    //! must be finite, positive for Log, and inside an explicit hard range.
    virtual void  setRange(float fMin, float fMax);
    //! Hard limits for setters and typed values, containing the soft range.
    //! An out-of-soft value keeps its real text and pins the thumb to an end.
    //! With no explicit hard range (the default), hard limits follow setRange.
    void setHardRange(float min, float max);
    void clearHardRange();
    bool hasHardRange() const { return m_mapping.hasHardRange(); }
    float getHardMin() const { return m_mapping.hardMin(); }
    float getHardMax() const { return m_mapping.hardMax(); }
    //! Log requires positive soft endpoints; a refused change returns false.
    //! Changing scale keeps the value, then snaps it if notches are enabled.
    bool setScale(Scale scale);
    Scale getScale() const { return m_mapping.scale(); }
    //! An optional tick at this value's mapped track position (one slot).
    //! Finite values outside the soft range pin the marker to an endpoint.
    void setDefaultValue(float value);
    void clearDefaultValue();
    bool hasDefaultValue() const { return m_hasDefault; }
    float getDefaultValue() const { return m_defaultValue; }
    //! Shared mapping, including clamping to the track. Keys and notches step
    //! positions, so equally spaced Log positions are geometric values.
    float positionForValue(float value) const { return m_mapping.positionForValue(value); }
    float valueForPosition(float position) const { return m_mapping.valueForPosition(position); }
    virtual float getFloatValue();
    virtual void  setFloatValue(float val, bool forceUpdate=true);

    virtual float calculateValue();
    virtual void  onMoved(event::Info info);

    void onMouseClickLeft(int /*x*/, int /*y*/, bool /*down*/) override
    {}
    void onMouseDoubleClickLeft(int x, int y) override;
    //! Used by both the track and thumb before starting a drag.
    bool typedEntryPress(bool down);
    //! Opens the shared numeric textbox, selected and focused. Return or
    //! lost focus commits within the hard range; Escape cancels.
    void beginEdit();
    void commitEdit(bool refocus=true) override;
    void cancelEdit(bool refocus=true) override;
    bool isEditing() const { return m_editing; }
    internal::DragNumberTextBox *getEditBox() const { return m_editBox; }

    //! Right and Up step the value up by getKeyStep(), Left and Down down,
    //! ten times that with Shift and a tenth with Alt (snapped to the
    //! notches while it is clamped to them), each a discrete edit.
    bool onKeyRight(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    //! Cancels a drag in progress (the value from the press back); passed on
    //! otherwise, so a dialog or a popup around the slider still takes it.
    bool onKeyEscape(bool down) override;

    //! A key step in value units: a hundredth of the track, one notch while
    //! clamped to notches. On Log this is the increase from the current value
    //! (the last interval at the maximum). Keys move positions in either scale.
    float getKeyStep();

    //! The thumb's press (a drag starting, or the track pressed) and release
    //! (SliderBar::onMouseClickLeft): a release commits the user's edit.
    void thumbPressed(bool down);

    //! The user's edits (docs/architecture.md -> "The edit lifecycle"): a
    //! thumb drag begins at its first motion and a track press at the press,
    //! each updating per real change and committing on the release; Escape
    //! cancels it (the value from the press back); a key step is a discrete
    //! edit. Its value as text is ValueEditor::numberText(getFloatValue()), parsed back
    //! through setFloatValue().
    //!
    //! Mixed (asValueEditor()->setMixed()) the thumb is not drawn (it still
    //! takes the mouse) and the value text is ValueEditor::MixedText; a drag or
    //! a key step from it starts at the value beneath and clears it, a press on
    //! the track clears it at once.
    ValueEditor *asValueEditor() override { return &m_edits; }
    //! Ctrl+C and Ctrl+V copy and paste its value (ValueEditor), only while
    //! it has the focus.
    bool AccelOnlyFocus() override { return true; }

    void renderFocus(gweni::skin::Base *skin) override;
    //! The value text's colour, for the slider's state.
    void updateColors() override;

    gweni::event::Caller onValueChanged;

    virtual float getMin()
    {
        return m_mapping.min();
    }

    virtual float getMax()
    {
        return m_mapping.max();
    }

protected:

    friend class PropertySlider;
    //! Composite synchronization uses the same setter mapping without the
    //! legacy setFloatValue() track redraw; only the thumb and text changed.
    void applyFloatValue(float value);
    virtual void setValueInternal(float value);
    virtual void updateBarFromValue() {}
    //! Sets the value text from the value, if its string changed.
    void updateValueText();
    //! Places the value text (an Owner child) at its preferred size: centred
    //! in a horizontal slider, in the column of a vertical one. Called from
    //! layout() and again at the start of the Y arrange (arrange()).
    void placeValueText();

    internal::SliderBar *m_sliderBar=nullptr;
    bool m_clampToNotches;
    int m_numNotches;
    //! Track position, cached so the thumb round trip keeps #466's rounding.
    float m_value;
    float m_number=0.0f;
    internal::SliderMapping m_mapping;

    String m_valueFormat;

    //! The real value at the thumb's press, including out-of-soft values.
    float m_pressValue=0.0f;
    //! Whether it was mixed at the press: a drag Escape cancels puts it back.
    bool m_pressMixed=false;
    ValueEditor m_edits{this};

    //! A key step of \p direction (1 or -1), the modifiers' factor applied.
    void keyStep(float direction);
    void setMappedValue(float number, float position);
    internal::Text *m_valueText=nullptr;
    //! A vertical slider's text column, from its last X measure.
    int m_valueColumn=0;
    bool m_hasDefault=false;
    float m_defaultValue=0.0f;
    bool m_editing=false;
    internal::DragNumberTextBox *m_editBox=nullptr;
    String m_editStartText;
    enum class EditFocus { Field, Drop, Leave };
    void endEdit(bool commit, EditFocus after);
    void onEditLostFocus(event::Info);
    void placeEditBox();
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_slider_h_

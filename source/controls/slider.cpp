/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/slider.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/inputHandler.h>
#include <gweni/controls/canvas.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>

namespace gweni
{
namespace controls
{
namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(SliderBar)
{
    setTarget(this);
    restrictToParent(true);
}

void SliderBar::onMouseClickLeft(int x, int y, bool down)
{
    Slider *slider=gweni_cast<Slider>(getParent());

    if(slider && slider->typedEntryPress(down))
        return;
    const bool wasDepressed=m_depressed;

    // a read-only slider's thumb takes no drag (the press still focuses it)
    if(down && slider && slider->asValueEditor()->isReadOnly())
        return;
    ParentClass::onMouseClickLeft(x, y, down);
    if(m_depressed == wasDepressed)
        return;
    if(slider)
        slider->thumbPressed(down);
}

void SliderBar::onMouseDoubleClickLeft(int x, int y)
{
    if(Slider *slider=gweni_cast<Slider>(getParent()))
        slider->onMouseDoubleClickLeft(x, y);
}

void SliderBar::cancelDrag()
{
    if(!m_depressed)
        return;

    m_depressed=false;
    if(gweni::MouseFocus == this)
        gweni::MouseFocus=nullptr;
    redraw();
}

}//namespace internal


GWENI_CONTROL_CONSTRUCTOR(Slider)
{
    setBounds(gweni::Rect(0, 0, 32, 128));
    m_sliderBar=newChild<internal::SliderBar>();
    // Sized from this control and placed at its value by layout(), so it
    // does not count in the size this control asks for.
    m_sliderBar->setPlacement(Placement::Owner);
    m_sliderBar->onDragged.add(this, &Slider::onMoved);
    m_clampToNotches=false;
    m_numNotches=5;
    m_value=0.0f;
    // a press gives it the focus, so its keys step it and Escape reaches a drag
    setKeyboardInputEnabled(true);
    setTabable(true);
    m_edits.setFormatter([this]() { return ValueEditor::numberText(getFloatValue()); });
    m_edits.setParser([this](const String &text) {
        double value;

        if(!DragNumber::parseNumber(text, value))
            return false;
        setFloatValue(float(value));
        return true;
    });
    m_edits.addClipboardAccelerators();
    // mixed, the thumb is not drawn and the value text is
    // ValueEditor::MixedText
    m_edits.setStateHandler([this](ValueEditor::State state) {
        // read-only, typed entry is cancelled and a drag in progress keeps
        // the value it reached
        if(state == ValueEditor::State::ReadOnly)
        {
            if(m_edits.isReadOnly())
                cancelEdit(false);
            if(m_edits.isReadOnly() && m_sliderBar->isDepressed())
            {
                m_sliderBar->cancelDrag();
                m_edits.commit();
            }
            return;
        }
        // inherited, the value text in SliderInheritedText
        if(state == ValueEditor::State::Inherited)
            return updateColors();
        updateValueText();
        m_sliderBar->addStateChange(StateChange_Background);
    });
}

void Slider::setDisabled(bool active)
{
    if(active)
        cancelEdit(false);
    // a drag the disable stops keeps the value it reached
    if(active && m_sliderBar->isDepressed())
    {
        m_sliderBar->cancelDrag();
        m_edits.commit();
    }
    ParentClass::setDisabled(active);
    m_sliderBar->setDisabled(active);

    if(m_valueText)
        updateColors();
}

// The value text is the skin's label colour, the disabled button colour while
// disabled, SliderInheritedText while inherited; read again here, so a theme changed at run time reaches it.
void Slider::updateColors()
{
    updateValueTextColor(m_valueText, this);
}

void Slider::updateValueTextColor(internal::Text *text, Base *owner)
{
    if(!text)
        return;
    if(owner->isDisabled())
        text->setTextColor(owner->getSkin()->Colors.Button.Disabled);
    else if(owner->asValueEditor() && owner->asValueEditor()->isInherited())
        text->setTextColor(owner->getSkin()->Colors.SliderInheritedText);
    else
        text->setSkinTextColor(internal::SkinTextColor::LabelDefault);
}

// From a thumb drag's motion and a track press: the user's, while the thumb is
// pressed (the drag's first motion begins the edit, a change or not).
void Slider::onMoved(event::Info)
{
    const float before=m_number;
    const bool user=m_sliderBar->isDepressed();
    bool unmixed=false;

    // the Begin comes before the change, so a composite forwarding it
    // (ValueEditor::forward()) keeps the value from before it; the user's
    // move gives a mixed slider a value
    if(user)
    {
        m_edits.begin();
        unmixed=m_edits.isMixed();
        m_edits.setMixed(false);
    }
    setValueInternal(calculateValue());
    if(user && m_edits.isEditing() && (m_number != before || unmixed))
        m_edits.update();
}

void Slider::onVisibleChanged()
{
    if(!visible() && m_sliderBar && m_sliderBar->isDepressed())
    {
        m_sliderBar->cancelDrag();
        m_edits.commit();
    }
}

void Slider::thumbPressed(bool down)
{
    if(down)
    {
        m_pressValue=getFloatValue();
        m_pressMixed=m_edits.isMixed();
    }
    else
        m_edits.commit();
}

bool Slider::onKeyEscape(bool down)
{
    if(!m_sliderBar->isDepressed())
        return false;

    if(down)
    {
        m_sliderBar->cancelDrag();
        const float restored=m_mapping.clampHard(m_pressValue);
        setMappedValue(restored, positionForValue(restored));
        if(m_pressMixed)
            m_edits.setMixed(true);
        redraw();
        m_edits.cancel();
    }
    return true;
}

float Slider::getKeyStep()
{
    const float intervals=float(m_clampToNotches && m_numNotches > 0?m_numNotches:100);
    if(getScale() == Scale::Linear)
    {
        const float span=getMax()-getMin();
        return std::isfinite(span)?span/intervals:float((double(getMax())-getMin())/intervals);
    }
    const float step=1.0f/intervals;
    if(m_value < 1.0f)
        return valueForPosition(m_value+step)-valueForPosition(m_value);
    return valueForPosition(1.0f)-valueForPosition(1.0f-step);
}

void Slider::keyStep(float direction)
{
    if(isDisabled() || m_editing || m_edits.isReadOnly())
        return;

    float factor=1.0f;

    if(input::isShiftDown())
        factor=float(DragNumber::ShiftFactor);
    else if(input::isKeyDown(keys::Alt))
        factor=float(DragNumber::AltFactor);

    const float before=m_number;
    const bool unmixed=m_edits.isMixed();

    // Linear retains its value-unit stepping; Log steps the same positions
    // the mouse and notches use. Both stay inside the soft track.
    if(getScale() == Scale::Linear)
        setFloatValue(m_mapping.clampSoft(getFloatValue()+direction*getKeyStep()*factor));
    else
    {
        const float step=1.0f/float(m_clampToNotches && m_numNotches > 0?m_numNotches:100);
        setValueInternal(m_value+direction*step*factor);
    }
    m_edits.setMixed(false);
    if(m_number == before && !unmixed)
        return;
    if(m_edits.isEditing())
        m_edits.update();
    else
        m_edits.discrete();
}

bool Slider::onKeyRight(bool down)
{
    if(down)
        keyStep(1.0f);
    return true;
}

bool Slider::onKeyLeft(bool down)
{
    if(down)
        keyStep(-1.0f);
    return true;
}

bool Slider::onKeyUp(bool down)
{
    if(down)
        keyStep(1.0f);
    return true;
}

bool Slider::onKeyDown(bool down)
{
    if(down)
        keyStep(-1.0f);
    return true;
}

void Slider::layout(skin::Base *skin)
{
    ParentClass::layout(skin);
    placeValueText();
}

// The value text's height is measured in the Y pass, after layout()'s run at
// the start of the X arrange read it: it is placed again here, with its
// height final, before the pass arranges it in Y.
void Slider::arrange(skin::Base *skin, Dim dim)
{
    if(dim == Dim::Y)
        placeValueText();
    ParentClass::arrange(skin, dim);
}

void Slider::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    const int column=m_valueColumn;
    const int content=valueTextSize(dim, isHorizontal(), m_valueText, m_valueFormat, getHardMin(), getHardMax(),
        dim == Dim::X?m_requestedBounds.w:m_requestedBounds.h, m_valueColumn,
        [this](const Font &font, const String &text) { return measureText(font, text); });

    if(m_valueText)
        m_preferredSize.value[int(dim)]=preferredFromContent(content, dim);

    // a vertical track is centred in the column left of the text, which a new
    // format or range can move with the bounds kept
    if(m_valueColumn != column)
        addStateChange(StateChange_Background);
}

gweni::Rect Slider::getTrackBounds()
{
    return valueTextTrackBounds(getRenderBounds(), isHorizontal(), m_valueText != nullptr, m_valueColumn);
}

Rect Slider::valueTextTrackBounds(Rect bounds, bool horizontal, bool hasText, int column)
{
    if(hasText && !horizontal)
        bounds.w=std::max(0, bounds.w-ValueTextGap-column);
    return bounds;
}

Rect Slider::valueTextBounds(int width, int height, int trackWidth, bool horizontal, const Size &size)
{
    return Rect(horizontal?(width-size.width)/2:trackWidth+ValueTextGap,
        (height-size.height)/2, size.width, size.height);
}

void Slider::placeValueText()
{
    if(m_valueText)
        placeChild(m_valueText, valueTextBounds(getWidth(), getHeight(), getTrackBounds().w,
            isHorizontal(), m_valueText->getPreferredSize()));
    placeEditBox();
}

void Slider::placeEditBox()
{
    if(m_editBox)
    {
        const int height=isHorizontal()?getHeight():std::min(getHeight(), 24);
        placeChild(m_editBox, 0, (getHeight()-height)/2, getWidth(), height);
    }
}

bool Slider::typedEntryPress(bool down)
{
    if(isDisabled() || m_editing)
        return true;
    // read-only, a Ctrl+click opens no typed entry (and the press no drag)
    if(down && input::isControlDown() && !m_edits.isReadOnly())
    {
        beginEdit();
        return true;
    }
    return false;
}

void Slider::onMouseDoubleClickLeft(int, int)
{
    beginEdit();
}

void Slider::beginEdit()
{
    if(m_editing || isDisabled() || m_edits.isReadOnly())
        return;
    if(m_sliderBar->isDepressed())
    {
        m_sliderBar->cancelDrag();
        m_edits.commit();
    }
    if(!m_editBox)
    {
        m_editBox=newChild<internal::DragNumberTextBox>();
        m_editBox->setOwner(this);
        m_editBox->setPlacement(Placement::Owner);
        m_editBox->onLostFocusCaller.add(this, &Slider::onEditLostFocus);
        invalidate();
    }
    m_editing=true;
    // Full precision, without the display format's units or rounding; a
    // mixed slider's entry starts empty.
    m_editStartText=m_edits.isMixed()?String():ValueEditor::numberText(getFloatValue());
    m_editBox->setText(m_editStartText, false);
    m_editBox->getUndoStack().clear();
    m_editBox->bringToFrontKeepingLayout();
    m_editBox->setHidden(false);
    m_editBox->focus();
    m_editBox->onSelectAll(m_editBox);
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    m_edits.begin();
}

void Slider::commitEdit(bool refocus)
{
    endEdit(true, refocus?EditFocus::Field:EditFocus::Drop);
}

void Slider::cancelEdit(bool refocus)
{
    endEdit(false, refocus?EditFocus::Field:EditFocus::Drop);
}

void Slider::endEdit(bool commit, EditFocus after)
{
    if(!m_editing)
        return;
    m_editing=false;
    double typed=0;
    const bool apply=commit && m_editBox->getText() != m_editStartText
        && DragNumber::parseNumber(m_editBox->getText(), typed);
    m_editBox->setHidden(true);
    if(KeyboardFocus == m_editBox)
    {
        if(after == EditFocus::Field)
            focus();
        else if(after == EditFocus::Drop)
            m_editBox->unfocus();
    }
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    if(!commit)
    {
        m_edits.cancel();
        return;
    }
    const float before=m_number;
    const bool unmixed=apply && m_edits.isMixed();
    if(apply)
    {
        setFloatValue(float(typed));
        // a typed number gives a mixed slider its value
        m_edits.setMixed(false);
    }
    if(m_number != before || unmixed)
        m_edits.update();
    m_edits.commit();
}

void Slider::onEditLostFocus(event::Info)
{
    endEdit(true, EditFocus::Leave);
}

void Slider::setDefaultValue(float value)
{
    if(!std::isfinite(value) || (m_hasDefault && m_defaultValue == value))
        return;
    m_hasDefault=true;
    m_defaultValue=value;
    redraw();
}

void Slider::clearDefaultValue()
{
    if(!m_hasDefault)
        return;
    m_hasDefault=false;
    redraw();
}

// One conversion of a double, with the flags, width and precision snprintf
// takes for it; "%%" anywhere. Width and precision are kept to 2 digits so a
// format cannot ask for a string of any length.
bool Slider::validValueFormat(const String &format)
{
    const size_t size=format.size();
    int conversions=0;

    for(size_t i=0; i<size; ++i)
    {
        if(format[i] != '%')
            continue;

        ++i;

        if(i<size && format[i] == '%')
            continue;

        while(i<size && format[i] != '\0' && std::strchr("-+ #0", format[i]))
            ++i;

        int digits=0;

        while(i<size && format[i] >= '0' && format[i] <= '9')
        {
            ++i;
            ++digits;
        }

        if(digits > 2)
            return false;

        if(i<size && format[i] == '.')
        {
            ++i;
            digits=0;

            while(i<size && format[i] >= '0' && format[i] <= '9')
            {
                ++i;
                ++digits;
            }

            if(digits > 2)
                return false;
        }

        if(i >= size || format[i] == '\0' || !std::strchr("fFeEgGaA", format[i]))
            return false;

        ++conversions;
    }

    return conversions == 1;
}

String Slider::formatValue(const String &format, double value)
{
    if(!validValueFormat(format))
        return String();

    // validValueFormat() has checked it takes exactly one double
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif
    const int length=std::snprintf(nullptr, 0, format.c_str(), double(value));

    if(length <= 0)
        return String();

    String text(size_t(length)+1, '\0');

    std::snprintf(&text[0], text.size(), format.c_str(), double(value));
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
    text.resize(size_t(length));
    return text;
}

bool Slider::setValueFormat(const String &format)
{
    if(format == m_valueFormat)
        return true;

    if(!format.empty() && !validValueFormat(format))
    {
        std::cerr<<"gweni: Slider::setValueFormat: \""<<format<<"\" refused: it must hold one "
            "conversion of a double (%f, %e, %g or %a, with flags, a width and a precision)\n";
        return false;
    }

    m_valueFormat=format;

    if(format.empty())
    {
        // the track is a horizontal field only while there is a text
        if(m_valueText)
            addStateChange(StateChange_Background);
        delete m_valueText;
        m_valueText=nullptr;
        m_valueColumn=0;
        invalidate();
        return true;
    }

    if(!m_valueText)
    {
        // After the thumb, so it is numbered, and drawn, over it.
        m_valueText=newChild<internal::Text>();
        m_valueText->setPlacement(Placement::Owner);
        if(m_editBox)
            m_editBox->bringToFrontKeepingLayout();
        updateColors();
        addStateChange(StateChange_Background);
    }

    updateValueText();
    // the column (vertical) or the least height (horizontal) is the format's
    invalidate();
    return true;
}

String Slider::getValueText() const
{
    return m_valueText?m_valueText->getText():String();
}

// Text::setText marks the text, and lays it out again, only for a new string.
void Slider::updateValueText()
{
    if(!m_valueText)
        return;

    m_valueText->setText(m_edits.isMixed()?String(ValueEditor::MixedText)
        :formatValue(m_valueFormat, getFloatValue()));
}

float Slider::calculateValue()
{
    return 0;
}

void Slider::setFloatValue(float val, bool /*forceUpdate*/)
{
    applyFloatValue(val);
    redraw();
}

void Slider::applyFloatValue(float val)
{
    val=m_mapping.clampHard(val);
    float position=positionForValue(val);
    // Values beyond the soft range are real values, not positions to snap.
    if(val >= getMin() && val <= getMax())
    {
        if(m_clampToNotches && m_numNotches > 0)
        {
            position=internal::SliderMapping::snapPosition(position, m_numNotches);
            val=valueForPosition(position);
        }
        else if(getScale() == Scale::Linear)
            val=valueForPosition(position);
    }
    setMappedValue(val, position);
}

void Slider::setValueInternal(float val)
{
    if(m_clampToNotches)
        val=internal::SliderMapping::snapPosition(val, m_numNotches);
    else
        val=std::isnan(val)?0.0f:std::clamp(val, 0.0f, 1.0f);
    setMappedValue(valueForPosition(val), val);
}

void Slider::setMappedValue(float number, float position)
{
    const bool changed=m_number != number;
    m_value=position;
    m_number=number;
    if(changed)
    {
        updateValueText();
        onValueChanged.call(this);
    }

    updateBarFromValue();
}

float Slider::getFloatValue()
{
    return m_number;
}

void Slider::setRange(float fMin, float fMax)
{
    if(!m_mapping.setRange(fMin, fMax))
    {
        std::cerr<<"gweni: Slider::setRange: endpoints must be finite, positive for Log, "
            "and inside the hard range\n";
        return;
    }

    // Legacy setRange keeps the position, changing the represented number
    // without a change event. Explicit hard limits opt into keeping the real
    // number, which may now lie beyond the soft range.
    if(hasHardRange())
        m_value=positionForValue(m_number);
    else
        m_number=valueForPosition(m_value);
    updateBarFromValue();
    if(m_valueText)
    {
        updateValueText();
        invalidate();
    }
    redraw();
}

void Slider::setHardRange(float min, float max)
{
    if(!m_mapping.setHardRange(min, max))
    {
        std::cerr<<"gweni: Slider::setHardRange: finite endpoints must contain the soft range\n";
        return;
    }
    if(m_mapping.clampHard(m_number) != m_number)
        setFloatValue(m_number);
    if(m_valueText)
        invalidate();
}

void Slider::clearHardRange()
{
    if(!hasHardRange())
        return;
    m_mapping.clearHardRange();
    setFloatValue(getFloatValue());
    if(m_valueText)
        invalidate();
}

bool Slider::setScale(Scale scale)
{
    if(scale == getScale())
        return true;
    if(!m_mapping.setScale(scale))
        return false;
    setFloatValue(getFloatValue());
    return true;
}

void Slider::renderFocus(gweni::skin::Base *skin)
{
    if(gweni::KeyboardFocus != this)
        return;

    if(!isTabable())
        return;

//    skin->drawKeyboardHighlight(this, skin::Generate, getRenderBounds(), 0);
//    skin->drawControl(this);
    if(getStateChange() != StateChange_Nothing)
        m_skinControl->update(skin->getRenderer(), this);
}

}//namespace controls
}//namespace gweni

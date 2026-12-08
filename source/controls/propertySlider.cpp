/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/propertySlider.h>

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace controls
{

GWENI_CONTROL_CONSTRUCTOR(PropertySlider)
{
    setSize(300, 24);
    setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    m_slider=newChild<HorizontalSlider>();
    m_field=newChild<DragNumber>();
    m_slider->setPlacement(Placement::Owner);
    m_field->setPlacement(Placement::Owner);
    m_field->setRange(0, 1);
    m_slider->onValueChanged.add(this, &PropertySlider::onPartChanged);
    m_field->onValueChanged.add(this, &PropertySlider::onPartChanged);
    m_slider->asValueEditor()->onEdit.add(this, &PropertySlider::onPartEdit);
    m_field->asValueEditor()->onEdit.add(this, &PropertySlider::onPartEdit);
    m_edits.setFormatter([this]() { return ValueEditor::numberText(m_value); });
    m_edits.setParser([this](const String &text) {
        double value;
        if(!DragNumber::parseNumber(text, value))
            return false;
        const float before=m_value;

        setFloatValue(float(value));
        // setFloatValue() fires nothing; a paste is the user's change
        if(m_edits.isPasting() && m_value != before)
            onValueChanged.call(this);
        return true;
    });
    // its states are both parts': mixed but for the part whose edit unmixes
    // the row, which gives itself its value
    m_edits.setStateHandler([this](ValueEditor::State state) {
        if(state != ValueEditor::State::Mixed)
        {
            ValueEditor::setPartsState(this, state, m_edits.hasState(state));
            return;
        }
        for(Base *part : {static_cast<Base *>(m_slider), static_cast<Base *>(m_field)})
            if(part != m_unmixingPart)
                part->asValueEditor()->setMixed(m_edits.isMixed());
    });
}

void PropertySlider::synchronize()
{
    m_value=m_slider->getFloatValue();
    if(m_whole)
    {
        // the nearest whole value inside the hard limits, the thumb put on it
        const float low=std::ceil(getHardMin());
        const float high=std::floor(getHardMax());
        float whole=std::round(m_value);

        if(low <= high)
            whole=std::min(std::max(whole, low), high);
        if(whole != m_value)
        {
            m_slider->applyFloatValue(whole);
            m_value=m_slider->getFloatValue();
        }
    }
    m_field->setNumber(m_value, false);
}

void PropertySlider::setWhole(bool whole)
{
    if(m_whole == whole)
        return;
    m_whole=whole;
    const bool was=m_syncing;
    m_syncing=true;
    synchronize();
    m_syncing=was;
}

void PropertySlider::setFloatValue(float value)
{
    const bool was=m_syncing;
    m_syncing=true;
    m_slider->applyFloatValue(value);
    synchronize();
    m_syncing=was;
}

void PropertySlider::setRange(float min, float max)
{
    auto mapping=m_slider->m_mapping;
    if(!mapping.setRange(min, max))
        return;
    const bool was=m_syncing;
    m_syncing=true;
    m_slider->setRange(min, max);
    m_field->setRange(min, max);
    // A new composite preserves its number across a range change.
    m_slider->applyFloatValue(m_value);
    synchronize();
    m_syncing=was;
    invalidate();
}

void PropertySlider::setHardRange(float min, float max)
{
    auto mapping=m_slider->m_mapping;
    if(!mapping.setHardRange(min, max))
        return;
    const bool was=m_syncing;
    m_syncing=true;
    m_slider->setHardRange(min, max);
    m_field->setHardRange(min, max);
    synchronize();
    m_syncing=was;
    invalidate();
}

void PropertySlider::clearHardRange()
{
    const bool was=m_syncing;
    m_syncing=true;
    m_slider->clearHardRange();
    m_field->clearHardRange();
    synchronize();
    m_syncing=was;
    invalidate();
}

bool PropertySlider::setScale(Scale scale)
{
    const bool was=m_syncing;
    m_syncing=true;
    const bool accepted=m_slider->setScale(scale);
    if(accepted)
    {
        m_field->setScale(scale);
        synchronize();
    }
    m_syncing=was;
    return accepted;
}

bool PropertySlider::setFormat(const String &format)
{
    if(!format.empty() && !Slider::validValueFormat(format))
        return false;
    m_format=format.empty()?"%.3f":format;
    updateFormat();
    return true;
}

void PropertySlider::setUnits(const String &units)
{
    if(m_units == units)
        return;
    m_units=units;
    updateFormat();
}

void PropertySlider::updateFormat()
{
    String format=m_format;
    if(!m_units.empty())
    {
        format+=' ';
        for(char c : m_units)
        {
            format+=c;
            if(c == '%')
                format+='%';
        }
    }
    m_field->setFormat(format);
    invalidate();
}

void PropertySlider::onPartChanged(event::Info info)
{
    if(m_syncing)
        return;
    const float before=m_value;
    m_syncing=true;
    if(info.controlCaller == m_field)
        m_slider->applyFloatValue(float(m_field->getNumber()));
    synchronize();
    m_syncing=false;
    if(m_value != before)
        onValueChanged.call(this);
}

void PropertySlider::onPartEdit(event::Info info)
{
    const EditPhase phase=static_cast<EditPhase>(info.integer);

    // a user's edit of a part gives a mixed row its value
    if(phase == EditPhase::Begin)
    {
        m_editBeganMixed=m_edits.isMixed();
        if(m_editBeganMixed)
        {
            m_unmixingPart=info.controlCaller;
            m_edits.setMixed(false);
            m_unmixingPart=nullptr;
        }
    }

    m_edits.forward(info, info.controlCaller, (phase == EditPhase::Begin) && m_editBeganMixed);

    // an edit that left its part mixed (cancelled, or typed entry committed
    // untouched) makes the row mixed again
    if(phase == EditPhase::Cancel || phase == EditPhase::Commit)
    {
        const bool remix=m_editBeganMixed && info.controlCaller
            && info.controlCaller->asValueEditor()->isMixed();

        m_editBeganMixed=false;
        if(remix)
            m_edits.setMixed(true);
    }
}

void PropertySlider::setDisabled(bool active)
{
    ParentClass::setDisabled(active);
    m_slider->setDisabled(active);
    m_field->setDisabled(active);
}

void PropertySlider::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);
    if(dim != Dim::X)
        return;
    m_column=MinFieldWidth;
    for(float value : {getHardMin(), getHardMax()})
        m_column=std::max(m_column, measureText(m_field->getFont(), m_field->formatNumber(value)).x+8);
    const Padding &p=getPadding();
    m_preferredSize.width=preferredFromContent(MinTrackWidth+Gap+m_column+p.left+p.right, dim);
}

void PropertySlider::layout(skin::Base *skin)
{
    ParentClass::layout(skin);
    const Padding &p=getPadding();
    const int width=std::max(0, getWidth()-p.left-p.right);
    const int height=std::max(0, getHeight()-p.top-p.bottom);
    const int field=std::min(width, m_column);
    const int gap=std::min(Gap, width-field);
    const int track=width-field-gap;
    placeChild(m_slider, p.left, p.top, track, height);
    placeChild(m_field, p.left+track+gap, p.top, field, height);
}

}//namespace controls
}//namespace gweni

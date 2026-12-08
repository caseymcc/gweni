/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_propertyslider_h_
#define _gweni_controls_propertyslider_h_

#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/dragNumber.h>

namespace gweni
{
namespace controls
{

//! A slider and a numeric field editing one float. Mouse/key edits stay on
//! the soft track; typed values may reach the hard limits with a pinned
//! thumb. Both parts share the scale. The field alone shows the format and
//! units, so a drag writes only the thumb and changed field glyphs.
//! Setters fire no events. User changes fire onValueChanged and one onEdit
//! lifecycle on this row, with its Slider or DragNumber as info.control.
class GWENI_EXPORT PropertySlider: public Base
{
public:
    GWENI_CONTROL(PropertySlider, Base);

public:
    GWENI_DRAWS_NOTHING
    using Scale=SliderScale;

    static constexpr int Gap=6;
    static constexpr int MinTrackWidth=48;
    static constexpr int MinFieldWidth=80;

    void setFloatValue(float value);
    float getFloatValue() const { return m_value; }
    void setRange(float min, float max);
    float getMin() const { return m_slider->getMin(); }
    float getMax() const { return m_slider->getMax(); }
    void setHardRange(float min, float max);
    void clearHardRange();
    bool hasHardRange() const { return m_slider->hasHardRange(); }
    float getHardMin() const { return m_slider->getHardMin(); }
    float getHardMax() const { return m_slider->getHardMax(); }
    bool setScale(Scale scale);
    Scale getScale() const { return m_slider->getScale(); }
    //! One validated double conversion, as on DragNumber. Empty restores
    //! "%.3f". Units are literal text (including any '%' characters).
    bool setFormat(const String &format);
    const String &getFormat() const { return m_format; }
    void setUnits(const String &units);
    const String &getUnits() const { return m_units; }
    void setDefaultValue(float value) { m_slider->setDefaultValue(value); }
    void clearDefaultValue() { m_slider->clearDefaultValue(); }
    bool hasDefaultValue() const { return m_slider->hasDefaultValue(); }
    float getDefaultValue() const { return m_slider->getDefaultValue(); }

    //! Whether the value is whole (an int row's): every value the slider,
    //! the field or a paste gives is rounded to the nearest whole number
    //! inside the hard limits, and the thumb put there. Off by default.
    void setWhole(bool whole);
    bool isWhole() const { return m_whole; }

    HorizontalSlider *getSlider() const { return m_slider; }
    DragNumber *getField() const { return m_field; }
    ValueEditor *asValueEditor() override { return &m_edits; }
    void setDisabled(bool active) override;
    bool sizedByRequest(Dim dim) const override { return dim == Dim::Y; }
    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;

    event::Caller onValueChanged;

protected:
    void onPartChanged(event::Info info);
    void onPartEdit(event::Info info);
    void synchronize();
    void updateFormat();

    HorizontalSlider *m_slider=nullptr;
    DragNumber *m_field=nullptr;
    float m_value=0;
    bool m_syncing=false;
    bool m_whole=false;
    //! The part whose edit is unmixing the row (it clears its own mixed).
    Base *m_unmixingPart=nullptr;
    bool m_editBeganMixed=false;
    String m_format="%.3f";
    String m_units;
    int m_column=MinFieldWidth;
    ValueEditor m_edits{this};
};

}//namespace controls
}//namespace gweni
#endif

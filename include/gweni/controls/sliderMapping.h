/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_slidermapping_h_
#define _gweni_controls_slidermapping_h_

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace controls
{

enum class SliderScale { Linear, Log };

namespace internal
{

//! Headless value/position mapping. Positions and notches cover the soft
//! range; hard limits may contain values beyond either end of the track.
//! Without an explicit hard range, the soft range is also the hard range.
template<class Number, class Wide=double>
class SliderValueMapping
{
public:
    bool setRange(Number min, Number max)
    {
        if(!orderedRange(min, max) || (m_scale == SliderScale::Log && min <= 0)
            || (m_hasHardRange && (min < m_hardMin || max > m_hardMax)))
            return false;
        m_min=min;
        m_max=max;
        updateLogRange();
        return true;
    }

    bool setHardRange(Number min, Number max)
    {
        if(!orderedRange(min, max) || min > m_min || max < m_max)
            return false;
        m_hardMin=min;
        m_hardMax=max;
        m_hasHardRange=true;
        return true;
    }

    void clearHardRange() { m_hasHardRange=false; }
    bool hasHardRange() const { return m_hasHardRange; }
    Number min() const { return m_min; }
    Number max() const { return m_max; }
    Number hardMin() const { return m_hasHardRange?m_hardMin:m_min; }
    Number hardMax() const { return m_hasHardRange?m_hardMax:m_max; }

    //! Invalid changes leave the mapping untouched. A log track must have
    //! positive endpoints; an equal pair is a constant track in either scale.
    bool setScale(SliderScale scale)
    {
        if((scale != SliderScale::Linear && scale != SliderScale::Log)
            || (scale == SliderScale::Log && m_min <= 0))
            return false;
        m_scale=scale;
        updateLogRange();
        return true;
    }
    SliderScale scale() const { return m_scale; }

    Number clampSoft(Number value) const { return bounded(value, m_min, m_max); }
    Number clampHard(Number value) const { return bounded(value, hardMin(), hardMax()); }

    //! Out-of-soft values pin to an end without losing their real value.
    Number positionForValue(Number value) const
    {
        value=clampSoft(value);
        if(value <= m_min || m_min == m_max)
            return 0;
        if(value >= m_max)
            return 1;
        if(m_scale == SliderScale::Log)
            return Number((std::log(double(value))-m_logMin)/m_logSpan);
        const Number span=m_max-m_min;
        if(std::isfinite(span))
            return (value-m_min)/span;
        return Number((Wide(value)-m_min)/(Wide(m_max)-m_min));
    }

    //! Positions outside the track clamp to its ends. The linear arithmetic
    //! keeps Slider's existing float rounding (#466), with a wider fallback
    //! for a finite range whose span overflows its value type.
    Number valueForPosition(Number position) const
    {
        position=bounded(position, 0, 1);
        if(position <= 0 || m_min == m_max)
            return m_min;
        if(position >= 1)
            return m_max;
        if(m_scale == SliderScale::Log)
            return clampSoft(Number(std::exp(m_logMin+double(position)*m_logSpan)));
        const Number span=m_max-m_min;
        if(std::isfinite(span))
            return m_min+position*span;
        return Number(Wide(m_min)+Wide(position)*(Wide(m_max)-m_min));
    }

    //! Equally spaced positions: logarithmic notches are geometric values.
    static Number snapPosition(Number position, int notches)
    {
        position=bounded(position, 0, 1);
        if(notches > 0)
            position=std::floor(position*Number(notches)+0.5f)/Number(notches);
        return position;
    }

private:
    static bool orderedRange(Number &min, Number &max)
    {
        if(!std::isfinite(min) || !std::isfinite(max))
            return false;
        if(min > max)
            std::swap(min, max);
        return true;
    }

    static Number bounded(Number value, Number min, Number max)
    {
        return std::isnan(value)?min:std::clamp(value, min, max);
    }

    void updateLogRange()
    {
        if(m_min > 0)
        {
            m_logMin=std::log(double(m_min));
            m_logSpan=std::log(double(m_max))-m_logMin;
        }
    }

    Number m_min=0, m_max=1;
    Number m_hardMin=0, m_hardMax=1;
    bool m_hasHardRange=false;
    SliderScale m_scale=SliderScale::Linear;
    double m_logMin=0, m_logSpan=0;
};

//! Slider keeps its legacy float arithmetic; number fields retain doubles.
using SliderMapping=SliderValueMapping<float>;
using NumberMapping=SliderValueMapping<double, long double>;

}//namespace internal
}//namespace controls
}//namespace gweni
#endif

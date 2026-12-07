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
class SliderMapping
{
public:
    bool setRange(float min, float max)
    {
        if(!orderedRange(min, max) || (m_scale == SliderScale::Log && min <= 0)
            || (m_hasHardRange && (min < m_hardMin || max > m_hardMax)))
            return false;
        m_min=min;
        m_max=max;
        updateLogRange();
        return true;
    }

    bool setHardRange(float min, float max)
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
    float min() const { return m_min; }
    float max() const { return m_max; }
    float hardMin() const { return m_hasHardRange?m_hardMin:m_min; }
    float hardMax() const { return m_hasHardRange?m_hardMax:m_max; }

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

    float clampSoft(float value) const { return bounded(value, m_min, m_max); }
    float clampHard(float value) const { return bounded(value, hardMin(), hardMax()); }

    //! Out-of-soft values pin to an end without losing their real value.
    float positionForValue(float value) const
    {
        value=clampSoft(value);
        if(value <= m_min || m_min == m_max)
            return 0;
        if(value >= m_max)
            return 1;
        if(m_scale == SliderScale::Log)
            return float((std::log(double(value))-m_logMin)/m_logSpan);
        const float span=m_max-m_min;
        if(std::isfinite(span))
            return (value-m_min)/span;
        return float((double(value)-m_min)/(double(m_max)-m_min));
    }

    //! Positions outside the track clamp to its ends. The linear arithmetic
    //! keeps Slider's existing float rounding (#466), with a double fallback
    //! for a finite range whose span overflows float.
    float valueForPosition(float position) const
    {
        position=bounded(position, 0, 1);
        if(position <= 0 || m_min == m_max)
            return m_min;
        if(position >= 1)
            return m_max;
        if(m_scale == SliderScale::Log)
            return clampSoft(float(std::exp(m_logMin+double(position)*m_logSpan)));
        const float span=m_max-m_min;
        if(std::isfinite(span))
            return m_min+position*span;
        return float(double(m_min)+double(position)*(double(m_max)-m_min));
    }

    //! Equally spaced positions: logarithmic notches are geometric values.
    static float snapPosition(float position, int notches)
    {
        position=bounded(position, 0, 1);
        if(notches > 0)
            position=std::floor(position*float(notches)+0.5f)/float(notches);
        return position;
    }

private:
    static bool orderedRange(float &min, float &max)
    {
        if(!std::isfinite(min) || !std::isfinite(max))
            return false;
        if(min > max)
            std::swap(min, max);
        return true;
    }

    static float bounded(float value, float min, float max)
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

    float m_min=0, m_max=1;
    float m_hardMin=0, m_hardMax=1;
    bool m_hasHardRange=false;
    SliderScale m_scale=SliderScale::Linear;
    double m_logMin=0, m_logSpan=0;
};

}//namespace internal
}//namespace controls
}//namespace gweni
#endif

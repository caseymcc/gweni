/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 */
#ifndef _gweni_propertyslider_example_h_
#define _gweni_propertyslider_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls { class PropertySlider; }

class PropertySliderDemo: public controls::Base
{
public:
    GWENI_CONTROL(PropertySliderDemo, controls::Base);

public:
    GWENI_DRAWS_NOTHING
    controls::PropertySlider *m_linear=nullptr;
    controls::PropertySlider *m_log=nullptr;
    controls::PropertySlider *m_signed=nullptr;
    controls::PropertySlider *m_time=nullptr;
};
}
#endif

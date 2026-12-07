/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 */
#include "demo/propertySlider.h"
#include <gweni/controls/label.h>
#include <gweni/controls/propertySlider.h>

namespace gweni
{
GWENI_CONTROL_CONSTRUCTOR(PropertySliderDemo)
{
    setDock(DockPosition::Center);
    auto label=[this](int x, int y, const char *text) {
        auto *item=newChild<controls::Label>();
        item->setPos(x, y);
        item->setText(text);
    };
    label(20, 16, "Property sliders");
    label(20, 42, "Drag either part. Ctrl+click or double-click to type. Escape cancels.");
    label(20, 62, "Blue ticks mark defaults. Typed values can go beyond the track.");
    auto row=[&](int y, const char *caption, const char *detail) {
        label(20, y+6, caption);
        label(164, y+34, detail);
        auto *item=newChild<controls::PropertySlider>();
        item->setBounds(164, y, 450, 28);
        return item;
    };
    m_linear=row(100, "Linear", "Track 0 to 100; typing -100 to 200; default 50");
    m_linear->setRange(0, 100);
    m_linear->setHardRange(-100, 200);
    m_linear->setDefaultValue(50);
    m_linear->setFloatValue(25);
    m_linear->setFormat("%.0f");
    m_linear->setUnits("%");

    m_log=row(178, "Logarithmic", "Track 1 to 10,000; typing 0.1 to 20,000; default 1,000");
    m_log->setRange(1, 10000);
    m_log->setHardRange(0.1f, 20000);
    m_log->setScale(controls::SliderScale::Log);
    m_log->setDefaultValue(1000);
    m_log->setFloatValue(100);
    m_log->setFormat("%.0f");
    m_log->setUnits("Hz");

    m_signed=row(256, "Signed", "Track -1 to +1; typing -5 to +5; default 0");
    m_signed->setRange(-1, 1);
    m_signed->setHardRange(-5, 5);
    m_signed->setDefaultValue(0);
    m_signed->setFloatValue(-0.25f);
    m_signed->setFormat("%+.2f");

    m_time=row(334, "Beyond the track", "150 ms is above the track's 100 ms; typing stops at 200 ms");
    m_time->setRange(0, 100);
    m_time->setHardRange(-100, 200);
    m_time->setDefaultValue(50);
    m_time->setFloatValue(150);
    m_time->setFormat("%.0f");
    m_time->setUnits("ms");
}
}

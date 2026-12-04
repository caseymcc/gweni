/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include "myGauge.h"

#include <gweni/skins/textured/themeEntries.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <algorithm>
#include <string>

namespace acme
{

using namespace gweni;
namespace textured=gweni::skin::textured;
namespace tokyonight=gweni::skin::textured::tokyonight;

namespace
{

// the entries addSurface()/addTextColor() give back: their storage never moves
const tokyonight::Surface *g_frame=nullptr;
const tokyonight::Surface *g_fill=nullptr;
const Color *g_text=nullptr;

constexpr int Inset=2;
constexpr int LabelWidth=50;

}//namespace

const tokyonight::Surface &gaugeFrame() { return *g_frame; }
const tokyonight::Surface &gaugeFill() { return *g_fill; }
const Color &gaugeText() { return *g_text; }

void registerMyGauge()
{
    // flat and opaque (top == bottom), so a pixel inside each is its colour
    g_frame=&textured::addSurface("MyGaugeFrame",
        {Color(30, 60, 90), Color(30, 60, 90), Color(160, 170, 180), 0.0f, 1.0f});
    g_fill=&textured::addSurface("MyGaugeFill",
        {Color(220, 120, 40), Color(220, 120, 40), Color(220, 120, 40), 0.0f, 0.0f});
    g_text=&textured::addTextColor("MyGaugeText", Color(240, 240, 240));
    textured::registerRenderer<MyGaugeRenderer>();
}

GWENI_CONTROL_CONSTRUCTOR(MyGauge)
{
    m_label=newChild<controls::Label>();
    // docked at the right, LabelWidth wide: the fill's track is what is left
    m_label->setDock(DockPosition::Right);
    m_label->setWidth(LabelWidth-Inset);
    m_label->setMouseInputEnabled(false);
    m_label->setText("0%");
    updateColors();
}

void MyGauge::setValue(int value)
{
    value=std::clamp(value, 0, Steps);
    if(value == m_value)
        return;
    m_value=value;
    // the fill's width changed: the renderer draws it again
    addStateChange(controls::StateChange_Background);
    m_label->setText(std::to_string(m_value*100/Steps)+"%");
}

Rect MyGauge::fillRect() const
{
    const int track=std::max(0, getWidth()-2*Inset-LabelWidth);

    return Rect(Inset, Inset, track*m_value/Steps, std::max(0, getHeight()-2*Inset));
}

void MyGauge::onMouseClickLeft(int /*x*/, int /*y*/, bool down)
{
    if(down)
        setValue((m_value+1)%(Steps+1));
}

void MyGauge::updateColors()
{
    // the theme's colour, read again after a theme edit (ThemeEditor's
    // applyToCanvas() runs every control's updateColors())
    if(m_label && g_text)
        m_label->setTextColor(*g_text);
}

void MyGaugeRenderer::update(renderer::Base *renderer, controls::Base *control)
{
    const unsigned int changes=control->getStateChange();

    if(changes == controls::StateChange_Nothing)
        return;

    // only this renderer's own control: a class named MyGauge is no other
    MyGauge *gauge=gweni_cast<MyGauge>(control);

    if(!gauge)
        return;

    tokyonight::paintSurface(renderer, &m_primitives[0], gauge, gaugeFrame());

    // the renderer draws in the parent's coordinates, as getRenderBounds() is
    const Rect &bounds=gauge->getRenderBounds();
    Rect fill=gauge->fillRect();

    fill.x+=bounds.x;
    fill.y+=bounds.y;

    if(fill.w > 0)
    {
        tokyonight::paintSurface(renderer, &m_primitives[1], gauge, gaugeFill(), fill, 0, 0.0f, 1);
        if(changes&(controls::StateChange_Background|controls::StateChange_Created|controls::StateChange_Visibility))
            renderer->showPrimitive(gauge->visible()?4:0, m_primitives[1]);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}

}//namespace acme

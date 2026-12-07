/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/slider.h>
#include <gweni/controls/verticalSlider.h>

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace controls
{


GWENI_CONTROL_CONSTRUCTOR(VerticalSlider)
{
    m_sliderBar->setHorizontal(false);
}

float VerticalSlider::calculateValue()
{
    const int travel=getHeight()-m_sliderBar->getHeight();
    return travel > 0?1.f-static_cast<float>(m_sliderBar->getY())/travel:0.0f;
}

// Rounded, so a thumb the mouse put at y, read back as 1-y/travel, lands at y
// again (a truncating cast left it a unit short on some positions, #466). On
// the track column at x 0, a value text's column right of it, whatever the
// drag did across it (#727): the Dragger moves the thumb in both axes, and
// this runs in the same input event.
void VerticalSlider::updateBarFromValue()
{
    const int travel=std::max(0, getHeight()-m_sliderBar->getHeight());

    placeChildPos(m_sliderBar, 0, thumbOffset(travel, 1.f-m_value));
}

// The thumb jumps to the click, kept on the track: computed, like the value.
void VerticalSlider::onMouseClickLeft(int x, int y, bool down)
{
    if(typedEntryPress(down))
        return;
    // a release once Escape cancelled the drag (the thumb let go) moves
    // nothing, and a read-only slider takes no press on its track
    if((!down && !m_sliderBar->isDepressed()) || (down && asValueEditor()->isReadOnly()))
        return;

    const Point pos=m_sliderBar->restrictedPos(0,
        canvasPosToLocal(gweni::Point(x, y)).y - m_sliderBar->getHeight()  *0.5f);

    placeChildPos(m_sliderBar, pos.x, pos.y);
    m_sliderBar->onMouseClickLeft(x, y, down);
    onMoved(m_sliderBar);
}

void VerticalSlider::layout(skin::Base * /*skin*/)
{
    // the track's column: the whole width, less a value text's column
    placeChildSize(m_sliderBar, getTrackBounds().w, 15);
    // a resize moves the thumb's travel, so put it back at the value
    updateBarFromValue();
    placeValueText();
}

//void VerticalSlider::render(skin::Base *skin)
//{
////    skin->drawSlider(this, skin::Generate, false, m_clampToNotches?m_numNotches:0, m_sliderBar->getHeight());
//    skin->drawControl(this);
//}

}//namespace controls
}//namespace gweni

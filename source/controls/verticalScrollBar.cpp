/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/scrollBar.h>
#include <gweni/controls/verticalScrollBar.h>

namespace gweni
{
namespace controls
{

GWENI_CONTROL_CONSTRUCTOR(VerticalScrollBar)
{
    m_bar->setVertical();
    m_scrollButton[SCROLL_BUTTON_UP]->setDirectionUp();
    m_scrollButton[SCROLL_BUTTON_UP]->onPressCaller.add(this, &VerticalScrollBar::nudgeUp);
    m_scrollButton[SCROLL_BUTTON_DOWN]->setDirectionDown();
    m_scrollButton[SCROLL_BUTTON_DOWN]->onPressCaller.add(this, &VerticalScrollBar::nudgeDown);
    m_bar->onDragged.add(this, &VerticalScrollBar::onBarMoved);
}

void VerticalScrollBar::layout(skin::Base *skin)
{
    ParentClass::layout(skin);

    // Everything below sets up children this pass lays out next.
    PlacementScope placement;

    const int thickness=getButtonSize();
    // The track between the two buttons, which the thumb runs along.
    const int track=getHeight()-thickness*2;

    placeChild(m_scrollButton[SCROLL_BUTTON_UP], 0, 0, thickness, thickness);
    placeChild(m_scrollButton[SCROLL_BUTTON_DOWN], 0, getHeight()-thickness, thickness, thickness);

    // Its padding keeps a dragged thumb on the track.
    m_bar->setPadding(Padding(0, thickness, 0, thickness));

    // No content yet (0/0) shows it all: a NaN would reach placeChildSize's int.
    float barHeight=m_contentSize > 0 ? (m_viewableContentSize/m_contentSize)*track : track;

    if(barHeight < thickness/2)
        barHeight=thickness/2;

    placeChildSize(m_bar, thickness, barHeight);
    m_bar->setHidden(track <= barHeight);

    // Based on our last scroll amount, produce a position for the bar. Only
    // the thumb moves: setScrolledAmount() would invalidate this bar and its
    // ScrollControl, which is laying it out right now.
    if(!m_bar->isDepressed())
        placeBar();
}

void VerticalScrollBar::placeBar()
{
    const int newY=getButtonSize()
        + getScrolledAmount()*(getHeight() - m_bar->getHeight() - getButtonSize()*2);
    const Point pos=m_bar->restrictedPos(m_bar->getX(), newY);

    placeChildPos(m_bar, pos.x, pos.y);
}

void VerticalScrollBar::scrollToTop()
{
    setScrolledAmount(0, true);
}

void VerticalScrollBar::scrollToBottom()
{
    setScrolledAmount(1, true);
}

void VerticalScrollBar::nudgeUp(event::Info)
{
    if(!isDisabled())
        setScrolledAmount(getScrolledAmount()-getNudgeAmount(), true);
}

void VerticalScrollBar::nudgeDown(event::Info)
{
    if(!isDisabled())
        setScrolledAmount(getScrolledAmount()+getNudgeAmount(), true);
}

float VerticalScrollBar::getNudgeAmount()
{
    if(m_depressed)
        return m_viewableContentSize/m_contentSize;
    else
        return ParentClass::getNudgeAmount();
}

void VerticalScrollBar::onMouseClickLeft(int x, int y, bool down)
{
    if(down)
    {
        m_depressed=true;
        gweni::MouseFocus=this;
    }
    else
    {
        gweni::Point clickPos=canvasPosToLocal(gweni::Point(x, y));

        if(clickPos.y < m_bar->getY())
            nudgeUp(this);
        else if(clickPos.y > m_bar->getY()+m_bar->getHeight())
            nudgeDown(this);

        m_depressed=false;
        gweni::MouseFocus=nullptr;
    }
}

float VerticalScrollBar::calculateScrolledAmount()
{
    return static_cast<float>(m_bar->getY() - getButtonSize())
        / (getHeight() - m_bar->getHeight() - getButtonSize()*2);
}

bool VerticalScrollBar::setScrolledAmount(float amount, bool forceUpdate)
{
    amount=gweni::clamp(amount, 0.f, 1.f);

    if(!ParentClass::setScrolledAmount(amount, forceUpdate))
        return false;

    if(forceUpdate)
        placeBar();

    return true;
}

void VerticalScrollBar::onBarMoved(event::Info info)
{
    if(m_bar->isDepressed())
    {
        setScrolledAmount(calculateScrolledAmount(), false);
        ParentClass::onBarMoved(info);
    }
    else
    {
        invalidateParent();
    }
}

}//namespace controls
}//namespace gweni

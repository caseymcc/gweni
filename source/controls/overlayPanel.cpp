/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/overlayPanel.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/menu.h>

#include <cmath>

namespace gweni
{
namespace controls
{

GWENI_CONTROL_CONSTRUCTOR(OverlayPanel)
{
    setPlacement(Placement::Owner);
    setPadding(Padding(6, 6, 6, 6));
}

void OverlayPanel::setParent(Base *parent)
{
    Canvas *canvas=parent ? parent->getCanvas() : nullptr;
    ParentClass::setParent(canvas ? canvas : parent);
    if(canvas)
        canvas->addFloatingPanel(this);
}

void OverlayPanel::setAnchor(Corner corner, const Point &offset)
{
    m_anchorId.reset();
    m_atEdge=false;
    m_corner=corner;
    m_offset=offset;
    invalidate();
}

void OverlayPanel::setAnchor(OverlayEdge edge, const Point &offset)
{
    m_anchorId.reset();
    m_atEdge=true;
    m_edge=edge;
    m_offset=offset;
    invalidate();
}

void OverlayPanel::setAnchor(Base *anchor, PopupPlacement side, const Point &offset)
{
    if(anchor && anchor->getCanvas() != getCanvas())
        return;
    for(Base *ancestor=anchor; ancestor; ancestor=ancestor->getActualParent())
    {
        if(ancestor == this)
            return;
    }
    m_anchorId=anchor ? std::optional<size_t>(anchor->getControlId()) : std::nullopt;
    m_side=side;
    m_offset=offset;
    invalidate();
}

Base *OverlayPanel::getAnchor() const
{
    Base *anchor=m_anchorId ? Base::getControlById(*m_anchorId) : nullptr;
    return anchor && (anchor->getCanvas() == const_cast<OverlayPanel *>(this)->getCanvas())
        ? anchor : nullptr;
}

void OverlayPanel::setOffset(const Point &offset)
{
    if(m_offset.x == offset.x && m_offset.y == offset.y)
        return;
    m_offset=offset;
    invalidate();
}

void OverlayPanel::setPassThrough(bool passThrough)
{
    if(m_passThrough == passThrough)
        return;
    m_passThrough=passThrough;
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
}

Rect OverlayPanel::anchorRect() const
{
    Base *anchor=getAnchor();
    return anchor ? anchor->getCanvasBounds() : Rect();
}

void OverlayPanel::followAnchor()
{
    if(hidden())
        return;
    const Rect rect=anchorRect();
    if(m_placedWithAnchor != (getAnchor() != nullptr)
        || rect.x != m_placedFor.x || rect.y != m_placedFor.y
        || rect.w != m_placedFor.w || rect.h != m_placedFor.h)
        invalidate();
}

Point OverlayPanel::position(const Point &size, const Rect &area) const
{
    Point pos;
    if(getAnchor())
        pos=Popup::placement(anchorRect(), size, area, m_side);
    else if(m_atEdge)
    {
        pos=Point(area.x+(area.w-size.x)/2, area.y+(area.h-size.y)/2);
        switch(m_edge)
        {
        case OverlayEdge::Left: pos.x=area.x; break;
        case OverlayEdge::Right: pos.x=area.x+area.w-size.x; break;
        case OverlayEdge::Top: pos.y=area.y; break;
        case OverlayEdge::Bottom: pos.y=area.y+area.h-size.y; break;
        }
    }
    else
    {
        const bool right=m_corner == Corner::TopRight || m_corner == Corner::BottomRight;
        const bool bottom=m_corner == Corner::BottomLeft || m_corner == Corner::BottomRight;
        pos=Point(area.x+(right ? area.w-size.x : 0), area.y+(bottom ? area.h-size.y : 0));
    }
    pos.x+=m_offset.x;
    pos.y+=m_offset.y;
    return Menu::keepInside(pos, size, area);
}

void OverlayPanel::arrange(skin::Base *skin, Dim dim)
{
    Canvas *canvas=getCanvas();
    if(canvas && getParent() == canvas)
    {
        policyResize(getPreferredSize(), dim);
        const Point pos=position(Point(getWidth(), getHeight()),
            Rect(0, 0, canvas->getWidth(), canvas->getHeight()));
        if(dim == Dim::X)
            setArrangedBounds(pos.x, getY(), getWidth(), getHeight());
        else
        {
            setArrangedBounds(pos.x, pos.y, getWidth(), getHeight());
            m_placedFor=anchorRect();
            m_placedWithAnchor=getAnchor() != nullptr;
        }
    }
    ParentClass::arrange(skin, dim);
}

Base *OverlayPanel::getControlAt(int x, int y, bool onlyIfMouseEnabled)
{
    if(!m_passThrough)
        return ParentClass::getControlAt(x, y, onlyIfMouseEnabled);
    if(hidden() || x < 0 || y < 0 || x >= getWidth() || y >= getHeight())
        return nullptr;

    const PointF at=toChildSpace(PointF(float(x), float(y)));
    const int childX=int(std::floor(at.x)), childY=int(std::floor(at.y));
    const auto &children=getActualChildren();
    for(auto iter=children.rbegin(); iter != children.rend(); ++iter)
    {
        Base *child=*iter;
        const Rect &bounds=child->getBounds();
        if(child->hidden() || child->isAttached() || childX < bounds.x || childY < bounds.y
            || childX >= bounds.x+bounds.w || childY >= bounds.y+bounds.h)
            continue;
        if(const Rect *clip=getChildClipRect(child))
        {
            if(childX < clip->x || childY < clip->y
                || childX >= clip->x+clip->w || childY >= clip->y+clip->h)
                continue;
        }
        if(Base *hit=child->getControlAt(childX-bounds.x, childY-bounds.y, true))
            return hit;
    }
    return nullptr;
}

}//namespace controls
}//namespace gweni

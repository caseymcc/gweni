/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/overlayPanel.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/menu.h>
#include <gweni/anim.h>
#include <gweni/platforms/platform.h>

#include <cmath>

namespace gweni
{
namespace controls
{

namespace
{
class OverlayFade: public anim::Animation
{
public:
    void think() override { gweni_cast<OverlayPanel>(m_control)->fadeStep(); }
};

// Mouse-disabled structural parts (the content, title columns, etc.) do not
// add visits for a gap. Interactive children still use their own hit test.
Base *interactiveChildAt(Base *parent, int x, int y)
{
    const PointF at=parent->toChildSpace(PointF(float(x), float(y)));
    const int childX=int(std::floor(at.x)), childY=int(std::floor(at.y));
    const auto &children=parent->getActualChildren();
    for(auto iter=children.rbegin(); iter != children.rend(); ++iter)
    {
        Base *child=*iter;
        const Rect &bounds=child->getBounds();
        if(child->hidden() || child->isAttached() || childX < bounds.x || childY < bounds.y
            || childX >= bounds.x+bounds.w || childY >= bounds.y+bounds.h)
            continue;
        if(const Rect *clip=parent->getChildClipRect(child))
        {
            if(childX < clip->x || childY < clip->y
                || childX >= clip->x+clip->w || childY >= clip->y+clip->h)
                continue;
        }
        Base *hit=child->getMouseInputEnabled()
            ? child->getControlAt(childX-bounds.x, childY-bounds.y, true)
            : interactiveChildAt(child, childX-bounds.x, childY-bounds.y);
        if(hit)
            return hit;
    }
    return nullptr;
}
}

GWENI_CONTROL_CONSTRUCTOR(OverlayPanel)
{
    setPlacement(Placement::Owner);
    setPadding(Padding(6, 6, 6, 6));
    getContent()->setMouseInputEnabled(false);
}

void OverlayPanel::setParent(Base *parent)
{
    cancelHide();
    stopFade();
    Canvas *canvas=parent ? parent->getCanvas() : nullptr;
    ParentClass::setParent(canvas ? canvas : parent);
    if(canvas)
        canvas->addFloatingPanel(this);
    m_mouseOver=false;
    m_fadeLevel=1.0f;
    if(m_autoHide > 0.0)
    {
        applyFade();
        scheduleHide();
    }
}

void OverlayPanel::setAnchor(Corner corner, const Point &offset)
{
    m_anchorId.reset();
    m_inside=false;
    m_atEdge=false;
    m_corner=corner;
    m_offset=offset;
    invalidate();
}

void OverlayPanel::setAnchor(OverlayEdge edge, const Point &offset)
{
    m_anchorId.reset();
    m_inside=false;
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
    m_inside=false;
    m_side=side;
    m_offset=offset;
    invalidate();
}

void OverlayPanel::setAnchor(Base *anchor, Corner corner, const Point &offset)
{
    setAnchor(anchor, PopupPlacement::Below, offset);
    if(getAnchor() != anchor)
        return;
    m_atEdge=false;
    m_corner=corner;
    m_inside=true;
}

void OverlayPanel::setAnchor(Base *anchor, OverlayEdge edge, const Point &offset)
{
    setAnchor(anchor, PopupPlacement::Below, offset);
    if(getAnchor() != anchor)
        return;
    m_atEdge=true;
    m_edge=edge;
    m_inside=true;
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
    const bool anchored=getAnchor() != nullptr;
    // a corner or edge of the anchor's rect, or of the canvas
    const Rect box=(anchored && m_inside) ? anchorRect() : area;
    if(anchored && !m_inside)
        pos=Popup::placement(anchorRect(), size, area, m_side);
    else if(m_atEdge)
    {
        pos=Point(box.x+(box.w-size.x)/2, box.y+(box.h-size.y)/2);
        switch(m_edge)
        {
        case OverlayEdge::Left: pos.x=box.x; break;
        case OverlayEdge::Right: pos.x=box.x+box.w-size.x; break;
        case OverlayEdge::Top: pos.y=box.y; break;
        case OverlayEdge::Bottom: pos.y=box.y+box.h-size.y; break;
        }
    }
    else
    {
        const bool right=m_corner == Corner::TopRight || m_corner == Corner::BottomRight;
        const bool bottom=m_corner == Corner::BottomLeft || m_corner == Corner::BottomRight;
        pos=Point(box.x+(right ? box.w-size.x : 0), box.y+(bottom ? box.h-size.y : 0));
    }
    pos.x+=m_offset.x;
    pos.y+=m_offset.y;
    return Menu::keepInside(pos, size, area);
}

int OverlayPanel::headerHeight() const
{
    const Padding &padding=getPadding();
    const Margin &margin=getHeader()->getMargin();
    return padding.top+padding.bottom+(getHeader()->hidden() ? 0 :
        margin.top+getHeader()->getPreferredSize().height+margin.bottom);
}

int OverlayPanel::shownContentHeight() const
{
    if(m_sizeFlags.vertical != SizeFlag::Fixed)
        return ParentClass::shownContentHeight();
    return int(std::floor(std::max(0, requestedSize(Dim::Y)-headerHeight())*getReveal()+0.5f));
}

void OverlayPanel::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);
    if(dim == Dim::Y && (m_sizeFlags.vertical == SizeFlag::Fixed || !isExpanded()))
        m_preferredSize.height=headerHeight()+shownContentHeight();
}

void OverlayPanel::policyResize(const Size &preferred, Dim dim)
{
    if(dim == Dim::Y && (m_sizeFlags.vertical == SizeFlag::Fixed || !isExpanded()))
        setArrangedBounds(getX(), getY(), getWidth(), preferred.height);
    else
        ParentClass::policyResize(preferred, dim);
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

void OverlayPanel::setAutoHide(double seconds)
{
    seconds=std::isfinite(seconds) && seconds > 0.0 ? seconds : 0.0;
    if(seconds == m_autoHide)
        return;
    cancelHide();
    stopFade();
    if(m_autoHide == 0.0)
    {
        m_unfadedOwn=hasOwnOpacity();
        m_unfadedSurface=ownSurfaceOpacity();
        m_unfadedText=ownTextOpacity();
    }
    m_autoHide=seconds;
    m_fadeLevel=1.0f;
    applyFade();
    scheduleHide();
}

void OverlayPanel::setOpacity(float surface, float text)
{
    auto clamp=[](float level) { return std::isnan(level) ? 1.0f : std::clamp(level, 0.0f, 1.0f); };
    m_unfadedOwn=true;
    m_unfadedSurface=clamp(surface);
    m_unfadedText=clamp(text);
    applyFade();
}

void OverlayPanel::clearOpacity()
{
    m_unfadedOwn=false;
    applyFade();
}

void OverlayPanel::applyFade()
{
    if(!m_unfadedOwn && m_fadeLevel == 1.0f)
    {
        Base::clearOpacity();
        return;
    }
    Base *parent=getActualParent();
    const float surface=m_unfadedOwn ? m_unfadedSurface :
        (parent ? parent->effectiveSurfaceOpacity() : 1.0f);
    const float text=m_unfadedOwn ? m_unfadedText :
        (parent ? parent->effectiveTextOpacity() : 1.0f);
    Base::setOpacity(surface*m_fadeLevel, text*m_fadeLevel);
}

void OverlayPanel::cancelHide()
{
    if(Canvas *canvas=getCanvas())
        canvas->cancel(m_hideTimer);
    m_hideTimer=TimerHandle();
}

void OverlayPanel::scheduleHide()
{
    if(m_hideTimer || m_autoHide <= 0.0 || m_mouseOver || !visible())
        return;
    if(Canvas *canvas=getCanvas())
    {
        m_hideTimer=canvas->after(m_autoHide, [this]()
        {
            m_hideTimer=TimerHandle();
            if(visible() && !m_mouseOver)
                fadeTo(0.0f);
        }, this);
    }
}

void OverlayPanel::updateMouseOver(bool over)
{
    if(over == m_mouseOver)
        return;
    m_mouseOver=over;
    if(m_autoHide <= 0.0)
        return;
    if(over)
    {
        cancelHide();
        fadeTo(1.0f);
    }
    else
        scheduleHide();
}

void OverlayPanel::fadeTo(float level)
{
    if(m_fade && m_fadeTarget == level)
        return;
    stopFade();
    m_fadeTarget=level;
    if(m_fadeLevel == level)
        return;
#if GWENI_ANIMATE
    if(visible() && getCanvas())
    {
        m_fadeFrom=m_fadeLevel;
        m_fadeStart=platform::getTimeInSeconds();
        m_fadeLength=FadeSeconds*std::fabs(double(level-m_fadeFrom));
        m_fade=new OverlayFade();
        anim::add(this, m_fade);
        return;
    }
#endif
    m_fadeLevel=level;
    applyFade();
}

void OverlayPanel::fadeStep()
{
    const double now=platform::getTimeInSeconds();
    const double elapsed=now-m_fadeStart;
    if(!visible() || now >= m_fadeStart+m_fadeLength)
    {
        stopFade();
        m_fadeLevel=m_fadeTarget;
    }
    else
    {
        const double t=std::max(0.0, elapsed/m_fadeLength);
        const double eased=0.5-0.5*std::cos(3.14159265358979323846*t);
        m_fadeLevel=float(m_fadeFrom+(m_fadeTarget-m_fadeFrom)*eased);
    }
    applyFade();
}

void OverlayPanel::stopFade()
{
    if(m_fade)
    {
        anim::cancel(this, m_fade);
        m_fade=nullptr;
    }
}

void OverlayPanel::onVisibleChanged()
{
    ParentClass::onVisibleChanged();
    cancelHide();
    stopFade();
    m_fadeLevel=1.0f;
    if(m_autoHide > 0.0)
    {
        applyFade();
        scheduleHide();
    }
}

Base *OverlayPanel::getControlAt(int x, int y, bool onlyIfMouseEnabled)
{
    if(!m_passThrough)
        return ParentClass::getControlAt(x, y, onlyIfMouseEnabled);
    if(hidden() || x < 0 || y < 0 || x >= getWidth() || y >= getHeight())
        return nullptr;

    return interactiveChildAt(this, x, y);
}

}//namespace controls
}//namespace gweni

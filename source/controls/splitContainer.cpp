/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include <gweni/gweni.h>
#include <gweni/controls/splitContainer.h>
#include <gweni/controls/canvas.h>
#include <gweni/platforms/commonPlatform.h>
#include <gweni/inputHandler.h>

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace controls
{

int SplitState::room(int extent) const
{
    return std::max(0, extent-barSize);
}

int SplitState::wantedPosition(int extent) const
{
    const int r=room(extent);
    int pos;

    if(fixedPane == 0)
        pos=fixedSize;
    else if(fixedPane == 1)
        pos=r-fixedSize;
    else
        pos=static_cast<int>(std::lround(r*static_cast<double>(fraction)));
    return std::clamp(pos, 0, r);
}

namespace
{

//! \p pos kept to the maximums of \p state along a room \p r: inside
//! [r-max1, max0] while that is not empty, else the room shared in the
//! maximums' proportion.
int clampToMaximums(const SplitState &state, int pos, int r)
{
    const int max0=std::max(0, state.maximum[0]);
    const int max1=std::max(0, state.maximum[1]);
    const int lo=(max1 > 0)?std::max(0, r-max1):0;
    const int hi=(max0 > 0)?std::min(r, max0):r;

    if(lo <= hi)
        return std::clamp(pos, lo, hi);
    return std::clamp(static_cast<int>(std::lround(static_cast<double>(r)*max0/(max0+max1))), 0, r);
}

//! \p pos kept to the maximums and then the minimums of \p state along a
//! room \p r: inside [min0, r-min1] while that is not empty, else the room
//! shared in the minimums' proportion.
int clampToMinimums(const SplitState &state, int pos, int r)
{
    pos=clampToMaximums(state, pos, r);

    const int lo=std::max(0, state.minimum[0]);
    const int hiRoom=std::max(0, state.minimum[1]);
    const int hi=r-hiRoom;

    if(lo <= hi)
        return std::clamp(pos, lo, hi);

    const int total=lo+hiRoom;
    const int shared=total > 0 ?
        static_cast<int>(std::lround(static_cast<double>(r)*lo/total)) : r/2;

    return std::clamp(shared, 0, r);
}

}//namespace

int SplitState::position(int extent) const
{
    const int r=room(extent);

    if(collapsed == 0)
        return 0;
    if(collapsed == 1)
        return r;
    return clampToMinimums(*this, wantedPosition(extent), r);
}

SplitState::Geometry SplitState::geometry(int extent) const
{
    Geometry g;

    extent=std::max(0, extent);
    g.bar=std::min(std::max(0, barSize), extent);
    g.barPos=position(extent);
    g.first=g.barPos;
    g.secondPos=g.barPos+g.bar;
    g.second=std::max(0, extent-g.secondPos);
    return g;
}

void SplitState::setPosition(int pos, int extent)
{
    const int r=room(extent);

    collapsed=NoPane;
    pos=clampToMinimums(*this, std::clamp(pos, 0, r), r);

    if(fixedPane == 0)
        fixedSize=pos;
    else if(fixedPane == 1)
        fixedSize=r-pos;
    else if(r > 0)
        fraction=static_cast<float>(pos)/r;
}

bool SplitState::operator==(const SplitState &other) const
{
    return barSize == other.barSize && fraction == other.fraction &&
        fixedPane == other.fixedPane && fixedSize == other.fixedSize &&
        minimum[0] == other.minimum[0] && minimum[1] == other.minimum[1] &&
        maximum[0] == other.maximum[0] && maximum[1] == other.maximum[1] &&
        collapsed == other.collapsed;
}

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(SplitContainerBar)
{
    // a Tab stop, and a press focuses it, so Escape reaches it during the
    // drag and the arrows move it after
    setKeyboardInputEnabled(true);
    setTabable(true);
}

SplitContainer *SplitContainerBar::getContainer() const
{
    return gweni_cast<SplitContainer>(getParent());
}

void SplitContainerBar::onMouseClickLeft(int x, int y, bool down)
{
    SplitContainer *container=getContainer();

    if(down)
    {
        if(!container || isDisabled())
            return;

        if(!m_depressed)
        {
            m_depressed=true;
            gweni::MouseFocus=this;
            redraw();
        }

        const Point local=canvasPosToLocal(Point(x, y));

        container->beginDrag(container->isVertical() ? local.y : local.x);
        return;
    }

    releasePress();
    if(container)
        container->endDrag();
}

void SplitContainerBar::mousePressCancelled()
{
    ParentClass::mousePressCancelled();
    // Cancellation stops movement without a release event or an Escape's
    // rollback. The holder keeps capture for the physical up.
    if(SplitContainer *container=getContainer())
        container->m_dragging=false;
}

void SplitContainerBar::onMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/)
{
    SplitContainer *container=getContainer();

    if(!m_depressed || !container || !container->isDragging())
        return;

    container->dragTo(container->canvasPosToLocal(Point(x, y)));
}

void SplitContainerBar::onMouseDoubleClickLeft(int /*x*/, int /*y*/)
{
    SplitContainer *container=getContainer();

    if(container && !isDisabled())
        container->barDoubleClicked();
}

bool SplitContainerBar::onKeyEscape(bool down)
{
    SplitContainer *container=getContainer();

    if(!container || !container->isDragging())
        return false;
    if(down)
        container->cancelDrag();
    return true;
}

namespace
{

//! An arrow along \p container's split: moves the bar one step (a coarse one
//! with Shift) towards \p sign. An arrow across it is not taken.
bool arrowKey(SplitContainer *container, bool vertical, int sign, bool down)
{
    if(!container || container->isVertical() != vertical)
        return false;
    if(down && !container->isDisabled())
        container->keyMove(sign*(input::isShiftDown() ?
            SplitContainer::CoarseKeyStep : SplitContainer::KeyStep));
    return true;
}

}//namespace

bool SplitContainerBar::onKeyLeft(bool down)
{
    return arrowKey(getContainer(), false, -1, down);
}

bool SplitContainerBar::onKeyRight(bool down)
{
    return arrowKey(getContainer(), false, 1, down);
}

bool SplitContainerBar::onKeyUp(bool down)
{
    return arrowKey(getContainer(), true, -1, down);
}

bool SplitContainerBar::onKeyDown(bool down)
{
    return arrowKey(getContainer(), true, 1, down);
}

void SplitContainerBar::releasePress()
{
    if(gweni::MouseFocus == this)
        gweni::MouseFocus=nullptr;

    if(!m_depressed)
        return;

    m_depressed=false;
    redraw();
}

}//namespace internal

GWENI_CONTROL_CONSTRUCTOR(SplitContainer)
{
    // The bar and the panes are placed by layout() (Placement::Owner), in
    // this control's own coordinates, so the bar needs no restrictToParent.
    // The children go first pane, bar, second pane: Tab's order.
    m_panes[0]=newChild<controls::Base>("first");
    m_panes[0]->setPlacement(Placement::Owner);

    m_bar=newChild<internal::SplitContainerBar>("bar");
    m_bar->setPlacement(Placement::Owner);
    m_bar->restrictToParent(false);
    m_bar->setCursor(cursor::SizeWE);

    m_panes[1]=newChild<controls::Base>("second");
    m_panes[1]->setPlacement(Placement::Owner);
}

void SplitContainer::onChildRemoved(controls::Base *child)
{
    for(int i=0; i < 2; ++i)
    {
        if(m_panes[i] == child)
        {
            m_panes[i]=nullptr;
            m_ownPane[i]=false;
        }
    }
    ParentClass::onChildRemoved(child);
}

void SplitContainer::stateChanged()
{
    invalidate();
}

SplitterBar *SplitContainer::getBar() const
{
    return m_bar;
}

void SplitContainer::syncPaneVisibility()
{
    for(int i=0; i < 2; ++i)
    {
        if(m_panes[i])
            m_panes[i]->setHidden(m_state.collapsed == i);
    }
}

void SplitContainer::setCollapseOnDoubleClick(int pane)
{
    m_collapseOnDoubleClick=(pane == 0 || pane == 1) ? pane : SplitState::NoPane;
}

void SplitContainer::beginDrag(int hold)
{
    m_dragging=true;
    m_dragHold=hold;
    m_dragStart=m_state;
}

bool SplitContainer::moveBar(SplitState next)
{
    const int extent=splitExtent();

    // the bar's place is what it shows: a fraction worked out again for the
    // same place (the room holds few fractions exactly) is no change
    if(next.position(extent) == m_state.position(extent))
        return false;

    const bool collapseChanged=next.collapsed != m_state.collapsed;

    m_state=next;
    if(collapseChanged)
        syncPaneVisibility();
    stateChanged();
    return true;
}

void SplitContainer::dragTo(const Point &local)
{
    const int extent=splitExtent();
    const int pos=std::clamp((isVertical() ? local.y : local.x)-m_dragHold,
        0, m_state.room(extent));

    // At or beyond the bar's folded edge there is nothing to move. Clamp
    // before applying minimums, which would otherwise unfold the pane.
    if(pos == m_state.position(extent))
        return;

    SplitState next=m_state;

    next.setPosition(pos, extent);

    // back where the press found it: the split it had, exactly
    if(m_dragStart.collapsed == SplitState::NoPane && next.position(extent) == m_dragStart.position(extent))
        next=m_dragStart;

    // a drag from a collapsed pane gives it back
    moveBar(next);
}

void SplitContainer::keyMove(int delta)
{
    if(m_dragging)
        return;

    const int extent=splitExtent();
    const int pos=std::clamp(m_state.position(extent)+delta, 0, m_state.room(extent));

    // A step toward a folded pane's edge keeps it folded, even when its
    // minimum would put an unfolded bar somewhere else.
    if(pos == m_state.position(extent))
        return;

    SplitState next=m_state;

    next.setPosition(pos, extent);
    if(!moveBar(next))
        return;

    // the bar moved from under the resting mouse
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    onSplitChanged.call(this);
}

void SplitContainer::endDrag()
{
    if(!m_dragging)
        return;

    m_dragging=false;
    if(m_state != m_dragStart)
        onSplitChanged.call(this);
}

bool SplitContainer::cancelDrag()
{
    if(!m_dragging)
        return false;

    m_dragging=false;
    m_bar->releasePress();

    if(m_state != m_dragStart)
    {
        m_state=m_dragStart;
        syncPaneVisibility();
        stateChanged();
    }
    // The capture ended, and restoring the split may have moved the bar
    // away from the mouse. Re-hit-test after layout, without another move.
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    return true;
}

void SplitContainer::barDoubleClicked()
{
    const int pane=m_collapseOnDoubleClick;

    if(pane == SplitState::NoPane)
        return;

    // a drag the double-click's press may have begun is no drag
    cancelDrag();
    setCollapsed(pane, !isCollapsed(pane));

    // the bar moved from under the resting mouse
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    onSplitChanged.call(this);
}

void SplitContainer::setOrientation(Orientation orientation)
{
    if(m_orientation == orientation)
        return;

    m_orientation=orientation;
    m_bar->setCursor(isVertical() ? cursor::SizeNS : cursor::SizeWE);
    stateChanged();
}

controls::Base *SplitContainer::getPane(int i) const
{
    GWENI_ASSERT_MSG(i == 0 || i == 1, "SplitContainer::getPane out of range");
    return m_panes[i];
}

void SplitContainer::setPane(int i, controls::Base *control)
{
    GWENI_ASSERT_MSG(i == 0 || i == 1, "SplitContainer::setPane out of range");

    controls::Base *old=m_panes[i];

    if(old == control)
        return;

    if(old)
    {
        if(m_ownPane[i])
            old->delayedDelete();
        else
        {
            old->setPlacement(Placement::Parent);
            old->setHidden(false);
        }
    }

    m_panes[i]=control;
    m_ownPane[i]=false;

    if(control)
    {
        control->setDock(DockPosition::None);
        control->setPlacement(Placement::Owner);
        control->setParent(this);
        // before the bar or after it, in Tab's order
        control->bringNextToControl(m_bar, i == 1);
        control->setHidden(isCollapsed(i));
    }
    stateChanged();
}

void SplitContainer::setSplitFraction(float fraction)
{
    fraction=std::clamp(fraction, 0.0f, 1.0f);

    if(m_state.fixedPane == SplitState::NoPane && m_state.fraction == fraction)
        return;

    m_state.fixedPane=SplitState::NoPane;
    m_state.fraction=fraction;
    stateChanged();
}

void SplitContainer::setFixedSize(int pane, int units)
{
    if(pane != 0 && pane != 1)
    {
        if(m_state.fixedPane == SplitState::NoPane)
            return;

        m_state.fixedPane=SplitState::NoPane;
        stateChanged();
        return;
    }

    units=std::max(0, units);

    if(m_state.fixedPane == pane && m_state.fixedSize == units)
        return;

    m_state.fixedPane=pane;
    m_state.fixedSize=units;
    stateChanged();
}

void SplitContainer::setMinimumSize(int pane, int units)
{
    GWENI_ASSERT_MSG(pane == 0 || pane == 1, "SplitContainer::setMinimumSize out of range");

    units=std::max(0, units);

    if(m_state.minimum[pane] == units)
        return;

    m_state.minimum[pane]=units;
    stateChanged();
}

int SplitContainer::getMinimumSize(int pane) const
{
    GWENI_ASSERT_MSG(pane == 0 || pane == 1, "SplitContainer::getMinimumSize out of range");
    return m_state.minimum[pane];
}

void SplitContainer::setMaximumSize(int pane, int units)
{
    GWENI_ASSERT_MSG(pane == 0 || pane == 1, "SplitContainer::setMaximumSize out of range");

    units=std::max(0, units);

    if(m_state.maximum[pane] == units)
        return;

    m_state.maximum[pane]=units;
    stateChanged();
}

int SplitContainer::getMaximumSize(int pane) const
{
    GWENI_ASSERT_MSG(pane == 0 || pane == 1, "SplitContainer::getMaximumSize out of range");
    return m_state.maximum[pane];
}

void SplitContainer::setBarSize(int units)
{
    units=std::max(0, units);

    if(m_state.barSize == units)
        return;

    m_state.barSize=units;
    stateChanged();
}

void SplitContainer::setCollapsed(int pane, bool collapsed)
{
    GWENI_ASSERT_MSG(pane == 0 || pane == 1, "SplitContainer::setCollapsed out of range");

    const int next=collapsed ? pane : (m_state.collapsed == pane ? SplitState::NoPane : m_state.collapsed);

    if(next == m_state.collapsed)
        return;

    m_state.collapsed=next;
    syncPaneVisibility();
    stateChanged();
}

int SplitContainer::splitExtent() const
{
    return isVertical() ? getHeight() : getWidth();
}

int SplitContainer::getSplitPosition() const
{
    return m_state.position(splitExtent());
}

void SplitContainer::layout(skin::Base * /*skin*/)
{
    const SplitState::Geometry g=m_state.geometry(splitExtent());
    const int across=isVertical() ? getWidth() : getHeight();

    // A part placed along the split: (pos, size) on the split's axis, the
    // whole of the other.
    auto place=[&](controls::Base *control, int pos, int size)
    {
        if(!control)
            return;

        if(isVertical())
            placeChild(control, 0, pos, across, size);
        else
            placeChild(control, pos, 0, size, across);
    };

    place(m_panes[0], 0, g.first);
    place(m_bar, g.barPos, g.bar);
    place(m_panes[1], g.secondPos, g.second);
}

}//namespace controls
}//namespace gweni

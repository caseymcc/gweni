/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_overlayPanel_h_
#define _gweni_controls_overlayPanel_h_

#include <gweni/controls/popup.h>
#include <optional>

namespace gweni
{
namespace controls
{

//! The centre of a canvas edge.
enum class OverlayEdge { Left, Right, Top, Bottom };

//! A persistent floating panel on the canvas, above the app and below
//! popups, floating menus, modals, toasts, tools and the tooltip. Unlike
//! Canvas::addOverlay(), it cannot take input over a modal.
//!
//! Make it with canvas->newChild<OverlayPanel>(). Giving setParent() a
//! control on a canvas puts it on that canvas; the canvas owns it. It sizes
//! and places itself in arrange(), following its canvas corner (TopRight
//! by default), edge centre, or an app control using Popup::placement().
//! Offsets are signed canvas units, added to the position before keeping it
//! inside the canvas. An anchor deleted or taken off this canvas falls back
//! to the last canvas corner/edge setting. Anchors should be in the app or
//! an earlier floating panel, so layout reaches them before this panel.
//!
//! Base::setOpacity() applies to the panel and its contents. Pass-through
//! leaves only mouse-enabled children interactive; its background and gaps
//! take no input and add no hit-test visit.
class GWENI_EXPORT OverlayPanel: public Base
{
public:
    GWENI_CONTROL(OverlayPanel, Base);

public:
    void setParent(Base *parent) override;

    //! Chooses a canvas corner or edge centre, dropping the control anchor.
    void setAnchor(Corner corner, const Point &offset=Point(0, 0));
    void setAnchor(OverlayEdge edge, const Point &offset=Point(0, 0));
    //! Follows this control's drawn canvas rect; null drops the control
    //! anchor. A control on another canvas is ignored.
    void setAnchor(Base *anchor, PopupPlacement side=PopupPlacement::Below,
        const Point &offset=Point(0, 0));
    Base *getAnchor() const;
    void setOffset(const Point &offset);
    Point getOffset() const { return m_offset; }

    void setPassThrough(bool passThrough);
    bool isPassThrough() const { return m_passThrough; }
    Base *getControlAt(int x, int y, bool onlyIfMouseEnabled=true) override;
    void arrange(skin::Base *skin, Dim dim) override;

    //! Canvas: follows moves that ran no layout (e.g. a ZoomPanel pan).
    void followAnchor();

private:
    Rect anchorRect() const;
    Point position(const Point &size, const Rect &area) const;

    Corner m_corner=Corner::TopRight;
    OverlayEdge m_edge=OverlayEdge::Right;
    bool m_atEdge=false;
    bool m_passThrough=false;
    std::optional<size_t> m_anchorId;
    PopupPlacement m_side=PopupPlacement::Below;
    Point m_offset=Point(0, 0);
    Rect m_placedFor;
    bool m_placedWithAnchor=false;
};

}//namespace controls
}//namespace gweni
#endif

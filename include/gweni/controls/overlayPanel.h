/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_overlayPanel_h_
#define _gweni_controls_overlayPanel_h_

#include <gweni/controls/popup.h>
#include <gweni/controls/collapsiblePanel.h>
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
//! A CollapsiblePanel: setTitle(), getHeader(), getContent(), setExpanded()
//! and onExpandedChanged have its usual meaning. A fixed requested height
//! is the expanded height; collapsed, it takes only its header and padding.
//!
//! setOpacity() applies to the panel and its contents. Pass-through
//! leaves only mouse-enabled children interactive; its background and gaps
//! take no input and add no hit-test visit.
class GWENI_EXPORT OverlayPanel: public CollapsiblePanel
{
public:
    GWENI_CONTROL(OverlayPanel, CollapsiblePanel);

public:
    void setParent(Base *parent) override;

    //! Chooses a canvas corner or edge centre, dropping the control anchor.
    void setAnchor(Corner corner, const Point &offset=Point(0, 0));
    void setAnchor(OverlayEdge edge, const Point &offset=Point(0, 0));
    //! Follows this control's drawn canvas rect; null drops the control
    //! anchor. A control on another canvas is ignored.
    void setAnchor(Base *anchor, PopupPlacement side=PopupPlacement::Below,
        const Point &offset=Point(0, 0));
    //! Inside this control's drawn canvas rect, at its corner or edge
    //! centre (a panel over an app's viewport rather than the canvas's);
    //! still kept inside the canvas. Null drops the control anchor, keeping
    //! the corner or edge on the canvas.
    void setAnchor(Base *anchor, Corner corner, const Point &offset=Point(0, 0));
    void setAnchor(Base *anchor, OverlayEdge edge, const Point &offset=Point(0, 0));
    //! Whether the control anchor places it inside the control (a corner or
    //! an edge) rather than beside it (Popup's placement).
    bool isAnchoredInside() const { return m_inside; }
    Base *getAnchor() const;
    void setOffset(const Point &offset);
    Point getOffset() const { return m_offset; }

    void setPassThrough(bool passThrough);
    bool isPassThrough() const { return m_passThrough; }
    Base *getControlAt(int x, int y, bool onlyIfMouseEnabled=true) override;
    void calculateSize(skin::Base *skin, Dim dim) override;
    void policyResize(const Size &preferred, Dim dim) override;
    void arrange(skin::Base *skin, Dim dim) override;

    //! With no mouse in its bounds for seconds, fade to zero over
    //! FadeSeconds. The delay is one owned Canvas::after timer; only the
    //! fade runs an animation. Hovering its bounds (including pass-through
    //! gaps) fades it back to the opacity set by the app. At zero it still
    //! hit-tests. Zero, negative or non-finite seconds disable auto-hide and
    //! restore that opacity. Hiding or detaching cancels the work; showing
    //! starts a fresh delay. A descendant's own opacity still wins.
    void setAutoHide(double seconds);
    double getAutoHide() const { return m_autoHide; }
    static constexpr double FadeSeconds=0.2;
    bool isFading() const { return m_fade != nullptr; }
    float getFade() const { return m_fadeLevel; }

    //! The unfaded levels; while auto-hide is enabled the fade multiplies
    //! these. Disabling it restores these levels (or inherited opacity).
    void setOpacity(float level) { setOpacity(level, level); }
    void setOpacity(float surface, float text) override;
    void clearOpacity() override;
    void onVisibleChanged() override;

    //! Canvas: follows moves that ran no layout (e.g. a ZoomPanel pan).
    void followAnchor();
    //! Canvas: pointer in this panel's bounds after input or layout,
    //! independent of whether pass-through made its child the hit target.
    void updateMouseOver(bool over);
    //! Its active fade's step on the canvas clock.
    void fadeStep();

protected:
    int shownContentHeight() const override;
private:
    Rect anchorRect() const;
    Point position(const Point &size, const Rect &area) const;
    int headerHeight() const;
    void scheduleHide();
    void cancelHide();
    void fadeTo(float level);
    void stopFade();
    void applyFade();

    Corner m_corner=Corner::TopRight;
    OverlayEdge m_edge=OverlayEdge::Right;
    bool m_atEdge=false;
    bool m_inside=false;
    bool m_passThrough=false;
    std::optional<size_t> m_anchorId;
    PopupPlacement m_side=PopupPlacement::Below;
    Point m_offset=Point(0, 0);
    Rect m_placedFor;
    bool m_placedWithAnchor=false;
    double m_autoHide=0.0;
    bool m_mouseOver=false;
    TimerHandle m_hideTimer;
    anim::Animation *m_fade=nullptr;
    float m_fadeLevel=1.0f;
    float m_fadeFrom=1.0f;
    float m_fadeTarget=1.0f;
    double m_fadeStart=0.0;
    double m_fadeLength=0.0;
    bool m_unfadedOwn=false;
    float m_unfadedSurface=1.0f;
    float m_unfadedText=1.0f;
};

}//namespace controls
}//namespace gweni
#endif

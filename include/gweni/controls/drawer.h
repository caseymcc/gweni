/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_drawer_h_
#define _gweni_controls_drawer_h_

#include <gweni/controls/button.h>
#include <gweni/controls/overlayPanel.h>

#include <optional>

namespace gweni
{
namespace anim
{
class Animation;
}

namespace controls
{

class Drawer;

//! How an open Drawer takes its room (see Drawer::setMode()).
enum class DrawerMode { Push, Overlay };

namespace internal
{

//! A plain part of a Drawer's strip that takes no mouse: a click on it is
//! the strip's, or goes to the buttons it holds.
class GWENI_EXPORT DrawerStripPart: public Base
{
public:
    GWENI_CONTROL(DrawerStripPart, Base);

public:
    GWENI_DRAWS_NOTHING
};

//! A Drawer's strip: the band along its edge, setCollapsedSize() thick,
//! that stays when the drawer is closed. Its renderer draws the band and a
//! chevron (getChevronRect(), at the strip's start: its top on a Left or
//! Right edge, its left on a Top or Bottom one) pointing the way a toggle
//! moves the drawer. It holds the title (shown on a Top or Bottom edge, where
//! it fits) and the buttons Drawer::addStripButton() adds (an icon strip),
//! each taking its own click. A click elsewhere on it, or Space or Return on
//! their release while it has the keyboard focus (it is a Tab stop), is the
//! user's toggle. Disabled, it and its buttons take nothing.
class GWENI_EXPORT DrawerStrip: public Button
{
public:
    GWENI_CONTROL(DrawerStrip, Button);

public:
    //! The chevron's square at the strip's start, in units.
    static constexpr int ChevronColumn=24;
    //! Units between the title and the buttons, and between buttons.
    static constexpr int Gap=4;

    Drawer *getDrawer() const;
    Label *getTitleLabel() const { return m_title; }
    //! Where addStripButton() puts its buttons.
    Base *getItems() const { return m_items; }

    //! In the strip's own units.
    Rect getChevronRect() const;
    //! kind 1's direction: 0 down, 1 up, 2 left, 3 right.
    int getChevronDirection() const;

    //! Lays its parts out for the drawer's edge.
    void edgeChanged();

    void onPress(event::Info info) override;
    bool onKeySpace(bool down) override;
    bool onKeyReturn(bool down) override;
    void acceleratePressed() override;
    void setDisabled(bool disabled) override;
    void updateColors() override;
    //! Across its edge, the drawer's collapsed size.
    void calculateSize(skin::Base *skin, Dim dim) override;

private:
    DrawerStripPart *m_items=nullptr;
    Label *m_title=nullptr;
};

//! What a Drawer shows open: the Panel surface behind the app's controls,
//! which are its children. Its owner (the sheet) places it.
class GWENI_EXPORT DrawerContent: public Base
{
public:
    GWENI_CONTROL(DrawerContent, Base);
};

//! The part of a Drawer beside its strip that holds its content and clips
//! it. In Push mode it is the drawer's child, docked to fill what the strip
//! leaves. In Overlay mode it is a canvas child in the floating panel band
//! (Canvas::addFloatingPanel()), placed by its own arrange beside the
//! drawer's strip (following the drawer's getCanvasBounds()), the open size
//! less the collapsed one thick; the content slides inside it, and only the
//! content's rect takes the mouse: the rest of the sheet passes the input to
//! what is under it and counts no hit-test visit. It draws nothing.
class GWENI_EXPORT DrawerSheet: public Base
{
public:
    GWENI_CONTROL(DrawerSheet, Base);

public:
    GWENI_DRAWS_NOTHING

    //! Null once the drawer is gone.
    Drawer *getDrawer() const;
    DrawerContent *getContent() const { return m_content; }
    //! Whether it is on a canvas (Overlay mode) rather than in its drawer.
    bool isFloating() const;

    Base *getControlAt(int x, int y, bool onlyIfMouseEnabled=true) override;
    void arrange(skin::Base *skin, Dim dim) override;

    //! Canvas: the drawer moved without a layout of this sheet.
    void followDrawer();
    //! The content's place for the drawer's slide: a pure move.
    void placeContent();
    //! The content's position in the sheet at the drawer's slide.
    Point contentPos() const;

private:
    friend class gweni::controls::Drawer;
    size_t m_drawerId=0;
    DrawerContent *m_content=nullptr;
    Rect m_placedFor;
};

}//namespace internal

//! A panel on an edge of its parent (Left, Right, Top or Bottom) that opens
//! and closes: an editor's timeline, asset browser or debug tools.
//!
//! Closed, it is its strip (internal::DrawerStrip, setCollapsedSize() thick,
//! 0 for none): a header with a title on a Top or Bottom edge, an icon strip
//! (addStripButton()) on a Left or Right one, with a chevron that toggles
//! it. Open, its content (getContent(): make its controls with
//! drawer->getContent()->newChild<T>(); the content is not the drawer's inner
//! panel, since in Overlay mode it is not under the drawer) shows beside the
//! strip, the whole drawer setOpenSize() thick.
//!
//! setMode(): Push (the default) docks the drawer to its edge in its
//! parent's layout at its open or collapsed size, so an open or a close lays
//! the content beside it out again, in one pass. Overlay keeps the drawer
//! docked at the strip's size and shows the content over its neighbours in
//! internal::DrawerSheet, a canvas child in the floating panel band (above
//! the app, below popups, menus, modals, toasts and the tooltip), sliding it
//! out from under the strip over SlideSeconds (eased, on the canvas clock):
//! each slide frame moves the content alone (Base::placeChildPos), laying
//! nothing out under it. A slide's animation runs only while it moves; with
//! setAnimated(false), when the drawer is not visible(), has not been laid
//! out yet or GWENI_ANIMATE is off, it jumps. Push mode does not slide.
//!
//! setOpen() fires nothing, and its current state marks nothing;
//! onOpenChanged fires once per toggle by the user: a click on the strip
//! (not on a strip button), Space or Return on the focused strip.
//!
//! The sheet is the drawer's: deleting the drawer deletes it, and hiding or
//! detaching the drawer hides it. setOpacity() reaches it too.
class GWENI_EXPORT Drawer: public Base
{
public:
    GWENI_CONTROL(Drawer, Base);
    ~Drawer() override;

public:
    //! The strip and the content draw; the drawer draws nothing of its own.
    GWENI_DRAWS_NOTHING

    //! A slide's length, in seconds.
    static constexpr double SlideSeconds=0.2;

    void setEdge(OverlayEdge edge);
    OverlayEdge getEdge() const { return m_edge; }

    void setMode(DrawerMode mode);
    DrawerMode getMode() const { return m_mode; }

    //! Opens or closes it (sliding, in Overlay mode). Fires nothing.
    void setOpen(bool open);
    bool isOpen() const { return m_open; }
    //! The user's toggle: setOpen(!isOpen()), then onOpenChanged.
    void toggleByUser();

    //! Its thickness open, strip included, in units (240 by default).
    void setOpenSize(int size);
    int getOpenSize() const { return m_openSize; }
    //! Its strip's thickness, in units (24 by default); 0 hides the strip.
    void setCollapsedSize(int size);
    int getCollapsedSize() const { return m_collapsedSize; }
    //! The content's thickness: the open size less the strip's.
    int getContentSize() const;

    //! The strip's title (shown on a Top or Bottom edge).
    void setTitle(const String &title);
    const String &getTitle() const;
    //! A Button in the strip after the ones before it: its text, or with an
    //! image name its image (the text then its tooltip). Its click is its
    //! own and toggles nothing.
    Button *addStripButton(const String &text, const String &image=String());

    internal::DrawerStrip *getStrip() const { return m_strip; }
    internal::DrawerSheet *getSheet() const { return m_sheet; }
    internal::DrawerContent *getContent() const;

    void setAnimated(bool animated);
    bool isAnimated() const { return m_animated; }
    //! How far the content is out: 0 closed, 1 open (Overlay mode).
    float getSlide() const { return m_slide; }
    bool isSliding() const { return m_slider != nullptr; }
    //! The slide's step, from its animation.
    void slideStep();

    void setParent(Base *parent) override;
    //! The floating sheet's too: it is not the drawer's child.
    void setSkin(skin::Base *skin, bool doChildren=true) override;
    void setDisabled(bool disabled) override;
    void setOpacity(float level) { setOpacity(level, level); }
    void setOpacity(float surface, float text) override;
    void clearOpacity() override;
    void onVisibleChanged() override;

    //! Its edge's thickness: the open or the collapsed size.
    void calculateSize(skin::Base *skin, Dim dim) override;
    void arrange(skin::Base *skin, Dim dim) override;

    //! Fired once per toggle by the user (not by setOpen()), after the
    //! state changed.
    gweni::event::Caller onOpenChanged;

private:
    friend class internal::DrawerSheet;
    //! The sheet where the mode, the canvas and the state put it.
    void syncSheet();
    //! Toward the state's end: a slide, or a jump.
    void moveSlide();
    void placeSlide(float slide);
    void stopSlide();
    bool horizontal() const { return m_edge == OverlayEdge::Left || m_edge == OverlayEdge::Right; }

    internal::DrawerStrip *m_strip=nullptr;
    internal::DrawerSheet *m_sheet=nullptr;
    size_t m_sheetId=0;
    OverlayEdge m_edge=OverlayEdge::Left;
    DrawerMode m_mode=DrawerMode::Push;
    bool m_open=false;
    bool m_animated=true;
    bool m_laidOut=false;
    int m_openSize=240;
    int m_collapsedSize=24;
    float m_slide=0.0f;
    float m_slideFrom=0.0f;
    double m_slideStart=0.0;
    double m_slideLength=0.0;
    anim::Animation *m_slider=nullptr;
};

}//namespace controls
}//namespace gweni
#endif

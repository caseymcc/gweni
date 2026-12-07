/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/drawer.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/label.h>
#include <gweni/anim.h>
#include <gweni/gweni.h>
#include <gweni/platforms/platform.h>
#include <gweni/skin.h>

#include <algorithm>
#include <cmath>

namespace gweni
{
namespace controls
{

namespace
{
//! A drawer's slide: one step a frame while it moves.
class DrawerSlide: public anim::Animation
{
public:
    void think() override { gweni_cast<Drawer>(m_control)->slideStep(); }
};

DockPosition dockFor(OverlayEdge edge)
{
    switch(edge)
    {
    case OverlayEdge::Left: return DockPosition::Left;
    case OverlayEdge::Right: return DockPosition::Right;
    case OverlayEdge::Top: return DockPosition::Top;
    case OverlayEdge::Bottom: return DockPosition::Bottom;
    }
    return DockPosition::Left;
}
}//namespace

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(DrawerStripPart)
{
    setMouseInputEnabled(false);
}

// The app's own disabled flag kept apart from the strip's, as a
// CollapsiblePanel's header actions do.
class DrawerStripButton: public Button
{
public:
    GWENI_CONTROL_INLINE(DrawerStripButton, Button) {}

    bool isDisabled() override
    {
        Base *items=getActualParent();
        auto *strip=items?gweni_cast<DrawerStrip>(items->getActualParent()):nullptr;

        return ParentClass::isDisabled() || (strip && strip->isDisabled());
    }
};

// A band along the drawer's edge, no request of its own: its thickness is
// the drawer's collapsed size (the strip is docked to the edge, its width or
// height its preferred one), its length the drawer's.
GWENI_CONTROL_CONSTRUCTOR(DrawerStrip)
{
    setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    setSize(0, 0);
    m_text->hide();
    setKeyboardInputEnabled(true);
    setTabable(true);
    setCursor(cursor::Finger);

    m_items=newChild<DrawerStripPart>();
    m_items->setDock(DockPosition::Center);
    m_title=m_items->newChild<Label>();
    m_title->setDock(DockPosition::Left);
    m_title->setAlignment(Alignment::CenterV|Alignment::Left);
}

Drawer *DrawerStrip::getDrawer() const
{
    return gweni_cast<Drawer>(getParent());
}

// The chevron's square at the strip's start, the title after it on a
// horizontal strip; on a vertical one the buttons stack under the chevron
// and the title is hidden (it would not fit across the strip).
void DrawerStrip::edgeChanged()
{
    Drawer *drawer=getDrawer();
    const OverlayEdge edge=drawer?drawer->getEdge():OverlayEdge::Left;
    const bool vertical=(edge == OverlayEdge::Left) || (edge == OverlayEdge::Right);

    setPadding(vertical?Padding(0, ChevronColumn, 0, 0):Padding(ChevronColumn, 0, Gap, 0));
    m_title->setHidden(vertical);
    for(Base *child : m_items->getChildren())
    {
        if(child == m_title)
            continue;
        child->setDock(vertical?DockPosition::Top:DockPosition::Left);
        child->setMargin(vertical?Margin(0, Gap, 0, 0):Margin(Gap, 0, 0, 0));
    }
    redraw();
}

Rect DrawerStrip::getChevronRect() const
{
    const Rect &bounds=getBounds();
    Drawer *drawer=getDrawer();
    const OverlayEdge edge=drawer?drawer->getEdge():OverlayEdge::Left;
    const bool vertical=(edge == OverlayEdge::Left) || (edge == OverlayEdge::Right);
    const int column=std::min(ChevronColumn, vertical?bounds.w:bounds.h);
    const int size=column*4/10;

    if(vertical)
        return Rect((bounds.w-size)/2, (column-size)/2, size, size);
    return Rect((column-size)/2, (bounds.h-size)/2, size, size);
}

// Toward where a toggle moves the drawer: closed, away from its edge.
int DrawerStrip::getChevronDirection() const
{
    Drawer *drawer=getDrawer();
    const bool open=drawer && drawer->isOpen();

    switch(drawer?drawer->getEdge():OverlayEdge::Left)
    {
    case OverlayEdge::Left: return open?2:3;
    case OverlayEdge::Right: return open?3:2;
    case OverlayEdge::Top: return open?1:0;
    case OverlayEdge::Bottom: return open?0:1;
    }
    return 3;
}

void DrawerStrip::onPress(event::Info info)
{
    if(isDisabled())
        return;

    ParentClass::onPress(info);
    if(Drawer *drawer=getDrawer())
        drawer->toggleByUser();
}

// On the release, as a CollapsiblePanel's header: a held key repeats its
// press.
bool DrawerStrip::onKeySpace(bool down)
{
    if(!down && !isDisabled())
        onPress(event::Info(this));

    return true;
}

bool DrawerStrip::onKeyReturn(bool down)
{
    return onKeySpace(down);
}

void DrawerStrip::acceleratePressed()
{
    if(!isDisabled())
        ParentClass::acceleratePressed();
}

void DrawerStrip::setDisabled(bool disabled)
{
    if(disabled == isDisabled())
        return;

    ParentClass::setDisabled(disabled);
    setCursor(disabled?cursor::Normal:cursor::Finger);
    setKeyboardInputEnabled(!disabled);
    setTabable(!disabled);
    if(disabled && (KeyboardFocus == this))
        unfocus();
    for(Base *child : m_items->getChildren())
        child->redraw();
}

void DrawerStrip::updateColors()
{
    const skin::Base *skin=getSkin();

    if(!skin)
        return;

    const auto &colors=skin->Colors.CollapsiblePanel;

    m_title->setTextColor(isDisabled()?colors.TitleDisabled:colors.Title);
}

void DrawerStrip::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    Drawer *drawer=getDrawer();

    if(!drawer)
        return;

    const bool vertical=(drawer->getEdge() == OverlayEdge::Left) || (drawer->getEdge() == OverlayEdge::Right);

    if(vertical && (dim == Dim::X))
        m_preferredSize.width=drawer->getCollapsedSize();
    else if(!vertical && (dim == Dim::Y))
        m_preferredSize.height=drawer->getCollapsedSize();
}

GWENI_CONTROL_CONSTRUCTOR(DrawerContent)
{
}

GWENI_CONTROL_CONSTRUCTOR(DrawerSheet)
{
    m_content=newChild<DrawerContent>();
    m_content->setPlacement(Placement::Owner);
    setDock(DockPosition::Center);
}

Drawer *DrawerSheet::getDrawer() const
{
    return gweni_cast<Drawer>(Base::getControlById(m_drawerId));
}

bool DrawerSheet::isFloating() const
{
    Canvas *canvas=const_cast<DrawerSheet *>(this)->getCanvas();

    return canvas && (getParent() == canvas);
}

Point DrawerSheet::contentPos() const
{
    Drawer *drawer=getDrawer();

    if(!drawer || !isFloating())
        return Point(0, 0);

    const int thickness=drawer->getContentSize();
    const int out=static_cast<int>(std::floor(thickness*(1.0f-drawer->getSlide())+0.5f));

    switch(drawer->getEdge())
    {
    case OverlayEdge::Left: return Point(-out, 0);
    case OverlayEdge::Right: return Point(out, 0);
    case OverlayEdge::Top: return Point(0, -out);
    case OverlayEdge::Bottom: return Point(0, out);
    }
    return Point(0, 0);
}

void DrawerSheet::placeContent()
{
    const Point pos=contentPos();

    if((pos.x != m_content->getX()) || (pos.y != m_content->getY()))
        placeChildPos(m_content, pos.x, pos.y);
}

void DrawerSheet::followDrawer()
{
    Drawer *drawer=getDrawer();

    if(hidden() || !drawer || !isFloating())
        return;
    // the drawer left this canvas with an ancestor: the sheet goes with it
    if(drawer->getCanvas() != getCanvas())
    {
        drawer->syncSheet();
        return;
    }

    const Rect rect=drawer->getCanvasBounds();

    if((rect.x != m_placedFor.x) || (rect.y != m_placedFor.y)
        || (rect.w != m_placedFor.w) || (rect.h != m_placedFor.h))
        invalidate();
}

// Floating, beside the drawer's strip on the canvas, the content's thickness
// across and the drawer's length along; in the drawer, where its dock put it.
// The content is its size either way, slid out by the drawer's slide.
void DrawerSheet::arrange(skin::Base *skin, Dim dim)
{
    Drawer *drawer=getDrawer();

    if(drawer && isFloating())
    {
        const Rect strip=drawer->getCanvasBounds();
        const int thickness=drawer->getContentSize();
        Rect rect;

        switch(drawer->getEdge())
        {
        case OverlayEdge::Left: rect=Rect(strip.x+strip.w, strip.y, thickness, strip.h); break;
        case OverlayEdge::Right: rect=Rect(strip.x-thickness, strip.y, thickness, strip.h); break;
        case OverlayEdge::Top: rect=Rect(strip.x, strip.y+strip.h, strip.w, thickness); break;
        case OverlayEdge::Bottom: rect=Rect(strip.x, strip.y-thickness, strip.w, thickness); break;
        }
        if(dim == Dim::X)
            setArrangedBounds(rect.x, getY(), rect.w, getHeight());
        else
        {
            setArrangedBounds(rect.x, rect.y, rect.w, rect.h);
            m_placedFor=strip;
        }
    }

    const Point pos=contentPos();

    if(dim == Dim::X)
        placeChild(m_content, pos.x, m_content->getY(), getWidth(), m_content->getHeight());
    else
        placeChild(m_content, m_content->getX(), pos.y, m_content->getWidth(), getHeight());

    ParentClass::arrange(skin, dim);
}

// Only the content as it is now takes the mouse: the part a slide has not
// reached yet passes the input through with no visit.
Base *DrawerSheet::getControlAt(int x, int y, bool onlyIfMouseEnabled)
{
    if(hidden() || (x < 0) || (y < 0) || (x >= getWidth()) || (y >= getHeight()))
        return nullptr;

    const Rect &content=m_content->getBounds();

    if(m_content->hidden() || (x < content.x) || (y < content.y)
        || (x >= content.x+content.w) || (y >= content.y+content.h))
        return nullptr;

    return ParentClass::getControlAt(x, y, onlyIfMouseEnabled);
}

}//namespace internal

// The strip docked to the edge, the sheet filling the rest. The content is
// not the drawer's inner panel: a floating sheet is not under the drawer, so
// the controls in it are the content's own children (getContent()).
GWENI_CONTROL_CONSTRUCTOR(Drawer)
{
    setDock(DockPosition::Left);

    m_strip=newChild<internal::DrawerStrip>();
    m_strip->setDock(DockPosition::Left);

    m_sheet=newChild<internal::DrawerSheet>();
    m_sheet->m_drawerId=getControlId();
    m_sheet->setHidden(true);
    m_sheetId=m_sheet->getControlId();

    m_strip->edgeChanged();
    syncSheet();
}

// A floating sheet is the drawer's, not the canvas's: it goes with the
// drawer, delayed (this may run from a click on the sheet's own content), or
// with the canvas when the canvas is going.
Drawer::~Drawer()
{
    stopSlide();

    Base *sheet=Base::getControlById(m_sheetId);

    if(!sheet || (sheet->getParent() == this))
        return;

    Canvas *canvas=sheet->getCanvas();

    if(canvas && canvas->releasingChildren())
        return;
    sheet->hide();
    sheet->delayedDelete();
}

internal::DrawerContent *Drawer::getContent() const
{
    return m_sheet->getContent();
}

void Drawer::setEdge(OverlayEdge edge)
{
    if(edge == m_edge)
        return;

    m_edge=edge;
    setDock(dockFor(edge));
    m_strip->setDock(dockFor(edge));
    m_strip->edgeChanged();
    invalidate();
    if(m_sheet->isFloating())
        m_sheet->invalidate();
}

void Drawer::setMode(DrawerMode mode)
{
    if(mode == m_mode)
        return;

    stopSlide();
    m_mode=mode;
    m_slide=m_open?1.0f:0.0f;
    syncSheet();
    invalidate();
}

void Drawer::setOpen(bool open)
{
    if(open == m_open)
        return;

    m_open=open;
    if(m_mode == DrawerMode::Push)
    {
        m_slide=m_open?1.0f:0.0f;
        syncSheet();
        // its thickness: the content beside it is laid out again
        invalidate();
    }
    else
        moveSlide();
    m_strip->redraw();
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
}

void Drawer::toggleByUser()
{
    setOpen(!m_open);
    onOpenChanged.call(this);
}

void Drawer::setOpenSize(int size)
{
    size=std::max(0, size);
    if(size == m_openSize)
        return;

    m_openSize=size;
    invalidate();
    if(m_sheet->isFloating())
        m_sheet->invalidate();
}

void Drawer::setCollapsedSize(int size)
{
    size=std::max(0, size);
    if(size == m_collapsedSize)
        return;

    m_collapsedSize=size;
    m_strip->setHidden(size == 0);
    m_strip->invalidate();
    invalidate();
    if(m_sheet->isFloating())
        m_sheet->invalidate();
}

int Drawer::getContentSize() const
{
    return std::max(0, m_openSize-(m_strip->hidden()?0:m_collapsedSize));
}

void Drawer::setTitle(const String &title)
{
    m_strip->getTitleLabel()->setText(title);
}

const String &Drawer::getTitle() const
{
    return m_strip->getTitleLabel()->getText();
}

Button *Drawer::addStripButton(const String &text, const String &image)
{
    Button *button=m_strip->getItems()->newChild<internal::DrawerStripButton>();

    button->setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    button->setSize(0, 0);
    if(image.empty())
    {
        button->setText(text);
        button->setTextPadding(Padding(4, 0, 4, 0));
    }
    else
    {
        button->setImage(image, true);
        button->setToolTipText(text);
    }
    m_strip->edgeChanged();
    return button;
}

void Drawer::setAnimated(bool animated)
{
    if(animated == m_animated)
        return;

    m_animated=animated;
    if(!m_animated && m_slider)
    {
        stopSlide();
        placeSlide(m_open?1.0f:0.0f);
        syncSheet();
    }
}

// A slide from where it is, as long as the part of the way left takes, or a
// jump when nothing would show it.
void Drawer::moveSlide()
{
    const float target=m_open?1.0f:0.0f;

#if GWENI_ANIMATE
    if(m_animated && visible() && m_laidOut && m_sheet->isFloating())
    {
        m_slideFrom=m_slide;
        m_slideStart=platform::getTimeInSeconds();
        m_slideLength=SlideSeconds*std::fabs(double(target-m_slideFrom));
        if(!m_slider)
        {
            m_slider=new DrawerSlide();
            anim::add(this, m_slider);
        }
        syncSheet();
        return;
    }
#endif
    stopSlide();
    placeSlide(target);
    syncSheet();
}

void Drawer::slideStep()
{
    const float target=m_open?1.0f:0.0f;
    const double elapsed=platform::getTimeInSeconds()-m_slideStart;

    if(!visible() || (elapsed >= m_slideLength) || (m_slideLength <= 0.0))
    {
        stopSlide();
        placeSlide(target);
        syncSheet();
        return;
    }

    const double t=std::max(0.0, elapsed/m_slideLength);
    const double eased=0.5-0.5*std::cos(3.14159265358979323846*t);

    placeSlide(static_cast<float>(m_slideFrom+(target-m_slideFrom)*eased));
}

// A pure move of the content: neither the sheet nor the content's subtree
// is laid out again, and only the content's subtree is drawn again.
void Drawer::placeSlide(float slide)
{
    m_slide=slide;
    if(m_sheet->isFloating() && !m_sheet->hidden())
        m_sheet->placeContent();
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
}

void Drawer::stopSlide()
{
    if(!m_slider)
        return;

    anim::cancel(this, m_slider);
    m_slider=nullptr;
}

void Drawer::syncSheet()
{
    // newChild() attaches a control before its constructor's body runs
    if(!m_sheet)
        return;

    Canvas *canvas=getCanvas();
    const bool floating=(m_mode == DrawerMode::Overlay) && canvas && (static_cast<Base *>(canvas) != this);

    if(floating && (m_sheet->getParent() != canvas))
    {
        m_sheet->setDock(DockPosition::None);
        m_sheet->setPlacement(Placement::Owner);
        m_sheet->setParent(canvas);
        canvas->addFloatingPanel(m_sheet);
        // a drawer made before it has its skin gives it in setSkin()
        if(m_skin)
            m_sheet->setSkin(m_skin, true);
    }
    else if(!floating && (m_sheet->getParent() != this))
    {
        m_sheet->setParent(this);
        m_sheet->setPlacement(Placement::Parent);
        m_sheet->setDock(DockPosition::Center);
    }

    if(floating)
    {
        // the drawer's levels, which a floating sheet does not inherit
        const float surface=effectiveSurfaceOpacity();
        const float text=effectiveTextOpacity();

        if((surface != m_sheet->effectiveSurfaceOpacity()) || (text != m_sheet->effectiveTextOpacity()))
            m_sheet->setOpacity(surface, text);
        m_sheet->setHidden(!visible() || (!m_open && !m_slider && (m_slide <= 0.0f)));
    }
    else
    {
        if(m_sheet->hasOwnOpacity())
            m_sheet->clearOpacity();
        m_sheet->setHidden(!m_open);
    }
}

void Drawer::setParent(Base *parent)
{
    stopSlide();
    m_slide=m_open?1.0f:0.0f;
    ParentClass::setParent(parent);
    syncSheet();
}

void Drawer::setSkin(skin::Base *skin, bool doChildren)
{
    ParentClass::setSkin(skin, doChildren);
    if(doChildren && skin && m_sheet && m_sheet->isFloating())
        m_sheet->setSkin(skin, true);
}

void Drawer::setDisabled(bool disabled)
{
    ParentClass::setDisabled(disabled);
    if(m_strip)
        m_strip->setDisabled(disabled);
}

void Drawer::setOpacity(float surface, float text)
{
    ParentClass::setOpacity(surface, text);
    if(m_sheet && m_sheet->isFloating())
        syncSheet();
}

void Drawer::clearOpacity()
{
    ParentClass::clearOpacity();
    if(m_sheet && m_sheet->isFloating())
        syncSheet();
}

void Drawer::onVisibleChanged()
{
    ParentClass::onVisibleChanged();
    if(!visible() && m_slider)
    {
        stopSlide();
        m_slide=m_open?1.0f:0.0f;
    }
    if(m_sheet && m_sheet->isFloating())
        syncSheet();
}

// Its thickness across its edge: open in Push mode, its strip's otherwise.
void Drawer::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(horizontal() != (dim == Dim::X))
        return;

    const int strip=m_strip->hidden()?0:m_collapsedSize;
    const int thickness=((m_mode == DrawerMode::Push) && m_open)?std::max(strip, m_openSize):strip;

    m_preferredSize.width=(dim == Dim::X)?preferredFromContent(thickness, dim):m_preferredSize.width;
    m_preferredSize.height=(dim == Dim::Y)?preferredFromContent(thickness, dim):m_preferredSize.height;
}

void Drawer::arrange(skin::Base *skin, Dim dim)
{
    ParentClass::arrange(skin, dim);
    if(dim == Dim::Y)
        m_laidOut=true;
}

}//namespace controls
}//namespace gweni

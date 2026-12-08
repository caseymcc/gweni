/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/collapsiblePanel.h>
#include <gweni/controls/accordion.h>
#include <gweni/controls/canvas.h>
#include <gweni/anim.h>
#include <gweni/gweni.h>
#include <gweni/platforms/platform.h>
#include <gweni/skin.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace gweni
{
namespace controls
{

namespace
{

//! A panel's reveal or fold: one step a frame while it moves.
class PanelReveal: public anim::Animation
{
public:
    void think() override
    {
        gweni_cast<CollapsiblePanel>(m_control)->revealStep();
    }
};

}//namespace

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanelHeaderPart)
{
    setMouseInputEnabled(false);
}

// Like a SegmentedButton, keep the app's own disabled flag independent of
// the container's: changing the header's state only repaints the actions.
class CollapsiblePanelHeaderAction: public Button
{
public:
    GWENI_CONTROL_INLINE(CollapsiblePanelHeaderAction, Button) {}

    bool isDisabled() override
    {
        Base *row=getActualParent();
        auto *header=row?gweni_cast<CollapsiblePanelHeader>(row->getActualParent()):nullptr;

        return ParentClass::isDisabled() || (header && header->isDisabled());
    }
};

// A band across the panel: the title column from the left, past the
// chevron's column; no request of its own (a Button asks for 100x20), so it
// is its parts' height (at least MinHeight) docked Top. The Button's own
// text is not used: the title is a Label of the title column, so the actions
// docked Right take their room beside it.
GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanelHeader)
{
    setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    setSize(0, 0);
    setPadding(Padding(ChevronColumn, 3, 4, 3));
    m_text->hide();
    setKeyboardInputEnabled(true);
    setTabable(true);
    setCursor(cursor::Finger);

    m_titles=newChild<CollapsiblePanelHeaderPart>();
    m_titles->setDock(DockPosition::Center);
    m_title=m_titles->newChild<Label>();
    m_title->setDock(DockPosition::Top);
}

CollapsiblePanel *CollapsiblePanelHeader::getPanel() const
{
    return gweni_cast<CollapsiblePanel>(getParent());
}

bool CollapsiblePanelHeader::isExpanded() const
{
    const CollapsiblePanel *panel=getPanel();

    return panel && panel->isExpanded();
}

void CollapsiblePanelHeader::setDescription(const String &text)
{
    if(text.empty())
    {
        if(m_description && !m_description->hidden())
        {
            m_description->setText(text);
            m_description->hide();
            redraw();
        }
        return;
    }

    if(!m_description)
    {
        m_description=m_titles->newChild<Label>();
        m_description->setDock(DockPosition::Top);
        updateColors();
    }
    m_description->setText(text);
    if(m_description->hidden())
    {
        m_description->show();
        // the title's line moves up, and the chevron with it
        redraw();
    }
}

const String &CollapsiblePanelHeader::getDescription() const
{
    static const String none;

    return m_description?m_description->getText():none;
}

Base *CollapsiblePanelHeader::actionRow()
{
    if(!m_actions)
    {
        m_actions=newChild<CollapsiblePanelHeaderPart>();
        m_actions->setDock(DockPosition::Right);
        m_actions->setMargin(Margin(Gap, 0, 0, 0));
    }
    return m_actions;
}

void CollapsiblePanelHeader::addActionControl(Base *control)
{
    control->setParent(actionRow());
    control->setDock(DockPosition::Left);
    if(m_actions->getChildren().front() != control)
        control->setMargin(Margin(Gap, 0, 0, 0));
}

Button *CollapsiblePanelHeader::addAction(const String &text, const String &image)
{
    // made in the row, so its first colours see the header's disabled state
    Button *action=actionRow()->newChild<CollapsiblePanelHeaderAction>();

    action->setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    action->setSize(0, 0);
    addActionControl(action);
    if(image.empty())
    {
        action->setText(text);
        action->setTextPadding(Padding(6, 0, 6, 0));
    }
    else
    {
        action->setImage(image, true);
        action->setToolTipText(text);
    }
    return action;
}

// Centred on the title's line, which is the header's height less its padding
// when there is no description.
Rect CollapsiblePanelHeader::getChevronRect() const
{
    const Rect &bounds=getBounds();
    const int column=std::min(ChevronColumn, bounds.w);
    int lineY=0;
    int lineH=bounds.h;

    if(m_description && !m_description->hidden())
    {
        lineY=m_titles->getY()+m_title->getY();
        lineH=m_title->getHeight();
    }

    const int size=std::min(column, MinHeight)*4/10;

    return Rect((column-size)/2, lineY+(lineH-size)/2, size, size);
}

void CollapsiblePanelHeader::onPress(event::Info info)
{
    if(isDisabled())
        return;

    // Button's onPressCaller, then the toggle
    ParentClass::onPress(info);
    if(CollapsiblePanel *panel=getPanel())
        panel->toggleByUser();
}

// On the release: a held key repeats its press, which would toggle it open
// and shut. The release goes to the control the press went to.
bool CollapsiblePanelHeader::onKeySpace(bool down)
{
    if(!down && !isDisabled())
        onPress(event::Info(this));

    return true;
}

bool CollapsiblePanelHeader::onKeyReturn(bool down)
{
    return onKeySpace(down);
}

void CollapsiblePanelHeader::acceleratePressed()
{
    if(!isDisabled())
        ParentClass::acceleratePressed();
}

void CollapsiblePanelHeader::setDisabled(bool disabled)
{
    if(disabled == isDisabled())
        return;

    ParentClass::setDisabled(disabled);
    setCursor(disabled?cursor::Normal:cursor::Finger);
    setKeyboardInputEnabled(!disabled);
    setTabable(!disabled);
    if(disabled && (KeyboardFocus == this))
        unfocus();
    if(m_actions)
    {
        for(Base *action : m_actions->getChildren())
            action->redraw();
    }
}

void CollapsiblePanelHeader::updateColors()
{
    const skin::Base *skin=getSkin();

    if(!skin)
        return;

    const auto &colors=skin->Colors.CollapsiblePanel;

    m_title->setTextColor(isDisabled()?colors.TitleDisabled:colors.Title);
    if(m_description)
        m_description->setTextColor(isDisabled()?colors.TitleDisabled:colors.Description);
}

// At least MinHeight: a title in a small font keeps the chevron's room.
void CollapsiblePanelHeader::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(dim == Dim::Y)
        m_preferredSize.height=std::max(m_preferredSize.height, MinHeight);
}

GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanelContent)
{
}

}//namespace internal

// The header first, then the content as the inner panel, so what is made on
// the panel goes under the header.
GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanel)
{
    setDock(DockPosition::Top);

    m_header=newChild<internal::CollapsiblePanelHeader>();
    m_header->setDock(DockPosition::Top);

    m_content=newChild<internal::CollapsiblePanelContent>();
    m_content->setPlacement(Placement::Owner);
    m_content->setPadding(Padding(internal::CollapsiblePanelHeader::ChevronColumn/2, 4, 0, 4));
    m_innerPanel=m_content;
}

void CollapsiblePanel::setTitle(const String &title)
{
    m_header->getTitleLabel()->setText(title);
}

const String &CollapsiblePanel::getTitle() const
{
    return m_header->getTitleLabel()->getText();
}

void CollapsiblePanel::setDescription(const String &text)
{
    m_header->setDescription(text);
}

const String &CollapsiblePanel::getDescription() const
{
    return m_header->getDescription();
}

Button *CollapsiblePanel::addHeaderAction(const String &text, const String &image)
{
    return m_header->addAction(text, image);
}

// The options first: setBuilder() builds at once on a shown page.
void CollapsiblePanel::setBuilder(LazyPage::Callback builder, LazyPage::Options options)
{
    m_content->setOptions(std::move(options));
    m_content->setBuilder(std::move(builder));
}

namespace
{
const char *const StoredExpanded="expanded";
const char *const StoredCollapsed="collapsed";
}//namespace

// A stored state wins over the current one; with none stored, the current
// one is written, so the key holds the state from now on.
void CollapsiblePanel::setStateKey(const String &key)
{
    m_stateKey.clear();
    if(key.empty())
        return;

    const std::optional<String> stored=platform::storageGet(key);

    if(stored && (*stored == StoredExpanded))
        setExpanded(true);
    else if(stored && (*stored == StoredCollapsed))
        setExpanded(false);
    else
        platform::storageSet(key, m_expanded?StoredExpanded:StoredCollapsed);
    m_stateKey=key;
}

// Hiding the content invalidates it, and so the panel and its ancestors: the
// pass measures the panel without it and moves the siblings below. Only the
// header's chevron is repainted. Animated, the content shows from the start
// of the move and is hidden at the end of a fold.
void CollapsiblePanel::setExpanded(bool expanded)
{
    if(expanded == m_expanded)
        return;

    m_expanded=expanded;
    moveReveal();
    // Showing or hiding content moves controls under a resting mouse. The
    // canvas takes the hover again once this frame's layout has placed them.
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    // an Accordion with single expand collapses the others
    if(m_expanded)
    {
        if(Accordion *accordion=gweni_cast<Accordion>(getParent()))
            accordion->panelExpanding(this, m_togglingByUser);
    }
    m_header->redraw();
    if(!m_stateKey.empty())
        platform::storageSet(m_stateKey, m_expanded?StoredExpanded:StoredCollapsed);
}

void CollapsiblePanel::setAnimated(bool animated)
{
    if(animated == m_animated)
        return;

    m_animated=animated;
    if(!m_animated && m_move)
    {
        stopMove();
        placeReveal(m_expanded?1.0f:0.0f);
        m_content->setHidden(!m_expanded);
    }
}

// A move from where the reveal is, as long as the part of the way left takes,
// or a jump when nothing would show it: not animated, not visible(), or not
// laid out yet (its first frame shows it where it ends).
void CollapsiblePanel::moveReveal()
{
    const float target=m_expanded?1.0f:0.0f;

#if GWENI_ANIMATE
    if(m_animated && visible() && m_laidOut && getCanvas())
    {
        m_content->setHidden(false);
        m_moveFrom=m_reveal;
        m_moveStart=platform::getTimeInSeconds();
        m_moveLength=RevealSeconds*std::fabs(double(target-m_moveFrom));
        if(!m_move)
        {
            m_move=new PanelReveal();
            anim::add(this, m_move);
        }
        return;
    }
#endif
    stopMove();
    placeReveal(target);
    m_content->setHidden(!m_expanded);
}

// Eased in and out (a half cosine), from m_moveFrom at m_moveStart to the
// state's end m_moveLength later. A panel not visible() ends where it goes.
void CollapsiblePanel::revealStep()
{
    const float target=m_expanded?1.0f:0.0f;
    const double elapsed=platform::getTimeInSeconds()-m_moveStart;

    if(!visible() || (elapsed >= m_moveLength) || (m_moveLength <= 0.0))
    {
        stopMove();
        placeReveal(target);
        m_content->setHidden(!m_expanded);
        return;
    }

    const double t=std::max(0.0, elapsed/m_moveLength);
    const double eased=0.5-0.5*std::cos(3.14159265358979323846*t);

    placeReveal(static_cast<float>(m_moveFrom+(target-m_moveFrom)*eased));
}

void CollapsiblePanel::stopMove()
{
    if(!m_move)
        return;

    anim::cancel(this, m_move);
    m_move=nullptr;
}

int CollapsiblePanel::shownContentHeight() const
{
    return static_cast<int>(std::floor(float(m_content->getPreferredSize().height)*m_reveal+0.5f));
}

// A step of less than a unit leaves the panel's height, and its layout, as
// they are; only the panel is invalidated, so its header and content, and
// what the siblings below hold, are not laid out again.
void CollapsiblePanel::placeReveal(float reveal)
{
    m_reveal=reveal;

    const int shown=shownContentHeight();

    if(shown == m_shownHeight)
        return;

    m_shownHeight=shown;
    invalidate();
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
}

// The content is Owner, measured for its own subtree but not counted: its
// width counts in full, its height as far as it shows.
void CollapsiblePanel::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(m_content->hidden())
        return;

    const Padding &padding=getPadding();

    if(dim == Dim::X)
    {
        const int width=m_content->getPreferredSize().width+padding.left+padding.right;

        m_preferredSize.width=std::max(m_preferredSize.width, preferredFromContent(width, Dim::X));
    }
    else
    {
        const Margin &margin=m_header->getMargin();

        m_shownHeight=shownContentHeight();
        m_preferredSize.height=preferredFromContent(padding.top+margin.top+m_header->getPreferredSize().height
            +margin.bottom+m_shownHeight+padding.bottom, Dim::Y);
    }
}

// Under the header at its full preferred height, past the panel's bottom
// while it is partly revealed (the panel clips it), so a move leaves its
// bounds, and its layout, as they are.
void CollapsiblePanel::arrange(skin::Base *skin, Dim dim)
{
    const Padding &padding=getPadding();

    if(!m_content->hidden())
    {
        if(dim == Dim::X)
            placeChild(m_content, padding.left, m_content->getY(),
                std::max(0, getWidth()-padding.left-padding.right), m_content->getHeight());
        else
        {
            const Margin &margin=m_header->getMargin();
            const int y=padding.top+margin.top+m_header->getPreferredSize().height+margin.bottom;

            placeChild(m_content, m_content->getX(), y, m_content->getWidth(),
                m_content->getPreferredSize().height);
        }
    }

    ParentClass::arrange(skin, dim);
    if(dim == Dim::Y)
        m_laidOut=true;
}

void CollapsiblePanel::toggleByUser()
{
    const bool outer=m_togglingByUser;

    m_togglingByUser=true;
    setExpanded(!m_expanded);
    m_togglingByUser=outer;
    onExpandedChanged.call(this);
}

void CollapsiblePanel::setDisabled(bool disabled)
{
    ParentClass::setDisabled(disabled);
    m_header->setDisabled(disabled);
}

}//namespace controls
}//namespace gweni

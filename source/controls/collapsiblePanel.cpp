/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/collapsiblePanel.h>
#include <gweni/gweni.h>
#include <gweni/platforms/platform.h>
#include <gweni/skin.h>

#include <algorithm>
#include <optional>

namespace gweni
{
namespace controls
{

namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanelHeaderPart)
{
    setMouseInputEnabled(false);
}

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

Button *CollapsiblePanelHeader::addAction(const String &text, const String &image)
{
    if(!m_actions)
    {
        m_actions=newChild<CollapsiblePanelHeaderPart>();
        m_actions->setDock(DockPosition::Right);
        m_actions->setMargin(Margin(Gap, 0, 0, 0));
    }

    Button *action=m_actions->newChild<Button>();

    action->setDock(DockPosition::Left);
    action->setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    action->setSize(0, 0);
    if(!m_actions->getChildren().empty() && (m_actions->getChildren().front() != action))
        action->setMargin(Margin(Gap, 0, 0, 0));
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
    action->setDisabled(isDisabled());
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
    ParentClass::setDisabled(disabled);
    setCursor(disabled?cursor::Normal:cursor::Finger);
    setKeyboardInputEnabled(!disabled);
    setTabable(!disabled);
    if(disabled && (KeyboardFocus == this))
        unfocus();
    if(m_actions)
    {
        for(Base *action : m_actions->getChildren())
            action->setDisabled(disabled);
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
    m_content->setDock(DockPosition::Top);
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
// header's chevron is repainted.
void CollapsiblePanel::setExpanded(bool expanded)
{
    if(expanded == m_expanded)
        return;

    m_expanded=expanded;
    m_content->setHidden(!expanded);
    m_header->redraw();
    if(!m_stateKey.empty())
        platform::storageSet(m_stateKey, m_expanded?StoredExpanded:StoredCollapsed);
}

void CollapsiblePanel::toggleByUser()
{
    setExpanded(!m_expanded);
    onExpandedChanged.call(this);
}

void CollapsiblePanel::setDisabled(bool disabled)
{
    ParentClass::setDisabled(disabled);
    m_header->setDisabled(disabled);
}

}//namespace controls
}//namespace gweni

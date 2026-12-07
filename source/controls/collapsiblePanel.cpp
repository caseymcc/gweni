/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/collapsiblePanel.h>
#include <gweni/gweni.h>
#include <gweni/skin.h>

#include <algorithm>

namespace gweni
{
namespace controls
{

namespace internal
{

// A band across the panel: the title from the left, past the chevron's
// column; no request of its own (a Button asks for 100x20), so it is its
// text's height (at least MinHeight) docked Top.
GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanelHeader)
{
    setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    setSize(0, 0);
    setTextPadding(Padding(ChevronColumn, 4, 6, 4));
    setTextAlignment(Alignment::Left|Alignment::CenterV);
    setKeyboardInputEnabled(true);
    setTabable(true);
    setCursor(cursor::Finger);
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
}

void CollapsiblePanelHeader::updateColors()
{
    const skin::Base *skin=getSkin();

    if(!skin)
        return;

    setTextColor(isDisabled()?skin->Colors.CollapsiblePanel.TitleDisabled:skin->Colors.CollapsiblePanel.Title);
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
    m_header->setText(title);
}

const String &CollapsiblePanel::getTitle() const
{
    return m_header->getText();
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

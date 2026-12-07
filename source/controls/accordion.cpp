/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/accordion.h>
#include <gweni/gweni.h>

namespace gweni
{
namespace controls
{

GWENI_CONTROL_CONSTRUCTOR(Accordion)
{
    setDock(DockPosition::Top);
}

// Collapsed from the start when single expand already has an expanded panel,
// before it is a child, so adding it opens nothing.
CollapsiblePanel *Accordion::addPanel(const String &title)
{
    bool othersExpanded=false;

    for(CollapsiblePanel *panel:getPanels())
        othersExpanded=othersExpanded || panel->isExpanded();

    CollapsiblePanel *panel=newChild<CollapsiblePanel>();

    panel->setTitle(title);
    panel->setAnimated(m_animated);
    if(getPanels().size() > 1)
        panel->setMargin(Margin(0, Gap, 0, 0));
    if(m_singleExpand && othersExpanded)
        panel->setExpanded(false);
    return panel;
}

std::vector<CollapsiblePanel *> Accordion::getPanels() const
{
    std::vector<CollapsiblePanel *> panels;

    for(Base *child:m_children)
    {
        if(CollapsiblePanel *panel=gweni_cast<CollapsiblePanel>(child))
            panels.push_back(panel);
    }
    return panels;
}

void Accordion::setSingleExpand(bool single)
{
    if(single == m_singleExpand)
        return;

    m_singleExpand=single;
    if(!m_singleExpand)
        return;

    bool kept=false;

    for(CollapsiblePanel *panel:getPanels())
    {
        if(!panel->isExpanded())
            continue;
        if(kept)
            panel->setExpanded(false);
        kept=true;
    }
}

void Accordion::setAnimated(bool animated)
{
    m_animated=animated;
    for(CollapsiblePanel *panel:getPanels())
        panel->setAnimated(animated);
}

// A collapse never calls back here (only an expand does), so a handler of
// another panel's onExpandedChanged that opens a third one starts a walk of
// its own, which this one then finds collapsed.
void Accordion::panelExpanding(CollapsiblePanel *opened, bool byUser)
{
    if(!m_singleExpand)
        return;

    for(CollapsiblePanel *panel:getPanels())
    {
        if((panel == opened) || !panel->isExpanded())
            continue;

        panel->setExpanded(false);
        if(byUser)
            panel->onExpandedChanged.call(panel);
    }
}

}//namespace controls
}//namespace gweni

/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_accordion_h_
#define _gweni_controls_accordion_h_

#include <gweni/controls/collapsiblePanel.h>

#include <vector>

namespace gweni
{
namespace controls
{

//! A column of CollapsiblePanels (Qt's QToolBox, WinUI's Expanders in a
//! StackPanel): addPanel() makes each one, docked Top in the order they come,
//! Gap apart. The Accordion is docked Top by default and draws nothing; its
//! preferred height is its panels'.
//!
//! With setSingleExpand(true) at most one panel is expanded: a user's toggle
//! that opens a panel collapses every other expanded one, firing each one's
//! onExpandedChanged once (before the opened panel's own), and an app's
//! setExpanded(true) collapses them too, firing nothing. Turned on, it keeps
//! the first expanded panel and collapses the rest, firing nothing; a panel
//! added while another is expanded starts collapsed. Off (the default), the
//! panels open and close on their own.
class GWENI_EXPORT Accordion: public Base
{
public:

    GWENI_CONTROL(Accordion, Base);

public:

    GWENI_DRAWS_NOTHING

    //! Units between two panels.
    static constexpr int Gap=2;

    //! A panel titled \p title after the others.
    CollapsiblePanel *addPanel(const String &title);

    //! The panels, in order (any CollapsiblePanel child counts, however it
    //! was made).
    std::vector<CollapsiblePanel *> getPanels() const;

    void setSingleExpand(bool single);
    bool isSingleExpand() const { return m_singleExpand; }

    //! Every panel's setAnimated(), and the one a new panel gets.
    void setAnimated(bool animated);
    bool isAnimated() const { return m_animated; }

    //! Called by \p panel as it expands (CollapsiblePanel::setExpanded):
    //! with single expand on, collapses the other expanded panels, firing
    //! their onExpandedChanged when \p byUser.
    void panelExpanding(CollapsiblePanel *panel, bool byUser);

private:
    bool m_singleExpand=false;
    bool m_animated=false;
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_accordion_h_

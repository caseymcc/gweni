/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/controls/dockSpace.h>
#include <gweni/controls/tabStrip.h>

#include <algorithm>
#include <unordered_set>

namespace gweni
{
namespace controls
{

///////////////////////////////////////////////////////////////////////////
// DockPanel

GWENI_CONTROL_CONSTRUCTOR(DockPanel)
{
}

DockPanel::~DockPanel()
{
    if(m_space && !m_space->m_destroying)
        m_space->panelDeleted(this);
}

void DockPanel::setTitle(const String &title)
{
    if(m_title == title)
        return;
    m_title=title;
    if(m_space)
        m_space->panelChanged(this);
}

void DockPanel::setIcon(const String &image)
{
    if(m_icon == image)
        return;
    m_icon=image;
    if(m_space)
        m_space->panelChanged(this);
}

void DockPanel::setMinimumSize(const Point &size)
{
    const Point clamped(std::max(0, size.x), std::max(0, size.y));

    if((m_minimumSize.x == clamped.x) && (m_minimumSize.y == clamped.y))
        return;
    m_minimumSize=clamped;
    if(m_space)
        m_space->panelChanged(this);
}

void DockPanel::setMaximumSize(const Point &size)
{
    const Point clamped(std::max(0, size.x), std::max(0, size.y));

    if((m_maximumSize.x == clamped.x) && (m_maximumSize.y == clamped.y))
        return;
    m_maximumSize=clamped;
    if(m_space)
        m_space->panelChanged(this);
}

void DockPanel::setClosable(bool closable)
{
    if(m_closable == closable)
        return;
    m_closable=closable;
    if(m_space)
        m_space->panelChanged(this);
}

void DockPanel::setShowTitleBar(bool show)
{
    if(m_showTitleBar == show)
        return;
    m_showTitleBar=show;
    if(m_space)
        m_space->panelChanged(this);
}

bool DockPanel::canDockTo(const DockPanel *target, DockArea area) const
{
    if(!target)
        return (m_edgeAreas & dockAreaBit(area)) != 0;
    if((m_dockAreas & dockAreaBit(area)) == 0)
        return false;
    return !m_filter || m_filter(target, area);
}

namespace internal
{

///////////////////////////////////////////////////////////////////////////
// DockTitleBar

GWENI_CONTROL_CONSTRUCTOR(DockTitleBar)
{
    setMouseInputEnabled(true);
    setTextPadding(Padding(5, 2, 5, 2));
    setPadding(Padding(1, 2, 1, 2));
    setDock(DockPosition::Top);

    m_close=newChild<TabCloseButton>();
    m_close->setSize(TabButton::CloseButtonSize, TabButton::CloseButtonSize);
    m_close->setDock(DockPosition::Right);
    m_close->setHidden(true);
    m_close->onPressCaller.add(this, &DockTitleBar::onClosePressed);
}

void DockTitleBar::onMouseDoubleClickLeft(int /*x*/, int /*y*/)
{
    DockGroup *group=gweni_cast<DockGroup>(getParent());

    if(group && group->getSpace())
        group->getSpace()->userFold(group);
}

void DockTitleBar::onClosePressed(event::Info /*info*/)
{
    DockGroup *group=gweni_cast<DockGroup>(getParent());

    if(!group || !group->getSpace())
        return;

    DockSpace *space=group->getSpace();
    DockPanel *panel=space->findPanel(space->getLayout().shownPanel(group->getNode()));

    if(panel)
        space->userClose(panel);
}

///////////////////////////////////////////////////////////////////////////
// DockGroup

GWENI_CONTROL_CONSTRUCTOR(DockGroup)
{
    setTabStripPosition(DockPosition::Top);
    setAllowReorder(false);

    // the title is the group's own, docked above its strip and pages, not a
    // page in its inner panel
    Base *inner=m_innerPanel;
    m_innerPanel=nullptr;
    m_title=newChild<DockTitleBar>();
    m_innerPanel=inner;

    onClose.add(this, &DockGroup::onTabClose);
}

void DockGroup::onTabPressed(event::Info info)
{
    const bool user=m_space && !m_space->m_syncing;
    TabButton *button=gweni_cast<TabButton>(info.controlCaller);

    ParentClass::onTabPressed(info);
    if(user && button && holdsTab(button))
        m_space->userActivated(this, button);
}

void DockGroup::onTabClose(event::Info info)
{
    // the space closes it, or keeps it: the tab is never the TabControl's
    // to delete, its page being the app's panel
    vetoClose();
    if(!m_space)
        return;

    DockPanel *panel=m_space->panelOfTab(info.control);

    if(panel)
        m_space->userClose(panel);
}

void DockGroup::setFolded(bool folded)
{
    if(m_folded == folded)
        return;
    m_folded=folded;
    if(m_innerPanel)
        m_innerPanel->setHidden(folded);
    invalidate();
}

///////////////////////////////////////////////////////////////////////////
// DockSplit

GWENI_CONTROL_CONSTRUCTOR(DockSplit)
{
    onSplitChanged.add(this, &DockSplit::onUserSplit);
}

void DockSplit::onUserSplit(event::Info /*info*/)
{
    if(m_space)
        m_space->userSplit(this);
}

void DockSplit::layout(skin::Base *skin)
{
    if(m_foldedPane == SplitState::NoPane)
    {
        ParentClass::layout(skin);
        return;
    }

    // the folded pane at its header's size, measured this pass, whatever
    // the node's split says (kept, and given back on the unfold)
    const SplitState kept=m_state;
    Base *pane=getPane(m_foldedPane);
    SplitState folded=kept;

    folded.fixedPane=m_foldedPane;
    folded.fixedSize=pane?(isVertical()?pane->getPreferredSize().height:pane->getPreferredSize().width):0;
    folded.minimum[0]=folded.minimum[1]=0;
    folded.maximum[0]=folded.maximum[1]=0;
    folded.collapsed=SplitState::NoPane;
    m_state=folded;
    ParentClass::layout(skin);
    m_state=kept;
}

void DockSplit::arrange(skin::Base *skin, Dim dim)
{
    // the X arrange placed a vertical split's folded pane from the height
    // measured before this pass; the Y measure has the header's now
    if((dim == Dim::Y) && isVertical() && (m_foldedPane != SplitState::NoPane))
        layout(skin);
    ParentClass::arrange(skin, dim);
}

}//namespace internal

///////////////////////////////////////////////////////////////////////////
// DockSpace

GWENI_CONTROL_CONSTRUCTOR(DockSpace)
{
}

DockSpace::~DockSpace()
{
    m_destroying=true;
    for(auto &entry:m_panels)
        entry.second->m_space=nullptr;
}

DockPanel *DockSpace::newPanel(const String &id, const String &title)
{
    if(id.empty() || m_panels.count(id))
        return nullptr;

    DockPanel *panel=newChild<DockPanel>();

    panel->m_id=id;
    panel->m_title=title;
    panel->m_space=this;
    m_panels[id]=panel;
    park(panel);
    return panel;
}

DockPanel *DockSpace::findPanel(const String &id) const
{
    const auto found=m_panels.find(id);
    return (found != m_panels.end())?found->second:nullptr;
}

DockPanel *DockSpace::panelOfTab(const Base *tab) const
{
    for(const auto &entry:m_panels)
    {
        if(entry.second->m_tab == tab)
            return entry.second;
    }
    return nullptr;
}

bool DockSpace::dock(DockPanel *panel, DockPanel *target, DockArea area, float share)
{
    if(!panel || (panel->m_space != this))
        return false;

    DockLayout::NodeId node=DockLayout::Root;

    if(target)
    {
        if((target->m_space != this) || (target == panel))
            return false;
        node=m_layout.groupOf(target->m_id);
        if(node == DockLayout::NoNode)
            return false;
    }
    // the edge of an empty space is the whole space: any area
    if(!(!target && (m_layout.root() == DockLayout::NoNode)) && !panel->canDockTo(target, area))
        return false;
    if(!target && (area == DockArea::Center) && (m_layout.root() != DockLayout::NoNode))
        return false;
    if(!m_layout.dock(panel->m_id, node, area, share))
        return false;
    sync();
    return true;
}

bool DockSpace::hide(DockPanel *panel)
{
    if(!panel || (panel->m_space != this) || !m_layout.setHidden(panel->m_id, true))
        return false;
    sync();
    return true;
}

bool DockSpace::show(DockPanel *panel)
{
    if(!panel || (panel->m_space != this) || !m_layout.setHidden(panel->m_id, false))
        return false;
    sync();
    return true;
}

bool DockSpace::isPanelHidden(const DockPanel *panel) const
{
    return panel && m_layout.isHidden(panel->m_id);
}

bool DockSpace::collapse(DockPanel *panel, bool collapsed)
{
    if(!panel || (panel->m_space != this) || !m_layout.setCollapsed(m_layout.groupOf(panel->m_id), collapsed))
        return false;
    sync();
    return true;
}

bool DockSpace::isCollapsed(const DockPanel *panel) const
{
    const DockLayout::Node *node=panel?m_layout.node(m_layout.groupOf(panel->m_id)):nullptr;
    return node && node->collapsed;
}

bool DockSpace::activate(DockPanel *panel)
{
    if(!panel || (panel->m_space != this) || !m_layout.setActive(panel->m_id))
        return false;
    sync();
    return true;
}

bool DockSpace::close(DockPanel *panel)
{
    if(!panel || (panel->m_space != this) || !panel->m_closable || !m_layout.remove(panel->m_id))
        return false;
    sync();
    return true;
}

bool DockSpace::isDocked(const DockPanel *panel) const
{
    return panel && m_layout.contains(panel->m_id);
}

void DockSpace::setBarSize(int units)
{
    units=std::max(0, units);
    if(m_barSize == units)
        return;
    m_barSize=units;
    sync();
}

internal::DockGroup *DockSpace::getGroup(const DockPanel *panel) const
{
    if(!panel)
        return nullptr;

    const auto found=m_groups.find(m_layout.groupOf(panel->m_id));
    return (found != m_groups.end())?found->second:nullptr;
}

internal::DockSplit *DockSpace::getSplit(DockLayout::NodeId node) const
{
    const auto found=m_splits.find(node);
    return (found != m_splits.end())?found->second:nullptr;
}

void DockSpace::park(DockPanel *panel)
{
    TabButton *tab=panel->m_tab;

    if(tab)
    {
        TabControl *group=tab->getTabControl();

        if(group && group->holdsTab(tab))
            group->removePage(tab);
        tab->setParent(this);
        tab->setPlacement(Placement::Owner);
        tab->setHidden(true);
    }
    panel->setParent(this);
    panel->setPlacement(Placement::Owner);
    panel->setHidden(true);
}

void DockSpace::retire(Base *control)
{
    control->setHidden(true);
    control->delayedDelete();
}

DockSpace::Limits DockSpace::limitsOf(DockLayout::NodeId id) const
{
    Limits limits;
    const DockLayout::Node *node=m_layout.node(id);

    if(!node || !m_layout.isShown(id))
        return limits;
    if(node->kind == DockLayout::Kind::Group)
    {
        if(node->collapsed)
            return limits;
        for(const String &panelId:node->panels)
        {
            const DockPanel *panel=findPanel(panelId);

            if(!panel || m_layout.isHidden(panelId))
                continue;
            limits.minimum.x=std::max(limits.minimum.x, panel->m_minimumSize.x);
            limits.minimum.y=std::max(limits.minimum.y, panel->m_minimumSize.y);
            if(panel->m_maximumSize.x > 0)
                limits.maximum.x=(limits.maximum.x > 0)?std::min(limits.maximum.x, panel->m_maximumSize.x):
                    panel->m_maximumSize.x;
            if(panel->m_maximumSize.y > 0)
                limits.maximum.y=(limits.maximum.y > 0)?std::min(limits.maximum.y, panel->m_maximumSize.y):
                    panel->m_maximumSize.y;
        }
        return limits;
    }

    const bool shown[2]={m_layout.isShown(node->children[0]), m_layout.isShown(node->children[1])};

    if(!shown[0] || !shown[1])
        return limitsOf(node->children[shown[0]?0:1]);

    const Limits a=limitsOf(node->children[0]);
    const Limits b=limitsOf(node->children[1]);
    const bool horizontal=(node->orientation == DockLayout::Orientation::Horizontal);
    // along the split the two add up, with the bar; across it the larger
    // minimum and the smaller maximum hold
    auto along=[&](int Point::*axis)
    {
        limits.minimum.*axis=a.minimum.*axis+m_barSize+b.minimum.*axis;
        limits.maximum.*axis=((a.maximum.*axis > 0) && (b.maximum.*axis > 0))?
            a.maximum.*axis+m_barSize+b.maximum.*axis:0;
    };
    auto across=[&](int Point::*axis)
    {
        limits.minimum.*axis=std::max(a.minimum.*axis, b.minimum.*axis);
        const int ma=a.maximum.*axis, mb=b.maximum.*axis;
        limits.maximum.*axis=(ma > 0 && mb > 0)?std::min(ma, mb):std::max(ma, mb);
    };

    if(horizontal)
    {
        along(&Point::x);
        across(&Point::y);
    }
    else
    {
        along(&Point::y);
        across(&Point::x);
    }
    return limits;
}

void DockSpace::syncGroup(internal::DockGroup *group, const DockLayout::Node &node)
{
    TabStrip *strip=group->getTabStrip();
    int shownCount=0;

    for(size_t i=0; i < node.panels.size(); ++i)
    {
        DockPanel *panel=findPanel(node.panels[i]);

        if(!panel)
            continue;

        TabButton *tab=panel->m_tab;

        if(!tab)
        {
            panel->setPlacement(Placement::Parent);
            tab=group->addPage(panel->m_title, panel);
            panel->m_tab=tab;
        }
        else if(!group->holdsTab(tab))
        {
            TabControl *old=tab->getTabControl();

            if(old && old->holdsTab(tab))
                old->removePage(tab);
            tab->setPlacement(Placement::Parent);
            panel->setPlacement(Placement::Parent);
            group->addPage(tab);
        }
        if(tab->getText() != panel->m_title)
            tab->setText(panel->m_title);
        if(tab->getImageName() != panel->m_icon)
            tab->setImage(panel->m_icon);
        tab->setClosable(panel->m_closable);

        const bool hidden=m_layout.isHidden(panel->m_id);
        tab->setHidden(hidden);
        if(!hidden)
            ++shownCount;

    }

    // in the layout's order on the strip: each tab taken to the end in turn
    bool ordered=true;
    for(size_t i=0; ordered && (i < node.panels.size()); ++i)
    {
        DockPanel *panel=findPanel(node.panels[i]);
        ordered=!panel || (strip->getChild((int)i) == panel->m_tab);
    }
    if(!ordered)
    {
        for(const String &id:node.panels)
        {
            if(DockPanel *panel=findPanel(id))
                panel->m_tab->bringToFront();
        }
    }

    DockPanel *shown=findPanel(m_layout.shownPanel(group->getNode()));

    if(shown && (group->getCurrentButton() != shown->m_tab))
    {
        event::Info info(shown->m_tab);
        info.controlCaller=shown->m_tab;
        group->TabControl::onTabPressed(info);
    }

    const bool titled=(shownCount == 1) && shown && shown->m_showTitleBar;

    strip->setHidden(shownCount < 2);
    group->m_title->setHidden(!titled);
    if(titled)
    {
        if(group->m_title->getText() != shown->m_title)
            group->m_title->setText(shown->m_title);
        group->m_title->getCloseButton()->setHidden(!shown->m_closable);
    }
    group->setFolded(node.collapsed);
}

Base *DockSpace::syncNode(DockLayout::NodeId id)
{
    const DockLayout::Node *node=m_layout.node(id);

    if(node->kind == DockLayout::Kind::Group)
    {
        internal::DockGroup *&group=m_groups[id];

        if(!group)
        {
            group=newChild<internal::DockGroup>();
            group->m_space=this;
            group->m_node=id;
        }
        syncGroup(group, *node);
        return group;
    }

    internal::DockSplit *&split=m_splits[id];

    if(!split)
    {
        split=newChild<internal::DockSplit>();
        split->m_space=this;
        split->m_node=id;
    }

    internal::DockSplit *control=split;
    Base *children[2]={syncNode(node->children[0]), syncNode(node->children[1])};
    const bool shown[2]={m_layout.isShown(node->children[0]), m_layout.isShown(node->children[1])};
    const bool both=shown[0] && shown[1];
    const bool vertical=(node->orientation == DockLayout::Orientation::Vertical);

    control->setOrientation(vertical?SplitContainer::Orientation::Vertical:SplitContainer::Orientation::Horizontal);
    if(node->fixedPane == -1)
        control->setSplitFraction(node->fraction);
    else
        control->setFixedSize(node->fixedPane, node->fixedSize);

    // a pane that shows nothing takes no room, and no bar shows beside it
    control->setBarSize(both?m_barSize:0);
    if(both || (!shown[0] && !shown[1]))
    {
        control->setCollapsed(0, false);
        control->setCollapsed(1, false);
    }
    else
        control->setCollapsed(shown[0]?1:0, true);

    int folded=SplitState::NoPane;
    for(int i=0; i < 2; ++i)
    {
        const DockLayout::Node *child=m_layout.node(node->children[i]);

        if(both && (child->kind == DockLayout::Kind::Group) && child->collapsed)
            folded=i;

        const Limits limits=limitsOf(node->children[i]);
        control->setMinimumSize(i, vertical?limits.minimum.y:limits.minimum.x);
        control->setMaximumSize(i, vertical?limits.maximum.y:limits.maximum.x);
    }
    if(control->m_foldedPane != folded)
    {
        control->m_foldedPane=folded;
        control->invalidate();
    }

    // the bar is the user's while both panes show at the split's size
    const bool live=both && (folded == SplitState::NoPane);
    control->getBar()->setMouseInputEnabled(live);
    control->getBar()->setKeyboardInputEnabled(live);
    control->getBar()->setTabable(live);

    // panes that swapped places are let go first, so neither is held twice
    if((control->getPane(0) == children[1]) || (control->getPane(1) == children[0]))
    {
        control->setPane(0, nullptr);
        control->setPane(1, nullptr);
    }
    for(int i=0; i < 2; ++i)
    {
        if(control->getPane(i) != children[i])
            control->setPane(i, children[i]);
    }
    return control;
}

void DockSpace::sync()
{
    if(m_syncing || m_destroying)
        return;
    m_syncing=true;

    // the panels out of the layout back in the space, hidden
    for(auto &entry:m_panels)
    {
        DockPanel *panel=entry.second;

        if(!m_layout.contains(panel->m_id) && (panel->getParent() != this))
            park(panel);
    }

    Base *root=(m_layout.root() != DockLayout::NoNode)?syncNode(m_layout.root()):nullptr;

    if(root)
    {
        if(root->getParent() != this)
            root->setParent(this);
        root->setPlacement(Placement::Parent);
        root->setDock(DockPosition::Center);
        root->setHidden(!m_layout.isShown(m_layout.root()));
    }
    m_rootControl=root;

    // the controls of the nodes gone
    for(auto it=m_groups.begin(); it != m_groups.end();)
    {
        if(!m_layout.node(it->first))
        {
            retire(it->second);
            it=m_groups.erase(it);
        }
        else
            ++it;
    }
    for(auto it=m_splits.begin(); it != m_splits.end();)
    {
        if(!m_layout.node(it->first))
        {
            retire(it->second);
            it=m_splits.erase(it);
        }
        else
            ++it;
    }

    m_syncing=false;
}

void DockSpace::panelChanged(DockPanel *panel)
{
    if(m_layout.contains(panel->m_id))
        sync();
}

void DockSpace::panelDeleted(DockPanel *panel)
{
    m_panels.erase(panel->m_id);

    TabButton *tab=panel->m_tab;

    panel->m_tab=nullptr;
    if(tab)
    {
        TabControl *group=tab->getTabControl();

        if(group && group->holdsTab(tab))
            group->removePage(tab);
        tab->setPage(nullptr);
        tab->setParent(this);
        retire(tab);
    }
    if(m_layout.remove(panel->m_id))
        sync();
}

void DockSpace::layoutChangedByUser()
{
    onLayoutChanged.call(this);
}

void DockSpace::userActivated(internal::DockGroup *group, TabButton *button)
{
    DockPanel *panel=panelOfTab(button);

    if(!panel)
        return;

    bool changed=m_layout.setActive(panel->m_id);

    changed=m_layout.setCollapsed(group->getNode(), false) || changed;
    if(!changed)
        return;
    sync();
    layoutChangedByUser();
}

void DockSpace::userClose(DockPanel *panel)
{
    if(!panel->m_closable || !m_layout.remove(panel->m_id))
        return;
    sync();

    event::Info info(panel);
    onPanelClosed.call(this, info);
    layoutChangedByUser();
}

void DockSpace::userFold(internal::DockGroup *group)
{
    const DockLayout::Node *node=m_layout.node(group->getNode());

    if(!node || !m_layout.setCollapsed(group->getNode(), !node->collapsed))
        return;
    sync();
    layoutChangedByUser();
}

void DockSpace::userSplit(internal::DockSplit *split)
{
    const SplitState &state=split->getState();
    const bool changed=(state.fixedPane != SplitState::NoPane)?
        m_layout.setFixedSize(split->getNode(), state.fixedPane, state.fixedSize):
        m_layout.setSplitFraction(split->getNode(), state.fraction);

    if(changed)
        layoutChangedByUser();
}

}//namespace controls
}//namespace gweni

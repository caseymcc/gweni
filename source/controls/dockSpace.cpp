/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/controls/dockSpace.h>
#include <gweni/controls/tabStrip.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>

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

void DockPanel::setFramed(bool framed)
{
    if(m_framed == framed)
        return;
    m_framed=framed;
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

DockGroup *DockTitleBar::getGroup() const
{
    for(Base *at=getParent(); at; at=at->getParent())
    {
        if(DockGroup *group=gweni_cast<DockGroup>(at))
            return group;
    }
    return nullptr;
}

void DockTitleBar::onMouseDoubleClickLeft(int /*x*/, int /*y*/)
{
    DockGroup *group=getGroup();

    if(group && group->getSpace())
        group->getSpace()->userFold(group);
}

void DockTitleBar::onMouseClickLeft(int x, int y, bool down)
{
    DockGroup *group=getGroup();
    DockSpace *space=group?group->getSpace():nullptr;

    if(down)
    {
        MouseFocus=this;
        if(space)
            space->notePress(this, Point(x, y));
        return;
    }
    if(MouseFocus == this)
        MouseFocus=nullptr;
    if(space)
        space->clearPress(this);
}

void DockTitleBar::onMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/)
{
    DockGroup *group=getGroup();

    if(group && group->getSpace())
        group->getSpace()->pressMoved(this, Point(x, y), nullptr, group->getNode());
}

void DockTitleBar::onClosePressed(event::Info /*info*/)
{
    DockGroup *group=getGroup();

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
    // a press on the strip between the tabs is the group's: its drag
    getTabStrip()->setMouseInputEnabled(false);

    // the frame (the inner panel) one unit in from the group's edges, so two
    // groups beside a split's bar are as far apart as the bar and those two
    // units; the title at the frame's top, above the pages
    setPadding(Padding(1, 1, 1, 1));
    m_title=newChild<DockTitleBar>();

    onClose.add(this, &DockGroup::onTabClose);
}

DockGroup::~DockGroup()
{
    if(m_space && !m_space->m_destroying)
    {
        auto found=m_space->m_groups.find(m_node);

        if((found != m_space->m_groups.end()) && (found->second == this))
            m_space->m_groups.erase(found);
    }
}

void DockGroup::onTabPressed(event::Info info)
{
    const bool user=m_space && !m_space->m_syncing;
    TabButton *button=gweni_cast<TabButton>(info.controlCaller);

    ParentClass::onTabPressed(info);
    if(user && button && holdsTab(button))
        m_space->userActivated(this, button);
}

void DockGroup::onMouseClickLeft(int x, int y, bool down)
{
    if(down)
    {
        MouseFocus=this;
        if(m_space)
            m_space->notePress(this, Point(x, y));
        return;
    }
    if(MouseFocus == this)
        MouseFocus=nullptr;
    if(m_space)
        m_space->clearPress(this);
}

void DockGroup::onMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/)
{
    if(m_space)
        m_space->pressMoved(this, Point(x, y), nullptr, m_node);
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
    m_folded=folded;
    // the pages hidden, the header (the title or the strip) kept: the tab
    // shown again when it unfolds, its page from the selection
    if(TabButton *current=getCurrentButton())
    {
        if(Base *page=current->getPage())
            page->setHidden(folded);
    }
}

void DockGroup::setBare(bool bare)
{
    if(m_bare == bare)
        return;
    m_bare=bare;
    setPadding(bare?Padding(0, 0, 0, 0):Padding(1, 1, 1, 1));
    if(m_innerPanel)
        m_innerPanel->setShouldDrawBackground(!bare);
}

///////////////////////////////////////////////////////////////////////////
// DockTab

GWENI_CONTROL_CONSTRUCTOR(DockTab)
{
}

void DockTab::onMouseClickLeft(int x, int y, bool down)
{
    ParentClass::onMouseClickLeft(x, y, down);
    if(!m_space)
        return;
    if(down)
        m_space->notePress(this, Point(x, y));
    else
        m_space->clearPress(this);
}

void DockTab::onMouseMoved(int x, int y, int deltaX, int deltaY)
{
    ParentClass::onMouseMoved(x, y, deltaX, deltaY);
    if(m_space)
        m_space->pressMoved(this, Point(x, y), m_space->panelOfTab(this), DockLayout::NoNode);
}

///////////////////////////////////////////////////////////////////////////
// DockDragOverlay

GWENI_CONTROL_CONSTRUCTOR(DockDragOverlay)
{
    setMouseInputEnabled(false);
    setKeyboardInputEnabled(false);
    setTabable(false);
}

DockDragOverlay::~DockDragOverlay()
{
    if(m_space)
        m_space->m_overlay=nullptr;
}

void DockDragOverlay::setPreview(const Rect &rect, bool shown)
{
    if((m_previewShown == shown) && (!shown || (m_preview == rect)))
        return;
    m_preview=rect;
    m_previewShown=shown;
    addStateChange(StateChange_Background);
}

void DockDragOverlay::setTarget(int i, const Target &target)
{
    Target &at=m_targets[i];

    if((at.shown == target.shown) && (!target.shown || (at == target)))
        return;
    at=target;
    addStateChange(StateChange_Background);
}

///////////////////////////////////////////////////////////////////////////
// DockFloatWindow

GWENI_CONTROL_CONSTRUCTOR(DockFloatWindow)
{
    setClosable(false);
    m_titleBar->onDragStart.add(this, &DockFloatWindow::onTitlePress);
    for(int i=0; i < 8; ++i)
    {
        if(internal::Resizer *resizer=getResizer(i))
            resizer->onDragEnd.add(this, &DockFloatWindow::onResizeEnd);
    }
    // the close button closes the shown panel; the window stays while panels
    // are left in it (WindowControl's own handler would hide it with them)
    m_closeButton->onPressCaller.removeHandler(this);
    m_closeButton->onPressCaller.add(this, &DockFloatWindow::onClosePressed);
}

DockFloatWindow::~DockFloatWindow()
{
    if(m_space)
        m_space->windowDeleted(this);
}

void DockFloatWindow::onTitlePress(event::Info /*info*/)
{
    if(m_space)
        m_space->beginWindowDrag(this, input::getMousePosition());
}

void DockFloatWindow::releaseTitle()
{
    const Point at=input::getMousePosition();

    m_titleBar->onMouseClickLeft(at.x, at.y, false);
}

void DockFloatWindow::onResizeEnd(event::Info /*info*/)
{
    if(m_space)
        m_space->userResizedWindow(this);
}

void DockFloatWindow::onClosePressed(event::Info info)
{
    if(m_space)
        m_space->userClosedWindow(this);
    else
        closeButtonPressed(info);
}

///////////////////////////////////////////////////////////////////////////
// DockSplit

GWENI_CONTROL_CONSTRUCTOR(DockSplit)
{
    onSplitChanged.add(this, &DockSplit::onUserSplit);
}

DockSplit::~DockSplit()
{
    if(m_space && !m_space->m_destroying)
    {
        auto found=m_space->m_splits.find(m_node);

        if((found != m_space->m_splits.end()) && (found->second == this))
            m_space->m_splits.erase(found);
    }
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
    if(m_captureCanvas && (m_captureCanvas->inputCapture() == &m_capture))
        m_captureCanvas->setInputCapture(nullptr);
    m_captureCanvas=nullptr;
    if(m_overlay)
    {
        Canvas *canvas=m_overlay->getCanvas();

        m_overlay->m_space=nullptr;
        // a canvas tearing down deletes it with its other children
        if(!canvas || !canvas->releasingChildren())
            m_overlay->delayedDelete();
        m_overlay=nullptr;
    }
    for(auto &entry:m_windows)
    {
        internal::DockFloatWindow *window=entry.second;
        Canvas *canvas=window->getCanvas();

        window->m_space=nullptr;
        if(!canvas || !canvas->releasingChildren())
            window->delayedDelete();
    }
    m_windows.clear();
    // the controls of its trees outlive it inside the windows (and those
    // waiting for a delayed delete): none reaches back into it
    for(auto &entry:m_groups)
        entry.second->m_space=nullptr;
    for(auto &entry:m_splits)
        entry.second->m_space=nullptr;
    for(auto &entry:m_panels)
    {
        entry.second->m_space=nullptr;
        if(auto *tab=gweni_cast<internal::DockTab>(entry.second->m_tab))
            tab->m_space=nullptr;
    }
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

bool DockSpace::setPanelSize(DockPanel *panel, int units)
{
    if(!panel || (panel->m_space != this))
        return false;

    const DockLayout::NodeId group=m_layout.groupOf(panel->m_id);
    const DockLayout::Node *node=m_layout.node(group);
    const DockLayout::Node *split=node?m_layout.node(node->parent):nullptr;

    if(!split)
        return false;
    if(m_layout.setFixedSize(node->parent, (split->children[0] == group)?0:1, units))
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
        // a parked tab belongs to no group: its group may go before it is
        // drawn again (its look reads its TabControl)
        if(group)
        {
            tab->onPressCaller.removeHandler(group);
            tab->setTabControl(nullptr);
        }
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
    for(Base *at=m_pressSource; at; at=at->getParent())
    {
        if(at == control)
        {
            m_pressSource=nullptr;
            break;
        }
    }
    // a panel still inside it is placed nowhere else: back in the space
    // first, so it is not deleted with it (off a canvas a delayedDelete()
    // deletes at once)
    for(auto &entry:m_panels)
    {
        for(Base *at=entry.second->getParent(); at; at=at->getParent())
        {
            if(at == control)
            {
                park(entry.second);
                break;
            }
        }
    }
    // it is no longer the space's: its destructor, now or later, tells the
    // space nothing (the caller takes its entry out of the space's maps)
    if(auto *group=gweni_cast<internal::DockGroup>(control))
        group->m_space=nullptr;
    else if(auto *split=gweni_cast<internal::DockSplit>(control))
        split->m_space=nullptr;
    else if(auto *tab=gweni_cast<internal::DockTab>(control))
        tab->m_space=nullptr;
    else if(auto *window=gweni_cast<internal::DockFloatWindow>(control))
        window->m_space=nullptr;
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
            internal::DockTab *dockTab=strip->newChild<internal::DockTab>();

            dockTab->m_space=this;
            dockTab->setText(panel->m_title);
            dockTab->setPage(panel);
            dockTab->setTabable(false);
            panel->setPlacement(Placement::Parent);
            group->addPage(dockTab);
            tab=dockTab;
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

    // a floating window's root group: the window's title is its title
    const DockLayout::Node *layoutNode=m_layout.node(group->getNode());
    const bool windowRoot=layoutNode && (layoutNode->parent == DockLayout::NoNode) &&
        (m_layout.floatingOf(group->getNode()) != DockLayout::NoFloat);
    // a frameless panel shown alone (a document area): no header, no frame,
    // its page the group's whole size
    const bool bare=(shownCount == 1) && shown && !shown->m_framed && !windowRoot;
    const bool titled=(shownCount == 1) && shown && shown->m_showTitleBar && !windowRoot && !bare;

    group->setBare(bare);
    for(const String &id:node.panels)
    {
        if(DockPanel *panel=findPanel(id))
            panel->setMargin(bare?Margin(0, 0, 0, 0):Margin(6, 6, 6, 6));
    }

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

bool DockSpace::tearingDown() const
{
    if(m_destroying)
        return true;

    const Canvas *canvas=const_cast<DockSpace *>(this)->getCanvas();
    return canvas && canvas->releasingChildren();
}

void DockSpace::syncWindow(const DockLayout::Floating &floating)
{
    internal::DockFloatWindow *&window=m_windows[floating.id];

    if(!window)
    {
        Canvas *canvas=getCanvas();

        if(!canvas)
        {
            m_windows.erase(floating.id);
            return;
        }
        window=canvas->newChild<internal::DockFloatWindow>();
        window->m_space=this;
        window->m_float=floating.id;
    }
    if(!(window->m_applied == floating.rect))
    {
        window->m_applied=floating.rect;
        window->setBounds(floating.rect.x, floating.rect.y, floating.rect.w, floating.rect.h);
    }

    Base *root=syncNode(floating.root);

    if(root->getParent() != window->getInnerPanel())
        root->setParent(window);
    // a tree made before the space had a skin of its own (in its parent's
    // constructor: getSkin() is then the canvas's, an ancestor's) is skinned
    // by its parent's later setSkin, which reaches no window: skinned here
    if(!root->getSkinControl() && window->getSkin())
        root->setSkin(window->getSkin());
    root->setPlacement(Placement::Parent);
    root->setDock(DockPosition::Center);
    root->setHidden(false);

    const DockLayout::Node *node=m_layout.node(floating.root);
    DockPanel *titlePanel=nullptr;

    if(node->kind == DockLayout::Kind::Group)
        titlePanel=findPanel(m_layout.shownPanel(floating.root));
    else
    {
        for(const String &id:m_layout.panels())
        {
            if((m_layout.floatingOf(m_layout.groupOf(id)) == floating.id) && !m_layout.isHidden(id))
            {
                titlePanel=findPanel(id);
                break;
            }
        }
    }
    const String title=titlePanel?titlePanel->m_title:String();

    if(window->getTitle() != title)
        window->setTitle(title);
    window->setClosable((node->kind == DockLayout::Kind::Group) && titlePanel && titlePanel->m_closable);
    // a show brings a window to the front: only when it changes
    const bool hidden=!m_layout.isShown(floating.root);

    if(window->hidden() != hidden)
        window->setHidden(hidden);
}

void DockSpace::sync()
{
    if(m_syncing || tearingDown())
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

    for(const DockLayout::Floating &floating:m_layout.floating())
        syncWindow(floating);

    // a drag whose panel, group or window left the layout ends
    if(m_dragging)
    {
        const bool gone=m_dragPanel?!m_layout.contains(m_dragPanel->m_id):
            (m_dragWindow != DockLayout::NoFloat)?!m_layout.findFloating(m_dragWindow):
            !m_layout.node(m_dragGroup);

        if(gone)
            endDrag();
    }

    for(auto it=m_windows.begin(); it != m_windows.end();)
    {
        if(!m_layout.findFloating(it->first))
        {
            it->second->m_space=nullptr;
            retire(it->second);
            it=m_windows.erase(it);
        }
        else
            ++it;
    }

    // the controls of the nodes gone, out of the maps first and each one the
    // space's own child, so retiring one deletes no other gone one inside it
    // (off a canvas a delayedDelete() deletes at once)
    std::vector<Base *> gone;

    for(auto it=m_groups.begin(); it != m_groups.end();)
    {
        if(!m_layout.node(it->first))
        {
            it->second->m_space=nullptr;
            gone.push_back(it->second);
            it=m_groups.erase(it);
        }
        else
            ++it;
    }
    for(auto it=m_splits.begin(); it != m_splits.end();)
    {
        if(!m_layout.node(it->first))
        {
            it->second->m_space=nullptr;
            gone.push_back(it->second);
            it=m_splits.erase(it);
        }
        else
            ++it;
    }
    for(Base *control:gone)
    {
        if(control->getParent() != this)
            control->setParent(this);
    }
    for(Base *control:gone)
        retire(control);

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
    if(m_pressSource && (m_pressSource == panel->m_tab))
        m_pressSource=nullptr;

    TabButton *tab=panel->m_tab;

    panel->m_tab=nullptr;
    if(tab)
    {
        TabControl *group=tab->getTabControl();

        if(group && group->holdsTab(tab))
            group->removePage(tab);
        if(group)
        {
            tab->onPressCaller.removeHandler(group);
            tab->setTabControl(nullptr);
        }
        tab->setPage(nullptr);
        tab->setParent(this);
        retire(tab);
    }
    // out of its group before the sync: off a canvas a group the sync
    // retires is deleted at once, and would delete the dying panel with it
    if(!tearingDown() && panel->getParent() && (panel->getParent() != this))
        panel->setParent(this);
    if(m_layout.remove(panel->m_id) && !tearingDown())
        sync();
}

void DockSpace::layoutChangedByUser()
{
    // what the user's change moved, showed or hid may be under the resting
    // mouse now
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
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

namespace gweni
{
namespace controls
{

namespace
{

bool contains(const Rect &r, const Point &p)
{
    return (p.x >= r.x) && (p.y >= r.y) && (p.x < r.x+r.w) && (p.y < r.y+r.h);
}

const DockArea Areas[5]={DockArea::Center, DockArea::Left, DockArea::Right, DockArea::Top, DockArea::Bottom};

}//namespace

void DockSpace::notePress(Base *source, const Point &at)
{
    if(m_dragging)
        return;
    m_pressSource=source;
    m_pressAt=at;
}

void DockSpace::clearPress(Base *source)
{
    if(m_pressSource == source)
        m_pressSource=nullptr;
}

void DockSpace::pressMoved(Base *source, const Point &at, DockPanel *panel, DockLayout::NodeId group)
{
    if(m_dragging || (m_pressSource != source))
        return;

    const int dx=at.x-m_pressAt.x;
    const int dy=at.y-m_pressAt.y;

    if(dx*dx+dy*dy < DragThreshold*DragThreshold)
        return;
    if(!panel && (group == DockLayout::NoNode))
        return;
    beginDrag(panel, group, at);
}

Rect DockSpace::compassTargetRect(DockLayout::NodeId group, DockArea area) const
{
    const auto found=m_groups.find(group);

    if(found == m_groups.end())
        return Rect();

    const Rect g=found->second->getCanvasBounds();
    const int cx=g.x+g.w/2-TargetSize/2;
    const int cy=g.y+g.h/2-TargetSize/2;
    const int step=TargetSize+TargetGap;

    switch(area)
    {
    case DockArea::Left: return Rect(cx-step, cy, TargetSize, TargetSize);
    case DockArea::Right: return Rect(cx+step, cy, TargetSize, TargetSize);
    case DockArea::Top: return Rect(cx, cy-step, TargetSize, TargetSize);
    case DockArea::Bottom: return Rect(cx, cy+step, TargetSize, TargetSize);
    default: return Rect(cx, cy, TargetSize, TargetSize);
    }
}

Rect DockSpace::edgeTargetRect(DockArea area) const
{
    const Rect b=const_cast<DockSpace *>(this)->getCanvasBounds();
    const int cx=b.x+b.w/2-TargetSize/2;
    const int cy=b.y+b.h/2-TargetSize/2;

    switch(area)
    {
    case DockArea::Left: return Rect(b.x+EdgeInset, cy, TargetSize, TargetSize);
    case DockArea::Right: return Rect(b.x+b.w-EdgeInset-TargetSize, cy, TargetSize, TargetSize);
    case DockArea::Top: return Rect(cx, b.y+EdgeInset, TargetSize, TargetSize);
    case DockArea::Bottom: return Rect(cx, b.y+b.h-EdgeInset-TargetSize, TargetSize, TargetSize);
    default: return Rect();
    }
}

Rect DockSpace::previewRect(const DropTarget &target) const
{
    Rect r;
    float share=EdgeShare;

    if(target.kind == DropTarget::Kind::Leaf)
    {
        const auto found=m_groups.find(target.group);

        if(found == m_groups.end())
            return Rect();
        r=found->second->getCanvasBounds();
        share=LeafShare;
    }
    else if(target.kind == DropTarget::Kind::Edge)
        r=const_cast<DockSpace *>(this)->getCanvasBounds();
    else
        return Rect();

    const int w=static_cast<int>(std::lround(r.w*share));
    const int h=static_cast<int>(std::lround(r.h*share));

    switch(target.area)
    {
    case DockArea::Left: return Rect(r.x, r.y, w, r.h);
    case DockArea::Right: return Rect(r.x+r.w-w, r.y, w, r.h);
    case DockArea::Top: return Rect(r.x, r.y, r.w, h);
    case DockArea::Bottom: return Rect(r.x, r.y+r.h-h, r.w, h);
    default: return r;
    }
}

bool DockSpace::dropAllowed(const DropTarget &target) const
{
    const bool edge=(target.kind == DropTarget::Kind::Edge);
    const DockLayout::NodeId node=edge?DockLayout::Root:target.group;
    const DockPanel *onto=edge?nullptr:findPanel(m_layout.shownPanel(target.group));

    if(!edge && !onto)
        return false;

    DockLayout trial=m_layout;

    if(m_dragPanel)
        return m_dragPanel->canDockTo(onto, target.area) &&
            trial.dock(m_dragPanel->m_id, node, target.area, edge?EdgeShare:LeafShare);

    // a group, or a window's root group: a window of splits docks nowhere
    DockLayout::NodeId group=m_dragGroup;

    if(m_dragWindow != DockLayout::NoFloat)
    {
        const DockLayout::Floating *floating=m_layout.findFloating(m_dragWindow);

        group=floating?floating->root:DockLayout::NoNode;
    }

    const DockLayout::Node *groupNode=m_layout.node(group);

    if(!groupNode || (groupNode->kind != DockLayout::Kind::Group))
        return false;
    for(const DockPanel *panel:draggedPanels())
    {
        if(!panel->canDockTo(onto, target.area))
            return false;
    }
    return trial.dockGroup(group, node, target.area, edge?EdgeShare:LeafShare);
}

std::vector<const DockPanel *> DockSpace::draggedPanels() const
{
    std::vector<const DockPanel *> panels;

    if(m_dragPanel)
    {
        panels.push_back(m_dragPanel);
        return panels;
    }

    std::vector<String> ids;

    if(m_dragWindow != DockLayout::NoFloat)
    {
        for(const String &id:m_layout.panels())
        {
            if(m_layout.floatingOf(m_layout.groupOf(id)) == m_dragWindow)
                ids.push_back(id);
        }
    }
    else if(const DockLayout::Node *group=m_layout.node(m_dragGroup))
        ids=group->panels;
    for(const String &id:ids)
    {
        if(const DockPanel *panel=findPanel(id))
            panels.push_back(panel);
    }
    return panels;
}

DockSpace::DropTarget DockSpace::targetAt(const Point &at)
{
    DropTarget target;

    for(int k=1; k < 5; ++k)
    {
        if(m_allowed[internal::DockDragOverlay::FirstEdge+k-1] && contains(edgeTargetRect(Areas[k]), at))
        {
            target.kind=DropTarget::Kind::Edge;
            target.area=Areas[k];
            return target;
        }
    }

    // the group under the mouse: a floating window's, the topmost window's
    // first, else the main tree's; never one of the dragged window's
    DockLayout::NodeId under=DockLayout::NoNode;
    int underZ=-1;

    for(const auto &entry:m_groups)
    {
        internal::DockGroup *group=entry.second;

        if(!group->visible() || !contains(group->getCanvasBounds(), at))
            continue;

        const DockLayout::FloatId window=m_layout.floatingOf(entry.first);

        if((window != DockLayout::NoFloat) && (window == m_dragWindow))
            continue;

        const int z=(window == DockLayout::NoFloat)?0:1+m_windows[window]->getZIndex();

        if(z > underZ)
        {
            under=entry.first;
            underZ=z;
        }
    }
    if(under != m_compassGroup)
    {
        m_compassGroup=under;
        for(int k=0; k < 5; ++k)
        {
            DropTarget leaf;

            leaf.kind=DropTarget::Kind::Leaf;
            leaf.group=under;
            leaf.area=Areas[k];
            m_allowed[k]=(under != DockLayout::NoNode) && dropAllowed(leaf);
        }
    }
    if(under == DockLayout::NoNode)
        return target;
    for(int k=0; k < 5; ++k)
    {
        if(m_allowed[k] && contains(compassTargetRect(under, Areas[k]), at))
        {
            target.kind=DropTarget::Kind::Leaf;
            target.group=under;
            target.area=Areas[k];
            return target;
        }
    }
    return target;
}

void DockSpace::showTargets(DockLayout::NodeId group, const DropTarget &target)
{
    if(!m_overlay)
        return;
    for(int k=0; k < 5; ++k)
    {
        internal::DockDragOverlay::Target t;

        t.shown=(group != DockLayout::NoNode) && m_allowed[k];
        if(t.shown)
        {
            t.rect=compassTargetRect(group, Areas[k]);
            t.hot=(target.kind == DropTarget::Kind::Leaf) && (target.area == Areas[k]);
        }
        m_overlay->setTarget(k, t);
    }
    for(int k=1; k < 5; ++k)
    {
        const int i=internal::DockDragOverlay::FirstEdge+k-1;
        internal::DockDragOverlay::Target t;

        t.shown=m_allowed[i];
        if(t.shown)
        {
            t.rect=edgeTargetRect(Areas[k]);
            t.hot=(target.kind == DropTarget::Kind::Edge) && (target.area == Areas[k]);
        }
        m_overlay->setTarget(i, t);
    }
    m_overlay->setPreview(previewRect(target), target.kind != DropTarget::Kind::None);
}

void DockSpace::beginDrag(DockPanel *panel, DockLayout::NodeId group, const Point &at)
{
    Canvas *canvas=getCanvas();

    if(!canvas || canvas->inputCapture())
        return;

    // the press ends here, its look given back: the drag holds the input now
    if(Button *button=gweni_cast<Button>(m_pressSource))
        button->setDepressed(false);
    if(MouseFocus == m_pressSource)
        MouseFocus=nullptr;
    m_pressSource=nullptr;

    m_dragging=true;
    m_dragPanel=panel;
    m_dragGroup=panel?DockLayout::NoNode:group;
    m_dragWindow=DockLayout::NoFloat;
    m_target=DropTarget();
    m_compassGroup=DockLayout::NoNode;
    m_dragAt=at;
    for(int k=1; k < 5; ++k)
    {
        DropTarget edge;

        edge.kind=DropTarget::Kind::Edge;
        edge.area=Areas[k];
        m_allowed[internal::DockDragOverlay::FirstEdge+k-1]=dropAllowed(edge);
    }

    if(!m_overlay)
    {
        m_overlay=canvas->newChild<internal::DockDragOverlay>();
        m_overlay->m_space=this;
        m_overlay->setHidden(true);
        canvas->addOverlay(m_overlay);
    }
    m_overlay->setBounds(0, 0, canvas->getWidth(), canvas->getHeight());
    // a window's drag shows it once it has moved past the threshold
    if(!m_windowArmed)
        m_overlay->setHidden(false);

    m_capture.space=this;
    m_captureCanvas=canvas;
    canvas->setInputCapture(&m_capture);
    dragMoved(at);
}

void DockSpace::beginWindowDrag(internal::DockFloatWindow *window, const Point &at)
{
    Canvas *canvas=getCanvas();

    // the title bar's own press lets go: the drag moves the window
    window->releaseTitle();
    if(m_dragging || !canvas || canvas->inputCapture())
        return;
    m_pressSource=nullptr;
    m_windowStart=window->getBounds();
    m_windowHold=Point(at.x-m_windowStart.x, at.y-m_windowStart.y);
    m_windowPress=at;
    m_windowArmed=true;
    beginDrag(nullptr, DockLayout::NoNode, at);
    if(!m_dragging)
    {
        m_windowArmed=false;
        return;
    }
    m_dragWindow=window->getFloat();
    // the edges, worked out again for the window's group
    for(int k=1; k < 5; ++k)
    {
        DropTarget edge;

        edge.kind=DropTarget::Kind::Edge;
        edge.area=Areas[k];
        m_allowed[internal::DockDragOverlay::FirstEdge+k-1]=dropAllowed(edge);
    }
    m_compassGroup=DockLayout::NoNode;
    dragMoved(at);
}

void DockSpace::dragMoved(const Point &at)
{
    if(!m_dragging)
        return;
    m_dragAt=at;
    if(m_dragWindow != DockLayout::NoFloat)
    {
        // a pure move, kept inside the canvas (the window clamps itself)
        if(internal::DockFloatWindow *window=getWindow(m_dragWindow))
            window->moveTo(at.x-m_windowHold.x, at.y-m_windowHold.y);
    }
    if(m_windowArmed)
    {
        const int dx=at.x-m_windowPress.x;
        const int dy=at.y-m_windowPress.y;

        if(dx*dx+dy*dy < DragThreshold*DragThreshold)
            return;
        m_windowArmed=false;
        if(m_overlay)
            m_overlay->setHidden(false);
    }
    m_target=targetAt(at);
    showTargets(m_compassGroup, m_target);
}

void DockSpace::endDrag()
{
    if(!m_dragging)
        return;
    m_dragging=false;
    m_windowArmed=false;
    m_target=DropTarget();
    m_compassGroup=DockLayout::NoNode;
    if(m_captureCanvas && (m_captureCanvas->inputCapture() == &m_capture))
    {
        m_captureCanvas->setInputCapture(nullptr);
        // what was moved or dropped on may be under the resting mouse now
        m_captureCanvas->hoverMayHaveMoved();
    }
    m_captureCanvas=nullptr;
    if(m_overlay)
    {
        for(int i=0; i < internal::DockDragOverlay::TargetCount; ++i)
            m_overlay->setTarget(i, internal::DockDragOverlay::Target());
        m_overlay->setPreview(Rect(), false);
        m_overlay->setHidden(true);
    }
}

bool DockSpace::cancelDrag()
{
    if(!m_dragging)
        return false;

    const DockLayout::FloatId window=m_dragWindow;

    endDrag();
    // a dragged window back where the press found it
    if(internal::DockFloatWindow *control=getWindow(window))
        control->moveTo(m_windowStart.x, m_windowStart.y);
    m_dragWindow=DockLayout::NoFloat;
    return true;
}

Rect DockSpace::floatRectAt(const Point &at) const
{
    // the size the dragged panel or group has now, the press's spot under
    // the mouse at its title's height
    int w=FloatMinWidth;
    int h=FloatMinHeight;
    const auto found=m_groups.find(m_dragPanel?m_layout.groupOf(m_dragPanel->m_id):m_dragGroup);

    if(found != m_groups.end())
    {
        w=std::max(w, found->second->getWidth());
        h=std::max(h, found->second->getHeight());
    }
    Rect rect(at.x-w/2, at.y-12, w, h);

    // inside the canvas, as the window keeps itself
    if(const Canvas *canvas=const_cast<DockSpace *>(this)->getCanvas())
    {
        rect.w=std::min(rect.w, canvas->getWidth());
        rect.h=std::min(rect.h, canvas->getHeight());
        rect.x=std::clamp(rect.x, 0, canvas->getWidth()-rect.w);
        rect.y=std::clamp(rect.y, 0, canvas->getHeight()-rect.h);
    }
    return rect;
}

void DockSpace::dragReleased()
{
    if(!m_dragging)
        return;

    const DropTarget target=m_target;
    DockPanel *panel=m_dragPanel;
    const DockLayout::NodeId group=m_dragGroup;
    const DockLayout::FloatId window=m_dragWindow;
    const Rect floatRect=floatRectAt(m_dragAt);
    std::vector<const DockPanel *> panels=draggedPanels();

    endDrag();
    m_dragWindow=DockLayout::NoFloat;

    bool changed=false;

    if(target.kind == DropTarget::Kind::None)
    {
        if(window != DockLayout::NoFloat)
        {
            // the window stays where it was moved to
            if(internal::DockFloatWindow *control=getWindow(window))
            {
                const Rect rect=control->getBounds();

                if(m_layout.setFloatingRect(window, rect))
                {
                    control->m_applied=rect;
                    layoutChangedByUser();
                }
            }
            return;
        }

        // floats when every panel it holds may
        bool floatable=!panels.empty();
        for(const DockPanel *each:panels)
            floatable=floatable && each->m_floatable;
        if(!floatable)
            return;
        if(panel)
            changed=(m_layout.floatPanel(panel->m_id, floatRect) != DockLayout::NoFloat);
        else
        {
            const DockLayout::FloatId own=m_layout.floatingOf(group);
            const DockLayout::Node *node=m_layout.node(group);

            // a window's root group is floating already: the window moves
            if(node && (node->parent == DockLayout::NoNode) && (own != DockLayout::NoFloat))
                changed=m_layout.setFloatingRect(own, floatRect);
            else
                changed=(m_layout.floatGroup(group, floatRect) != DockLayout::NoFloat);
        }
    }
    else
    {
        const bool edge=(target.kind == DropTarget::Kind::Edge);
        const DockLayout::NodeId node=edge?DockLayout::Root:target.group;
        const float share=edge?EdgeShare:LeafShare;

        if(panel)
            changed=m_layout.dock(panel->m_id, node, target.area, share);
        else if(window != DockLayout::NoFloat)
        {
            const DockLayout::Floating *floating=m_layout.findFloating(window);

            changed=floating && m_layout.dockGroup(floating->root, node, target.area, share);
        }
        else
            changed=m_layout.dockGroup(group, node, target.area, share);
    }
    if(!changed)
        return;
    sync();
    layoutChangedByUser();
}

bool DockSpace::floatPanel(DockPanel *panel, const Rect &rect)
{
    // a floating window is the canvas's: off a canvas there is none to make
    if(!panel || (panel->m_space != this) || !getCanvas() ||
        (m_layout.floatPanel(panel->m_id, rect) == DockLayout::NoFloat))
        return false;
    sync();
    return true;
}

internal::DockFloatWindow *DockSpace::getWindow(DockLayout::FloatId id) const
{
    const auto found=m_windows.find(id);
    return (found != m_windows.end())?found->second:nullptr;
}

internal::DockFloatWindow *DockSpace::getWindow(const DockPanel *panel) const
{
    return panel?getWindow(m_layout.floatingOf(m_layout.groupOf(panel->m_id))):nullptr;
}

void DockSpace::userResizedWindow(internal::DockFloatWindow *window)
{
    const Rect rect=window->getBounds();

    if(!m_layout.setFloatingRect(window->getFloat(), rect))
        return;
    window->m_applied=rect;
    layoutChangedByUser();
}

void DockSpace::userClosedWindow(internal::DockFloatWindow *window)
{
    const DockLayout::Floating *floating=m_layout.findFloating(window->getFloat());
    DockPanel *panel=floating?findPanel(m_layout.shownPanel(floating->root)):nullptr;

    if(panel && panel->m_closable)
        userClose(panel);
    else
        sync();
}

void DockSpace::windowDeleted(internal::DockFloatWindow *window)
{
    auto found=m_windows.find(window->getFloat());

    if((found == m_windows.end()) || (found->second != window))
        return;
    m_windows.erase(found);
    // a press held or a drag begun inside it ends: its tab, group or panel
    // goes with it
    for(Base *at=m_pressSource; at; at=at->getParent())
    {
        if(at == window)
        {
            m_pressSource=nullptr;
            break;
        }
    }
    if(m_dragging)
    {
        const DockLayout::FloatId own=window->getFloat();
        const bool inside=(m_dragWindow == own) ||
            (m_dragPanel && (m_layout.floatingOf(m_layout.groupOf(m_dragPanel->m_id)) == own)) ||
            (!m_dragPanel && (m_dragGroup != DockLayout::NoNode) && (m_layout.floatingOf(m_dragGroup) == own));

        if(inside)
        {
            endDrag();
            m_dragPanel=nullptr;
            m_dragGroup=DockLayout::NoNode;
            m_dragWindow=DockLayout::NoFloat;
        }
    }
    // its tree's controls go with it
    for(auto it=m_groups.begin(); it != m_groups.end();)
    {
        if(m_layout.floatingOf(it->first) == window->getFloat())
        {
            it->second->m_space=nullptr;
            it=m_groups.erase(it);
        }
        else
            ++it;
    }
    for(auto it=m_splits.begin(); it != m_splits.end();)
    {
        if(m_layout.floatingOf(it->first) == window->getFloat())
        {
            it->second->m_space=nullptr;
            it=m_splits.erase(it);
        }
        else
            ++it;
    }
    // deleted by the app (not retired): its panels go with it, out of the
    // layout and the space, their own destructors told nothing
    if(m_layout.findFloating(window->getFloat()))
    {
        for(const String &id:m_layout.panels())
        {
            if(m_layout.floatingOf(m_layout.groupOf(id)) != window->getFloat())
                continue;
            if(DockPanel *panel=findPanel(id))
            {
                panel->m_space=nullptr;
                panel->m_tab=nullptr;
                m_panels.erase(id);
            }
            m_layout.remove(id);
        }
    }
}

void DockSpace::Capture::captureMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/)
{
    space->dragMoved(Point(x, y));
}

void DockSpace::Capture::captureMouseButton(int button, bool down)
{
    if((button == 0) && !down)
        space->dragReleased();
}

void DockSpace::Capture::captureKey(int key, bool down)
{
    if(down && (key == keys::Escape))
        space->cancelDrag();
}

void DockSpace::Capture::captureCanvasDeleted(Canvas * /*canvas*/)
{
    space->m_captureCanvas=nullptr;
    space->m_dragging=false;
}

}//namespace controls
}//namespace gweni

namespace gweni
{
namespace controls
{

String DockSpace::saveLayout() const
{
    return m_layout.toJson();
}

bool DockSpace::restoreLayout(const String &json, const PanelFactory &factory)
{
    // read into a copy, so node ids go on counting and bad text changes nothing
    DockLayout next=m_layout;

    if(!next.fromJson(json))
        return false;

    const PanelFactory &make=factory?factory:m_factory;

    // each id the space does not hold is asked for once; an id still not
    // held after that is left out
    for(const String &id:next.panels())
    {
        if(findPanel(id))
            continue;

        DockPanel *made=make?make(this, id):nullptr;

        if(!made || (findPanel(id) != made))
            next.remove(id);
    }
    if(m_dragging)
        cancelDrag();
    m_layout=next;
    sync();
    return true;
}

bool DockSpace::saveWorkspace(const String &name)
{
    if(name.empty())
        return false;
    m_workspaces[name]=saveLayout();
    m_currentWorkspace=name;
    storeWorkspaces();
    return true;
}

bool DockSpace::switchWorkspace(const String &name)
{
    if(!m_workspaces.count(name))
        return false;
    // the current one kept first, so a switch to it restores what shows
    if(!m_currentWorkspace.empty())
        m_workspaces[m_currentWorkspace]=saveLayout();

    const String layout=m_workspaces[name];

    if(!restoreLayout(layout))
        return false;
    m_currentWorkspace=name;
    storeWorkspaces();
    return true;
}

bool DockSpace::removeWorkspace(const String &name)
{
    if(!m_workspaces.erase(name))
        return false;
    if(m_currentWorkspace == name)
        m_currentWorkspace.clear();
    storeWorkspaces();
    return true;
}

std::vector<String> DockSpace::workspaceNames() const
{
    std::vector<String> names;

    for(const auto &entry:m_workspaces)
        names.push_back(entry.first);
    return names;
}

std::optional<String> DockSpace::workspaceLayout(const String &name) const
{
    const auto found=m_workspaces.find(name);

    if(found == m_workspaces.end())
        return std::nullopt;
    return found->second;
}

String DockSpace::workspacesJson() const
{
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);

    writer.StartObject();
    writer.Key("current");
    writer.String(m_currentWorkspace.c_str(), (rapidjson::SizeType)m_currentWorkspace.size());
    writer.Key("workspaces");
    writer.StartObject();
    for(const auto &entry:m_workspaces)
    {
        writer.Key(entry.first.c_str(), (rapidjson::SizeType)entry.first.size());
        writer.String(entry.second.c_str(), (rapidjson::SizeType)entry.second.size());
    }
    writer.EndObject();
    writer.EndObject();
    return String(buffer.GetString(), buffer.GetSize());
}

bool DockSpace::loadWorkspaces(const String &json)
{
    rapidjson::Document doc;

    doc.Parse(json.c_str(), json.size());
    if(doc.HasParseError() || !doc.IsObject())
        return false;

    const auto current=doc.FindMember("current");
    const auto workspaces=doc.FindMember("workspaces");

    if((current == doc.MemberEnd()) || !current->value.IsString() ||
        (workspaces == doc.MemberEnd()) || !workspaces->value.IsObject())
        return false;

    std::map<String, String> read;

    for(const auto &entry:workspaces->value.GetObject())
    {
        DockLayout check;

        if(!entry.value.IsString())
            return false;

        String layout(entry.value.GetString(), entry.value.GetStringLength());

        if(!check.fromJson(layout))
            return false;
        read[String(entry.name.GetString(), entry.name.GetStringLength())]=std::move(layout);
    }

    String name(current->value.GetString(), current->value.GetStringLength());

    if(!name.empty() && !read.count(name))
        return false;
    m_workspaces=std::move(read);
    m_currentWorkspace=name;
    if(!name.empty())
        restoreLayout(m_workspaces[name]);
    return true;
}

void DockSpace::storeWorkspaces() const
{
    if(!m_storageKey.empty())
        platform::storageSet(m_storageKey, workspacesJson());
}

bool DockSpace::setWorkspaceStorageKey(const String &key)
{
    m_storageKey=key;
    if(key.empty())
        return false;

    const std::optional<String> stored=platform::storageGet(key);

    return stored && loadWorkspaces(*stored);
}

}//namespace controls
}//namespace gweni

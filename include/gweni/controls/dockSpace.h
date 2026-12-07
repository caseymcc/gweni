/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#ifndef _gweni_controls_dockspace_h_
#define _gweni_controls_dockspace_h_

#include <gweni/controls/base.h>
#include <gweni/controls/dockLayout.h>
#include <gweni/controls/label.h>
#include <gweni/controls/splitContainer.h>
#include <gweni/controls/tabButton.h>
#include <gweni/controls/tabControl.h>

#include <functional>
#include <memory>
#include <unordered_map>

namespace gweni
{
namespace controls
{

class DockSpace;

//! The bit of \p area in a DockPanel's area masks.
constexpr unsigned dockAreaBit(DockArea area)
{
    return 1u<<static_cast<unsigned>(area);
}

//! Every area: Center, Left, Right, Top and Bottom.
constexpr unsigned AllDockAreas=0x1f;

//! One panel of a DockSpace: the app's id, a title and an icon for its tab,
//! the least and largest size it may be given, and the content, its own
//! children (newChild() on the panel). Made by DockSpace::newPanel(), which
//! registers it under its id; the space moves it into the tab group it is
//! docked in, as that group's page, and back into itself, hidden, while it is
//! not docked. Deleting it takes it out of the space's layout.
//!
//! Its flags: closable (a close button on its tab or title, and
//! DockSpace::close()), floatable (it may be floated, by a drop on nothing or
//! DockSpace::floatPanel()), and the areas it may be docked to, in a group
//! (dockAreaBit() of Center, Left, Right, Top, Bottom) and at the space's
//! edges (Left, Right, Top, Bottom), with an optional filter of the groups.
class GWENI_EXPORT DockPanel: public Base
{
public:
    GWENI_CONTROL(DockPanel, Base);

public:
    //! The panel's look is its content's.
    GWENI_DRAWS_NOTHING

    ~DockPanel() override;

    const String &getId() const { return m_id; }
    DockSpace *getSpace() const { return m_space; }

    void setTitle(const String &title);
    const String &getTitle() const { return m_title; }

    //! An image (a resource name) on its tab, "" for none.
    void setIcon(const String &image);
    const String &getIcon() const { return m_icon; }

    //! Its least and largest size, in units; 0 in an axis for none. The
    //! splits of the space hold its group to them while they have room.
    void setMinimumSize(const Point &size);
    const Point &getMinimumSize() const { return m_minimumSize; }
    void setMaximumSize(const Point &size);
    const Point &getMaximumSize() const { return m_maximumSize; }

    void setClosable(bool closable);
    bool isClosable() const { return m_closable; }
    void setFloatable(bool floatable) { m_floatable=floatable; }
    bool isFloatable() const { return m_floatable; }

    //! The areas of a group it may be docked to (AllDockAreas by default).
    void setDockAreas(unsigned mask) { m_dockAreas=mask; }
    unsigned getDockAreas() const { return m_dockAreas; }
    //! The space's edges it may be docked to (Left, Right, Top and Bottom by
    //! default; Center has no meaning there).
    void setEdgeAreas(unsigned mask) { m_edgeAreas=mask; }
    unsigned getEdgeAreas() const { return m_edgeAreas; }
    //! Which groups it may join or split: called with a panel of the group
    //! and the area. None by default: every group.
    using DockFilter=std::function<bool(const DockPanel *target, DockArea area)>;
    void setDockFilter(DockFilter filter) { m_filter=std::move(filter); }
    //! Whether it may go to \p area of \p target's group (null: the space's
    //! edge), by its masks and its filter.
    bool canDockTo(const DockPanel *target, DockArea area) const;

    //! Whether its group shows its title above it while it is the group's
    //! only shown panel (on by default). Off, such a group shows no header
    //! at all: a document area's panel.
    void setShowTitleBar(bool show);
    bool showsTitleBar() const { return m_showTitleBar; }

    //! Its tab in the group it is docked in, null before it is first docked.
    TabButton *getTabButton() const { return m_tab; }

private:
    friend class DockSpace;

    String m_id;
    String m_title;
    String m_icon;
    DockSpace *m_space=nullptr;
    TabButton *m_tab=nullptr;
    Point m_minimumSize;
    Point m_maximumSize;
    bool m_closable=false;
    bool m_floatable=true;
    bool m_showTitleBar=true;
    unsigned m_dockAreas=AllDockAreas;
    unsigned m_edgeAreas=AllDockAreas & ~dockAreaBit(DockArea::Center);
    DockFilter m_filter;
};

namespace internal
{

class DockGroup;

//! A tab group's title, shown while the group shows one panel (and that
//! panel shows a title): the panel's title, a close button for a closable
//! one, and a double-click folding the group to it or giving it back.
class GWENI_EXPORT DockTitleBar: public Label
{
public:
    GWENI_CONTROL(DockTitleBar, Label);

public:
    void onMouseDoubleClickLeft(int x, int y) override;

    TabCloseButton *getCloseButton() const { return m_close; }

private:
    friend class DockGroup;
    void onClosePressed(event::Info info);

    TabCloseButton *m_close=nullptr;
};

//! A leaf of a DockSpace's tree: a TabControl of its panels, its strip shown
//! while it shows two or more, its title bar while it shows one. Folded
//! (DockSpace::collapse()), its pages are hidden and its splits give it its
//! header's size.
class GWENI_EXPORT DockGroup: public TabControl
{
public:
    GWENI_CONTROL(DockGroup, TabControl);

public:
    DockLayout::NodeId getNode() const { return m_node; }
    DockSpace *getSpace() const { return m_space; }
    DockTitleBar *getTitleBar() const { return m_title; }
    bool isFolded() const { return m_folded; }

    //! A press on a tab: the user's choice of the active panel (and an
    //! unfold of a folded group).
    void onTabPressed(event::Info info) override;

private:
    friend class gweni::controls::DockSpace;
    friend class DockTitleBar;

    void onTabClose(event::Info info);
    //! Folds or unfolds: the pages' frame hidden or shown.
    void setFolded(bool folded);

    DockSpace *m_space=nullptr;
    DockLayout::NodeId m_node=DockLayout::NoNode;
    DockTitleBar *m_title=nullptr;
    bool m_folded=false;
};

//! An inner node of a DockSpace's tree: a SplitContainer whose split is the
//! node's, a folded group's pane at its header's size and a pane that shows
//! nothing taking no room (no bar either).
class GWENI_EXPORT DockSplit: public SplitContainer
{
public:
    GWENI_CONTROL(DockSplit, SplitContainer);

public:
    GWENI_DRAWS_NOTHING

    DockLayout::NodeId getNode() const { return m_node; }

    void layout(skin::Base *skin) override;

protected:
    //! A vertical split with a folded pane places it again once the pane's
    //! preferred height, its header's, is measured.
    void arrange(skin::Base *skin, Dim dim) override;

private:
    friend class gweni::controls::DockSpace;

    void onUserSplit(event::Info info);

    DockSpace *m_space=nullptr;
    DockLayout::NodeId m_node=DockLayout::NoNode;
    //! The pane whose group is folded, or SplitState::NoPane.
    int m_foldedPane=SplitState::NoPane;
};

}//namespace internal

//! A docking workspace: panels in tab groups, the groups in a tree of
//! splits filling the space, each split a SplitContainer with its ratio
//! (docs/architecture.md → "The dock space"). The tree is a DockLayout, the
//! space's data (getLayout()); every operation changes it and then the
//! controls follow it, each split and group a control kept by its node.
//!
//! The app makes its panels with newPanel() and puts them in place with
//! dock(): Center into a panel's group as a tab, Left, Right, Top or Bottom
//! of a panel's group (splitting it), or, with no target, at the space's
//! edge. hide() and show() keep a panel where it is; collapse() folds its
//! group to its header; close() takes a closable panel out (it stays the
//! space's, undocked, until docked again or deleted). The setters fire
//! nothing; onLayoutChanged fires on the user's changes alone (a tab chosen,
//! a split dragged, a group folded, a tab closed), and onPanelClosed when the
//! user closes a panel.
class GWENI_EXPORT DockSpace: public Base
{
public:
    GWENI_CONTROL(DockSpace, Base);

public:
    //! A container: its groups, splits and panels draw themselves.
    GWENI_DRAWS_NOTHING

    ~DockSpace() override;

    //! A new panel registered under \p id, undocked; null for an empty id or
    //! one taken.
    DockPanel *newPanel(const String &id, const String &title);
    //! The panel registered under \p id, or null.
    DockPanel *findPanel(const String &id) const;

    //! Puts \p panel at \p area of \p target's group, or at the space's edge
    //! for a null \p target (the whole space when it is empty, any area);
    //! an edge area gives the new group \p share of its split. False, nothing
    //! changed, for what the layout refuses or the panel's flags do not allow.
    bool dock(DockPanel *panel, DockPanel *target, DockArea area, float share=0.5f);

    bool hide(DockPanel *panel);
    bool show(DockPanel *panel);
    bool isPanelHidden(const DockPanel *panel) const;
    //! Folds the panel's group to its header, or gives it back.
    bool collapse(DockPanel *panel, bool collapsed=true);
    bool isCollapsed(const DockPanel *panel) const;
    //! Makes \p panel its group's shown tab.
    bool activate(DockPanel *panel);
    //! Takes a closable panel out of the layout. Fires nothing.
    bool close(DockPanel *panel);
    bool isDocked(const DockPanel *panel) const;

    //! The bar's thickness of every split, in units (5 by default).
    void setBarSize(int units);
    int getBarSize() const { return m_barSize; }

    const DockLayout &getLayout() const { return m_layout; }

    //! The group control holding \p panel, null when it is not docked.
    internal::DockGroup *getGroup(const DockPanel *panel) const;
    //! The control of a split node, null for none.
    internal::DockSplit *getSplit(DockLayout::NodeId node) const;
    //! The control of the main tree's root, null when it is empty.
    Base *getRootControl() const { return m_rootControl; }

    //! The user changed the layout (info's control this space).
    event::Caller onLayoutChanged;
    //! The user closed a panel (info's control the panel), after it left.
    event::Caller onPanelClosed;

private:
    friend class DockPanel;
    friend class internal::DockGroup;
    friend class internal::DockSplit;
    friend class internal::DockTitleBar;

    //! What the layout says, in controls: every node's control made or kept,
    //! placed, its tabs, title, fold and limits; the panels out of the layout
    //! back in the space, hidden; the controls of nodes gone deleted.
    void sync();
    //! The control for \p node, made or kept, its subtree synced.
    Base *syncNode(DockLayout::NodeId node);
    void syncGroup(internal::DockGroup *group, const DockLayout::Node &node);
    //! A panel's least and largest size in each axis (0: none), of a node's
    //! shown panels.
    struct Limits
    {
        Point minimum;
        Point maximum;
    };
    Limits limitsOf(DockLayout::NodeId node) const;
    //! Puts an undocked panel and its tab back in the space, hidden.
    void park(DockPanel *panel);
    void retire(Base *control);

    void panelChanged(DockPanel *panel);
    void panelDeleted(DockPanel *panel);
    void userActivated(internal::DockGroup *group, TabButton *button);
    void userClose(DockPanel *panel);
    void userFold(internal::DockGroup *group);
    void userSplit(internal::DockSplit *split);
    void layoutChangedByUser();

    DockPanel *panelOfTab(const Base *tab) const;

    DockLayout m_layout;
    std::unordered_map<String, DockPanel *> m_panels;
    std::unordered_map<DockLayout::NodeId, internal::DockGroup *> m_groups;
    std::unordered_map<DockLayout::NodeId, internal::DockSplit *> m_splits;
    Base *m_rootControl=nullptr;
    int m_barSize=5;
    bool m_syncing=false;
    bool m_destroying=false;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_dockspace_h_

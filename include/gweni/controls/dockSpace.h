/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#ifndef _gweni_controls_dockspace_h_
#define _gweni_controls_dockspace_h_

#include <gweni/controls/base.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/dockLayout.h>
#include <gweni/controls/label.h>
#include <gweni/controls/splitContainer.h>
#include <gweni/controls/tabButton.h>
#include <gweni/controls/tabControl.h>
#include <gweni/controls/windowControl.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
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
    //! Whether its group draws its frame round it while it is the group's only
    //! shown panel (on by default). Off, such a group shows no header, no
    //! frame and no margin: the panel is the whole of its pane (a document
    //! area, the demo shell's page area).
    void setFramed(bool framed);
    bool isFramed() const { return m_framed; }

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
    bool m_framed=true;
    unsigned m_dockAreas=AllDockAreas;
    unsigned m_edgeAreas=AllDockAreas & ~dockAreaBit(DockArea::Center);
    DockFilter m_filter;
};

namespace internal
{

class DockGroup;

//! A panel's tab in a DockSpace group: a TabButton whose press, dragged
//! DockSpace::DragThreshold units, starts the panel's drag.
class GWENI_EXPORT DockTab: public TabButton
{
public:
    GWENI_CONTROL(DockTab, TabButton);

public:
    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

    //! Its space, null once the space let go of it (retired, or the space
    //! deleted).
    DockSpace *getSpace() const { return m_space; }

private:
    friend class gweni::controls::DockSpace;
    DockSpace *m_space=nullptr;
};

//! What a DockSpace drag shows, in one canvas overlay: the preview of where
//! the dragged panel or group lands (one slot) and the drop targets, the
//! five of the leaf under the mouse (a compass: Center, Left, Right, Top,
//! Bottom) and the four at the space's edges, the one under the mouse lit.
//! Takes no mouse input; its rects are the canvas's coordinates (it is at
//! the canvas's origin). Hidden while no drag runs.
class GWENI_EXPORT DockDragOverlay: public Base
{
public:
    GWENI_CONTROL(DockDragOverlay, Base);

public:
    ~DockDragOverlay() override;

    //! The targets' order: the compass's Center, Left, Right, Top and Bottom
    //! (DockArea order), then the edges' Left, Right, Top and Bottom.
    static constexpr int TargetCount=9;
    static constexpr int FirstEdge=5;

    struct Target
    {
        Rect rect;
        bool shown=false;
        bool hot=false;
        bool operator==(const Target &o) const { return rect == o.rect && shown == o.shown && hot == o.hot; }
    };

    //! Each marks the overlay (StateChange_Background) only when it changes.
    void setPreview(const Rect &rect, bool shown);
    void setTarget(int i, const Target &target);

    const Rect &getPreview() const { return m_preview; }
    bool isPreviewShown() const { return m_previewShown; }
    const Target &getTarget(int i) const { return m_targets[i]; }

private:
    friend class gweni::controls::DockSpace;

    DockSpace *m_space=nullptr;
    Rect m_preview;
    bool m_previewShown=false;
    Target m_targets[TargetCount];
};

//! A tab group's title, shown while the group shows one panel (and that
//! panel shows a title): the panel's title, a close button for a closable
//! one, and a double-click folding the group to it or giving it back.
class GWENI_EXPORT DockTitleBar: public Label
{
public:
    GWENI_CONTROL(DockTitleBar, Label);

public:
    void onMouseDoubleClickLeft(int x, int y) override;
    //! A press dragged DockSpace::DragThreshold units drags the group.
    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

    TabCloseButton *getCloseButton() const { return m_close; }
    //! The group whose title it is (it is in the group's frame).
    DockGroup *getGroup() const;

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
    ~DockGroup() override;
    DockLayout::NodeId getNode() const { return m_node; }
    DockSpace *getSpace() const { return m_space; }
    DockTitleBar *getTitleBar() const { return m_title; }
    bool isFolded() const { return m_folded; }
    //! Its one shown panel is not framed (DockPanel::setFramed).
    bool isBare() const { return m_bare; }

    //! A press on a tab: the user's choice of the active panel (and an
    //! unfold of a folded group).
    void onTabPressed(event::Info info) override;

    //! A press on the strip around the tabs, dragged DockSpace::DragThreshold
    //! units, drags the group (the strip takes no mouse input of its own).
    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

private:
    friend class gweni::controls::DockSpace;
    friend class DockTitleBar;

    void onTabClose(event::Info info);
    //! Folds or unfolds: the shown page hidden or shown, the header kept.
    void setFolded(bool folded);
    //! No padding and no frame drawn, or the frame one unit in.
    void setBare(bool bare);

    DockSpace *m_space=nullptr;
    DockLayout::NodeId m_node=DockLayout::NoNode;
    DockTitleBar *m_title=nullptr;
    bool m_folded=false;
    bool m_bare=false;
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

    ~DockSplit() override;

    DockLayout::NodeId getNode() const { return m_node; }
    //! Its space, null once the space let go of it (retired, or the space
    //! deleted).
    DockSpace *getSpace() const { return m_space; }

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

//! A floating window of a DockSpace (DockLayout::Floating): a WindowControl
//! on the canvas holding a tree of its own, its title its root group's shown
//! panel's (that group shows no title bar of its own), closable when that
//! panel is. A press on its title bar drags it: it moves as a pure move,
//! kept inside the canvas, and over a target of the space a release docks
//! its root group there (DockSpace::beginWindowDrag).
class GWENI_EXPORT DockFloatWindow: public WindowControl
{
public:
    GWENI_CONTROL(DockFloatWindow, WindowControl);

public:
    ~DockFloatWindow() override;

    DockLayout::FloatId getFloat() const { return m_float; }
    DockSpace *getSpace() const { return m_space; }
    //! The window's title bar, whose press drags it.
    Base *getTitleBar() const { return m_titleBar; }

private:
    friend class gweni::controls::DockSpace;

    void onTitlePress(event::Info info);
    void onResizeEnd(event::Info info);
    void onClosePressed(event::Info info);
    //! Lets go of the title bar's press, so it moves nothing itself.
    void releaseTitle();

    DockSpace *m_space=nullptr;
    DockLayout::FloatId m_float=DockLayout::NoFloat;
    //! The layout's rect the window was last given.
    Rect m_applied;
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
    //! Keeps the panel's group \p units along the split it is in, as that
    //! split resizes (a sidebar's width): the split's fixed size. False when
    //! the group is the root of its tree (in no split).
    bool setPanelSize(DockPanel *panel, int units);
    //! Takes a closable panel out of the layout. Fires nothing.
    bool close(DockPanel *panel);
    bool isDocked(const DockPanel *panel) const;

    //! Takes \p panel (docked or not) out into a floating window at \p rect
    //! (canvas coordinates), whatever its floatable flag (which only the
    //! user's drop honours). False when the layout refuses (it is a window's
    //! only panel already) and off a canvas, which has no window to make.
    bool floatPanel(DockPanel *panel, const Rect &rect);
    //! The floating window holding \p panel, null when it is in the main tree
    //! or not docked.
    internal::DockFloatWindow *getWindow(const DockPanel *panel) const;
    internal::DockFloatWindow *getWindow(DockLayout::FloatId id) const;
    //! The size a panel or a group dropped on nothing floats at, at least.
    static constexpr int FloatMinWidth=200;
    static constexpr int FloatMinHeight=150;

    //! How far a press on a tab, a title or a strip moves before it is a
    //! drag of the panel or the group.
    static constexpr int DragThreshold=5;
    //! A drop target's side, the gap between a compass's targets, and the
    //! edge targets' inset from the space's edges, in units.
    static constexpr int TargetSize=32;
    static constexpr int TargetGap=4;
    static constexpr int EdgeInset=8;
    //! The share a drop beside a group gives the new group, and a drop at the
    //! space's edge.
    static constexpr float LeafShare=0.5f;
    static constexpr float EdgeShare=0.25f;

    //! Where a drag would drop: nothing, an area of a group (Leaf) or an edge
    //! of the space (Edge).
    struct DropTarget
    {
        enum class Kind { None, Leaf, Edge };
        Kind kind=Kind::None;
        DockLayout::NodeId group=DockLayout::NoNode;
        DockArea area=DockArea::Center;
        bool operator==(const DropTarget &o) const { return kind == o.kind && group == o.group && area == o.area; }
        bool operator!=(const DropTarget &o) const { return !(*this == o); }
    };

    //! Whether a drag runs: a panel's (getDraggedPanel()), a group's
    //! (getDraggedGroup()) or a floating window's (getDraggedWindow()). It
    //! holds the canvas's input (an InputCapture): a move shows the targets
    //! and the preview (and moves a dragged window), a release drops, Escape
    //! cancels with nothing changed (a dragged window back where it was). A
    //! panel or group dropped on nothing floats there when floatable (every
    //! panel of the group), and a window stays where it was moved to. A
    //! window's title drag shows and takes targets only once the mouse has
    //! moved DragThreshold from the press.
    bool isDragging() const { return m_dragging; }
    //! The tab, title or strip a press is held on that has not moved
    //! DragThreshold yet (a drag once it does), null with none.
    Base *getPressSource() const { return m_pressSource; }
    DockPanel *getDraggedPanel() const { return m_dragging?m_dragPanel:nullptr; }
    DockLayout::NodeId getDraggedGroup() const { return m_dragging?m_dragGroup:DockLayout::NoNode; }
    DockLayout::FloatId getDraggedWindow() const { return m_dragging?m_dragWindow:DockLayout::NoFloat; }
    const DropTarget &getDropTarget() const { return m_target; }
    //! Ends a drag with nothing changed; false with none.
    bool cancelDrag();
    //! The drag's overlay, made by the first drag, null before.
    internal::DockDragOverlay *getDragOverlay() const { return m_overlay; }

    //! A compass target's rect of \p group's (canvas coordinates), and an
    //! edge target's of the space's.
    Rect compassTargetRect(DockLayout::NodeId group, DockArea area) const;
    Rect edgeTargetRect(DockArea area) const;
    //! Where a drop at \p target puts the dragged panel or group (canvas
    //! coordinates).
    Rect previewRect(const DropTarget &target) const;

    //! \name Saving and restoring
    //! \{
    //! The layout as JSON (DockLayout::toJson()): the tree, its splits, the
    //! panels' ids, the active tabs, the floating windows' rects and the
    //! hidden and collapsed panels.
    String saveLayout() const;
    //! Makes a panel for an id the space does not hold: a panel made with
    //! newPanel(id, ...) on \p space, or null for an id it does not know.
    using PanelFactory=std::function<DockPanel *(DockSpace *space, const String &id)>;
    //! The factory restoreLayout() and the workspaces ask when none is given.
    void setPanelFactory(PanelFactory factory) { m_factory=std::move(factory); }
    //! Puts every panel where \p json (saveLayout()'s) says: the panels the
    //! space holds are moved there, an id it does not hold is asked of
    //! \p factory (else setPanelFactory()'s) once, and one it does not know is
    //! left out; the panels it holds that the layout does not name are
    //! undocked. False, nothing changed, for text that is no layout. Fires
    //! nothing.
    bool restoreLayout(const String &json, const PanelFactory &factory=PanelFactory());

    //! Named workspaces: a layout kept under a name, one of them the current
    //! one. saveWorkspace() keeps the layout under \p name and makes it the
    //! current one; switchWorkspace() keeps the layout under the current name
    //! first, then restores \p name's (false, nothing changed, for a name not
    //! kept), so a switch to the current name changes nothing. The app keeps them (workspacesJson(), loadWorkspaces()), or
    //! the platform's storage does (setWorkspaceStorageKey()). None fires
    //! onLayoutChanged.
    bool saveWorkspace(const String &name);
    bool switchWorkspace(const String &name);
    bool removeWorkspace(const String &name);
    std::vector<String> workspaceNames() const;
    const String &currentWorkspace() const { return m_currentWorkspace; }
    //! The layout kept under \p name.
    std::optional<String> workspaceLayout(const String &name) const;
    //! Every workspace and the current name as one JSON object:
    //! {"current":name,"workspaces":{name:layout,...}}.
    String workspacesJson() const;
    //! Takes what workspacesJson() wrote in place of the kept workspaces, and
    //! restores the current one's layout. False, nothing changed, for text
    //! that is not that.
    bool loadWorkspaces(const String &json);
    //! Keeps the workspaces in platform::storageSet() under \p key, rewritten
    //! on every save, switch and removal, and loads what is stored there now,
    //! restoring the workspace that was current (the last one switched to or
    //! saved). An empty key stops it. Returns whether something was loaded.
    bool setWorkspaceStorageKey(const String &key);
    const String &getWorkspaceStorageKey() const { return m_storageKey; }
    //! \}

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
    friend class internal::DockTab;
    friend class internal::DockDragOverlay;
    friend class internal::DockGroup;
    friend class internal::DockSplit;
    friend class internal::DockTitleBar;
    friend class internal::DockFloatWindow;

    //! What the layout says, in controls: every node's control made or kept,
    //! placed, its tabs, title, fold and limits; the panels out of the layout
    //! back in the space, hidden; the controls of nodes gone deleted.
    void sync();
    //! The control for \p node, made or kept, its subtree synced.
    Base *syncNode(DockLayout::NodeId node);
    void syncGroup(internal::DockGroup *group, const DockLayout::Node &node);
    //! The window of a floating tree, made or kept, its tree synced.
    void syncWindow(const DockLayout::Floating &floating);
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

    //! A press on a drag source (a tab, a title bar, a strip), at canvas
    //! \p at; a move of it, which past DragThreshold starts the drag of
    //! \p panel, or with none of \p group.
    void notePress(Base *source, const Point &at);
    void clearPress(Base *source);
    void pressMoved(Base *source, const Point &at, DockPanel *panel, DockLayout::NodeId group);
    void beginDrag(DockPanel *panel, DockLayout::NodeId group, const Point &at);
    //! A press on a floating window's title bar: its drag, at once.
    void beginWindowDrag(internal::DockFloatWindow *window, const Point &at);
    void userResizedWindow(internal::DockFloatWindow *window);
    void userClosedWindow(internal::DockFloatWindow *window);
    void windowDeleted(internal::DockFloatWindow *window);
    //! Where a panel or group dropped on nothing at \p at floats.
    Rect floatRectAt(const Point &at) const;
    //! The panels a dragged panel, group or window holds.
    std::vector<const DockPanel *> draggedPanels() const;
    //! The canvas is deleting its children: nothing may sync.
    bool tearingDown() const;
    void dragMoved(const Point &at);
    void dragReleased();
    void endDrag();
    //! The target under \p at, and the compass of the group under it.
    DropTarget targetAt(const Point &at);
    //! Whether the drag may drop at \p target (the panel's flags, the layout).
    bool dropAllowed(const DropTarget &target) const;
    //! The overlay shows the compass of \p group (NoNode: none), \p target lit
    //! and its preview.
    void showTargets(DockLayout::NodeId group, const DropTarget &target);

    struct Capture: public InputCapture
    {
        DockSpace *space=nullptr;
        void captureMouseMoved(int x, int y, int deltaX, int deltaY) override;
        void captureMouseButton(int button, bool down) override;
        void captureKey(int key, bool down) override;
        void captureCanvasDeleted(Canvas *canvas) override;
    };

    DockLayout m_layout;
    std::unordered_map<String, DockPanel *> m_panels;
    std::unordered_map<DockLayout::NodeId, internal::DockGroup *> m_groups;
    std::unordered_map<DockLayout::NodeId, internal::DockSplit *> m_splits;
    std::unordered_map<DockLayout::FloatId, internal::DockFloatWindow *> m_windows;
    Base *m_rootControl=nullptr;
    int m_barSize=5;

    PanelFactory m_factory;
    std::map<String, String> m_workspaces;
    String m_currentWorkspace;
    String m_storageKey;
    //! Writes the workspaces to the storage key, when one is set.
    void storeWorkspaces() const;

    // the press that may become a drag, and the drag
    Base *m_pressSource=nullptr;
    Point m_pressAt;
    bool m_dragging=false;
    DockPanel *m_dragPanel=nullptr;
    DockLayout::NodeId m_dragGroup=DockLayout::NoNode;
    DockLayout::FloatId m_dragWindow=DockLayout::NoFloat;
    //! A dragged window's rect at the press, and the press's offset in it.
    Rect m_windowStart;
    Point m_windowHold;
    //! A window's drag whose mouse has not moved DragThreshold from the press
    //! yet: the window follows it, but no target shows or is dropped on (a
    //! click on a title docks nothing).
    bool m_windowArmed=false;
    Point m_windowPress;
    //! The drag's last mouse position (canvas coordinates).
    Point m_dragAt;
    DropTarget m_target;
    DockLayout::NodeId m_compassGroup=DockLayout::NoNode;
    //! The compass's and the edges' targets the drag may drop at, by index.
    bool m_allowed[internal::DockDragOverlay::TargetCount]={};
    Capture m_capture;
    Canvas *m_captureCanvas=nullptr;
    internal::DockDragOverlay *m_overlay=nullptr;
    bool m_syncing=false;
    bool m_destroying=false;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_dockspace_h_

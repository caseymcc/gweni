/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#ifndef _gweni_controls_docklayout_h_
#define _gweni_controls_docklayout_h_

#include <gweni/export.h>
#include <gweni/platforms/platformTypes.h>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace gweni
{
namespace controls
{

//! Where a panel or a group goes relative to a dock target: into a tab group
//! as a tab (Center), or beside the target, splitting it.
enum class DockArea
{
    Center,
    Left,
    Right,
    Top,
    Bottom
};

//! A docking workspace as data, headless: the split tree of the docked
//! panels, the floating windows, each with a tree of its own, and which
//! panels are hidden. No controls live here; a DockSpace keeps one and builds
//! its controls from it, and saveLayout()/restoreLayout() are toJson() and
//! fromJson().
//!
//! A tree is binary: an inner node is a split of two children, side by side
//! (Horizontal) or one above the other (Vertical), with the split as a
//! fraction or one child's fixed size; a leaf is a tab group, an ordered list
//! of panels with an active one. A panel is the app's id, a non-empty string
//! unique in the layout. Node ids are handed out once and never reused, so a
//! view can key its controls by them; they are not saved.
//!
//! A tree never holds an empty group or a split with one child: removing a
//! group's last panel removes the group, and its split is replaced by the
//! other child. A hidden panel stays in its group (show puts it back where it
//! was); a group whose panels are all hidden is not shown, nor is a split
//! neither of whose children is (isShown()). A floating window whose tree is
//! emptied is removed.
//!
//! Every operation returns whether the layout changed, and refuses (false,
//! nothing changed) what it cannot do: an unknown panel or node, an empty id,
//! a move onto itself. None of them reports anything; the view decides what
//! is a user change.
class GWENI_EXPORT DockLayout
{
public:
    using NodeId=int64_t;
    using FloatId=int64_t;

    static constexpr NodeId NoNode=-1;
    //! The main tree's root as a target, whatever node it is, or the empty
    //! tree: an edge area docks beside the whole tree (the space's edge), and
    //! any area docks as the root when the tree is empty.
    static constexpr NodeId Root=-2;
    static constexpr FloatId NoFloat=-1;

    enum class Kind
    {
        Split,
        Group
    };

    enum class Orientation
    {
        Horizontal,  //!< children left and right
        Vertical     //!< children above and below
    };

    struct Node
    {
        Kind kind=Kind::Group;
        NodeId parent=NoNode;

        // A split's.
        Orientation orientation=Orientation::Horizontal;
        NodeId children[2]={NoNode, NoNode};
        //! The first child's share of the split, 0..1.
        float fraction=0.5f;
        //! The child whose size the split keeps (0 or 1), or -1: the fraction.
        int fixedPane=-1;
        int fixedSize=0;

        // A group's.
        std::vector<std::string> panels;
        //! The active panel's id (one of panels).
        std::string active;
        //! Folded to its tab strip.
        bool collapsed=false;
    };

    struct Floating
    {
        FloatId id=NoFloat;
        Rect rect;
        NodeId root=NoNode;
    };

    DockLayout()=default;

    //! Everything removed; the node and float ids go on counting.
    void clear();
    bool empty() const;

    //! The main tree's root, NoNode while it is empty.
    NodeId root() const { return m_root; }
    //! A node, or null for an id not in the layout.
    const Node *node(NodeId id) const;
    //! How many nodes the layout holds, every tree's.
    size_t nodeCount() const { return m_nodes.size(); }
    //! The floating windows, oldest first.
    const std::vector<Floating> &floating() const { return m_floating; }
    const Floating *findFloating(FloatId id) const;
    //! The floating window whose tree holds \p node, or NoFloat (the main
    //! tree's, or no node).
    FloatId floatingOf(NodeId node) const;
    //! The root of the tree holding \p node.
    NodeId treeRoot(NodeId node) const;

    bool contains(const std::string &panel) const;
    //! The group holding \p panel, or NoNode.
    NodeId groupOf(const std::string &panel) const;
    //! Every panel, the main tree's first, each tree in depth-first order.
    std::vector<std::string> panels() const;

    //! Puts \p panel (new, or moved from wherever it is) at \p target:
    //! Center a group as a tab at \p index (the end by default), made the
    //! active one; an edge area beside the target node (a group or a split,
    //! Root the whole main tree), in a new group taking \p share of the new
    //! split. A docked panel is shown. Refused: Center on a split, a panel
    //! moved onto the place it has (Center into its own group, beside its own
    //! group when it is the group's only panel).
    bool dock(const std::string &panel, NodeId target, DockArea area,
        float share=0.5f, size_t index=SIZE_MAX);
    //! Moves a whole group: Center merges its panels into the target group
    //! (after the target's own, the moved group's active panel made the
    //! target's); an edge area puts the group node beside the target, taking
    //! \p share. Its split's parent as the target means beside what is left
    //! of it once the group is out (its sibling). Refused onto itself.
    bool dockGroup(NodeId group, NodeId target, DockArea area, float share=0.5f);

    //! Takes \p panel (new or moved) out into a new floating window at
    //! \p rect, returning its id (NoFloat when refused: the panel is already a
    //! floating window's only one).
    FloatId floatPanel(const std::string &panel, const Rect &rect);
    //! Takes a whole group out into a new floating window. A floating
    //! window's root group is refused (it is floating already).
    FloatId floatGroup(NodeId group, const Rect &rect);
    bool setFloatingRect(FloatId id, const Rect &rect);

    //! Takes \p panel out of the layout (a close).
    bool remove(const std::string &panel);

    //! A hidden panel stays where it is, shown again in place.
    bool setHidden(const std::string &panel, bool hidden);
    bool isHidden(const std::string &panel) const;
    //! Whether a node shows: a group with a panel that is not hidden, a split
    //! with a child that shows.
    bool isShown(NodeId node) const;

    //! Makes \p panel its group's active tab.
    bool setActive(const std::string &panel);
    //! The tab a group shows: its active panel, or when that is hidden the
    //! nearest one after it that is not (else before it); "" when none shows.
    std::string shownPanel(NodeId group) const;

    //! Folds a group to its tab strip, or gives it back.
    bool setCollapsed(NodeId group, bool collapsed);

    //! A split's fraction (clamped to 0..1; fixes no pane from then on), or a
    //! fixed child's size (\p pane -1 goes back to the fraction).
    bool setSplitFraction(NodeId split, float fraction);
    bool setFixedSize(NodeId split, int pane, int units);

    //! Takes out every panel \p keep says no to.
    void prune(const std::function<bool(const std::string &)> &keep);

    //! The layout as JSON: {"version":1,"root":node,"floating":[{"rect":
    //! [x,y,w,h],"root":node}...]}, a split {"split":"horizontal"|"vertical",
    //! "fraction":f[,"fixedPane":i,"fixedSize":n],"children":[a,b]}, a group
    //! {"tabs":[ids],"active":id[,"hidden":[ids]][,"collapsed":true]}. The
    //! same layout gives the same bytes.
    std::string toJson() const;
    //! Reads what toJson() writes, replacing this layout; false (the layout
    //! left as it was) for text that is no such layout. A panel named twice
    //! is kept where it comes first, a group left with no panel and a split
    //! with one child are dropped, unknown keys are ignored.
    bool fromJson(const std::string &text);

private:
    NodeId newNode(Kind kind);
    Node *mut(NodeId id);
    //! Replaces \p old (a root or a child) by \p replacement in its parent,
    //! the main root or its floating window's root.
    void replaceInParent(NodeId old, NodeId replacement);
    //! Takes a panel out of its group, removing the group when it empties.
    void detachPanel(const std::string &panel);
    //! Takes a node out of its tree (its split replaced by the sibling), the
    //! node itself kept, parentless.
    void detachNode(NodeId node);
    //! Puts the parentless \p node beside \p target.
    void insertBeside(NodeId node, NodeId target, DockArea area, float share);
    void removeEmptyFloating();
    void collectPanels(NodeId node, std::vector<std::string> &out) const;

    std::unordered_map<NodeId, Node> m_nodes;
    std::unordered_map<std::string, NodeId> m_panelGroup;
    std::unordered_set<std::string> m_hidden;
    std::vector<Floating> m_floating;
    NodeId m_root=NoNode;
    NodeId m_nextNode=0;
    FloatId m_nextFloat=0;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_docklayout_h_

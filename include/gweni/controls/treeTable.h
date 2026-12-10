/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_controls_treetable_h_
#define _gweni_controls_treetable_h_

#include <gweni/controls/canvas.h>
#include <gweni/controls/dataTable.h>

#include <memory>

#include <unordered_map>

namespace gweni
{
namespace controls
{

class TreeTable;
class TreeTableRow;
class TreeTableReorder;

namespace internal
{

//! A tree row's expand/collapse button: ExpanderSize square, in the tree
//! cell after the row's indent. Its skin renderer draws a surface while it is
//! hovered or pressed and a chevron, right while the node is collapsed and
//! down while it is expanded. A press toggles the node; it neither selects
//! the row nor takes the keyboard focus.
class GWENI_EXPORT TreeTableExpander: public Button
{
public:
    GWENI_CONTROL(TreeTableExpander, Button);

public:
    bool isExpanded() const { return m_expanded; }

    void onPress(event::Info info) override;
    void renderFocus(skin::Base * /*skin*/) override {}

private:
    friend class controls::TreeTableRow;

    //! The node's state as the row shows it: marks this button alone.
    void setExpanded(bool expanded);

    TreeTableRow *m_row=nullptr;
    bool m_expanded=false;
};

}//namespace internal

//! A TreeTable's pooled row: a DataTableRow whose tree cell is indented by
//! its node's depth and holds the expander (hidden for a node with no
//! children, which keeps the indent). A depth change gives the tree cell a
//! new left padding and lays out this row alone; an expansion change marks
//! the expander alone.
class GWENI_EXPORT TreeTableRow: public DataTableRow
{
public:
    GWENI_CONTROL(TreeTableRow, DataTableRow);

public:
    internal::TreeTableExpander *getExpander() const { return m_expander; }
    //! The depth of the node the row shows.
    size_t getDepth() const { return m_depth; }

    //! Whether the row shows a lazy node's "Loading…" placeholder, which is
    //! no node: a press on it selects nothing. Cell contents are hidden until
    //! it binds a node again; their prior visibility is restored before the
    //! app's binder runs.
    bool isPlaceholder() const { return m_placeholder; }

    //! A double-click toggles a parent and activates a leaf (onNodeActivated).
    void onMouseDoubleClickLeft(int x, int y) override;
    void onPress(event::Info info) override;
    //! The expander is drawn and hit-tested inside the tree cell only; the
    //! other children get Label's rects. The row marks the expander itself
    //! when its rect changes, so a new row size marks no cell.
    const Rect *getChildClipRect(const Base *child) const override;

protected:
    //! A placeholder's tree cell temporarily uses TreeTable.Placeholder,
    //! preserving its application source until it shows a node again.
    void updateCellTextColor(int column) override;

    void arrangeHorizontal(skin::Base *skin) override;
    void arrangeVertical(skin::Base *skin) override;

private:
    friend class TreeTable;
    friend class internal::TreeTableExpander;

    //! What the row shows of its node: the tree column, the depth, and
    //! whether it has an expander and in which state.
    void setTreeState(int column, size_t depth, bool hasChildren, bool expanded);
    void setPlaceholder(bool placeholder);
    void expanderPressed();

    TreeTable *m_tree=nullptr;
    internal::TreeTableExpander *m_expander=nullptr;
    int m_treeColumn=0;
    size_t m_depth=0;
    bool m_placeholder=false;
    std::vector<size_t> m_placeholderContents;
    Rect m_expanderClip;
};

//! A hierarchy of records shown through DataTable's source mode. Nodes are
//! data, not controls: only the visible, expanded tree is indexed, and only
//! the viewport's rows have pooled DataTableRows. Columns, the frozen header,
//! grips, stripes, borders and sort notifications are DataTable's.
//!
//! App ids are unique, stable size_t values, also used as handles; Root
//! denotes no parent and cannot be a node's id. Live edits splice the visible
//! preorder and keep the first shown node anchored, with only changed or
//! newly shown nodes bound again. A node may load its children lazily
//! (setHasChildren, onChildrenRequested), showing a placeholder row until the
//! app answers. A column with a comparator sorts every sibling group, the
//! hierarchy kept (setSortComparator).
class GWENI_EXPORT TreeTable: public DataTable
{
public:
    GWENI_CONTROL(TreeTable, DataTable);

public:
    using NodeId=size_t;
    static constexpr NodeId NoNode=static_cast<NodeId>(-1);
    static constexpr NodeId Root=NoNode;

    struct Node
    {
        NodeId id=NoNode;
        NodeId parent=Root;
        std::vector<NodeId> children;
        size_t depth=0;
        bool expanded=false;
        //! True even before children are supplied, if the app says so.
        bool hasChildren=false;
        //! Lazy children: onChildrenRequested has fired for this node (until
        //! resetChildren), and the app has not answered yet.
        bool childrenRequested=false;
        bool loading=false;
    };

    //! A visible row. A lazy node waiting for its children (expanded and
    //! loading) has one placeholder row under it, id NoNode.
    struct VisibleNode
    {
        NodeId id=NoNode;
        size_t depth=0;
    };

    //! Fills the cells of a pooled row for an app id and its tree depth.
    //! As with DataTable's binder, do not move or resize the row.
    //! Assign or clear item-owned row/cell colour sources on every bind.
    //! Placeholders do not call this binder and keep the sources underneath
    //! their temporary dimming; node binding resumes with those sources intact.
    using NodeBinder=std::function<void(DataTableRow *row, NodeId id, size_t depth)>;

    //! Adds a node at the end of its parent's children (Root: another root).
    //! The handle is appId. A duplicate/reserved id or missing parent returns
    //! NoNode and changes nothing. hasChildren may advertise unloaded children.
    NodeId addNode(NodeId parentId, NodeId appId, bool hasChildren=false);
    //! Inserts before child index (Root: a root), clamped to the end.
    //! Same id/parent validation and return value as addNode.
    NodeId insertNode(NodeId parentId, size_t index, NodeId appId);
    //! Inserts the ids as one run. False on a missing parent, reserved or
    //! duplicate id (also within ids), changing nothing; empty ids succeeds
    //! with a valid parent. index is clamped to the end.
    bool insertNodes(NodeId parentId, size_t index, const std::vector<NodeId> &ids);
    //! Removes the node and its entire subtree. A removed selection takes
    //! this subtree's next sibling, previous sibling, then parent (or none),
    //! firing onSelectionChange once. A parent left with no children is a
    //! collapsed leaf (onCollapsed if it was expanded). False for an unknown
    //! id.
    bool removeNode(NodeId id);
    //! Moves the subtree to index in newParent's children after detaching it
    //! (Root: the roots), clamped to the end. Expansion and selection stay
    //! with their nodes, even when hidden at the destination. A move under a
    //! loading node is its answer (the placeholder goes), and an old parent
    //! left with no children is a collapsed leaf. False for unknown
    //! nodes/parents or a move into the node or its descendants.
    bool moveNode(NodeId id, NodeId newParent, size_t index);
    //! The app's fields changed: bind this node again if on screen. While a
    //! sort is active the node also moves to its sorted place among its
    //! siblings (its visible subtree with it), so a rename re-sorts it; if
    //! other siblings were renamed first, their order is checked (linear in
    //! the group) and the group is sorted again whole.
    void nodeChanged(NodeId id);

    //! Lazy children. setHasChildren(id, true) gives a node with no children
    //! an expander; its first expand fires onChildrenRequested (the id as the
    //! info's `integer`) before the node expands. The app answers in that
    //! call or later with insertNodes/insertNode/addNode under it, which put
    //! the children in the place of its one "Loading…" placeholder row in a
    //! single splice; or with no children (insertNodes with none, or
    //! setHasChildren(id, false)), which takes the expander and the
    //! placeholder away and collapses the node (onCollapsed if it had
    //! expanded). A node with children keeps hasChildren whatever this says.
    //! The request fires once per node until resetChildren.
    void setHasChildren(NodeId id, bool hasChildren);
    //! Removes the node's children (their subtrees; a selection among them
    //! moves to the node, firing onSelectionChange once), collapses it
    //! (onCollapsed if it was expanded) and keeps its expander, so its next
    //! expand asks for the children again.
    void resetChildren(NodeId id);
    event::Caller onChildrenRequested;

    //! Sorting across the hierarchy. A column with a comparator (`less` over
    //! app ids; null removes it) sorts every sibling group by it, stably, on
    //! the header's sort cycle (DataTable's: ascending, then descending;
    //! setSortColumn(-1, None) gives back the app's order). Expansion, the
    //! selection and the first shown node are kept. Only the shown, expanded
    //! groups are sorted at once; a collapsed or hidden one is sorted when
    //! it is next shown. Inserts, moves and nodeChanged while sorted go to
    //! their sorted place, and the indexes insertNode and moveNode take are
    //! in the app's order (getNode()->children), not the shown one. Without
    //! a comparator for the sort column the order is the app's and the
    //! header only fires onSortChanged.
    using Comparator=std::function<bool(NodeId a, NodeId b)>;
    void setSortComparator(int column, Comparator less);
    //! With a sort active, nodes with children (advertised ones included)
    //! come before leaves in both directions, as in a file manager.
    void setFoldersFirst(bool foldersFirst);
    bool getFoldersFirst() const { return m_foldersFirst; }
    //! Whether a column with a comparator is the sort column.
    bool isSorted() const;
    //! The parent's children in the order shown (sorted, or the app's). A
    //! collapsed group is sorted by this call if it was stale. The reference
    //! lasts until the next model edit or sort change.
    const std::vector<NodeId> &getShownChildren(NodeId parent);
    size_t getNodeCount() const { return m_nodes.size(); }
    //! The roots in the app's order (Node::children for a node's children).
    const std::vector<NodeId> &getRoots() const { return m_roots; }
    //! Null for an unknown id. The pointer lasts until the next model edit.
    const Node *getNode(NodeId id) const;

    void setNodeBinder(NodeBinder binder);

    //! The units a level of depth indents the tree cell by, and the
    //! expander's side; the tree cell's text starts after both.
    static constexpr int Indent=16;
    //! A loading node's placeholder row's tree cell text.
    static constexpr const char *PlaceholderText="Loading\xE2\x80\xA6";
    static constexpr int ExpanderSize=15;
    //! The column the tree is drawn in (0 by default). Out of range does
    //! nothing.
    void setTreeColumn(int column);
    int getTreeColumn() const { return m_treeColumn; }

    //! Expands the node if it is collapsed, and collapses it if it is
    //! expanded (a leaf: nothing).
    void toggleExpanded(NodeId id);
    //! Fired on Return (any node) or a double-click on a node with no
    //! children, with the id as the info's `integer`.
    event::Caller onNodeActivated;

    //! Expands the node and every node under it that has children, with one
    //! onExpanded per node that changed, building the visible rows once.
    void expandSubtree(NodeId id);

    //! The selection is a node: it stays on it across expand, collapse and
    //! scroll and moves. A move under a collapsed parent keeps the selected
    //! node with NoItem until it shows again. Collapsing an ancestor of
    //! a shown selection moves it to that ancestor (a hidden one stays on
    //! its node), firing
    //! onSelectionChange (DataTable's caller) with the id as the info's
    //! `integer` (NoNode for none) and the row showing it, if any, as its
    //! `control`. A click on a row and the row keys select its node, firing
    //! it too.
    //!
    //! With multi-selection (setSelectionMode(SelectionMode::Multiple)) the
    //! selection is DataTable's set keyed by NodeId (getSelection(),
    //! setSelection()), the item order the shown order: a hidden node stays
    //! selected across a collapse, an expand, a move and a sort, and a
    //! removed node (removeNode, resetChildren) leaves it, firing
    //! onSelectionChange once; a placeholder row is never selected.
    //! getSelectedNode() is then the focus if selected, else the anchor if
    //! selected, else NoNode, and the tree keys act on the focus.
    NodeId getSelectedNode() const;
    //! Selects the node with no event (NoNode: none). A node that is not
    //! shown (an ancestor is collapsed) or unknown is refused, leaving the
    //! selection as it was; it returns whether the node is now selected.
    //! With multi-selection, the set becomes that node alone.
    bool setSelectedNode(NodeId id);
    //! A switch keeps one node selected going back to Single (the focus,
    //! else the anchor, else the lowest id), hidden or not.
    void setSelectionMode(SelectionMode mode) override;
    //! In Single, the selected node, shown or not.
    ItemSelection::Keys getSelection() const override;

    //! The tree keys, besides DataTable's row keys: Right expands a collapsed
    //! parent or else moves to its first child; Left collapses an expanded
    //! node or else moves to its parent; Return activates the selected node;
    //! `*` expands its whole subtree (onChar). With nothing selected they do
    //! nothing.
    bool onKeyRight(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyReturn(bool down) override;
    bool onChar(UnicodeChar c) override;

    //! Changes expansion, firing onExpanded/onCollapsed once if it changed,
    //! even when the node is hidden by an ancestor. Leaves cannot expand.
    void setExpanded(NodeId id, bool expanded);
    bool isExpanded(NodeId id) const;
    //! Changes every parent, with one notification per changed node.
    void expandAll();
    void collapseAll();
    event::Caller onExpanded;
    event::Caller onCollapsed;

    //! Expanded nodes in display order, with roots at depth zero. This vector
    //! is the source-mode item index; insert/erase moves the suffix in memory.
    const std::vector<VisibleNode> &getVisibleNodes() const { return m_visible; }
    NodeId nodeForItem(size_t item) const;
    //! The visible item of id, or NoItem when unknown or hidden. O(visible N).
    size_t itemForNode(NodeId id) const;

    //! The filter. setFilter(query) keeps the nodes whose filter text (the
    //! app's setFilterText function; none matches nothing) holds the query as
    //! a substring, ASCII letters folded (FilteredList::lowerAscii);
    //! setFilter(predicate) keeps those the app's test takes. An empty query
    //! or a null predicate clears it, as clearFilter() does. The shown nodes
    //! are the kept ones and their ancestors, each ancestor of a kept node
    //! expanded; a node's other children are not shown, so a kept folder with
    //! no kept descendant shows nothing when expanded. Only loaded nodes are
    //! searched: a lazy node's children are the app's to supply, and are
    //! filtered as they come. The pass is over every node, once per filter
    //! change (the projection is then spliced, binding only the rows on screen
    //! that show another node); setFilter fires no onExpanded/onCollapsed.
    //!
    //! While filtered, expand and collapse act on the filtered view, and live
    //! edits are filtered: an inserted, moved or changed node shows when it is
    //! kept (its path expanding as it becomes a kept node's), and an ancestor
    //! left with no kept node is hidden. Clearing gives back the expansion
    //! every node had when the filter was set (nodes added since keep theirs).
    //! The selection stays on its nodes throughout, shown or not.
    using FilterText=std::function<String(NodeId id)>;
    using FilterPredicate=std::function<bool(NodeId id)>;
    void setFilterText(FilterText text);
    void setFilter(const String &query);
    void setFilter(FilterPredicate predicate);
    void clearFilter();
    bool isFiltered() const { return m_filter != nullptr; }
    //! The query of a query filter ("" for none or a predicate)
    const String &getFilterQuery() const;
    //! Whether the node matches the filter itself, and whether it is kept (it
    //! or a descendant matches); false for both when not filtered
    bool filterMatches(NodeId id) const;
    bool filterKeeps(NodeId id) const;
    //! The nodes the filter matches
    size_t filterMatchCount() const;

    //! Nodes reparented and reordered by drag and drop (TreeTableReorder, a
    //! VirtualListReorder over the body keyed by NodeId): a drop before,
    //! after or into a node is reported and the app applies it (moveNode,
    //! insertNode). Returns the adapter (its rules, group and handler), made
    //! once and kept; false takes it away (null).
    TreeTableReorder *setNodesReorderable(bool reorderable);
    TreeTableReorder *getNodeReorderable() const;

protected:
    DataTableRow *newSourceRow(Base *parent) override;
    void selectedItemChanged(DataTableRow *row, size_t item, bool doEvents) override;
    void sortOrderChanged() override;

private:
    friend class TreeTableRow;
    friend class TreeTableReorder;

    //! The model owns the source count and its item-to-node binder.
    using DataTable::setItemCount;
    using DataTable::setRowBinder;

    //! The row's tree cell, depth and expander for the node it shows.
    void showNode(TreeTableRow *row, const VisibleNode &node);
    //! The row shows a placeholder: the tree cell "Loading…", the others empty.
    void showPlaceholder(TreeTableRow *row, const VisibleNode &node);
    //! The loading node is answered: with no children its placeholder goes
    //! (and the node collapses), otherwise the caller splices the children
    //! into the placeholder's place. Returns the placeholder's item (NoItem
    //! when not shown) for that splice.
    size_t endLoading(Node &node, bool empty);
    //! Marks a lazy node with nothing yet as requested and loading, so its
    //! expansion shows the placeholder; false when it needs no request.
    static bool beginRequest(Node &node);
    void requestChildren(NodeId id);
    //! The node's children, or its placeholder while it is loading.
    void appendSubtree(std::vector<VisibleNode> &into, NodeId id);
    //! Sorting: the comparator of the sort, with folders first and the
    //! direction applied; where a node goes among its parent's sorted
    //! children (ties in the app's order); the visible item where the shown
    //! child at pos would start (the parent's visible end past the last).
    bool shownLess(NodeId a, NodeId b) const;
    size_t sortedPlace(NodeId parent, const std::vector<NodeId> &order, NodeId id) const;
    size_t shownChildItem(NodeId parent, size_t pos);
    //! The parent's sorted order if it is current, else null.
    std::vector<NodeId> *currentSorted(NodeId parent);
    //! Moves the node to its sorted place among its siblings, its visible
    //! subtree with it. With verify (the app's nodeChanged) the rest of the
    //! group is checked first: other siblings whose keys changed before
    //! their own nodeChanged leave it out of order, and it is sorted again
    //! whole (resortGroup) instead.
    void keepSorted(NodeId id, bool verify);
    //! The parent's group sorted again from the app's order and, if shown,
    //! put in place of its visible run (the same entries, reordered): only
    //! the pooled rows whose node changed are bound again.
    void resortGroup(NodeId parent);
    //! nodeChanged's work; the model's own calls (a parent's expander after
    //! an insert, say) need no check of the rest of the group.
    void refreshNode(NodeId id, bool verify);
    //! A new sort: the shown groups are sorted and the projection is built
    //! again, the first shown node and the selection kept.
    void applySort();
    //! The first shown node and how far into its row the view is, and
    //! putting it back at the top after an edit moved it.
    struct Anchor
    {
        NodeId node=NoNode;
        int into=0;
    };
    Anchor captureAnchor();
    void restoreAnchor(const Anchor &anchor);
    //! One anchor over a whole public edit: the outermost scope captures it
    //! and, as it ends, puts that node back at the top (and the selection's
    //! row in step); the scopes of the steps inside it (a re-sort, a parent
    //! placed again) do nothing, so no step anchors on a top an earlier one
    //! clamped at the list's end. A step taken once the anchored node is gone
    //! (removed with its subtree) anchors on the top it finds.
    class AnchorScope
    {
    public:
        explicit AnchorScope(TreeTable &table);
        ~AnchorScope();
        AnchorScope(const AnchorScope &)=delete;
        AnchorScope &operator=(const AnchorScope &)=delete;

    private:
        TreeTable &m_table;
    };
    //! Drops the store records of these nodes and their whole subtrees.
    //! Returns whether a multi-selection lost a removed node.
    bool eraseRecords(std::vector<NodeId> pending);
    //! Every pooled row shows its node's expansion again (the toggled node's
    //! row is before the changed suffix and is not bound again).
    void syncExpanders(size_t before);
    void rowDoubleClicked(TreeTableRow *row);
    void activateNode(NodeId id);

    //! The visible preorder of these nodes' subtrees, each expanded group in
    //! its shown order (sorted on the way when stale).
    void appendVisible(std::vector<VisibleNode> &into, const std::vector<NodeId> &children);
    size_t subtreeEnd(size_t item) const;
    std::vector<NodeId> &childrenOf(NodeId parent);
    //! Where child index of this parent starts in the visible preorder, or
    //! NoItem when the parent's children are hidden.
    size_t insertionItem(NodeId parent, size_t index) const;
    bool isInSubtree(NodeId id, NodeId ancestor) const;
    //! A parent left with no children becomes a collapsed leaf; true when
    //! it was expanded.
    bool collapseIfEmpty(NodeId parent);
    //! The single-node path uses a stack id, the batch path the app's ids.
    bool insertNodes(NodeId parent, size_t index, const NodeId *ids, size_t count);
    //! Replace only this range; the VirtualList shifts its row associations
    //! and anchor, then the selection and stripes follow without rebinding
    //! rows that kept their nodes.
    void spliceVisible(size_t at, size_t removed, const std::vector<VisibleNode> &added);
    void spliceVisible(size_t at, size_t removed, const VisibleNode *added, size_t count);
    void syncVisibleSelection();
    //! The visible rows changed from firstChanged on, and the selected node
    //! is now `selected` (or none; it may be hidden): the item count, the
    //! selection's item and the pooled rows of the suffix follow.
    void visibleChanged(size_t firstChanged, NodeId selected);
    //! The topmost collapsed ancestor of the node, or the node itself when
    //! every ancestor is expanded: the node that shows in its place.
    NodeId shownAncestor(NodeId id) const;
    //! Fires onSelectionChange for the node selected now.
    void selectionEvent();
    //! The node the tree keys act on: the selection in Single, the focus
    //! (selected or not) in Multiple; and its item, NoItem when hidden.
    NodeId keyNode() const;
    size_t keyItem() const;
    void setAllExpanded(bool expanded);
    void expansionEvent(NodeId id, bool expanded);

    //! The filter's state, only while one is set: each node's match, its
    //! kept children's count and whether it is kept, and the expansion every
    //! node had as the filter was set. Kept beside the store, so an unfiltered
    //! table carries nothing for it.
    struct FilterNode
    {
        bool match=false;
        bool keep=false;
        uint32_t keptChildren=0;
    };
    struct FilterState
    {
        String query;
        FilterPredicate predicate;
        std::unordered_map<NodeId, FilterNode> nodes;
        std::unordered_map<NodeId, bool> savedExpanded;
        size_t matches=0;
    };
    //! An edit while filtered: the projection is not spliced step by step
    //! (its positions assume every child shows) but built again once as the
    //! outermost scope ends, and spliced into place
    class FilterEditScope
    {
    public:
        explicit FilterEditScope(TreeTable &table);
        ~FilterEditScope();
        FilterEditScope(const FilterEditScope &)=delete;
        FilterEditScope &operator=(const FilterEditScope &)=delete;

    private:
        TreeTable &m_table;
    };
    //! An open cell edit names its item by index: a change of the shown rows
    //! moves it to its node's new index (no app code runs inside a splice:
    //! the commit, which calls the app, comes only before a public edit reads
    //! anything). The node no longer shown (pathological: a commit handler
    //! that opened another edit) cancels it in the next update.
    class EditFollowScope
    {
    public:
        explicit EditFollowScope(TreeTable &table);
        ~EditFollowScope();
        EditFollowScope(const EditFollowScope &)=delete;
        EditFollowScope &operator=(const EditFollowScope &)=delete;

    private:
        TreeTable &m_table;
        NodeId m_node;
    };
    //! The node an open edit is on, NoNode for none.
    NodeId editNode() const;
    //! Before a public edit that hides the subtree under `ancestor` (its own
    //! row too with `self`) reads any index: an open edit on a node there is
    //! committed (or cancelled, for a removal), the app's handler running
    //! with every index as it was.
    void endEditUnder(NodeId ancestor, bool self, bool commit);
    void applyFilter(std::unique_ptr<FilterState> filter);
    bool nodeMatches(const FilterState &filter, NodeId id) const;
    bool keptChild(NodeId id) const;
    //! The node's keep from its match and kept children; a change goes to
    //! its parent's count and on up, a parent newly holding a kept child
    //! expanding
    void filterRecheck(NodeId id);
    //! The node (kept or not) joins or leaves its parent's kept count
    void filterAttach(NodeId id);
    void filterDetach(NodeId id);
    //! A new node while filtered: its own state, then attached
    void filterAdd(NodeId id);
    //! The projection built again from the model and spliced in where it
    //! differs from the shown one
    void rebuildProjection();

    std::vector<Node> m_nodes;
    std::unique_ptr<FilterState> m_filter;
    FilterText m_filterText;
    int m_filterEditDepth=0;
    std::unordered_map<NodeId, size_t> m_nodeIndex;
    std::vector<NodeId> m_roots;
    std::vector<VisibleNode> m_visible;
    NodeBinder m_nodeBinder;
    int m_treeColumn=0;
    NodeId m_selectedNode=NoNode;
    //! Keeps the stripes of anchored rows when an odd run changes above them.
    size_t m_stripePhase=0;
    std::vector<Comparator> m_comparators;
    bool m_foldersFirst=false;
    //! A parent's children in the active sort's order (`children` stays the
    //! app's), valid while `generation` is m_sortGeneration, which every
    //! change of the shown order raises: a stale group (collapsed or hidden)
    //! is sorted when it is next shown. Kept beside the store, only for the
    //! groups sorted (the roots' under Root), so an unsorted table's nodes
    //! carry nothing for it; dropped when the sort ends.
    struct SortedGroup
    {
        std::vector<NodeId> order;
        uint32_t generation=0;
    };
    uint32_t m_sortGeneration=1;
    std::unordered_map<NodeId, SortedGroup> m_sortedGroups;
    //! Whether m_visible is in a sort's order (so a sort's end rebuilds it).
    bool m_projectionSorted=false;
    //! The AnchorScopes open and the anchor the outermost one holds.
    int m_anchorDepth=0;
    Anchor m_scopeAnchor;
};

//! The Reorderable of a TreeTable (TreeTable::setNodesReorderable): its shown
//! rows, keyed by NodeId, dropped before, after or into a node. Over a row,
//! its top quarter is the gap before it, its bottom quarter the gap after it
//! and the rest a drop into its node (not for a lazy node's placeholder row).
//! At a gap the depth is read from the cursor's x, a level per Indent from
//! where the tree cell's indent starts, held to what the rows either side
//! allow: from the depth of the row below (0 at the end) to the depth of the
//! row above, or one more when the row above shows its children. A gap at
//! depth d drops after the row above's ancestor at depth d (as the first child
//! of the row above at its depth plus one); the indicator is the gap's bar,
//! indented to d's level, and a drop into a node frames its row
//! (DropIndicatorInto). A drop is the new parent (Root for the roots) and the
//! index in the parent's children in the app's order (Node::children) once
//! the dragged nodes have left it, what moveNode takes; within a sorted tree
//! it is the index of the shown sibling after the gap.
//!
//! A drop into a dragged node or under it is refused (no indicator, the No
//! cursor); a drop where the node is reports nothing. setCanDrop's rule is
//! asked once per change of the place, with the dragged keys, the parent and
//! the index. Escape cancels, as for every Reorderable. A drag selects
//! nothing (a row selects on its release, which the drop takes).
//!
//! With multi-selection, a drag of a selected node drags the selection: every
//! selected node but those under another selected one (they go with it), in
//! the tree's order (the app's, depth first), taken as the drag starts; the
//! veil is over the pressed node's row. A drag of a node that is not selected
//! drags it alone.
//!
//! A collapsed node with children (or advertised ones, setHasChildren) that a
//! drop would go into for ExpandDelay seconds of the canvas clock expands
//! (a canvas timer, set as the place becomes it and cancelled as it changes),
//! asking a lazy node for its children (onChildrenRequested); the place stays
//! into it. Auto-scroll is Reorderable's: the cursor in the viewport's top or
//! bottom band scrolls the tree.
class GWENI_EXPORT TreeTableReorder: public VirtualListReorder
{
public:
    using NodeId=TreeTable::NodeId;

    //! The variant of a drop into the item after the gap; any other variant
    //! is the depth at the gap
    static constexpr uint32_t IntoVariant=0xffffffffu;

    //! One drop, as setOnNodesDropped's handler gets it: the dragged keys of
    //! `source` (its NodeIds when it is a tree, in their shown order), dropped
    //! on `target` under `parent` (TreeTable::Root for a root) at `index`, the
    //! index in parent's children once the dragged nodes have left them.
    struct NodeDrop
    {
        Reorderable *source=nullptr;
        std::vector<uint64_t> keys;
        TreeTable *target=nullptr;
        NodeId parent=TreeTable::Root;
        size_t index=0;
    };

    using CanDropNodes=std::function<bool(Reorderable *source, const std::vector<uint64_t> &keys,
        NodeId parent, size_t index)>;
    using NodesDropHandler=std::function<void(const NodeDrop &)>;

    //! How long a drop into a collapsed node is held before it expands
    static constexpr double ExpandDelay=0.7;

    explicit TreeTableReorder(TreeTable *tree);
    ~TreeTableReorder() override;

    TreeTable *getTree() const { return m_tree; }

    //! Asked once per change of the drop place; none takes every place but a
    //! dragged node's own subtree
    void setCanDrop(CanDropNodes canDrop) { m_canDropNodes=std::move(canDrop); }
    //! Called once per drop on this tree, not for one that leaves the node
    //! where it is
    void setOnNodesDropped(NodesDropHandler handler) { m_onNodesDropped=std::move(handler); }

    //! The keys of this tree's drag (empty when none is live from it)
    const std::vector<uint64_t> &draggedKeys() const { return m_dragKeys; }
    //! The collapsed node waiting to expand (NoNode for none)
    NodeId expandPending() const { return m_expandNode; }

    //! While this tree is the drop target and shows a place: the parent and
    //! index a drop there gives, whether it is into a node, and the depth of
    //! the dropped nodes there. NoNode / NoItem otherwise.
    NodeId dropParent() const;
    size_t dropIndex() const;
    bool dropsInto() const;
    size_t dropDepth() const;

protected:
    uint64_t keyAt(size_t index) const override;
    size_t gapAt(Point local) const override;
    size_t itemAt(Point local) const override;
    uint32_t variantAt(size_t gap, Point local) const override;
    uint32_t variantAfterEdit(size_t gap, uint32_t variant) const override;
    bool allowsDrop(Reorderable *source, size_t gap, uint32_t variant) override;
    Rect indicatorRect(size_t gap, uint32_t variant) const override;
    bool indicatorFramesItem(size_t gap, uint32_t variant) const override;
    bool reportDrop(Reorderable *source, size_t sourceIndex, size_t gap, uint32_t variant) override;
    void gapChanged() override;
    void dragChanged() override;

private:
    //! The drag's keys: the pressed node, or the selection holding it
    void takeDragKeys();
    void cancelExpand();
    void expandHeld();

    //! A drop place resolved: the parent, the index in its app-order children
    //! once the dragged nodes left, and the depth the nodes get
    struct Place
    {
        bool valid=false;
        NodeId parent=TreeTable::Root;
        size_t index=0;
        size_t depth=0;
    };
    Place resolve(Reorderable *source, size_t gap, uint32_t variant) const;
    //! The depths a gap allows, [min, max]
    void depthRange(size_t gap, size_t &minDepth, size_t &maxDepth) const;
    //! Where depth 0's indent starts in the panel
    int indentOrigin() const;
    //! The dragged keys of \p source
    static std::vector<uint64_t> keysOf(Reorderable *source);
    //! Whether the place is under a dragged node of this tree's own drag
    bool intoOwnSubtree(Reorderable *source, const std::vector<uint64_t> &keys, NodeId parent) const;

    TreeTable *m_tree;
    CanDropNodes m_canDropNodes;
    NodesDropHandler m_onNodesDropped;
    std::vector<uint64_t> m_dragKeys;
    NodeId m_expandNode=TreeTable::NoNode;
    TimerHandle m_expandTimer;
    //! Read by the timer's function, so one firing after this is gone does nothing
    std::shared_ptr<bool> m_alive=std::make_shared<bool>(true);
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_treetable_h_

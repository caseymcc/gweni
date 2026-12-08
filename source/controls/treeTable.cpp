/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include <gweni/controls/treeTable.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/reorderable.h>
#include <gweni/controls/filteredList.h>

#include <algorithm>
#include <climits>
#include <optional>
#include <unordered_set>
#include <utility>

namespace gweni
{
namespace controls
{

namespace internal
{

///////////////////////////////////////////////////////////////////////////
//TreeTableExpander

// A glyph with no caption, as a TreeNode's toggle: a fixed square that takes
// the mouse but no keyboard focus.
GWENI_CONTROL_CONSTRUCTOR(TreeTableExpander)
{
    setTabable(false);
    setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    setSize(TreeTable::ExpanderSize, TreeTable::ExpanderSize);
}

void TreeTableExpander::onPress(event::Info info)
{
    ParentClass::onPress(info);

    if(m_row)
        m_row->expanderPressed();
}

void TreeTableExpander::setExpanded(bool expanded)
{
    if(m_expanded == expanded)
        return;

    m_expanded=expanded;
    // the chevron's direction, this button only
    addStateChange(StateChange_Background);
}

}//namespace internal

///////////////////////////////////////////////////////////////////////////
//TreeTableRow

// The expander is made with the row, so binding a parent to a pooled row
// later shows it and makes nothing. It is owner-placed in the tree cell.
GWENI_CONTROL_CONSTRUCTOR(TreeTableRow)
{
    m_expander=newChild<internal::TreeTableExpander>();
    m_expander->m_row=this;
    m_expander->setPlacement(Placement::Owner);
    m_expander->setHidden(true);
}

// The tree cell's text starts past the indent and the expander's column, a
// leaf's too, so siblings' text lines up whether they have children or not:
// a child's expander is under its parent's text.
void TreeTableRow::setTreeState(int column, size_t depth, bool hasChildren, bool expanded)
{
    if(column != m_treeColumn)
    {
        if(Label *previous=getCell(m_treeColumn))
            previous->setPadding(Padding(CellPaddingX, CellPaddingY, CellPaddingX, CellPaddingY));
        m_treeColumn=column;
        invalidate();
    }

    if(Label *cell=getCell(column))
    {
        const int left=CellPaddingX+static_cast<int>(depth)*TreeTable::Indent+TreeTable::Indent;

        cell->setPadding(Padding(left, CellPaddingY, CellPaddingX, CellPaddingY));
    }

    if(depth != m_depth)
    {
        m_depth=depth;
        // the expander's place
        invalidate();
    }

    m_expander->setHidden(!hasChildren);
    m_expander->setExpanded(expanded);
}

// Only a change marks anything: a node bound to a row that showed a node
// sets nothing here.
void TreeTableRow::setPlaceholder(bool placeholder)
{
    if(placeholder == m_placeholder)
        return;

    // Cell contents installed by the app must neither draw nor take input
    // while a placeholder shows. The Label's own caption still draws.
    // Keep only the ids we hide, so an already-hidden child stays hidden and
    // deleting a child while the request is pending leaves no dangling pointer.
    for(int column=0; column < getCellCount(); ++column)
    {
        const Label *cell=getCell(column);

        for(Base *child : cell->getActualChildren())
        {
            if(child == cell->getTextControl())
                continue;
            if(placeholder)
            {
                if(!child->hidden())
                {
                    m_placeholderContents.push_back(child->getControlId());
                    child->setHidden(true);
                }
            }
            else if(std::find(m_placeholderContents.begin(), m_placeholderContents.end(),
                child->getControlId()) != m_placeholderContents.end())
                child->setHidden(false);
        }
    }
    if(!placeholder)
    {
        m_placeholderContents.clear();
        // This caption belongs to the placeholder. A binder that fills the
        // tree cell with widgets may leave its Label caption empty.
        setCellText(m_treeColumn, String());
    }
    m_placeholder=placeholder;
    updateColors();
}

// DataTableRow's cell colours, with a placeholder's tree cell dimmer: set once
// per cell, so a colour that stays marks nothing.
void TreeTableRow::updateColors()
{
    Selectable::updateColors();

    const Color &color=getTextColor();

    for(int column=0; column < getCellCount(); ++column)
    {
        const bool dim=m_placeholder && column == m_treeColumn && getSkin();

        getCell(column)->setTextColor(dim?getSkin()->Colors.TreeTable.Placeholder:color);
    }
}

void TreeTableRow::onPress(event::Info info)
{
    if(m_placeholder)
        return;
    ParentClass::onPress(info);
}

void TreeTableRow::expanderPressed()
{
    if(!m_tree)
        return;

    m_tree->toggleExpanded(m_tree->nodeForItem(m_tree->itemForRow(this)));
}

void TreeTableRow::onMouseDoubleClickLeft(int x, int y)
{
    ParentClass::onMouseDoubleClickLeft(x, y);

    // a double-click that opened a cell's editor edits; it toggles nothing
    if(m_tree && !isDisabled() && !doubleClickEdited())
        m_tree->rowDoubleClicked(this);
}

const Rect *TreeTableRow::getChildClipRect(const Base *child) const
{
    return child == m_expander?&m_expanderClip:ParentClass::getChildClipRect(child);
}

// The expander after the tree cell's padding and the indent, clipped to the
// cell: a column narrower than the indent cuts it, as it cuts the text. A new
// clip with the same bounds still re-stamps its slots.
void TreeTableRow::arrangeHorizontal(skin::Base *skin)
{
    ParentClass::arrangeHorizontal(skin);

    Rect clip(0, m_expanderClip.y, 0, m_expanderClip.h);
    int x=0;

    if(Label *cell=getCell(m_treeColumn))
    {
        clip.x=cell->getX();
        clip.w=cell->getWidth();
        x=cell->getX()+CellPaddingX+static_cast<int>(m_depth)*TreeTable::Indent;
    }

    placeChild(m_expander, x, m_expander->getY(), TreeTable::ExpanderSize, m_expander->getHeight());

    if(!(clip == m_expanderClip))
    {
        m_expanderClip=clip;
        m_expander->addStateChangeRecursive(StateChange_Geometry);
    }
}

void TreeTableRow::arrangeVertical(skin::Base *skin)
{
    ParentClass::arrangeVertical(skin);

    const int size=std::min(TreeTable::ExpanderSize, getHeight());
    const Rect clip(m_expanderClip.x, 0, m_expanderClip.w, getHeight());

    placeChild(m_expander, m_expander->getX(), (getHeight()-size)/2, m_expander->getWidth(), size);

    if(!(clip == m_expanderClip))
    {
        m_expanderClip=clip;
        m_expander->addStateChangeRecursive(StateChange_Geometry);
    }
}

///////////////////////////////////////////////////////////////////////////
//TreeTable

GWENI_CONTROL_CONSTRUCTOR(TreeTable)
{
    DataTable::setRowBinder([this](DataTableRow *row, size_t item)
        {
            if(item >= m_visible.size())
                return;

            const VisibleNode node=m_visible[item];
            TreeTableRow *treeRow=gweni_cast<TreeTableRow>(row);

            if(treeRow)
                showNode(treeRow, node);
            // a placeholder is no node: the app's binder is not asked
            if(node.id == NoNode)
                return;
            if(m_nodeBinder)
                m_nodeBinder(row, node.id, node.depth);
        });
    // the multi-selection's keys are the nodes, a placeholder none
    setItemKeys([this](size_t item) { return static_cast<uint64_t>(nodeForItem(item)); },
        [this](uint64_t key) { return itemForNode(static_cast<NodeId>(key)); });
    setUnselectableKey(static_cast<uint64_t>(NoNode));
}

DataTableRow *TreeTable::newSourceRow(Base *parent)
{
    TreeTableRow *row=parent->newChild<TreeTableRow>();

    row->m_tree=this;
    return row;
}

void TreeTable::showNode(TreeTableRow *row, const VisibleNode &visible)
{
    if(visible.id == NoNode)
    {
        showPlaceholder(row, visible);
        return;
    }

    const Node *node=getNode(visible.id);

    row->setPlaceholder(false);
    row->setTreeState(m_treeColumn, visible.depth, node && node->hasChildren, node && node->expanded);
}

// The placeholder is at its loading node's child depth, with no expander; the
// node binder may have filled every cell, so they are emptied.
void TreeTable::showPlaceholder(TreeTableRow *row, const VisibleNode &visible)
{
    row->setTreeState(m_treeColumn, visible.depth, false, false);
    for(int column=0; column < row->getCellCount(); ++column)
        row->setCellText(column, column == m_treeColumn?String(PlaceholderText):String());
    row->setPlaceholder(true);
    // a tree column changed under a row that already was one
    row->updateColors();
}

// The rows before the changed suffix keep their nodes, but one of them may be
// the node whose expansion changed: its expander shows the new state. The
// suffix's rows are bound again, which shows theirs.
void TreeTable::syncExpanders(size_t before)
{
    for(Base *control : getVirtualBody()->getRows())
    {
        const size_t item=getVirtualBody()->itemForRow(control);

        if(item == NoItem || item >= before || item >= m_visible.size())
            continue;
        if(TreeTableRow *row=gweni_cast<TreeTableRow>(control))
            showNode(row, m_visible[item]);
    }
}

void TreeTable::setTreeColumn(int column)
{
    if(column < 0 || column >= getColumnCount() || column == m_treeColumn)
        return;

    m_treeColumn=column;
    syncExpanders(m_visible.size());
}

void TreeTable::toggleExpanded(NodeId id)
{
    if(const Node *node=getNode(id))
        setExpanded(id, !node->expanded);
}

void TreeTable::rowDoubleClicked(TreeTableRow *row)
{
    const NodeId id=nodeForItem(itemForRow(row));
    const Node *node=getNode(id);

    if(!node)
        return;

    if(node->hasChildren)
        toggleExpanded(id);
    else
        activateNode(id);
}

void TreeTable::activateNode(NodeId id)
{
    event::Info info(this);

    info.integer=id;
    onNodeActivated.call(this, info);
}

const TreeTable::Node *TreeTable::getNode(NodeId id) const
{
    const auto found=m_nodeIndex.find(id);

    return found == m_nodeIndex.end()?nullptr:&m_nodes[found->second];
}

TreeTable::NodeId TreeTable::addNode(NodeId parentId, NodeId appId, bool hasChildren)
{
    // The insert and the leaf turning a folder may each place nodes again:
    // one anchor over both, so the second does not anchor on a top the
    // first clamped at the list's end.
    std::optional<AnchorScope> anchor;

    if(hasChildren)
        anchor.emplace(*this);

    // While filtered, the leaf turning a folder (keepSorted's move) is
    // built again with the insert, never spliced on its own
    const FilterEditScope filterEdit(*this);
    const NodeId id=insertNode(parentId, NoItem, appId);

    if(id != NoNode && hasChildren)
    {
        m_nodes[m_nodeIndex.at(id)].hasChildren=true;
        refreshNode(id, false);
    }
    return id;
}

std::vector<TreeTable::NodeId> &TreeTable::childrenOf(NodeId parent)
{
    return parent == Root?m_roots:m_nodes[m_nodeIndex.at(parent)].children;
}

size_t TreeTable::insertionItem(NodeId parent, size_t index) const
{
    const Node *node=getNode(parent);
    const auto &children=parent == Root?m_roots:node->children;

    if(parent != Root && (!node->expanded || itemForNode(parent) == NoItem))
        return NoItem;

    if(index < children.size())
        return itemForNode(children[index]);
    if(parent == Root)
        return m_visible.size();
    return subtreeEnd(itemForNode(parent));
}

TreeTable::NodeId TreeTable::insertNode(NodeId parent, size_t index, NodeId appId)
{
    return insertNodes(parent, index, &appId, 1)?appId:NoNode;
}

bool TreeTable::insertNodes(NodeId parent, size_t index, const std::vector<NodeId> &ids)
{
    return insertNodes(parent, index, ids.data(), ids.size());
}

bool TreeTable::insertNodes(NodeId parent, size_t index, const NodeId *ids, size_t count)
{
    if(parent != Root && !getNode(parent))
        return false;

    const FilterEditScope filterEdit(*this);

    // Validate the entire batch before modifying either the hierarchy or its
    // projection. The common one-node edit needs no duplicate-check set.
    std::unordered_set<NodeId> unique;

    for(size_t i=0; i < count; ++i)
    {
        const NodeId id=ids[i];

        if(id == NoNode || m_nodeIndex.count(id)
            || (count > 1 && !unique.insert(id).second))
            return false;
    }
    // The first insert under a loading node is the app's answer: its children
    // take the placeholder's place, or with none the expander goes.
    const bool answer=parent != Root && getNode(parent)->loading;
    size_t placeholder=NoItem;

    if(answer)
        placeholder=endLoading(m_nodes[m_nodeIndex.at(parent)], count == 0);
    if(count == 0)
        return true;

    index=std::min(index, childrenOf(parent).size());

    const bool priorEmpty=childrenOf(parent).empty();
    const size_t at=answer?placeholder:insertionItem(parent, index);
    const size_t replaced=answer?1:0;
    const size_t depth=parent == Root?0:getNode(parent)->depth+1;
    std::vector<VisibleNode> visible;

    if(at != NoItem && count > 1)
        visible.reserve(count);
    for(size_t i=0; i < count; ++i)
    {
        const NodeId id=ids[i];
        Node node;

        node.id=id;
        node.parent=parent;
        node.depth=depth;
        m_nodeIndex.emplace(id, m_nodes.size());
        m_nodes.push_back(std::move(node));
        if(at != NoItem && count > 1)
            visible.push_back({id, depth});
    }

    // The node store may have moved while the batch was appended.
    auto &siblings=childrenOf(parent);

    siblings.insert(siblings.begin()+index, ids, ids+count);
    if(parent != Root)
        m_nodes[m_nodeIndex.at(parent)].hasChildren=true;
    if(m_filter)
    {
        for(size_t i=0; i < count; ++i)
            filterAdd(ids[i]);
    }

    // Sorted: a group that had no children is sorted whole and shown as one
    // run (a lazy node's answer in its placeholder's place); otherwise each
    // node goes to its sorted place, a splice each.
    std::vector<NodeId> *order=isSorted()?currentSorted(parent):nullptr;
    const bool anchorBatch=order && at != NoItem && count > 1;
    // A per-id splice can clamp against a list still missing later ids:
    // the anchor is put back once all are shown and the parent's new key is
    // placed.
    std::optional<AnchorScope> anchor;

    if(anchorBatch)
        anchor.emplace(*this);

    if(isSorted() && priorEmpty)
    {
        m_sortedGroups.erase(parent);
        if(at != NoItem)
        {
            std::vector<VisibleNode> run;

            appendVisible(run, getShownChildren(parent));
            spliceVisible(at, replaced, run);
        }
    }
    else if(order)
    {
        for(size_t i=0; i < count; ++i)
        {
            const size_t pos=sortedPlace(parent, *order, ids[i]);

            order->insert(order->begin()+pos, ids[i]);
            if(at != NoItem)
            {
                const VisibleNode single{ids[i], depth};

                spliceVisible(shownChildItem(parent, pos+1), 0, &single, 1);
            }
        }
    }
    else if(at != NoItem)
    {
        if(count == 1)
        {
            const VisibleNode single{ids[0], depth};

            spliceVisible(at, replaced, &single, 1);
        }
        else
            spliceVisible(at, replaced, visible);
    }
    refreshNode(parent, false);
    return true;
}

// A parent whose last child went is a leaf: no expander, and not expanded
// (so Left and onCollapsed see a leaf). True when it was expanded, for the
// caller's onCollapsed once the edit is done. Its row is bound again by the
// caller's refresh.
bool TreeTable::collapseIfEmpty(NodeId parent)
{
    if(parent == Root)
        return false;

    Node &node=m_nodes[m_nodeIndex.at(parent)];

    if(!node.children.empty())
        return false;

    const bool wasExpanded=node.expanded;

    node.hasChildren=false;
    node.expanded=false;
    return wasExpanded;
}

bool TreeTable::isInSubtree(NodeId id, NodeId ancestor) const
{
    for(const Node *node=getNode(id); node; node=getNode(node->parent))
    {
        if(node->id == ancestor)
            return true;
    }
    return false;
}

bool TreeTable::removeNode(NodeId id)
{
    endEditUnder(id, true, false);

    const Node *node=getNode(id);

    if(!node)
        return false;

    const FilterEditScope filterEdit(*this);
    const NodeId parent=node->parent;
    auto &siblings=childrenOf(parent);
    const auto found=std::find(siblings.begin(), siblings.end(), id);
    const bool selected=isInSubtree(m_selectedNode, id);

    // the siblings as shown: a removed selection takes the one next to it,
    // so a stale or absent group (a collapsed parent) is sorted first
    if(selected && isSorted())
        getShownChildren(parent);

    std::vector<NodeId> *order=currentSorted(parent);
    const std::vector<NodeId> &shown=order?*order:siblings;
    const size_t index=static_cast<size_t>(std::find(shown.begin(), shown.end(), id)-shown.begin());
    // the splice may clamp at the list's end before the parent's new key
    // (a child count) places it again
    std::optional<AnchorScope> anchor(std::in_place, *this);

    if(selected)
        m_selectedNode=index+1 < shown.size()?shown[index+1]
            :index > 0?shown[index-1]:parent;
    if(order)
        order->erase(order->begin()+index);
    filterDetach(id);
    siblings.erase(found);

    const bool emptied=collapseIfEmpty(parent);

    const size_t item=itemForNode(id);

    if(item != NoItem)
        spliceVisible(item, subtreeEnd(item)-item, {});

    const bool erasedSelected=eraseRecords({id});
    syncVisibleSelection();
    refreshNode(parent, false);
    anchor.reset();
    if(emptied)
        expansionEvent(parent, false);
    if(selected || erasedSelected)
        selectionEvent();
    return true;
}

// Swap/pop just the removed subtrees' records, keeping every surviving id's
// store lookup current; neither a store rebuild nor a recursive walk.
bool TreeTable::eraseRecords(std::vector<NodeId> pending)
{
    const bool multi=isMultiSelect() && !getItemSelection().getSelection().empty();
    bool erasedSelected=false;

    while(!pending.empty())
    {
        const NodeId next=pending.back();
        const size_t at=m_nodeIndex.at(next);

        pending.pop_back();
        if(multi && getItemSelection().contains(static_cast<uint64_t>(next)))
            erasedSelected=deselectKey(static_cast<uint64_t>(next)) || erasedSelected;
        const auto &children=m_nodes[at].children;

        pending.insert(pending.end(), children.begin(), children.end());
        if(at != m_nodes.size()-1)
        {
            m_nodes[at]=std::move(m_nodes.back());
            m_nodeIndex.at(m_nodes[at].id)=at;
        }
        m_nodes.pop_back();
        m_nodeIndex.erase(next);
        if(!m_sortedGroups.empty())
            m_sortedGroups.erase(next);
        if(m_filter)
        {
            const auto state=m_filter->nodes.find(next);

            if(state != m_filter->nodes.end())
            {
                m_filter->matches-=state->second.match ? 1 : 0;
                m_filter->nodes.erase(state);
            }
            m_filter->savedExpanded.erase(next);
        }
    }
    return erasedSelected;
}

void TreeTable::setHasChildren(NodeId id, bool hasChildren)
{
    const auto found=m_nodeIndex.find(id);

    if(found == m_nodeIndex.end())
        return;

    Node &node=m_nodes[found->second];

    // a node with children shows them whatever the app advertises
    if(!node.children.empty() || node.hasChildren == hasChildren)
        return;

    const bool wasExpanded=node.expanded;

    {
        // while filtered, keepSorted's move is built again, never spliced:
        // its next shown sibling may be one the filter hides
        const FilterEditScope filterEdit(*this);

        if(node.loading)
        {
            endLoading(node, true);
            return;
        }
        node.hasChildren=hasChildren;
        node.expanded=node.expanded && hasChildren;

        AnchorScope anchor(*this);

        refreshNode(id, false);
    }
    if(wasExpanded && !hasChildren)
        expansionEvent(id, false);
}

bool TreeTable::beginRequest(Node &node)
{
    if(!node.hasChildren || !node.children.empty() || node.childrenRequested)
        return false;

    node.childrenRequested=true;
    node.loading=true;
    return true;
}

void TreeTable::requestChildren(NodeId id)
{
    event::Info info(this);

    info.integer=id;
    onChildrenRequested.call(this, info);
}

// The placeholder is the row right after its shown, expanded node. An empty
// answer removes it and collapses the node, binding the node's row again for
// its expander; the reference is not used past the splice, whose binders may
// add nodes.
size_t TreeTable::endLoading(Node &node, bool empty)
{
    const NodeId id=node.id;
    size_t item=NoItem;

    node.loading=false;
    if(node.expanded)
    {
        const size_t at=itemForNode(id);

        if(at != NoItem)
            item=at+1;
    }
    if(!empty)
        return item;

    const bool wasExpanded=node.expanded;

    {
        AnchorScope anchor(*this);

        node.hasChildren=false;
        node.expanded=false;
        if(item != NoItem)
            spliceVisible(item, 1, {});
        refreshNode(id, false);
    }
    if(wasExpanded)
        expansionEvent(id, false);
    return NoItem;
}

// One splice takes the node's visible subtree (its children or placeholder)
// away; then the records go, as a removeNode of each child would drop them.
void TreeTable::resetChildren(NodeId id)
{
    endEditUnder(id, false, true);

    const auto found=m_nodeIndex.find(id);

    if(found == m_nodeIndex.end())
        return;

    const bool selectionMoved=m_selectedNode != id && isInSubtree(m_selectedNode, id);
    const FilterEditScope filterEdit(*this);
    std::optional<AnchorScope> anchor(std::in_place, *this);
    Node &node=m_nodes[found->second];
    const bool wasExpanded=node.expanded;
    const size_t item=wasExpanded?itemForNode(id):NoItem;
    std::vector<NodeId> children;

    children.swap(node.children);
    m_sortedGroups.erase(id);
    node.expanded=false;
    node.loading=false;
    node.childrenRequested=false;
    node.hasChildren=true;
    if(selectionMoved)
        m_selectedNode=id;
    if(item != NoItem)
    {
        const size_t end=subtreeEnd(item);

        if(end > item+1)
            spliceVisible(item+1, end-item-1, {});
    }
    const bool erasedSelected=eraseRecords(std::move(children));
    if(m_filter)
    {
        m_filter->nodes[id].keptChildren=0;
        filterRecheck(id);
    }
    syncVisibleSelection();
    refreshNode(id, false);
    anchor.reset();
    if(wasExpanded)
        expansionEvent(id, false);
    if(selectionMoved || erasedSelected)
        selectionEvent();
}

bool TreeTable::moveNode(NodeId id, NodeId newParent, size_t index)
{
    if(getNode(id) && (newParent == Root || getNode(newParent)) && !isInSubtree(newParent, id))
        endEditUnder(id, true, true);

    const Node *node=getNode(id);

    if(!node || (newParent != Root && !getNode(newParent)) || isInSubtree(newParent, id))
        return false;

    const NodeId oldParent=node->parent;
    auto &old=childrenOf(oldParent);
    const auto found=std::find(old.begin(), old.end(), id);
    const size_t oldIndex=static_cast<size_t>(found-old.begin());
    const size_t finalSize=childrenOf(newParent).size()-(oldParent == newParent?1:0);

    index=std::min(index, finalSize);
    if(oldParent == newParent && oldIndex == index)
        return true;

    const FilterEditScope filterEdit(*this);

    // Follow the original node through every re-placement, its parents'
    // included: intermediate removals may have clamped the viewport.
    std::optional<AnchorScope> anchor(std::in_place, *this);
    const size_t item=itemForNode(id);

    if(item != NoItem)
        spliceVisible(item, subtreeEnd(item)-item, {});
    if(std::vector<NodeId> *order=currentSorted(oldParent))
        order->erase(std::find(order->begin(), order->end(), id));
    filterDetach(id);
    old.erase(found);

    const bool emptied=collapseIfEmpty(oldParent);

    // sorted: the detach may have changed the old parent's key (a leaf now, a
    // child count dropped), so it is placed again before anything is searched
    // for among its siblings, the moved node among them if it goes there
    keepSorted(oldParent, false);

    // A move under a node still loading is its answer, as an insert is: the
    // moved subtree takes the placeholder's place (only after the detach,
    // which may have shifted it).
    const bool answer=newParent != Root && getNode(newParent)->loading;
    size_t at=answer?endLoading(m_nodes[m_nodeIndex.at(newParent)], false)
        :insertionItem(newParent, index);
    const size_t replaced=answer && at != NoItem?1:0;
    auto &siblings=childrenOf(newParent);

    siblings.insert(siblings.begin()+index, id);
    // sorted: shown at its sorted place, the app's index kept for the order
    // a sort's end gives back (a loading group had none to sort among)
    // (sorted again at once: the group is shown, and a later insert under it
    // needs its current order to find its place)
    if(answer)
    {
        m_sortedGroups.erase(newParent);
        if(isSorted())
            getShownChildren(newParent);
    }
    else if(std::vector<NodeId> *order=currentSorted(newParent))
    {
        const size_t pos=sortedPlace(newParent, *order, id);

        order->insert(order->begin()+pos, id);
        if(at != NoItem)
            at=shownChildItem(newParent, pos+1);
    }
    m_nodes[m_nodeIndex.at(id)].parent=newParent;
    if(newParent != Root)
        m_nodes[m_nodeIndex.at(newParent)].hasChildren=true;
    filterAttach(id);

    // A moved subtree's hidden nodes need the new depth too, so a later
    // expansion agrees with a tree built directly at the destination.
    std::vector<NodeId> pending{id};

    while(!pending.empty())
    {
        Node &next=m_nodes[m_nodeIndex.at(pending.back())];

        pending.pop_back();
        next.depth=next.parent == Root?0:getNode(next.parent)->depth+1;
        pending.insert(pending.end(), next.children.rbegin(), next.children.rend());
    }
    if(at != NoItem)
    {
        std::vector<VisibleNode> visible;

        appendVisible(visible, {id});
        spliceVisible(at, replaced, visible);
    }

    // the new parent's key changed with the insert: placed among siblings
    // whose keys are all current (the old parent's was placed above)
    if(oldParent != newParent)
        refreshNode(newParent, false);
    refreshNode(oldParent, false);
    anchor.reset();
    if(emptied)
        expansionEvent(oldParent, false);
    return true;
}

void TreeTable::nodeChanged(NodeId id)
{
    const FilterEditScope filterEdit(*this);

    if(m_filter && getNode(id))
    {
        FilterNode &state=m_filter->nodes[id];
        const bool match=nodeMatches(*m_filter, id);

        if(match != state.match)
        {
            state.match=match;
            m_filter->matches+=match ? 1 : 0;
            m_filter->matches-=match ? 0 : 1;
            filterRecheck(id);
        }
    }
    refreshNode(id, true);
}

void TreeTable::refreshNode(NodeId id, bool verify)
{
    if(!getNode(id))
        return;
    // its sort key, or (folders first) whether it has children, may have
    // changed: its place among its siblings follows
    keepSorted(id, verify);

    // A hidden/offscreen node costs no layout and no binder call. In
    // particular, building children under an unseen parent never scans the
    // whole visible index just to discover that it has no row.
    for(Base *control : getVirtualBody()->getRows())
    {
        const size_t item=getVirtualBody()->itemForRow(control);

        if(item != NoItem && nodeForItem(item) == id)
        {
            rebindItem(item);
            if(Canvas *canvas=getCanvas())
                canvas->hoverMayHaveMoved();
            return;
        }
    }
}

///////////////////////////////////////////////////////////////////////////
// Sorting across the hierarchy

bool TreeTable::isSorted() const
{
    const int column=getSortColumn();

    return column >= 0 && static_cast<size_t>(column) < m_comparators.size()
        && m_comparators[column] && getSortDirection() != SortDirection::None;
}

void TreeTable::setSortComparator(int column, Comparator less)
{
    if(column < 0)
        return;
    if(static_cast<size_t>(column) >= m_comparators.size())
        m_comparators.resize(column+1);
    m_comparators[column]=std::move(less);
    if(column == getSortColumn())
        applySort();
}

void TreeTable::setFoldersFirst(bool foldersFirst)
{
    if(m_foldersFirst == foldersFirst)
        return;

    m_foldersFirst=foldersFirst;
    applySort();
}

void TreeTable::sortOrderChanged()
{
    applySort();
}

// Folders before leaves in either direction, then the column's order, its
// reverse when descending; std::stable_sort and sortedPlace keep ties in the
// app's order.
bool TreeTable::shownLess(NodeId a, NodeId b) const
{
    if(m_foldersFirst)
    {
        const bool folderA=getNode(a)->hasChildren;
        const bool folderB=getNode(b)->hasChildren;

        if(folderA != folderB)
            return folderA;
    }

    const Comparator &less=m_comparators[getSortColumn()];

    return getSortDirection() == SortDirection::Descending?less(b, a):less(a, b);
}

std::vector<TreeTable::NodeId> *TreeTable::currentSorted(NodeId parent)
{
    if(!isSorted())
        return nullptr;

    const auto found=m_sortedGroups.find(parent);

    return found != m_sortedGroups.end() && found->second.generation == m_sortGeneration?
        &found->second.order:nullptr;
}

// A stale group is sorted from the app's order the first time it is asked
// for, so a collapsed subtree costs nothing until it is shown.
const std::vector<TreeTable::NodeId> &TreeTable::getShownChildren(NodeId parent)
{
    static const std::vector<NodeId> none;

    if(parent != Root && !getNode(parent))
        return none;
    if(!isSorted())
        return childrenOf(parent);
    if(std::vector<NodeId> *order=currentSorted(parent))
        return *order;

    // (map references stay valid as other groups are added)
    SortedGroup &group=m_sortedGroups[parent];

    group.order=childrenOf(parent);
    std::stable_sort(group.order.begin(), group.order.end(), [this](NodeId a, NodeId b) { return shownLess(a, b); });
    group.generation=m_sortGeneration;
    return group.order;
}

// Where stable_sort would put it: after the nodes that sort before it and
// the equal ones before it in the app's order. A scan of the equal run only.
size_t TreeTable::sortedPlace(NodeId parent, const std::vector<NodeId> &order, NodeId id) const
{
    const auto less=[this](NodeId a, NodeId b) { return shownLess(a, b); };
    auto at=std::lower_bound(order.begin(), order.end(), id, less);
    const auto end=std::upper_bound(at, order.end(), id, less);

    if(at != end)
    {
        const std::vector<NodeId> &app=parent == Root?m_roots:getNode(parent)->children;
        const auto appIndex=[&app](NodeId node) { return std::find(app.begin(), app.end(), node)-app.begin(); };
        const auto own=appIndex(id);

        while(at != end && appIndex(*at) < own)
            ++at;
    }
    return static_cast<size_t>(at-order.begin());
}

size_t TreeTable::shownChildItem(NodeId parent, size_t pos)
{
    const std::vector<NodeId> &shown=getShownChildren(parent);

    if(pos < shown.size())
        return itemForNode(shown[pos]);
    return parent == Root?m_visible.size():subtreeEnd(itemForNode(parent));
}

TreeTable::Anchor TreeTable::captureAnchor()
{
    Anchor anchor;
    const int offset=sourceScrollOffset();

    const size_t top=getVirtualBody()->firstVisibleItem();

    anchor.node=nodeForItem(top);
    anchor.into=offset%getRowHeight();
    // a placeholder is no node: its loading node is the row above it
    if(anchor.node == NoNode && top != NoItem && top > 0 && top < m_visible.size())
    {
        anchor.node=m_visible[top-1].id;
        anchor.into+=getRowHeight();
    }
    return anchor;
}

void TreeTable::restoreAnchor(const Anchor &anchor)
{
    const size_t item=itemForNode(anchor.node);

    if(item == NoItem)
        return;

    VirtualList *body=getVirtualBody();

    // a scrollToItem() not yet laid out is where the app wants the view
    if(body->getPendingItem() != NoItem)
        return;

    const size_t before=body->firstVisibleItem();
    const uint64_t target=static_cast<uint64_t>(item)*getRowHeight()+anchor.into;
    const int offset=static_cast<int>(std::min<uint64_t>(target, INT_MAX));

    if(offset == body->getVerticalScrollOffset())
        return;
    body->setVerticalScrollOffset(offset);
    m_stripePhase^=(before^body->firstVisibleItem())%2;
}

TreeTable::AnchorScope::AnchorScope(TreeTable &table)
    : m_table(table)
{
    // a removed anchor (the edit took the top's node away) is taken anew
    // from the top the next step finds
    if(m_table.m_anchorDepth++ == 0 || !m_table.getNode(m_table.m_scopeAnchor.node))
        m_table.m_scopeAnchor=m_table.captureAnchor();
}

TreeTable::AnchorScope::~AnchorScope()
{
    if(--m_table.m_anchorDepth > 0)
        return;
    m_table.restoreAnchor(m_table.m_scopeAnchor);
    m_table.syncVisibleSelection();
}

// Only a group sorted in this generation holds the node; a stale one is
// sorted whole when it is next shown.
void TreeTable::keepSorted(NodeId id, bool verify)
{
    const Node *node=getNode(id);

    if(!node)
        return;

    const NodeId parent=node->parent;
    std::vector<NodeId> *order=currentSorted(parent);

    if(!order)
        return;

    const auto found=std::find(order->begin(), order->end(), id);

    if(found == order->end())
        return;

    const size_t from=static_cast<size_t>(found-order->begin());

    order->erase(found);
    // A binary search needs the others in order. Siblings renamed before
    // their own nodeChanged may have changed keys or formed a new tie run;
    // ties must also follow the app's order. Build its indices once so this
    // verification is linear in the group size, including a group of ties.
    bool resort=false;

    if(verify)
    {
        const std::vector<NodeId> &app=childrenOf(parent);
        std::unordered_map<NodeId, size_t> appIndex;

        appIndex.reserve(app.size());
        for(size_t i=0; i < app.size(); ++i)
            appIndex.emplace(app[i], i);
        resort=!std::is_sorted(order->begin(), order->end(),
            [this, &appIndex](NodeId a, NodeId b)
            {
                if(shownLess(a, b))
                    return true;
                return !shownLess(b, a) && appIndex.at(a) < appIndex.at(b);
            });
    }
    if(resort)
    {
        resortGroup(parent);
        return;
    }

    const size_t to=sortedPlace(parent, *order, id);

    order->insert(order->begin()+to, id);
    if(to == from)
        return;

    const size_t item=itemForNode(id);

    if(item == NoItem)
        return;

    const AnchorScope anchor(*this);
    // One scope round both splices: the first takes the edited node out
    // and only the second puts it back.
    const EditFollowScope editFollow(*this);
    const size_t end=subtreeEnd(item);
    const std::vector<VisibleNode> moved(m_visible.begin()+item, m_visible.begin()+end);

    spliceVisible(item, end-item, {});
    spliceVisible(shownChildItem(parent, to+1), 0, moved);
}

// A hidden group is only made stale: it is sorted when next shown. A shown
// one keeps its entries, so its run is rewritten in place, no item count or
// row shifted, and only the rows whose node changed are bound again.
void TreeTable::resortGroup(NodeId parent)
{
    m_sortedGroups.erase(parent);

    size_t start=0;
    size_t end=m_visible.size();

    if(parent != Root)
    {
        const Node *node=getNode(parent);
        const size_t item=itemForNode(parent);

        if(!node || !node->expanded || node->loading || item == NoItem)
            return;
        start=item+1;
        end=subtreeEnd(item);
    }

    std::vector<VisibleNode> run;

    run.reserve(end-start);
    appendVisible(run, getShownChildren(parent));
    if(run.size() != end-start)
        return;

    std::optional<AnchorScope> anchor(std::in_place, *this);
    const EditFollowScope editFollow(*this);
    std::vector<size_t> changed;

    for(Base *control : getVirtualBody()->getRows())
    {
        const size_t item=getVirtualBody()->itemForRow(control);

        if(item != NoItem && item >= start && item < end
            && (m_visible[item].id != run[item-start].id || m_visible[item].depth != run[item-start].depth))
            changed.push_back(item);
    }
    std::copy(run.begin(), run.end(), m_visible.begin()+start);
    for(size_t item : changed)
        rebindItem(item);
    anchor.reset();
    if(!changed.empty())
    {
        if(Canvas *canvas=getCanvas())
            canvas->hoverMayHaveMoved();
    }
}

// A new generation makes every group stale; the shown ones are sorted as
// the projection is built again, which binds the pooled rows from the first
// item whose node changed on (those above it keep their binding). The
// first shown node goes back to the top and the selection,
// shown or not, stays on its node.
void TreeTable::applySort()
{
    ++m_sortGeneration;
    // every group is stale now; with no sort none is needed again
    if(!isSorted())
        m_sortedGroups.clear();
    if(!isSorted() && !m_projectionSorted)
        return;
    m_projectionSorted=isSorted();

    std::optional<AnchorScope> anchor(std::in_place, *this);
    std::vector<VisibleNode> visible;

    visible.reserve(m_visible.size());
    appendVisible(visible, getShownChildren(Root));

    size_t first=0;

    while(first < visible.size() && first < m_visible.size() && visible[first].id == m_visible[first].id)
        ++first;
    if(first == visible.size() && first == m_visible.size())
        return;

    const EditFollowScope editFollow(*this);
    m_visible.swap(visible);

    bool rebound=false;

    for(Base *control : getVirtualBody()->getRows())
    {
        const size_t item=getVirtualBody()->itemForRow(control);

        if(item != NoItem && item >= first && item < m_visible.size())
        {
            rebindItem(item);
            rebound=true;
        }
    }
    // (the scope restores the anchor before the sync: the stripe phase it
    // moves is what the sync applies)
    anchor.reset();
    if(rebound)
    {
        if(Canvas *canvas=getCanvas())
            canvas->hoverMayHaveMoved();
    }
}

void TreeTable::setNodeBinder(NodeBinder binder)
{
    m_nodeBinder=std::move(binder);
    rebind();
}

TreeTable::NodeId TreeTable::nodeForItem(size_t item) const
{
    return item < m_visible.size()?m_visible[item].id:NoNode;
}

size_t TreeTable::itemForNode(NodeId id) const
{
    if(!getNode(id))
        return NoItem;

    const auto found=std::find_if(m_visible.begin(), m_visible.end(),
        [id](const VisibleNode &node) { return node.id == id; });

    return found == m_visible.end()?NoItem:static_cast<size_t>(found-m_visible.begin());
}

size_t TreeTable::subtreeEnd(size_t item) const
{
    const size_t depth=m_visible[item].depth;
    size_t end=item+1;

    while(end < m_visible.size() && m_visible[end].depth > depth)
        ++end;
    return end;
}

void TreeTable::syncVisibleSelection()
{
    syncSourceRows(itemForNode(m_selectedNode), m_stripePhase);
}

void TreeTable::spliceVisible(size_t at, size_t removed, const std::vector<VisibleNode> &added)
{
    spliceVisible(at, removed, added.data(), added.size());
}

void TreeTable::spliceVisible(size_t at, size_t removed, const VisibleNode *added, size_t count)
{
    if(removed == 0 && count == 0)
        return;
    // an edit while filtered: built again once it is done
    if(m_filter && m_filterEditDepth > 0)
        return;

    const EditFollowScope editFollow(*this);
    sourceScrollOffset();
    VirtualList *body=getVirtualBody();
    const size_t top=body->firstVisibleItem();

    m_visible.erase(m_visible.begin()+at, m_visible.begin()+at+removed);
    if(count > 0)
        m_visible.insert(m_visible.begin()+at, added, added+count);
    // Grow before shrinking for any replacement, so the list never clamps
    // the offset to a temporarily shorter content height at its end. If the
    // top lies inside the old range, its removal puts the first new row there.
    if(removed > 0 && count > 0)
    {
        body->insertItems(at+removed, count);
        body->removeItems(at, removed);
    }
    else
    {
        body->removeItems(at, removed);
        body->insertItems(at, count);
    }
    m_stripePhase^=(top^body->firstVisibleItem())%2;
    syncVisibleSelection();
}

// Iterative preorder, so a hierarchy deeper than the process stack still
// works. Only expanded descendants are visited, in the app's child order.
void TreeTable::appendVisible(std::vector<VisibleNode> &into,
    const std::vector<NodeId> &children)
{
    std::vector<NodeId> pending(children.rbegin(), children.rend());

    while(!pending.empty())
    {
        const NodeId id=pending.back();
        const Node &node=m_nodes[m_nodeIndex.at(id)];

        pending.pop_back();
        if(m_filter && !keptChild(id))
            continue;
        into.push_back({id, node.depth});
        if(node.expanded && node.loading)
            into.push_back({NoNode, node.depth+1});
        else if(node.expanded)
        {
            const std::vector<NodeId> &shown=getShownChildren(id);

            pending.insert(pending.end(), shown.rbegin(), shown.rend());
        }
    }
}

void TreeTable::appendSubtree(std::vector<VisibleNode> &into, NodeId id)
{
    const Node *node=getNode(id);

    if(!node)
        return;
    if(node->loading)
        into.push_back({NoNode, node->depth+1});
    else
        appendVisible(into, getShownChildren(id));
}

// The item count takes care of rows newly shown or hidden by a changed range.
// Pooled rows still showing an index in the suffix now show another node:
// refresh those alone. Rows before the insertion/removal keep their content.
// A row bound again in place may show or hide its expander under a resting
// mouse, so the hover is hit-tested again after the layout.
// Bulk expansion can replace the whole projection. Unlike a splice, its
// unchanged prefix keeps its indexes and only the suffix is bound again.
void TreeTable::visibleChanged(size_t firstChanged, NodeId selected)
{
    getVirtualBody()->setItemCount(m_visible.size());
    m_selectedNode=selected;
    syncSourceRows(itemForNode(selected), m_stripePhase);

    bool rebound=false;

    for(Base *control : getVirtualBody()->getRows())
    {
        const size_t item=getVirtualBody()->itemForRow(control);

        if(item != NoItem && item >= firstChanged && item < m_visible.size())
        {
            rebindItem(item);
            rebound=true;
        }
    }

    if(rebound)
    {
        if(Canvas *canvas=getCanvas())
            canvas->hoverMayHaveMoved();
    }
}

bool TreeTable::isExpanded(NodeId id) const
{
    const Node *node=getNode(id);

    return node && node->expanded;
}

void TreeTable::expansionEvent(NodeId id, bool expanded)
{
    event::Info info(this);

    info.integer=id;
    (expanded?onExpanded:onCollapsed).call(this, info);
}

void TreeTable::setExpanded(NodeId id, bool expanded)
{
    if(!expanded)
        endEditUnder(id, false, true);

    const auto found=m_nodeIndex.find(id);

    if(found == m_nodeIndex.end())
        return;

    std::optional<AnchorScope> anchor;

    if(expanded && beginRequest(m_nodes[found->second]))
    {
        // Asked before the node expands, so an answer in the handler expands
        // it with its children, and an empty one leaves it a collapsed leaf.
        // Its new sort key may move it while the list still lacks its children.
        // The handler's own edits are steps inside this anchor.
        anchor.emplace(*this);
        requestChildren(id);

        const Node *now=getNode(id);

        if(!now || now->expanded || !now->hasChildren)
            // The handler may have completed the expansion itself.
            return;
    }

    Node &node=m_nodes[m_nodeIndex.at(id)];

    if(node.expanded == expanded || (expanded && !node.hasChildren))
        return;
    node.expanded=expanded;

    const size_t item=itemForNode(id);

    bool selectionMoved=false;

    if(item != NoItem)
    {
        syncExpanders(item+1);

        const size_t at=item+1;
        if(expanded)
        {
            std::vector<VisibleNode> children;

            appendSubtree(children, id);
            if(!children.empty())
            {
                spliceVisible(at, 0, children);
            }
        }
        else
        {
            const size_t end=subtreeEnd(item);

            if(end > at)
            {
                // a shown selected descendant hides: the collapsed node takes
                // it (one hidden already, under a collapsed descendant, stays
                // on its node, as collapseAll keeps it)
                const auto selectedShown=[this](const VisibleNode &shown) { return shown.id == m_selectedNode; };

                if(m_selectedNode != id && m_selectedNode != NoNode
                    && std::any_of(m_visible.begin()+at, m_visible.begin()+end, selectedShown))
                {
                    m_selectedNode=id;
                    selectionMoved=true;
                }
                spliceVisible(at, end-at, {});
            }
        }
    }
    anchor.reset();
    expansionEvent(id, expanded);
    if(selectionMoved)
        selectionEvent();
}

// A bulk change builds the projection once and binds only its changed suffix,
// instead of performing one vector insert and one invalidation per parent.
void TreeTable::setAllExpanded(bool expanded)
{
    if(!expanded)
        endEditUnder(Root, false, true);

    std::vector<NodeId> changed;
    std::vector<NodeId> requests;

    for(Node &node : m_nodes)
    {
        if(node.expanded != expanded && (!expanded || node.hasChildren))
        {
            if(expanded && beginRequest(node))
                requests.push_back(node.id);
            node.expanded=expanded;
            changed.push_back(node.id);
        }
    }
    if(changed.empty())
        return;

    std::vector<VisibleNode> visible;

    visible.reserve(expanded?m_nodes.size():m_roots.size());
    appendVisible(visible, getShownChildren(Root));

    size_t first=0;

    while(first < visible.size() && first < m_visible.size()
        && visible[first].id == m_visible[first].id)
        ++first;

    // A shown selection a collapse hides goes to the node shown in its place;
    // one hidden already (moved under a collapsed node) stays on its node.
    const NodeId selected=m_selectedNode;
    const bool wasShown=selected != NoNode && itemForNode(selected) != NoItem;
    const NodeId shown=wasShown?shownAncestor(selected):selected;

    if(first < visible.size() || first < m_visible.size())
    {
        const EditFollowScope editFollow(*this);
        m_visible.swap(visible);
        visibleChanged(first, shown);
    }
    else
        m_selectedNode=shown;
    syncExpanders(first);

    for(NodeId id : changed)
        expansionEvent(id, expanded);
    if(m_selectedNode != selected)
        selectionEvent();
    // a bulk expansion shows the placeholders first, then asks
    for(NodeId id : requests)
    {
        if(getNode(id))
            requestChildren(id);
    }
}

TreeTable::NodeId TreeTable::shownAncestor(NodeId id) const
{
    NodeId shown=id;

    for(const Node *node=getNode(id); node && node->parent != Root;)
    {
        node=getNode(node->parent);
        if(node && !node->expanded)
            shown=node->id;
    }
    return shown;
}

// Every node under it with children expanded, then its visible subtree built
// once and put in place of the one it had.
void TreeTable::expandSubtree(NodeId id)
{
    if(!getNode(id))
        return;

    std::vector<NodeId> changed;
    std::vector<NodeId> requests;
    std::vector<NodeId> pending{id};

    while(!pending.empty())
    {
        Node &node=m_nodes[m_nodeIndex.at(pending.back())];

        pending.pop_back();
        if(node.hasChildren && !node.expanded)
        {
            if(beginRequest(node))
                requests.push_back(node.id);
            node.expanded=true;
            changed.push_back(node.id);
        }
        pending.insert(pending.end(), node.children.rbegin(), node.children.rend());
    }
    if(changed.empty())
        return;

    const size_t item=itemForNode(id);

    if(item != NoItem)
    {
        syncExpanders(item+1);

        const size_t at=item+1;
        const size_t end=subtreeEnd(item);
        std::vector<VisibleNode> children;

        appendSubtree(children, id);

        // the subtree's shown rows go out and come back with the rest: a
        // first shown row among them stays at the top
        const AnchorScope anchor(*this);

        spliceVisible(at, end-at, children);
    }

    for(NodeId changedId : changed)
        expansionEvent(changedId, true);
    for(NodeId requested : requests)
    {
        if(getNode(requested))
            requestChildren(requested);
    }
}

TreeTable::NodeId TreeTable::getSelectedNode() const
{
    if(!isMultiSelect())
        return m_selectedNode;

    const ItemSelection &selection=getItemSelection();

    for(const std::optional<uint64_t> &end : {selection.focus(), selection.anchor()})
    {
        if(end && selection.contains(*end))
            return static_cast<NodeId>(*end);
    }
    return NoNode;
}

TreeTable::NodeId TreeTable::keyNode() const
{
    if(!isMultiSelect())
        return m_selectedNode;

    const std::optional<uint64_t> focus=getItemSelection().focus();
    const NodeId id=focus?static_cast<NodeId>(*focus):NoNode;

    return getNode(id)?id:NoNode;
}

size_t TreeTable::keyItem() const
{
    return isMultiSelect()?itemForNode(keyNode()):getSelectedItem();
}

void TreeTable::setSelectionMode(SelectionMode mode)
{
    if(mode == getSelectionMode())
        return;
    if(mode == SelectionMode::Multiple)
    {
        DataTable::setSelectionMode(mode);
        // the set is seeded with the shown selected item's node; a hidden
        // selected node too
        if(getSelection().empty() && getNode(m_selectedNode))
            setSelection({static_cast<uint64_t>(m_selectedNode)});
        m_selectedNode=NoNode;
        syncVisibleSelection();
        return;
    }

    // the one node Single keeps, hidden or not
    ItemSelection kept=getItemSelection();

    kept.setSelectionMode(SelectionMode::Single);
    DataTable::setSelectionMode(mode);

    const ItemSelection::Keys &keys=kept.getSelection();
    const NodeId id=keys.empty()?NoNode:static_cast<NodeId>(*keys.begin());

    m_selectedNode=getNode(id)?id:NoNode;
    syncVisibleSelection();
}

ItemSelection::Keys TreeTable::getSelection() const
{
    if(isMultiSelect())
        return DataTable::getSelection();

    ItemSelection::Keys keys;

    if(m_selectedNode != NoNode)
        keys.insert(static_cast<uint64_t>(m_selectedNode));
    return keys;
}

bool TreeTable::setSelectedNode(NodeId id)
{
    if(isMultiSelect())
    {
        if(id != NoNode && itemForNode(id) == NoItem)
            return false;
        setSelection(id == NoNode?std::vector<uint64_t>{}:std::vector<uint64_t>{static_cast<uint64_t>(id)});
        return true;
    }
    if(id == NoNode)
    {
        DataTable::setSelectedItem(NoItem, false);
        m_selectedNode=NoNode;
        return true;
    }

    const size_t item=itemForNode(id);

    if(item == NoItem)
        return false;

    DataTable::setSelectedItem(item, false);
    m_selectedNode=id;
    return true;
}

// The item is the visible index: the node it shows is the selection.
void TreeTable::selectedItemChanged(DataTableRow *row, size_t item, bool doEvents)
{
    // the cell focus ring follows the selection; the events are this one's
    DataTable::selectedItemChanged(row, item, false);
    // the set is DataTable's, placeholders already left out
    if(isMultiSelect())
    {
        if(doEvents)
            selectionEvent();
        return;
    }

    // A placeholder is no node: a key moving down passes over it to the row
    // after it, anything else (up, End onto it) lands on its loading node,
    // the row before it. The row after a placeholder is always a node.
    if(item < m_visible.size() && m_visible[item].id == NoNode)
    {
        const size_t from=itemForNode(m_selectedNode);
        const bool down=from != NoItem && from < item && item+1 < m_visible.size();
        const size_t to=down?item+1:item-1;

        DataTable::setSelectedItem(to, doEvents && nodeForItem(to) != m_selectedNode);
        return;
    }

    m_selectedNode=nodeForItem(item);

    if(doEvents)
        selectionEvent();
}

void TreeTable::selectionEvent()
{
    event::Info info(this);

    info.control=rowForItem(getSelectedItem());
    info.integer=getSelectedNode();
    onSelectionChange.call(this, info);
}

// The tree keys are the table's own: from a focused control in a cell (a
// TextBox) they go on to its parents, as a Selectable row's Return does.
bool TreeTable::onKeyRight(bool down)
{
    const Node *node=getNode(keyNode());

    if(!node || KeyboardFocus != this)
        return false;
    if(!down)
        return true;

    if(node->hasChildren && !node->expanded)
        setExpanded(node->id, true);
    else if(node->expanded && !node->children.empty() && keyItem() != NoItem)
        moveSelectionTo(keyItem()+1);
    return true;
}

// The parent is the nearest row above at a lesser depth.
bool TreeTable::onKeyLeft(bool down)
{
    const Node *node=getNode(keyNode());

    if(!node || KeyboardFocus != this)
        return false;
    if(!down)
        return true;

    if(node->expanded)
        setExpanded(node->id, false);
    else if(node->parent != Root && keyItem() != NoItem)
    {
        // (a hidden selection, moved under a collapsed node, has no row)
        size_t item=keyItem();

        while(item > 0 && m_visible[item].depth >= node->depth)
            --item;
        moveSelectionTo(item);
    }
    return true;
}

bool TreeTable::onKeyReturn(bool down)
{
    // an open cell editor's Return (its press passed up) commits it
    if(isEditingCell())
        return ParentClass::onKeyReturn(down);

    const NodeId id=keyNode();

    if(id == NoNode || KeyboardFocus != this)
        return false;
    if(down)
        activateNode(id);
    return true;
}

bool TreeTable::onChar(UnicodeChar c)
{
    const NodeId id=keyNode();

    if(c != '*' || id == NoNode || KeyboardFocus != this)
        return ParentClass::onChar(c);

    expandSubtree(id);
    return true;
}

void TreeTable::expandAll()
{
    setAllExpanded(true);
}

void TreeTable::collapseAll()
{
    setAllExpanded(false);
}

TreeTableReorder *TreeTable::setNodesReorderable(bool reorderable)
{
    VirtualList *body=getVirtualBody();

    if(!reorderable)
    {
        if(getNodeReorderable())
            body->setReorderable(nullptr);
        return nullptr;
    }

    if(TreeTableReorder *reorder=getNodeReorderable())
        return reorder;

    auto reorder=std::make_unique<TreeTableReorder>(this);
    TreeTableReorder *result=reorder.get();

    body->setReorderable(std::move(reorder));
    return result;
}

TreeTableReorder *TreeTable::getNodeReorderable() const
{
    return dynamic_cast<TreeTableReorder *>(getVirtualBody()->getReorderable());
}

///////////////////////////////////////////////////////////////////////////
//TreeTableReorder

TreeTableReorder::TreeTableReorder(TreeTable *tree):
    VirtualListReorder(tree->getVirtualBody(),
        [tree](size_t item) { return static_cast<uint64_t>(tree->nodeForItem(item)); },
        [tree](uint64_t key) { return tree->itemForNode(static_cast<NodeId>(key)); }),
    m_tree(tree)
{}

// A placeholder row is no node: it is never dragged, and no drop goes into it
uint64_t TreeTableReorder::keyAt(size_t index) const
{
    return static_cast<uint64_t>(m_tree->nodeForItem(index));
}

// The quarter of a row at its top and its bottom that is a gap, the rest a
// drop into its node
static int gapBand(int height)
{
    return std::max(1, height/4);
}

size_t TreeTableReorder::gapAt(Point local) const
{
    const size_t count=itemCount();
    const size_t item=itemAtY(local.y);

    if(item >= count)
        return count;

    const int64_t top=viewTop(item);
    const int height=itemHeight(item);

    // a placeholder takes nothing into it: the half-height rule
    if(m_tree->nodeForItem(item) == TreeTable::NoNode)
        return (local.y < top+height/2) ? item : item+1;

    if(local.y < top+gapBand(height))
        return item;
    if(local.y >= top+height-gapBand(height))
        return item+1;
    return item;
}

size_t TreeTableReorder::itemAt(Point local) const
{
    const size_t item=VirtualListReorder::itemAt(local);

    if(item == NoItem || m_tree->nodeForItem(item) == TreeTable::NoNode)
        return NoItem;
    return item;
}

int TreeTableReorder::indentOrigin() const
{
    VirtualList *body=m_tree->getVirtualBody();
    const int padding=DataTableRow::CellPaddingX;

    // the tree cell of a row on screen (each row places its cells alike)
    if(auto *row=gweni_cast<DataTableRow>(body->rowForItem(body->firstVisibleItem())))
    {
        if(Label *cell=row->getCell(m_tree->getTreeColumn()))
            return row->getX()+cell->getX()+padding;
    }
    return padding;
}

void TreeTableReorder::depthRange(size_t gap, size_t &minDepth, size_t &maxDepth) const
{
    const std::vector<TreeTable::VisibleNode> &visible=m_tree->m_visible;
    const size_t count=visible.size();

    minDepth=(gap < count) ? visible[gap].depth : 0;
    maxDepth=0;

    if(gap > 0 && gap <= count)
    {
        const size_t above=visible[gap-1].depth;

        // the row above shows its children (or its placeholder): the gap is
        // before its first one
        maxDepth=(gap < count && visible[gap].depth == above+1) ? above+1 : above;
    }
    minDepth=std::min(minDepth, maxDepth);
}

uint32_t TreeTableReorder::variantAt(size_t gap, Point local) const
{
    const size_t count=itemCount();

    if(gap == NoItem)
        return 0;

    // the middle of a node's row: into it (gapAt gave the row's own index)
    if(gap < count && m_tree->nodeForItem(gap) != TreeTable::NoNode)
    {
        const size_t item=itemAtY(local.y);

        if(item == gap)
        {
            const int64_t top=viewTop(item);
            const int height=itemHeight(item);

            if(local.y >= top+gapBand(height) && local.y < top+height-gapBand(height))
                return IntoVariant;
        }
    }

    size_t minDepth=0, maxDepth=0;

    depthRange(gap, minDepth, maxDepth);

    const int offset=local.x-indentOrigin();
    const size_t depth=(offset <= 0) ? 0 : static_cast<size_t>(offset/TreeTable::Indent);

    return static_cast<uint32_t>(std::clamp(depth, minDepth, maxDepth));
}

uint32_t TreeTableReorder::variantAfterEdit(size_t gap, uint32_t variant) const
{
    const size_t count=itemCount();

    if(variant == IntoVariant && gap < count && m_tree->nodeForItem(gap) != TreeTable::NoNode)
        return variant;

    size_t minDepth=0, maxDepth=0;

    depthRange(gap, minDepth, maxDepth);
    if(variant == IntoVariant)
        return static_cast<uint32_t>(maxDepth);
    return static_cast<uint32_t>(std::clamp<size_t>(variant, minDepth, maxDepth));
}

// The tree may be going (the adapter is its body's): a pending timer is left
// to fire as nothing, or to go with its owner, the tree
TreeTableReorder::~TreeTableReorder()
{
    *m_alive=false;
}

void TreeTableReorder::dragChanged()
{
    if(dragSource() == this)
    {
        if(m_dragKeys.empty())
            takeDragKeys();
        return;
    }
    m_dragKeys.clear();
}

void TreeTableReorder::takeDragKeys()
{
    const NodeId pressed=static_cast<NodeId>(dragKey());

    m_dragKeys.assign(1, dragKey());
    if(!m_tree->isMultiSelect())
        return;

    const ItemSelection::Keys selection=m_tree->getSelection();

    if(selection.count(dragKey()) == 0)
        return;

    // the selected nodes no other selected one holds, each with its path of
    // app-order child indexes from the roots, sorted by it: the tree's order
    std::vector<std::pair<std::vector<size_t>, uint64_t>> nodes;

    for(uint64_t key : selection)
    {
        const TreeTable::Node *node=m_tree->getNode(static_cast<NodeId>(key));
        bool held=false;
        std::vector<size_t> path;

        if(!node)
            continue;
        for(const TreeTable::Node *at=node; at; at=m_tree->getNode(at->parent))
        {
            if(at != node && selection.count(at->id) != 0)
            {
                held=true;
                break;
            }

            const std::vector<NodeId> &siblings=(at->parent == TreeTable::Root) ? m_tree->m_roots
                : m_tree->getNode(at->parent)->children;

            path.push_back(static_cast<size_t>(std::find(siblings.begin(), siblings.end(), at->id)
                -siblings.begin()));
        }
        if(held)
            continue;
        std::reverse(path.begin(), path.end());
        nodes.emplace_back(std::move(path), key);
    }

    std::sort(nodes.begin(), nodes.end());
    m_dragKeys.clear();
    for(const auto &node : nodes)
        m_dragKeys.push_back(node.second);
    if(m_dragKeys.empty())
        m_dragKeys.assign(1, static_cast<uint64_t>(pressed));
}

void TreeTableReorder::cancelExpand()
{
    if(m_expandTimer)
    {
        if(Canvas *canvas=m_tree->getCanvas())
            canvas->cancel(m_expandTimer);
    }
    m_expandTimer=TimerHandle();
    m_expandNode=TreeTable::NoNode;
}

void TreeTableReorder::gapChanged()
{
    NodeId node=TreeTable::NoNode;

    // a drop into a collapsed node with children, allowed or not, but never
    // the dragged nodes' own subtrees, which no drop can go into
    if(dropTarget() == this && gapVariant() == IntoVariant)
    {
        const TreeTable::Node *into=m_tree->getNode(m_tree->nodeForItem(gap()));

        if(into && !into->expanded && into->hasChildren
            && !intoOwnSubtree(dragSource(), keysOf(dragSource()), into->id))
            node=into->id;
    }

    if(node == m_expandNode)
        return;

    cancelExpand();
    if(node == TreeTable::NoNode)
        return;

    Canvas *canvas=m_tree->getCanvas();

    if(!canvas)
        return;

    std::shared_ptr<bool> alive=m_alive;

    m_expandNode=node;
    m_expandTimer=canvas->after(ExpandDelay, [this, alive]()
        {
            if(*alive)
                expandHeld();
        }, m_tree);
}

void TreeTableReorder::expandHeld()
{
    const NodeId node=m_expandNode;

    m_expandTimer=TimerHandle();
    m_expandNode=TreeTable::NoNode;

    // still the place: the timer is cancelled as it changes
    if(dropTarget() == this && gapVariant() == IntoVariant && m_tree->nodeForItem(gap()) == node)
        m_tree->setExpanded(node, true);
}

std::vector<uint64_t> TreeTableReorder::keysOf(Reorderable *source)
{
    if(!source)
        return {};
    if(auto *tree=dynamic_cast<TreeTableReorder *>(source))
        return (dragSource() == source) ? tree->draggedKeys() : std::vector<uint64_t>{};
    if(dragSource() != source)
        return {};
    return {source->dragKey()};
}

TreeTableReorder::Place TreeTableReorder::resolve(Reorderable *source, size_t gap, uint32_t variant) const
{
    const std::vector<TreeTable::VisibleNode> &visible=m_tree->m_visible;
    const size_t count=visible.size();
    Place place;

    if(gap == NoItem || gap > count)
        return place;

    // the shown sibling the drop goes before, none for the end of the parent
    NodeId before=TreeTable::NoNode;

    if(variant == IntoVariant)
    {
        if(gap >= count || visible[gap].id == TreeTable::NoNode)
            return place;

        const TreeTable::Node *node=m_tree->getNode(visible[gap].id);

        place.parent=node->id;
        place.depth=node->depth+1;
    }
    else
    {
        size_t minDepth=0, maxDepth=0;

        depthRange(gap, minDepth, maxDepth);

        const size_t depth=std::clamp<size_t>(variant, minDepth, maxDepth);
        const TreeTable::VisibleNode *below=(gap < count) ? &visible[gap] : nullptr;

        place.depth=depth;

        if(gap == 0)
        {
            place.parent=TreeTable::Root;
            before=below ? below->id : TreeTable::NoNode;
        }
        else
        {
            const TreeTable::VisibleNode &above=visible[gap-1];

            if(depth == above.depth+1)
            {
                // the first child of the row above (which shows its children)
                place.parent=above.id;
                if(below && below->depth == depth)
                    before=below->id;
            }
            else
            {
                // after the row above's ancestor at that depth; a placeholder
                // stands for its loading node's (absent) children
                NodeId node=above.id;
                size_t nodeDepth=above.depth;
                bool found=false;

                if(node == TreeTable::NoNode)
                {
                    const TreeTable::VisibleNode &owner=visible[gap-2];

                    if(depth == above.depth)
                    {
                        place.parent=owner.id;
                        found=true;
                    }
                    node=owner.id;
                    nodeDepth=owner.depth;
                }

                if(!found)
                {
                    while(nodeDepth > depth)
                    {
                        node=m_tree->getNode(node)->parent;
                        --nodeDepth;
                    }
                    place.parent=m_tree->getNode(node)->parent;
                    if(below && below->depth == depth)
                        before=below->id;
                }
            }
        }
    }

    // the index in the app's order, once the dragged nodes have left it
    const std::vector<NodeId> &children=(place.parent == TreeTable::Root) ? m_tree->m_roots
        : m_tree->getNode(place.parent)->children;
    size_t index=children.size();

    if(before != TreeTable::NoNode)
        index=static_cast<size_t>(std::find(children.begin(), children.end(), before)-children.begin());

    if(source == this)
    {
        size_t leaving=0;

        for(uint64_t key : keysOf(source))
        {
            const TreeTable::Node *node=m_tree->getNode(static_cast<NodeId>(key));

            if(!node || node->parent != place.parent)
                continue;

            const auto at=std::find(children.begin(), children.end(), node->id);

            if(static_cast<size_t>(at-children.begin()) < index)
                ++leaving;
        }
        index-=leaving;
    }

    place.index=index;
    place.valid=true;
    return place;
}

bool TreeTableReorder::intoOwnSubtree(Reorderable *source, const std::vector<uint64_t> &keys,
    NodeId parent) const
{
    if(source != this || parent == TreeTable::Root)
        return false;

    for(uint64_t key : keys)
    {
        if(m_tree->isInSubtree(parent, static_cast<NodeId>(key)))
            return true;
    }
    return false;
}

bool TreeTableReorder::allowsDrop(Reorderable *source, size_t gap, uint32_t variant)
{
    const Place place=resolve(source, gap, variant);

    if(!place.valid)
        return false;

    const std::vector<uint64_t> keys=keysOf(source);

    if(keys.empty() || intoOwnSubtree(source, keys, place.parent))
        return false;

    return !m_canDropNodes || m_canDropNodes(source, keys, place.parent, place.index);
}

Rect TreeTableReorder::indicatorRect(size_t gap, uint32_t variant) const
{
    if(variant == IntoVariant)
        return itemRect(gap);

    const Place place=resolve(dragSource(), gap, variant);
    const int width=getPanel()->getWidth();
    const int x=std::clamp(indentOrigin()+static_cast<int>(place.depth)*TreeTable::Indent, 0,
        std::max(0, width-TreeTable::Indent));

    return Rect(x, gapPosition(gap)-IndicatorThickness/2, width-x, IndicatorThickness);
}

bool TreeTableReorder::indicatorFramesItem(size_t /*gap*/, uint32_t variant) const
{
    return variant == IntoVariant;
}

TreeTable::NodeId TreeTableReorder::dropParent() const
{
    if(!showsGap())
        return TreeTable::NoNode;
    return resolve(dragSource(), gap(), gapVariant()).parent;
}

size_t TreeTableReorder::dropIndex() const
{
    if(!showsGap())
        return NoItem;
    return resolve(dragSource(), gap(), gapVariant()).index;
}

bool TreeTableReorder::dropsInto() const
{
    return showsGap() && gapVariant() == IntoVariant;
}

size_t TreeTableReorder::dropDepth() const
{
    if(!showsGap())
        return NoItem;
    return resolve(dragSource(), gap(), gapVariant()).depth;
}

bool TreeTableReorder::reportDrop(Reorderable *source, size_t /*sourceIndex*/, size_t gap, uint32_t variant)
{
    const Place place=resolve(source, gap, variant);
    std::vector<uint64_t> keys=keysOf(source);

    // selected nodes the app removed during the drag are not reported
    if(source == this)
    {
        keys.erase(std::remove_if(keys.begin(), keys.end(),
            [this](uint64_t key) { return !m_tree->getNode(static_cast<NodeId>(key)); }), keys.end());
    }

    if(!place.valid || keys.empty() || intoOwnSubtree(source, keys, place.parent))
        return false;

    // a place the rule was not asked about (the rows changed since)
    if((gap != lastGap() || variant != gapVariant()) && m_canDropNodes
        && !m_canDropNodes(source, keys, place.parent, place.index))
        return false;

    // dropped where it is: nothing to report
    if(source == this && keys.size() == 1)
    {
        const TreeTable::Node *node=m_tree->getNode(static_cast<NodeId>(keys.front()));

        if(node && node->parent == place.parent)
        {
            const std::vector<NodeId> &children=(place.parent == TreeTable::Root) ? m_tree->m_roots
                : m_tree->getNode(place.parent)->children;
            const auto at=std::find(children.begin(), children.end(), node->id);

            if(static_cast<size_t>(at-children.begin()) == place.index)
                return false;
        }
    }

    endDrag(source);

    NodeDrop drop;
    drop.source=source;
    drop.keys=keys;
    drop.target=m_tree;
    drop.parent=place.parent;
    drop.index=place.index;

    // called on a copy: the handler may take this adapter away
    if(m_onNodesDropped)
    {
        const NodesDropHandler handler=m_onNodesDropped;

        handler(drop);
    }
    return true;
}

///////////////////////////////////////////////////////////////////////////
// An open cell edit

TreeTable::EditFollowScope::EditFollowScope(TreeTable &table):
    m_table(table),
    m_node(table.editNode())
{
}

TreeTable::EditFollowScope::~EditFollowScope()
{
    if(m_node != NoNode && m_table.isEditingCell())
        m_table.editItemMoved(m_table.itemForNode(m_node));
}

TreeTable::NodeId TreeTable::editNode() const
{
    return isEditingCell()?nodeForItem(getEditItem()):NoNode;
}

void TreeTable::endEditUnder(NodeId ancestor, bool self, bool commit)
{
    const NodeId node=editNode();

    if(node == NoNode || (node == ancestor && !self))
        return;
    if(ancestor != Root && !isInSubtree(node, ancestor))
        return;
    if(commit)
        commitCellEdit();
    else
        cancelCellEdit();
}

///////////////////////////////////////////////////////////////////////////
// The filter

TreeTable::FilterEditScope::FilterEditScope(TreeTable &table):
    m_table(table)
{
    ++m_table.m_filterEditDepth;
}

TreeTable::FilterEditScope::~FilterEditScope()
{
    if(--m_table.m_filterEditDepth == 0 && m_table.m_filter)
        m_table.rebuildProjection();
}

void TreeTable::setFilterText(FilterText text)
{
    m_filterText=std::move(text);

    // a query filter reads the texts: it is applied again
    if(m_filter && !m_filter->predicate)
        setFilter(String(m_filter->query));
}

void TreeTable::setFilter(const String &query)
{
    if(query.empty())
    {
        clearFilter();
        return;
    }

    auto filter=std::make_unique<FilterState>();

    filter->query=FilteredList::lowerAscii(query);
    applyFilter(std::move(filter));
}

void TreeTable::setFilter(FilterPredicate predicate)
{
    if(!predicate)
    {
        clearFilter();
        return;
    }

    auto filter=std::make_unique<FilterState>();

    filter->predicate=std::move(predicate);
    applyFilter(std::move(filter));
}

void TreeTable::clearFilter()
{
    applyFilter(nullptr);
}

const String &TreeTable::getFilterQuery() const
{
    static const String none;

    return m_filter ? m_filter->query : none;
}

bool TreeTable::nodeMatches(const FilterState &filter, NodeId id) const
{
    if(filter.predicate)
        return filter.predicate(id);
    if(!m_filterText)
        return false;
    return FilteredList::lowerAscii(m_filterText(id)).find(filter.query) != String::npos;
}

bool TreeTable::keptChild(NodeId id) const
{
    const auto found=m_filter->nodes.find(id);

    return found != m_filter->nodes.end() && found->second.keep;
}

bool TreeTable::filterMatches(NodeId id) const
{
    if(!m_filter)
        return false;

    const auto found=m_filter->nodes.find(id);

    return found != m_filter->nodes.end() && found->second.match;
}

bool TreeTable::filterKeeps(NodeId id) const
{
    return m_filter && keptChild(id);
}

size_t TreeTable::filterMatchCount() const
{
    return m_filter ? m_filter->matches : 0;
}

// The pass over every node: its match, then (children before parents, the
// reverse of a preorder) its keep and its parent's count; an ancestor of a
// kept node is expanded, every other node collapsed in the filtered view
void TreeTable::applyFilter(std::unique_ptr<FilterState> filter)
{
    // the filtered view hides most rows: the edit is committed first
    if(filter || m_filter)
        endEditUnder(Root, false, true);

    if(!filter)
    {
        if(!m_filter)
            return;

        // the expansion as the filter found it; a node added since keeps its own
        for(const auto &saved : m_filter->savedExpanded)
        {
            const auto found=m_nodeIndex.find(saved.first);

            if(found != m_nodeIndex.end())
            {
                Node &node=m_nodes[found->second];

                node.expanded=saved.second && node.hasChildren;
            }
        }
        m_filter.reset();
        rebuildProjection();
        return;
    }

    if(m_filter)
        filter->savedExpanded=std::move(m_filter->savedExpanded);
    else
    {
        filter->savedExpanded.reserve(m_nodes.size());
        for(const Node &node : m_nodes)
            filter->savedExpanded.emplace(node.id, node.expanded);
    }

    filter->nodes.reserve(m_nodes.size());

    std::vector<NodeId> order;
    std::vector<NodeId> pending(m_roots.rbegin(), m_roots.rend());

    order.reserve(m_nodes.size());
    while(!pending.empty())
    {
        const NodeId id=pending.back();
        const Node &node=m_nodes[m_nodeIndex.at(id)];

        pending.pop_back();
        order.push_back(id);
        pending.insert(pending.end(), node.children.rbegin(), node.children.rend());
    }

    for(auto at=order.rbegin(); at != order.rend(); ++at)
    {
        Node &node=m_nodes[m_nodeIndex.at(*at)];
        FilterNode &state=filter->nodes[*at];

        state.match=nodeMatches(*filter, *at);
        state.keep=state.match || state.keptChildren > 0;
        filter->matches+=state.match ? 1 : 0;
        node.expanded=state.keptChildren > 0;
        if(state.keep && node.parent != Root)
            ++filter->nodes[node.parent].keptChildren;
    }

    m_filter=std::move(filter);
    rebuildProjection();
}

void TreeTable::filterRecheck(NodeId id)
{
    while(id != Root)
    {
        FilterNode &state=m_filter->nodes[id];
        const bool keep=state.match || state.keptChildren > 0;

        if(keep == state.keep)
            return;
        state.keep=keep;

        const NodeId parent=getNode(id)->parent;

        if(parent == Root)
            return;

        FilterNode &parentState=m_filter->nodes[parent];

        if(keep)
        {
            // newly an ancestor of a kept node: its path shows
            if(parentState.keptChildren++ == 0)
                m_nodes[m_nodeIndex.at(parent)].expanded=true;
        }
        else
            --parentState.keptChildren;
        id=parent;
    }
}

void TreeTable::filterAttach(NodeId id)
{
    if(!m_filter)
        return;

    const NodeId parent=getNode(id)->parent;

    if(!keptChild(id) || parent == Root)
        return;

    if(m_filter->nodes[parent].keptChildren++ == 0)
        m_nodes[m_nodeIndex.at(parent)].expanded=true;
    filterRecheck(parent);
}

void TreeTable::filterDetach(NodeId id)
{
    if(!m_filter)
        return;

    const NodeId parent=getNode(id)->parent;

    if(!keptChild(id) || parent == Root)
        return;

    --m_filter->nodes[parent].keptChildren;
    filterRecheck(parent);
}

void TreeTable::filterAdd(NodeId id)
{
    FilterNode &state=m_filter->nodes[id];

    state=FilterNode();
    state.match=nodeMatches(*m_filter, id);
    m_filter->matches+=state.match ? 1 : 0;
    filterRecheck(id);
}

// Where the projection built again differs from the shown one: its common
// start and end kept, the middle spliced, so only the pooled rows showing
// another node are bound again; the first shown node stays at the top, and
// every pooled row shows its node's expansion (a filter expands paths)
void TreeTable::rebuildProjection()
{
    std::vector<VisibleNode> visible;

    visible.reserve(m_visible.size());
    appendVisible(visible, getShownChildren(Root));

    const size_t shorter=std::min(visible.size(), m_visible.size());

    const auto same=[](const VisibleNode &a, const VisibleNode &b) { return a.id == b.id && a.depth == b.depth; };
    size_t first=0;

    while(first < shorter && same(visible[first], m_visible[first]))
        ++first;

    size_t last=0;

    while(last < shorter-first && same(visible[visible.size()-1-last], m_visible[m_visible.size()-1-last]))
        ++last;

    if(first == visible.size() && first == m_visible.size())
    {
        syncExpanders(NoItem);
        return;
    }

    const AnchorScope anchor(*this);

    spliceVisible(first, m_visible.size()-first-last, visible.data()+first, visible.size()-first-last);
    syncExpanders(NoItem);
}

}//namespace controls
}//namespace gweni

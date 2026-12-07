/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  TreeTableDemo: a generated file-system-like tree of 100 000 nodes, a
 *  folder whose children load lazily, sortable columns, live edits, drag and
 *  drop and a filter bar.
 */
#ifndef _gweni_treeTable_example_h_
#define _gweni_treeTable_example_h_

#include <gweni/controls/base.h>
#include <gweni/controls/treeTable.h>

#include <cstddef>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace gweni
{
namespace controls
{
class TreeTable;
class DataTableRow;
class Label;
class Button;
class CheckBoxWithLabel;
class Chip;
class DropDownButton;
class TextBox;
class ToolBar;
}

//! A generated file-system-like tree in a TreeTable: RootCount top-level
//! folders, each folder holding Fanout files and folders, numbered breadth
//! first (node n's parent is (n-RootCount)/Fanout), so the folders near the
//! top are the same whatever the node count and only the rows on screen
//! exist. A first root, "remote", loads its children lazily: its first
//! expand asks for them and LazyDelay seconds of the canvas clock later
//! (answerPending()) they arrive in place of its "Loading…" row. The Name,
//! Size and Modified columns sort with folders first, and three buttons add a
//! file to the selected folder (or beside the selected file), remove the
//! selection and rename it (the focused node in multiple selection, which
//! its check box or setMultiSelect turns on).
//!
//! Nodes drag (TreeTable::setNodesReorderable): before, after or into a
//! folder (never into a file), the selection with them in multiple selection,
//! a collapsed folder opening when held, and the demo applies each drop with
//! moveNode. Above the table is the filter bar recipe, a ToolBar holding a
//! search TextBox (its text filters by name, TreeTable::setFilter), a Folders
//! and a Files Chip (each on by default; one turned off leaves out that kind
//! of node, through a predicate filter) and a Sort DropDownButton (by Name,
//! Size or Modified, or unsorted).
class TreeTableDemo: public controls::Base
{
public:
    GWENI_CONTROL(TreeTableDemo, controls::Base);

public:
    static constexpr size_t RootCount=8;
    static constexpr size_t Fanout=10;
    static constexpr size_t NodeCount=100000;
    //! The lazy folder's id, past every generated one, and its children's
    //! (LazyFolder+1 ...), and the ids the Add button hands out.
    static constexpr size_t LazyFolder=900000000;
    static constexpr size_t LazyChildren=12;
    static constexpr size_t FirstAdded=900001000;
    static constexpr double LazyDelay=0.4;

    //! Builds the tree again with `count` nodes (a new table, the old one
    //! deleted with the frame's delayed deletes), the first root and its first
    //! folder expanded and the first file of that folder selected.
    void setNodeCount(size_t count);
    size_t getNodeCount() const { return m_count; }

    //! Whether the label follows the selection (on by default): a scenario
    //! turns it off to count a selection's own work.
    void setShowSelection(bool show) { m_showSelection=show; }

    //! Multiple selection (off by default), keyed by node: a click, Ctrl,
    //! Shift, the keys and Ctrl+A over the shown nodes, kept across a sort
    //! and the live edits. Kept by setNodeCount.
    void setMultiSelect(bool multi);
    bool isMultiSelect() const { return m_multi; }

    //! The lazy folder's answer, if it was asked for and has not come: its
    //! children inserted at once. False when nothing is pending.
    bool answerPending();
    //! The order a column sorts in (0 Name, 1 Size, 2 Modified): whether a
    //! comes before b, ascending, folders first left to the table.
    bool less(int column, size_t a, size_t b) const;
    //! The name a row shows.
    std::string displayName(size_t id) const;
    //! Whether the node shows as a folder: it has children, or Remove took
    //! its last one (the table makes that a leaf; the demo keeps its name).
    bool showsAsFolder(size_t id) const;

    //! The buttons' actions: add a file to the selected folder (beside a
    //! selected file), remove the selection, rename it.
    void addFile();
    void removeSelected();
    void renameSelected();

    //! The filter bar's state: the query (the search box's text, set into it)
    //! and whether folders and files are shown; the filter applied from them
    void setFilterQuery(const String &query);
    void setShowKinds(bool folders, bool files);
    bool showsFolders() const { return m_showFolders; }
    bool showsFiles() const { return m_showFiles; }
    //! The drops the demo applied, and the last one
    size_t getDropCount() const { return m_dropCount; }
    const controls::TreeTableReorder::NodeDrop &getLastDrop() const { return m_lastDrop; }
    //! Whether a drop applies (on by default): a scenario turns it off to
    //! read the reports alone, the tree as it was
    void setApplyDrops(bool apply) { m_applyDrops=apply; }
    //! The Sort menu's choice (its items are filled as it first opens)
    void onSortChosen(event::Info info);

    controls::TreeTable *m_table=nullptr;
    controls::Label *m_selected=nullptr;
    controls::Button *m_add=nullptr;
    controls::Button *m_remove=nullptr;
    controls::Button *m_rename=nullptr;
    controls::CheckBoxWithLabel *m_multiBox=nullptr;
    controls::ToolBar *m_filterBar=nullptr;
    controls::TextBox *m_search=nullptr;
    controls::Chip *m_folderChip=nullptr;
    controls::Chip *m_fileChip=nullptr;
    controls::DropDownButton *m_sort=nullptr;

private:
    void build();
    void bind(controls::DataTableRow *row, size_t id);
    void onSelectionChange(event::Info info);
    void onNodeActivated(event::Info info);
    void onChildrenRequested(event::Info info);
    void onAddPressed(event::Info info);
    void onRemovePressed(event::Info info);
    void onRenamePressed(event::Info info);
    void onMultiChanged(event::Info info);
    void showSelection();
    void applyFilter();
    void showKinds();
    void onSearchChanged(event::Info info);
    void onFolderChip(event::Info info);
    void onFileChip(event::Info info);
    void onNodesDropped(const controls::TreeTableReorder::NodeDrop &drop);

    size_t m_count=NodeCount;
    bool m_showSelection=true;
    bool m_multi=false;
    //! Names the app gave (added and renamed nodes), the rest generated.
    std::unordered_map<size_t, std::string> m_names;
    size_t m_nextAdded=FirstAdded;
    size_t m_renames=0;
    //! Folders Remove emptied.
    std::unordered_set<size_t> m_emptiedFolders;
    bool m_lazyPending=false;
    bool m_showFolders=true;
    bool m_showFiles=true;
    String m_query;
    bool m_applyDrops=true;
    size_t m_dropCount=0;
    controls::TreeTableReorder::NodeDrop m_lastDrop;
};

}//namespace gweni

#endif//_gweni_treeTable_example_h_

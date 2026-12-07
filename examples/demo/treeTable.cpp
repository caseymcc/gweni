/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  TreeTableDemo: the tree, its columns and the selection label, the lazy
 *  folder, the sort comparators and the edit buttons.
 */
#include "demo/treeTable.h"
#include "gweni/controls/button.h"
#include "gweni/controls/canvas.h"
#include "gweni/controls/checkBox.h"
#include "gweni/controls/chip.h"
#include "gweni/controls/dropDownButton.h"
#include "gweni/controls/filteredList.h"
#include "gweni/controls/label.h"
#include "gweni/controls/menu.h"
#include "gweni/controls/textBox.h"
#include "gweni/controls/toolBar.h"
#include "gweni/controls/treeTable.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace gweni
{

namespace
{

// Every field of a node comes from its number, so 100 000 nodes hold no
// strings: a row's text is made when the row is bound.
uint32_t mix(uint32_t x)
{
    x*=2654435761u;
    x^=x>>16;
    x*=0x45d9f3bu;
    x^=x>>16;
    return x;
}

const char *const roots[]={"home", "projects", "media", "system", "archive", "shared", "backup", "work"};
const char *const folders[]={"src", "docs", "assets", "build", "tests", "tools", "config", "lib", "notes", "data"};
const char *const stems[]={"main", "readme", "index", "photo", "report", "notes", "draft", "export", "schema",
    "theme"};
const char *const extensions[]={".cpp", ".md", ".png", ".json", ".txt", ".yaml", ".log", ".h"};
const char *const captions[]={"Name", "Size", "Modified"};
const char *const sortItems[]={"Name", "Size", "Modified", "Unsorted"};

std::string nodeName(size_t id, bool folder)
{
    if(id < TreeTableDemo::RootCount)
        return roots[id];

    const uint32_t key=mix(static_cast<uint32_t>(id));

    if(folder)
        return std::string(folders[key%10])+"-"+std::to_string(id);
    return std::string(stems[key%10])+"-"+std::to_string(id)+extensions[(key>>8)%8];
}

uint32_t fileBytes(size_t id)
{
    return mix(static_cast<uint32_t>(id)^0x9e3779b9u)%50000000u;
}

std::string fileSize(size_t id)
{
    const uint32_t bytes=fileBytes(id);
    char text[32];

    if(bytes < 1024u)
        std::snprintf(text, sizeof(text), "%u B", bytes);
    else if(bytes < 1024u*1024u)
        std::snprintf(text, sizeof(text), "%.1f KB", bytes/1024.0);
    else
        std::snprintf(text, sizeof(text), "%.1f MB", bytes/(1024.0*1024.0));
    return text;
}

std::string modified(size_t id)
{
    const uint32_t key=mix(static_cast<uint32_t>(id)+77u);
    char text[32];

    std::snprintf(text, sizeof(text), "2026-%02u-%02u %02u:%02u", 1+key%12, 1+(key>>4)%28,
        (key>>9)%24, (key>>14)%60);
    return text;
}

// The filter bar's Sort button: its menu made and filled the first time it
// opens, so a demo never sorted holds no menu (a hidden canvas child built
// while the demo is hidden would wait, unrendered, outside it)
class TreeSortDropDown: public controls::DropDownButton
{
public:
    GWENI_CONTROL_INLINE(TreeSortDropDown, controls::DropDownButton)
    {
    }

    TreeTableDemo *m_demo=nullptr;

protected:
    bool m_filled=false;

    void aboutToOpenMenu(controls::Menu *menu) override
    {
        if(m_filled || !m_demo)
            return;
        m_filled=true;
        for(const char *item : sortItems)
            menu->addItem(item)->onMenuItemSelected.add(m_demo, &TreeTableDemo::onSortChosen);
    }
};

}//namespace

// The table and its label; the tree is built by setNodeCount.
GWENI_CONTROL_CONSTRUCTOR(TreeTableDemo)
{
    setDock(DockPosition::Center);

    // The filter bar recipe: a search box, a chip per kind of node and a sort
    // menu, in a ToolBar above the table
    m_filterBar=newChild<controls::ToolBar>();
    m_filterBar->setBounds(10, 2, 600, 30);
    m_search=newChild<controls::TextBox>();
    m_search->setWidth(220);
    m_search->setPlaceholder("Filter "+std::to_string(NodeCount)+" files and folders");
    m_search->onTextChangedCaller.add(this, &TreeTableDemo::onSearchChanged);
    m_filterBar->addControl(m_search);
    m_folderChip=newChild<controls::Chip>();
    m_folderChip->setText("Folders");
    m_folderChip->setClickable(true);
    m_folderChip->onPressCaller.add(this, &TreeTableDemo::onFolderChip);
    m_filterBar->addControl(m_folderChip);
    m_fileChip=newChild<controls::Chip>();
    m_fileChip->setText("Files");
    m_fileChip->setClickable(true);
    m_fileChip->onPressCaller.add(this, &TreeTableDemo::onFileChip);
    m_filterBar->addControl(m_fileChip);
    m_filterBar->addSeparator();
    auto *sort=newChild<TreeSortDropDown>();

    sort->m_demo=this;
    sort->setText("Sort");
    sort->setTextPadding(gweni::Padding(controls::ToolButton::SidePadding, 0,
        controls::ToolButton::SidePadding+controls::DropDownButton::ChevronRoom, 0));
    m_sort=sort;
    m_filterBar->addControl(sort, "Sort");
    showKinds();

    m_selected=newChild<controls::Label>();
    m_selected->setPos(10, 420);

    m_add=newChild<controls::Button>();
    m_add->setText("Add file");
    m_add->setBounds(10, 446, 90, 24);
    m_add->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    m_add->onPressCaller.add(this, &TreeTableDemo::onAddPressed);
    m_remove=newChild<controls::Button>();
    m_remove->setText("Remove");
    m_remove->setBounds(106, 446, 80, 24);
    m_remove->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    m_remove->onPressCaller.add(this, &TreeTableDemo::onRemovePressed);
    m_rename=newChild<controls::Button>();
    m_rename->setText("Rename");
    m_rename->setBounds(192, 446, 80, 24);
    m_rename->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    m_rename->onPressCaller.add(this, &TreeTableDemo::onRenamePressed);
    m_multiBox=newChild<controls::CheckBoxWithLabel>();
    m_multiBox->setPos(286, 448);
    m_multiBox->label()->setText("Multiple selection");
    m_multiBox->checkBox()->onCheckChanged.add(this, &TreeTableDemo::onMultiChanged);

    build();
}

void TreeTableDemo::setNodeCount(size_t count)
{
    count=std::max(count, RootCount);
    if(count == m_count)
        return;

    m_count=count;
    m_names.clear();
    m_nextAdded=FirstAdded;
    m_renames=0;
    m_emptiedFolders.clear();
    m_lazyPending=false;
    m_table->setHidden(true);
    m_table->delayedDelete();
    m_table=nullptr;
    build();
}

// The two top levels are folders; below them two nodes in five are.
static bool isFolder(size_t id)
{
    return id < TreeTableDemo::RootCount*(TreeTableDemo::Fanout+1)
        || mix(static_cast<uint32_t>(id)^0x5bd1e995u)%5 < 2;
}

// Breadth first, so every parent is added before its children: node n's
// parent is (n-RootCount)/Fanout, and a number whose parent is a file is
// skipped. A node with children shows as a folder, the rest as files.
void TreeTableDemo::build()
{
    m_table=newChild<controls::TreeTable>();
    m_table->setBounds(10, 34, 600, 380);
    m_table->setColumnCount(3);
    for(int i=0; i < 3; ++i)
        m_table->setColumnCaption(i, captions[i]);
    m_table->setColumnWidth(0, 300);
    m_table->setColumnWidth(1, 100);

    // the lazy folder first, its children asked for when it is expanded
    m_names[LazyFolder]="remote";
    m_table->addNode(controls::TreeTable::Root, LazyFolder, true);

    std::vector<uint8_t> folder;

    for(size_t id=0, added=0; added < m_count; ++id)
    {
        const size_t parent=(id < RootCount)?controls::TreeTable::Root:(id-RootCount)/Fanout;

        folder.push_back(0);
        if(parent != controls::TreeTable::Root && !folder[parent])
            continue;
        m_table->addNode(parent, id);
        folder[id]=isFolder(id)?1:0;
        ++added;
    }

    m_table->setNodeBinder([this](controls::DataTableRow *row, size_t id, size_t) { bind(row, id); });
    m_table->onSelectionChange.add(this, &TreeTableDemo::onSelectionChange);
    m_table->onNodeActivated.add(this, &TreeTableDemo::onNodeActivated);
    m_table->onChildrenRequested.add(this, &TreeTableDemo::onChildrenRequested);

    // a header click sorts by the column, folders first (a node with
    // children: a folder Remove emptied keeps its name and size but sorts
    // among the files)
    for(int column=0; column < 3; ++column)
        m_table->setSortComparator(column, [this, column](size_t a, size_t b) { return less(column, a, b); });
    m_table->setFoldersFirst(true);

    // drag and drop, applied with moveNode; nothing goes into a file
    controls::TreeTableReorder *reorder=m_table->setNodesReorderable(true);

    reorder->setCanDrop([this](controls::Reorderable *, const std::vector<uint64_t> &, size_t parent, size_t)
        {
            return parent == controls::TreeTable::Root || showsAsFolder(parent);
        });
    reorder->setOnNodesDropped([this](const controls::TreeTableReorder::NodeDrop &drop) { onNodesDropped(drop); });
    m_table->setFilterText([this](size_t id) { return displayName(id); });

    // the first root and its first folder open, its first child selected
    const size_t first=RootCount;

    m_table->setExpanded(0, true);
    m_table->setExpanded(first, true);
    m_table->setSelectedNode(RootCount+first*Fanout);
    if(m_multi)
        m_table->setSelectionMode(controls::SelectionMode::Multiple);
    applyFilter();
    onSelectionChange(event::Info(m_table));
}

// The query alone filters by name (setFilterText's texts); a kind left out
// makes it the demo's own test
void TreeTableDemo::applyFilter()
{
    if(!m_table)
        return;

    if(m_showFolders && m_showFiles)
    {
        m_table->setFilter(m_query);
        return;
    }

    const String query=controls::FilteredList::lowerAscii(m_query);

    m_table->setFilter([this, query](size_t id)
        {
            if(!(showsAsFolder(id) ? m_showFolders : m_showFiles))
                return false;
            return query.empty()
                || controls::FilteredList::lowerAscii(displayName(id)).find(query) != String::npos;
        });
}

void TreeTableDemo::setFilterQuery(const String &query)
{
    if(m_search->getText() != query)
        m_search->setText(query);
    if(query == m_query)
        return;
    m_query=query;
    applyFilter();
}

void TreeTableDemo::setShowKinds(bool folders, bool files)
{
    if(folders == m_showFolders && files == m_showFiles)
        return;
    m_showFolders=folders;
    m_showFiles=files;
    showKinds();
    applyFilter();
}

// a chip on is accented, off neutral
void TreeTableDemo::showKinds()
{
    m_folderChip->setTone(m_showFolders ? controls::ChipTone::Accent : controls::ChipTone::Neutral);
    m_fileChip->setTone(m_showFiles ? controls::ChipTone::Accent : controls::ChipTone::Neutral);
}

void TreeTableDemo::onSearchChanged(event::Info)
{
    setFilterQuery(m_search->getText());
}

void TreeTableDemo::onFolderChip(event::Info)
{
    setShowKinds(!m_showFolders, m_showFiles);
}

void TreeTableDemo::onFileChip(event::Info)
{
    setShowKinds(m_showFolders, !m_showFiles);
}

void TreeTableDemo::onSortChosen(event::Info info)
{
    const auto *item=gweni::gweni_cast<controls::MenuItem>(info.controlCaller);

    if(!item)
        return;
    for(int column=0; column < 3; ++column)
    {
        if(item->getText() == sortItems[column])
        {
            m_table->setSortColumn(column, controls::SortDirection::Ascending);
            return;
        }
    }
    m_table->setSortColumn(-1, controls::SortDirection::None);
}

// The dropped nodes, in order, before the sibling the drop's index names
// among the parent's children once they have left (none: the end)
void TreeTableDemo::onNodesDropped(const controls::TreeTableReorder::NodeDrop &drop)
{
    ++m_dropCount;
    m_lastDrop=drop;
    if(!m_applyDrops)
        return;

    const auto childrenOf=[this](size_t parent) -> const std::vector<size_t> &
        {
            static const std::vector<size_t> none;
            const controls::TreeTable::Node *node=m_table->getNode(parent);

            if(parent == controls::TreeTable::Root)
                return m_table->getRoots();
            return node ? node->children : none;
        };
    const auto dragged=[&drop](size_t id)
        {
            return std::find(drop.keys.begin(), drop.keys.end(), static_cast<uint64_t>(id)) != drop.keys.end();
        };
    size_t before=controls::TreeTable::NoNode;
    size_t left=0;

    for(size_t child : childrenOf(drop.parent))
    {
        if(dragged(child))
            continue;
        if(left++ == drop.index)
        {
            before=child;
            break;
        }
    }

    for(uint64_t key : drop.keys)
    {
        const std::vector<size_t> &children=childrenOf(drop.parent);
        size_t at=static_cast<size_t>(std::find(children.begin(), children.end(), before)-children.begin());
        const auto own=std::find(children.begin(), children.end(), static_cast<size_t>(key));

        // moveNode's index is the one after the node has left
        if(own != children.end() && static_cast<size_t>(own-children.begin()) < at)
            --at;
        m_table->moveNode(static_cast<size_t>(key), drop.parent, at);
    }
    if(m_showSelection)
    {
        m_selected->setText("Moved "+std::to_string(drop.keys.size())+(drop.keys.size() == 1 ? " node" : " nodes")
            +" to "+(drop.parent == controls::TreeTable::Root ? String("the top") : displayName(drop.parent)));
    }
}

void TreeTableDemo::setMultiSelect(bool multi)
{
    if(multi == m_multi)
        return;

    m_multi=multi;
    m_table->setSelectionMode(multi?controls::SelectionMode::Multiple:controls::SelectionMode::Single);
    if(m_multiBox->checkBox()->isChecked() != multi)
        m_multiBox->checkBox()->setChecked(multi);
    showSelection();
}

void TreeTableDemo::onMultiChanged(event::Info)
{
    setMultiSelect(m_multiBox->checkBox()->isChecked());
}

void TreeTableDemo::bind(controls::DataTableRow *row, size_t id)
{
    const controls::TreeTable::Node *node=m_table->getNode(id);
    const bool folder=showsAsFolder(id);

    row->setCellText(0, displayName(id));
    // a lazy folder not loaded yet has no count to show
    row->setCellText(1, !folder?fileSize(id)
        :node->children.empty() && node->hasChildren?String("-")
        :std::to_string(node->children.size())+" items");
    row->setCellText(2, modified(id));
}

std::string TreeTableDemo::displayName(size_t id) const
{
    const auto named=m_names.find(id);

    if(named != m_names.end())
        return named->second;

    return nodeName(id, showsAsFolder(id));
}

bool TreeTableDemo::showsAsFolder(size_t id) const
{
    const controls::TreeTable::Node *node=m_table?m_table->getNode(id):nullptr;

    return node && (node->hasChildren || m_emptiedFolders.count(id) != 0);
}

// Name and Modified as their text sorts (the dates are written to sort so),
// Size by bytes, a folder by its item count; ties fall to the table, which
// keeps them in the tree's order.
bool TreeTableDemo::less(int column, size_t a, size_t b) const
{
    if(column == 0)
        return displayName(a) < displayName(b);
    if(column == 2)
        return modified(a) < modified(b);

    const auto size=[this](size_t id) -> uint64_t
        {
            const controls::TreeTable::Node *node=m_table->getNode(id);

            return showsAsFolder(id)?node->children.size():fileBytes(id);
        };

    return size(a) < size(b);
}

void TreeTableDemo::onSelectionChange(event::Info)
{
    showSelection();
}

void TreeTableDemo::showSelection()
{
    if(!m_showSelection)
        return;

    const size_t id=m_table->getSelectedNode();

    if(m_multi)
    {
        const size_t count=m_table->getSelection().size();
        String text="Selected: "+std::to_string(count)+(count == 1?" node":" nodes");

        if(m_table->getNode(id))
            text+=", "+displayName(id);
        m_selected->setText(text);
        return;
    }
    if(!m_table->getNode(id))
    {
        m_selected->setText("Selected: none");
        return;
    }
    m_selected->setText("Selected: "+displayName(id));
}

// The children come later, on the canvas clock, as a fetch's would.
void TreeTableDemo::onChildrenRequested(event::Info info)
{
    if(info.integer != LazyFolder)
        return;

    m_lazyPending=true;
    if(controls::Canvas *canvas=getCanvas())
        canvas->after(LazyDelay, [this]() { answerPending(); }, this);
}

bool TreeTableDemo::answerPending()
{
    if(!m_lazyPending)
        return false;

    m_lazyPending=false;

    std::vector<size_t> ids;

    for(size_t i=1; i <= LazyChildren; ++i)
    {
        const uint32_t key=mix(static_cast<uint32_t>(i));

        ids.push_back(LazyFolder+i);
        m_names[LazyFolder+i]=std::string(stems[key%10])+"-remote-"+std::to_string(i)+extensions[(key>>8)%8];
    }
    return m_table->insertNodes(LazyFolder, 0, ids);
}

// A new file goes into the selected folder, or beside the selected file; it
// is named before it is inserted, since a sorted table asks where it goes.
void TreeTableDemo::addFile()
{
    const size_t selected=m_table->getSelectedNode();
    const controls::TreeTable::Node *node=m_table->getNode(selected);
    size_t parent=controls::TreeTable::Root;

    if(node)
        parent=showsAsFolder(selected)?selected:node->parent;

    // a lazy folder never opened asks for its own files first: an added
    // file would otherwise be its children, and it would never ask
    if(parent != controls::TreeTable::Root)
        m_table->setExpanded(parent, true);
    // and one still loading gets its answer now, so the file goes in among
    // its files rather than in their place
    if(parent == LazyFolder)
        answerPending();

    const size_t id=m_nextAdded++;

    m_names[id]="new-file-"+std::to_string(id-FirstAdded+1)+".txt";
    if(m_table->insertNode(parent, static_cast<size_t>(-1), id) != id)
        return;
    // a folder Remove emptied is a collapsed leaf to the table, which the
    // setExpanded above left as it was: open it onto the new file
    if(parent != controls::TreeTable::Root)
        m_table->setExpanded(parent, true);
    m_table->setSelectedNode(id);
    m_table->scrollToItem(m_table->itemForNode(id));
    showSelection();
}

void TreeTableDemo::onAddPressed(event::Info)
{
    addFile();
}

void TreeTableDemo::onRemovePressed(event::Info)
{
    removeSelected();
}

void TreeTableDemo::onRenamePressed(event::Info)
{
    renameSelected();
}

void TreeTableDemo::removeSelected()
{
    const size_t selected=m_table->getSelectedNode();

    const controls::TreeTable::Node *node=m_table->getNode(selected);

    if(!node)
        return;

    // the parent stays a folder by name when this was its last child
    const controls::TreeTable::Node *parent=m_table->getNode(node->parent);

    if(parent && parent->children.size() == 1)
        m_emptiedFolders.insert(parent->id);
    m_table->removeNode(selected);
}

void TreeTableDemo::renameSelected()
{
    const size_t selected=m_table->getSelectedNode();
    const controls::TreeTable::Node *node=m_table->getNode(selected);

    if(!node)
        return;

    m_names[selected]="renamed-"+std::to_string(++m_renames)+(showsAsFolder(selected)?"":".txt");
    m_table->nodeChanged(selected);
    showSelection();
}

void TreeTableDemo::onNodeActivated(event::Info info)
{
    const size_t id=info.integer;
    const controls::TreeTable::Node *node=m_table->getNode(id);

    if(m_showSelection && node)
        m_selected->setText("Opened: "+displayName(id));
}

}//namespace gweni

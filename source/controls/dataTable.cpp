/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/dataTable.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>

#include <algorithm>
#include <memory>

namespace gweni
{
namespace controls
{

namespace
{

// A part a control drops: hidden at once, deleted by the canvas once the
// frame is over (an event handler of the part itself may be running), or at
// once off any canvas.
void dropPart(Base *part)
{
    part->setHidden(true);
    part->delayedDelete();
}

// Whether \p control is \p root or under it.
bool within(const Base *control, const Base *root)
{
    for(; control; control=control->getParent())
    {
        if(control == root)
            return true;
    }
    return false;
}

}//namespace

namespace internal
{

///////////////////////////////////////////////////////////////////////////
//DataTableColumnGrip

GWENI_CONTROL_CONSTRUCTOR(DataTableColumnGrip)
{
    setMouseInputEnabled(true);
    setCursor(cursor::SizeWE);
}

// A press holds the mouse and takes the column's width as the drag's start;
// each move gives the column that width plus how far the mouse went. The start
// is the width the column is laid out at, which for the stretched last column
// is more than it asks for: its edge follows the mouse from where it is drawn.
void DataTableColumnGrip::onMouseClickLeft(int x, int /*y*/, bool down)
{
    if(down && (isDisabled() || !m_table))
        return;

    const bool wasDragging=m_dragging;

    if(down)
    {
        m_dragging=true;
        m_startX=x;
        m_startWidth=m_table->getColumnLaidOutWidth(m_column);
        MouseFocus=this;
    }
    else
    {
        m_dragging=false;
        MouseFocus=nullptr;
    }

    if(m_dragging != wasDragging)
        redraw();
}

void DataTableColumnGrip::mousePressCancelled()
{
    if(!m_dragging)
        return;

    m_dragging=false;
    redraw();
}

void DataTableColumnGrip::onMouseMoved(int x, int /*y*/, int /*deltaX*/, int /*deltaY*/)
{
    if(!m_dragging || !m_table)
        return;

    m_table->setColumnWidth(m_column, m_startWidth+(x-m_startX));
}

///////////////////////////////////////////////////////////////////////////
//DataTableHeaderCell

// The caption reads from the left, with the chevron's column kept on the
// right whether or not the column is sorted.
GWENI_CONTROL_CONSTRUCTOR(DataTableHeaderCell)
{
    setTextPadding(Padding(6, 3, ChevronInset+ChevronSize+ChevronInset, 3));
    setTextAlignment(Alignment::Left|Alignment::CenterV);

    m_grip=newChild<DataTableColumnGrip>();
    m_grip->setPlacement(Placement::Owner);
}

void DataTableHeaderCell::onPress(event::Info info)
{
    ParentClass::onPress(info);

    if(m_table)
        m_table->headerCellPressed(m_column);
}

void DataTableHeaderCell::setSortDirection(SortDirection direction)
{
    if(m_sort == direction)
        return;

    m_sort=direction;
    // the chevron, this cell only
    addStateChange(StateChange_Background);
}

// The grip is the cell's right edge: placed in X at the width the header just
// gave the cell, in Y at its full height.
void DataTableHeaderCell::arrangeHorizontal(skin::Base *skin)
{
    ParentClass::arrangeHorizontal(skin);

    const int width=std::min(DataTableColumnGrip::Width, getWidth());

    placeChild(m_grip, getWidth()-width, m_grip->getY(), width, m_grip->getHeight());
}

void DataTableHeaderCell::arrangeVertical(skin::Base *skin)
{
    ParentClass::arrangeVertical(skin);

    placeChild(m_grip, m_grip->getX(), 0, m_grip->getWidth(), getHeight());
}

///////////////////////////////////////////////////////////////////////////
//DataTableHeader

// The column drag's package names the header as its list: the drag is the
// header's, not the pressed cell's (see dragAndDrop_takesDescendantDrag).
static const char *const ColumnPackageName="DataTableColumn";

GWENI_CONTROL_CONSTRUCTOR(DataTableHeader)
{
    setMouseInputEnabled(false);

    m_package.name=ColumnPackageName;
    m_package.draggable=true;
    m_package.sourceList=this;
}

bool DataTableHeader::dragAndDrop_draggable()
{
    return m_table && m_table->areColumnsReorderable() && !isDisabled();
}

// A press on a cell itself, not on its grip (which holds the mouse to resize).
bool DataTableHeader::dragAndDrop_takesDescendantDrag(Base *descendant)
{
    return gweni_cast<DataTableHeaderCell>(descendant) && dragAndDrop_draggable();
}

int DataTableHeader::columnAtCanvas(int x, int y) const
{
    for(DataTableHeaderCell *cell : m_cells)
    {
        const Point local=cell->canvasPosToLocal(Point(x, y));

        if(local.x >= 0 && local.x < cell->getWidth() && local.y >= 0 && local.y < cell->getHeight())
            return cell->getColumn();
    }
    return -1;
}

void DataTableHeader::dragAndDrop_pressed(int x, int y)
{
    m_pressedColumn=columnAtCanvas(x, y);
}

draganddrop::Package *DataTableHeader::dragAndDrop_getPackage(int /*x*/, int /*y*/)
{
    if(m_pressedColumn < 0)
        return nullptr;

    m_package.key=static_cast<uint64_t>(m_pressedColumn);
    return &m_package;
}

void DataTableHeader::dragAndDrop_startDragging(draganddrop::Package *package, int /*x*/, int /*y*/)
{
    m_dragColumn=static_cast<int>(package->key);
    m_pressedColumn=-1;
}

void DataTableHeader::dragAndDrop_endDragging(bool /*success*/, int /*x*/, int /*y*/)
{
    m_dragColumn=-1;
}

// As wide as the columns ask for together and as high as the tallest caption;
// the cells are its owner-placed children, measured for their own subtrees.
void DataTableHeader::calculateSize(skin::Base *skin, Dim dim)
{
    int content=0;

    for(auto &&child : m_children)
    {
        if(child->hidden())
            continue;

        child->doCalculateSize(skin, dim);

        // the cells' heights: the drop indicator is placed at the header's
        if(dim == Dim::Y && child != m_indicator)
            content=std::max(content, child->getPreferredSize().height);
    }

    if(dim == Dim::X)
    {
        content=(m_table?m_table->contentWidth():0)+m_padding.left+m_padding.right;
        m_preferredSize.width=preferredFromContent(content, Dim::X);
    }
    else
        m_preferredSize.height=preferredFromContent(content+m_padding.top+m_padding.bottom, Dim::Y);
}

const Rect *DataTableHeader::getChildClipRect(const Base * /*child*/) const
{
    return &m_clip;
}

// Set by the DataTable once the body is laid out, before this header is
// arranged: what it changes is placement. A new clip with the same cell
// bounds still re-stamps the cells' slots with it.
void DataTableHeader::setTrack(int origin, int width, int clipX, int clipWidth)
{
    const Rect clip(clipX, 0, clipWidth, getHeight());

    if(m_origin != origin || m_trackWidth != width)
    {
        m_origin=origin;
        m_trackWidth=width;

        PlacementScope placement;
        invalidate();
    }

    if(!(clip == m_clip))
    {
        m_clip=clip;

        for(DataTableHeaderCell *cell : m_cells)
            cell->addStateChangeRecursive(StateChange_Geometry);
    }
}

// Each cell at its column of the body's content, which starts at m_origin.
void DataTableHeader::arrangeHorizontal(skin::Base *skin)
{
    ParentClass::arrangeHorizontal(skin);

    if(!m_table)
        return;

    std::vector<int> x, w;

    m_table->columnSpans(m_trackWidth, x, w);

    for(size_t i=0; i < m_cells.size() && i < x.size(); ++i)
    {
        DataTableHeaderCell *cell=m_cells[i];

        placeChild(cell, m_origin+x[i], cell->getY(), w[i], cell->getHeight());
    }
}

void DataTableHeader::arrangeVertical(skin::Base *skin)
{
    ParentClass::arrangeVertical(skin);

    for(DataTableHeaderCell *cell : m_cells)
        placeChild(cell, cell->getX(), 0, cell->getWidth(), getHeight());
}

///////////////////////////////////////////////////////////////////////////
//DataTableBody

// The rows meet the header and the table's edges: no inset around them.
GWENI_CONTROL_CONSTRUCTOR(DataTableBody)
{
    setScroll(true, true);
    setAutoHideBars(true);
    m_innerPanel->setMargin(Margin(0, 0, 0, 0));
}

///////////////////////////////////////////////////////////////////////////
//DataTableVirtualBody

// A VirtualList that scrolls both ways: the rows sideways past the viewport
// when the columns are wider than it, as the row-mode body's do.
GWENI_CONTROL_CONSTRUCTOR(DataTableVirtualBody)
{
    setScroll(true, true);
}

// The pooled rows are owner-placed, so the inner panel's preferred width is
// none of theirs: the content is as wide as the columns ask for together,
// which is what a row asks for (DataTableRow::calculateSize).
Size DataTableVirtualBody::contentSize() const
{
    Size content=ParentClass::contentSize();

    if(m_table)
        content.width=m_table->contentWidth();
    return content;
}

}//namespace internal

///////////////////////////////////////////////////////////////////////////
//DataTableRow

// The row's own string is not shown: its cells are its text.
GWENI_CONTROL_CONSTRUCTOR(DataTableRow)
{
    m_text->setHidden(true);
}

DataTableRow::~DataTableRow()
{
    if(m_table)
        m_table->rowDeleted(this);
}

void DataTableRow::setCellCount(int count)
{
    count=std::max(count, 0);

    if(static_cast<int>(m_cells.size()) == count)
        return;

    while(static_cast<int>(m_cells.size()) > count)
    {
        Label *cell=m_cells.back();

        m_cells.pop_back();
        dropPart(cell);
    }

    while(static_cast<int>(m_cells.size()) < count)
    {
        Label *cell=newChild<Label>();

        cell->setPlacement(Placement::Owner);
        cell->setPadding(Padding(CellPaddingX, CellPaddingY, CellPaddingX, CellPaddingY));
        cell->setTextAlignment(Alignment::Left|Alignment::CenterV);
        m_cells.push_back(cell);
        updateCellTextColor(static_cast<int>(m_cells.size())-1);
    }

    invalidate();
    // the column rules, one per cell but the last
    addStateChange(StateChange_Background);
}

void DataTableRow::setCellText(int column, const String &text)
{
    if(Label *cell=getCell(column))
        cell->setText(text);
}

const String &DataTableRow::getCellText(int column) const
{
    static const String empty;

    if(Label *cell=getCell(column))
        return cell->getText();
    return empty;
}

void DataTableRow::setCellContents(int column, Base *control)
{
    Label *cell=getCell(column);

    if(!cell || !control)
        return;

    control->setParent(cell);
}

Label *DataTableRow::getCell(int column) const
{
    if(column < 0 || column >= static_cast<int>(m_cells.size()))
        return nullptr;
    return m_cells[column];
}

void DataTableRow::setStriped(bool striped)
{
    if(m_striped == striped)
        return;

    m_striped=striped;
    // the fill, this row only
    addStateChange(StateChange_Background);
}

// As wide as the table's columns ask for together (the body scrolls sideways
// past that), as high as its tallest cell. The cells are owner-placed: they
// are measured for their own subtrees, but do not count as Base counts them.
void DataTableRow::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(dim == Dim::X)
    {
        const int content=(m_table?m_table->contentWidth():0)+m_padding.left+m_padding.right;

        m_preferredSize.width=preferredFromContent(content, Dim::X);
        return;
    }

    int height=0;

    for(Label *cell : m_cells)
    {
        if(!cell->hidden())
            height=std::max(height, cell->getPreferredSize().height);
    }

    m_preferredSize.height=preferredFromContent(height+m_padding.top+m_padding.bottom, Dim::Y);
}

// The cells at the table's columns across this row's width, which is the
// body's content width: the header places its cells at the same spans.
void DataTableRow::arrangeHorizontal(skin::Base *skin)
{
    ParentClass::arrangeHorizontal(skin);

    if(!m_table)
        return;

    std::vector<int> x, w;

    m_table->columnSpans(getWidth()-m_padding.left-m_padding.right, x, w);

    bool moved=false;

    for(size_t i=0; i < m_cells.size() && i < x.size(); ++i)
    {
        Label *cell=m_cells[i];

        if(placeChild(cell, m_padding.left+x[i], cell->getY(), w[i], cell->getHeight()))
            moved=true;
    }

    // the column rules and the cell focus ring are drawn at the cells' edges
    if(moved && (m_table->hasColumnBorders() || m_focusedCell >= 0))
        addStateChange(StateChange_Background);
}

void DataTableRow::arrangeVertical(skin::Base *skin)
{
    ParentClass::arrangeVertical(skin);

    const int height=std::max(0, getHeight()-m_padding.top-m_padding.bottom);

    for(Label *cell : m_cells)
        placeChild(cell, cell->getX(), m_padding.top, cell->getWidth(), height);
}

void DataTableRow::onPress(event::Info info)
{
    if(!m_table || !m_table->isSourceMode())
    {
        ParentClass::onPress(info);
        return;
    }

    if(isDisabled())
        return;

    m_table->itemRowPressed(this);
    Button::onPress(info);
}

void DataTableRow::setFocusedCell(int column)
{
    if(m_focusedCell == column)
        return;

    m_focusedCell=column;
    // the ring, this row only
    addStateChange(StateChange_Background);
}

int DataTableRow::cellAtCanvas(int x, int y) const
{
    for(size_t i=0; i < m_cells.size(); ++i)
    {
        const Point local=m_cells[i]->canvasPosToLocal(Point(x, y));

        if(local.x >= 0 && local.x < m_cells[i]->getWidth() && local.y >= 0 && local.y < m_cells[i]->getHeight())
            return static_cast<int>(i);
    }
    return -1;
}

void DataTableRow::onMouseDoubleClickLeft(int x, int y)
{
    ParentClass::onMouseDoubleClickLeft(x, y);

    m_doubleClickEdited=m_table && !isDisabled() && m_table->rowDoubleClicked(this, x, y);
}

bool DataTableRow::onKeyReturn(bool down)
{
    if(m_table && KeyboardFocus == this && m_table->hasColumnEditor(m_table->getFocusedColumn()))
    {
        if(down)
            m_table->editCell(m_table->itemOf(this), m_table->getFocusedColumn());
        return true;
    }
    return ParentClass::onKeyReturn(down);
}

void DataTableRow::setTextColor(const Color &color)
{
    ParentClass::setTextColor(color);
    updateColors();
}

void DataTableRow::setSkinTextColor(internal::SkinTextColor role)
{
    ParentClass::setSkinTextColor(role);
    updateColors();
}

void DataTableRow::clearTextColor()
{
    ParentClass::clearTextColor();
    updateColors();
}

void DataTableRow::updateColors()
{
    ParentClass::updateColors();

    for(int column=0; column<getCellCount(); ++column)
        updateCellTextColor(column);
}

void DataTableRow::updateCellTextColor(int column)
{
    getCell(column)->setTextColorFromState(getTextColor(), isDisabled());
}

///////////////////////////////////////////////////////////////////////////
//DataTable

// The header and the body are placed by the table (arrange), the header above
// the body. A default size, which the app overrides or a dock replaces: with
// no request the table would be as big as all its rows.
GWENI_CONTROL_CONSTRUCTOR(DataTable)
{
    setMouseInputEnabled(false);
    setPadding(Padding(1, 1, 1, 1));

    m_header=newChild<internal::DataTableHeader>();
    m_header->m_table=this;
    m_header->setPlacement(Placement::Owner);

    m_rowBody=newChild<internal::DataTableBody>();
    m_rowBody->setPlacement(Placement::Owner);
    m_body=m_rowBody;

    m_selection.onSelectionChange.add(this, &DataTable::groupSelectionChanged);

    setSize(400, 200);
}

// The rows outlive this body (Base deletes them): they no longer report to it.
DataTable::~DataTable()
{
    for(DataTableRow *row : bodyRows())
        row->m_table=nullptr;
}

std::vector<DataTableRow *> DataTable::bodyRows() const
{
    if(!m_virtualBody)
        return m_rows;

    std::vector<DataTableRow *> rows;

    for(Base *control : m_virtualBody->getRows())
    {
        if(DataTableRow *row=gweni_cast<DataTableRow>(control))
            rows.push_back(row);
    }
    return rows;
}

void DataTable::setColumnCount(int count)
{
    count=std::max(count, 0);

    if(getColumnCount() == count)
        return;

    // an editor of a column that goes is closed and deleted with it
    if(m_editing && m_editColumn >= count)
        endCellEdit(false, true);
    for(int column=count; column < getColumnCount(); ++column)
        setColumnEditor(column, nullptr);

    m_columns.resize(static_cast<size_t>(count));
    m_columnEditors.resize(static_cast<size_t>(count));

    // the kept columns in their order, the new ones after them
    m_order.erase(std::remove_if(m_order.begin(), m_order.end(), [count](int column) { return column >= count; }),
        m_order.end());
    for(int column=static_cast<int>(m_position.size()); column < count; ++column)
        m_order.push_back(column);
    m_position.assign(static_cast<size_t>(count), 0);
    for(size_t i=0; i < m_order.size(); ++i)
        m_position[static_cast<size_t>(m_order[i])]=static_cast<int>(i);

    std::vector<internal::DataTableHeaderCell *> &cells=m_header->m_cells;

    while(static_cast<int>(cells.size()) > count)
    {
        internal::DataTableHeaderCell *cell=cells.back();

        cells.pop_back();
        dropPart(cell);
    }

    while(static_cast<int>(cells.size()) < count)
    {
        internal::DataTableHeaderCell *cell=m_header->newChild<internal::DataTableHeaderCell>();
        const int column=static_cast<int>(cells.size());

        cell->setPlacement(Placement::Owner);
        cell->m_table=this;
        cell->m_column=column;
        cell->m_grip->m_table=this;
        cell->m_grip->m_column=column;
        cell->setText(m_columns[column].caption);
        cells.push_back(cell);
    }

    // the drop indicator stays numbered after (drawn over) the cells
    if(m_header->m_indicator && m_header->getChildren().back() != m_header->m_indicator)
        m_header->m_indicator->bringToFront();

    for(DataTableRow *row : bodyRows())
        row->setCellCount(count);

    // a new column's cells are empty until the binder fills them
    if(m_virtualBody)
        m_virtualBody->refresh();

    if(m_sortColumn >= count)
        setSortColumn(-1, SortDirection::None, false);

    columnsChanged();
}

void DataTable::setColumnCaption(int column, const String &caption)
{
    if(column < 0 || column >= getColumnCount())
        return;

    m_columns[column].caption=caption;
    m_header->m_cells[column]->setText(caption);
}

const String &DataTable::getColumnCaption(int column) const
{
    static const String empty;

    if(column < 0 || column >= getColumnCount())
        return empty;
    return m_columns[column].caption;
}

void DataTable::setColumnWidth(int column, int width)
{
    if(column < 0 || column >= getColumnCount())
        return;

    Column &entry=m_columns[column];

    width=std::max(width, entry.minWidth);

    if(entry.width == width)
        return;

    entry.width=width;
    columnsChanged();
}

int DataTable::getColumnWidth(int column) const
{
    if(column < 0 || column >= getColumnCount())
        return 0;
    return m_columns[column].width;
}

void DataTable::setColumnMinWidth(int column, int width)
{
    if(column < 0 || column >= getColumnCount())
        return;

    Column &entry=m_columns[column];

    entry.minWidth=std::max(width, 0);

    if(entry.width < entry.minWidth)
    {
        entry.width=entry.minWidth;
        columnsChanged();
    }
}

int DataTable::getColumnMinWidth(int column) const
{
    if(column < 0 || column >= getColumnCount())
        return 0;
    return m_columns[column].minWidth;
}

int DataTable::getColumnLaidOutWidth(int column) const
{
    if(column < 0 || column >= getColumnCount())
        return 0;
    return m_header->m_cells[column]->getWidth();
}

void DataTable::setColumnOrder(const std::vector<int> &order)
{
    const int count=getColumnCount();

    if(order == m_order || static_cast<int>(order.size()) != count)
        return;

    std::vector<int> position(static_cast<size_t>(count), -1);

    for(size_t i=0; i < order.size(); ++i)
    {
        const int column=order[i];

        if(column < 0 || column >= count || position[static_cast<size_t>(column)] >= 0)
            return;
        position[static_cast<size_t>(column)]=static_cast<int>(i);
    }

    m_order=order;
    m_position.swap(position);
    columnsChanged();
}

int DataTable::getColumnAt(int position) const
{
    if(position < 0 || position >= static_cast<int>(m_order.size()))
        return -1;
    return m_order[static_cast<size_t>(position)];
}

int DataTable::getColumnPosition(int column) const
{
    if(column < 0 || column >= static_cast<int>(m_position.size()))
        return -1;
    return m_position[static_cast<size_t>(column)];
}

bool DataTable::moveColumn(int from, int to)
{
    const int count=getColumnCount();

    if(from < 0 || from >= count || to < 0 || to >= count || from == to)
        return false;

    std::vector<int> order=m_order;
    const int column=order[static_cast<size_t>(from)];

    order.erase(order.begin()+from);
    order.insert(order.begin()+to, column);
    setColumnOrder(order);
    return true;
}

///////////////////////////////////////////////////////////////////////////
// Cell editing

void DataTable::setColumnEditor(int column, CellEditorFactory factory)
{
    if(column < 0 || column >= getColumnCount())
        return;

    ColumnEditor &entry=m_columnEditors[static_cast<size_t>(column)];
    const bool had=static_cast<bool>(entry.factory);

    if(!factory && m_editing && m_editColumn == column)
        endCellEdit(false, true);

    if(!factory && entry.controlId)
    {
        if(Base *editor=Base::getControlById(entry.controlId))
            dropPart(editor);
        entry.controlId=0;
    }

    entry.factory=std::move(factory);

    const bool has=static_cast<bool>(entry.factory);

    if(had == has)
        return;

    m_cellEditorCount+=has ? 1 : -1;

    // the cell focus starts on the first editable column displayed
    if(!hasCellEditors())
        m_focusColumn=-1;
    else if(m_focusColumn < 0 || !hasColumnEditor(m_focusColumn))
    {
        m_focusColumn=-1;
        for(int position=0; position < getColumnCount() && m_focusColumn < 0; ++position)
        {
            if(hasColumnEditor(getColumnAt(position)))
                m_focusColumn=getColumnAt(position);
        }
    }

    // the rows' renderer keeps a ring slot while there are editors
    for(DataTableRow *row : bodyRows())
        row->addStateChange(StateChange_Background);
    syncCellFocus();
}

bool DataTable::hasColumnEditor(int column) const
{
    return column >= 0 && column < getColumnCount() && m_columnEditors[static_cast<size_t>(column)].factory;
}

Base *DataTable::getColumnEditor(int column) const
{
    if(column < 0 || column >= getColumnCount())
        return nullptr;

    const size_t id=m_columnEditors[static_cast<size_t>(column)].controlId;

    return id ? Base::getControlById(id) : nullptr;
}

Base *DataTable::getCellEditor() const
{
    return getColumnEditor(m_editColumn);
}

void DataTable::setFocusedColumn(int column)
{
    if(!hasCellEditors() || column < 0 || column >= getColumnCount() || column == m_focusColumn)
        return;

    m_focusColumn=column;
    syncCellFocus();
}

DataTableRow *DataTable::rowShowing(size_t item) const
{
    if(item == NoItem)
        return nullptr;
    if(m_virtualBody)
        return rowForItem(item);
    return item < m_rows.size() ? m_rows[item] : nullptr;
}

size_t DataTable::itemOf(const DataTableRow *row) const
{
    if(m_virtualBody)
        return itemForRow(row);

    const int index=getRowIndex(row);

    return index < 0 ? NoItem : static_cast<size_t>(index);
}

// Source mode: the selection's item (the multi-selection's focus); row mode:
// the focused row, else the selected one.
size_t DataTable::focusItem() const
{
    if(m_virtualBody)
        return cursorItem();

    if(const DataTableRow *row=gweni_cast<DataTableRow>(KeyboardFocus))
    {
        if(row->m_table == this)
            return itemOf(row);
    }
    if(const DataTableRow *row=gweni_cast<DataTableRow>(m_selection.getSelected()))
        return itemOf(row);
    return NoItem;
}

void DataTable::focusOnItem(size_t item)
{
    if(item == NoItem || item >= getItemCount())
        return;

    if(!m_virtualBody)
    {
        setSelectedRow(m_rows[item]);
        syncCellFocus();
        return;
    }
    if(!isMultiSelect())
        setSelectedItem(item, true);
    else if(itemSelectable(item) && cursorItem() != item)
        selectionGesture(m_items.select(itemKey(item)));
    scrollToItem(item);
    syncCellFocus();
}

void DataTable::syncCellFocus()
{
    // Row mode: every row is a control, so only the ringed row and the new
    // focus row are touched (a row's index is a scan, so no loop over them).
    if(!m_virtualBody)
    {
        DataTableRow *ringed=m_ringRowId ? gweni_cast<DataTableRow>(Base::getControlById(m_ringRowId)) : nullptr;

        if(!hasCellEditors() && !ringed)
            return;

        DataTableRow *target=hasCellEditors() ? rowShowing(focusItem()) : nullptr;

        if(ringed && ringed != target && ringed->m_table == this)
            ringed->setFocusedCell(-1);
        if(target)
            target->setFocusedCell(m_focusColumn);
        m_ringRowId=target ? target->getControlId() : 0;
        return;
    }

    // source mode: the pooled rows, the ones on screen
    const size_t item=hasCellEditors() ? focusItem() : NoItem;

    for(DataTableRow *row : bodyRows())
    {
        const size_t shown=itemOf(row);

        row->setFocusedCell((item != NoItem && shown == item) ? m_focusColumn : -1);
    }
}

bool DataTable::tableHoldsKeyboard() const
{
    if(KeyboardFocus == this)
        return true;

    const DataTableRow *row=gweni_cast<DataTableRow>(KeyboardFocus);

    return row && row->m_table == this;
}

bool DataTable::cellFocusKey(int step, bool down)
{
    if(!hasCellEditors() || m_editing || !tableHoldsKeyboard() || m_focusColumn < 0)
        return false;
    if(!down)
        return true;

    const int position=getColumnPosition(m_focusColumn)+step;

    if(position >= 0 && position < getColumnCount())
        setFocusedColumn(getColumnAt(position));
    return true;
}

bool DataTable::onKeyLeft(bool down)
{
    return cellFocusKey(-1, down) || ParentClass::onKeyLeft(down);
}

bool DataTable::onKeyRight(bool down)
{
    return cellFocusKey(1, down) || ParentClass::onKeyRight(down);
}

bool DataTable::onKeyF2(bool down)
{
    if(m_editing || !hasColumnEditor(m_focusColumn) || !tableHoldsKeyboard())
        return false;
    if(down)
        editCell(focusItem(), m_focusColumn);
    return true;
}

// Return commits an open editor (a single-line TextBox passes its press up
// here); on the focused table it opens the focused cell's.
bool DataTable::onKeyReturn(bool down)
{
    if(m_editing)
    {
        if(down)
            commitCellEdit();
        return true;
    }
    if(KeyboardFocus != this || !hasColumnEditor(m_focusColumn))
        return ParentClass::onKeyReturn(down);
    if(down)
        editCell(focusItem(), m_focusColumn);
    return true;
}

bool DataTable::onKeyEscape(bool down)
{
    if(!m_editing)
        return ParentClass::onKeyEscape(down);
    if(down)
        cancelCellEdit();
    return true;
}

bool DataTable::rowDoubleClicked(DataTableRow *row, int x, int y)
{
    const int column=row->cellAtCanvas(x, y);

    return hasColumnEditor(column) && editCell(itemOf(row), column);
}

bool DataTable::editCell(size_t item, int column)
{
    return openCellEditor(item, column, 2);
}

void DataTable::scrollCellIntoView(size_t item, int column)
{
    if(!m_body || column < 0 || column >= getColumnCount())
        return;

    const Rect &viewport=m_body->getViewport();

    if(!m_virtualBody && item < m_rows.size())
    {
        const DataTableRow *row=m_rows[item];
        const int top=m_body->getVerticalScrollOffset();

        if(row->getY() < top)
            m_body->setVerticalScrollOffset(row->getY());
        else if(row->getY()+row->getHeight() > top+viewport.h)
            m_body->setVerticalScrollOffset(row->getY()+row->getHeight()-viewport.h);
    }

    std::vector<int> x, w;
    const DataTableRow *row=rowShowing(item);
    const int pad=row ? row->getPadding().left : 0;

    columnSpans(contentWidth(), x, w);

    const int left=pad+x[static_cast<size_t>(column)];
    const int right=left+w[static_cast<size_t>(column)];
    const int at=m_body->getHorizontalScrollOffset();

    if(left < at)
        m_body->setHorizontalScrollOffset(left);
    else if(right > at+viewport.w)
        m_body->setHorizontalScrollOffset(std::min(left, right-viewport.w));
}

bool DataTable::openCellEditor(size_t item, int column, int waits)
{
    // an item that is no record (a TreeTable's placeholder row) is not edited
    if(!hasColumnEditor(column) || item == NoItem || item >= getItemCount() || !itemSelectable(item))
        return false;

    if(m_editing)
    {
        if(item == m_editItem && column == m_editColumn)
            return true;
        commitCellEdit();
    }

    ColumnEditor &entry=m_columnEditors[static_cast<size_t>(column)];
    Base *editor=getColumnEditor(column);

    if(!editor)
    {
        editor=entry.factory(this);

        if(!editor)
            return false;
        if(editor->getParent() != this)
            editor->setParent(this);
        if(!editor->asValueEditor())
        {
            dropPart(editor);
            return false;
        }
        editor->setPlacement(Placement::Owner);
        editor->setHidden(true);
        editor->asValueEditor()->onEdit.add(this, &DataTable::editorEdited);
        entry.controlId=editor->getControlId();
    }

    focusOnItem(item);
    m_focusColumn=column;
    syncCellFocus();
    scrollCellIntoView(item, column);

    // the cell's text is the row's: an item no row shows yet waits for the
    // layout that binds it (scrollToItem above), and opens in the next update
    if(waits > 0 && m_virtualBody && !m_cellValueText && !rowShowing(item))
    {
        if(Canvas *canvas=getCanvas())
        {
            const size_t id=getControlId();

            canvas->post([id, item, column, waits]()
                {
                    if(DataTable *table=gweni_cast<DataTable>(Base::getControlById(id)))
                        table->openCellEditor(item, column, waits-1);
                });
            return true;
        }
    }

    String text;

    if(m_cellValueText)
        text=m_cellValueText(item, column);
    else if(DataTableRow *row=rowShowing(item))
        text=row->getCellText(column);

    m_editItem=item;
    m_editColumn=column;
    m_editing=true;
    m_leavePosted=false;
    ++m_editSerial;
    m_editorClip=Rect();

    editor->asValueEditor()->setValueText(text);
    // a text editor's caret at the end, as F2 leaves a spreadsheet's
    if(TextBox *box=gweni_cast<TextBox>(editor))
        box->moveCaretToend();
    editor->setHidden(false);
    editor->bringToFront();
    // shown under a resting mouse: a click with no move after it is the
    // editor's, not the row's under it
    if(Canvas *canvas=getCanvas())
        canvas->hoverMayHaveMoved();
    invalidate();
    editor->focus();

    event::Info info(this);

    info.integer=static_cast<size_t>(EditPhase::Begin);
    info.point=Point(column, static_cast<int>(item));
    info.string=text;
    info.control=editor;
    onCellEdit.call(this, info);
    return true;
}

void DataTable::editorEdited(event::Info info)
{
    if(!m_editing || m_closingEdit || info.integer != static_cast<size_t>(EditPhase::Update))
        return;

    Base *editor=getCellEditor();

    if(!editor || info.controlCaller != editor)
        return;

    event::Info out(this);

    out.integer=static_cast<size_t>(EditPhase::Update);
    out.point=Point(m_editColumn, static_cast<int>(m_editItem));
    out.string=editor->asValueEditor()->valueText();
    out.control=editor;
    onCellEdit.call(this, out);
}

void DataTable::itemsReordering()
{
    if(m_editing)
        commitCellEdit();
}

void DataTable::editItemMoved(size_t item)
{
    if(!m_editing || item == m_editItem)
        return;
    m_editItem=item;
    // placed over its new row in the next layout (none: an empty clip, and
    // the cancel posted from there)
    invalidate();
}

void DataTable::commitCellEdit()
{
    endCellEdit(true, true);
}

void DataTable::cancelCellEdit()
{
    endCellEdit(false, true);
}

void DataTable::endCellEdit(bool commit, bool refocus)
{
    if(!m_editing)
        return;

    Base *editor=getCellEditor();
    const String text=editor ? editor->asValueEditor()->valueText() : String();
    const bool hadFocus=editor && within(KeyboardFocus, editor);
    // the editor lost the keyboard to a press in the table and its posted
    // leave has not run (a header sort click commits first): the press's
    // focus is given here, as the leave would have
    const bool leavePending=m_leavePosted && refocus && !hadFocus && pressedInTable(editor);

    // an edit whose record is no longer shown has no cell to commit to
    if(m_editItem == NoItem)
        commit=false;

    m_closingEdit=true;
    m_editing=false;
    ++m_editSerial;

    if(refocus && hadFocus)
    {
        if(m_virtualBody)
            focus();
        else if(DataTableRow *row=rowShowing(m_editItem))
            row->focus();
        else
            editor->unfocus();
    }

    if(editor)
    {
        if(inLayoutPass())
        {
            PlacementScope placement;
            editor->setHidden(true);
        }
        else
            editor->setHidden(true);
        // hidden under a resting mouse: the next click is the row's again
        if(Canvas *canvas=getCanvas())
            canvas->hoverMayHaveMoved();
    }
    invalidate();
    m_closingEdit=false;
    m_leavePosted=false;
    if(leavePending && m_virtualBody && !KeyboardFocus && visible())
        focus();

    event::Info info(this);

    info.integer=static_cast<size_t>(commit ? EditPhase::Commit : EditPhase::Cancel);
    info.point=Point(m_editColumn, static_cast<int>(m_editItem));
    info.string=text;
    info.control=editor;
    onCellEdit.call(this, info);

    // the cell stays named until the next edit opens, unless the handler
    // opened one
    if(!m_editing)
    {
        m_editItem=NoItem;
        m_editColumn=-1;
    }
}

bool DataTable::nextEditableCell(bool backwards, size_t &item, int &column) const
{
    const int count=getColumnCount();
    const size_t items=getItemCount();
    int position=getColumnPosition(m_editColumn);
    size_t at=m_editItem;

    for(size_t guard=0; guard <= static_cast<size_t>(count)*2; ++guard)
    {
        position+=backwards ? -1 : 1;
        if(position >= count)
        {
            if(at+1 >= items)
                return false;
            ++at;
            position=0;
        }
        else if(position < 0)
        {
            if(at == 0)
                return false;
            --at;
            position=count-1;
        }
        if(hasColumnEditor(getColumnAt(position)) && itemSelectable(at))
        {
            item=at;
            column=getColumnAt(position);
            return true;
        }
    }
    return false;
}

// The editor lost the keyboard: what follows is posted, so it never runs
// inside the focus change (or the layout pass) that told of it.
void DataTable::onDescendantInteraction(Base *control)
{
    ParentClass::onDescendantInteraction(control);

    // row mode: the focus item is the focused row, so the ring follows the
    // keyboard focus from row to row (each holder tells its table)
    if(!m_virtualBody && hasCellEditors() && gweni_cast<DataTableRow>(control))
        syncCellFocus();

    if(!m_editing || m_closingEdit)
        return;

    Base *editor=getCellEditor();

    if(!editor || !within(control, editor))
        return;
    if(within(KeyboardFocus, editor))
        return;

    postEditorLeft(input::isKeyDown(keys::Tab), input::isShiftDown());
}

void DataTable::postEditorLeft(bool tab, bool backwards)
{
    Canvas *canvas=getCanvas();

    if(m_leavePosted || !canvas)
        return;

    m_leavePosted=true;

    const size_t id=getControlId();
    const unsigned serial=m_editSerial;

    canvas->post([id, serial, tab, backwards]()
        {
            if(DataTable *table=gweni_cast<DataTable>(Base::getControlById(id)))
                table->editorLeft(serial, tab, backwards);
        });
}

void DataTable::editorLeft(unsigned serial, bool tab, bool backwards)
{
    if(!m_editing || serial != m_editSerial)
        return;

    m_leavePosted=false;

    Base *editor=getCellEditor();

    // A Tab commits and opens the next (or previous) editable cell.
    if(tab)
    {
        size_t item=NoItem;
        int column=-1;
        const bool next=nextEditableCell(backwards, item, column);
        // named by its key: the commit's handler may reorder the items (a
        // TreeTable rename re-sorted by nodeChanged())
        const uint64_t key=next ? itemKey(item) : 0;

        endCellEdit(true, true);
        if(next)
        {
            item=itemForKey(key);
            if(item != NoItem)
                editCell(item, column);
        }
        return;
    }

    // focused again meanwhile (a click back into it): it stays open, unless
    // its row is out of view
    const bool focused=editor && within(KeyboardFocus, editor);

    if(focused && m_editorClip.w > 0 && m_editorClip.h > 0)
        return;

    // A press on the table's own rows leaves nothing with the keyboard (the
    // input handler gives no focus to a keyboard-enabled parent of the focused
    // child, and the editor is the table's child): it goes back to the table,
    // as for a press with no edit open. (A row-mode row takes it itself.)
    const bool pressed=pressedInTable(editor);

    // the focus went elsewhere and stays there; a row scrolled out gives it
    // back to the table
    endCellEdit(true, focused);

    if(pressed && !KeyboardFocus && visible())
        focus();
}

bool DataTable::pressedInTable(const Base *editor) const
{
    return !KeyboardFocus && HoveredControl && within(HoveredControl, this)
        && !(editor && within(HoveredControl, editor));
}

const Rect *DataTable::getChildClipRect(const Base *child) const
{
    if(m_editColumn >= 0 && child == getCellEditor())
        return &m_editorClip;
    return ParentClass::getChildClipRect(child);
}

///////////////////////////////////////////////////////////////////////////
// Column drag

void DataTable::setColumnsReorderable(bool reorderable)
{
    if(m_columnsReorderable == reorderable)
        return;

    // a live column drag of this table ends with nothing moved
    if(!reorderable && draganddrop::isDragging() && draganddrop::SourceControl == m_header)
        draganddrop::cancel();

    m_columnsReorderable=reorderable;

    if(reorderable && !m_header->m_indicator)
    {
        internal::DropIndicator *indicator=m_header->newChild<internal::DropIndicator>();

        indicator->setPlacement(Placement::Owner);
        indicator->setMouseInputEnabled(false);
        indicator->setHidden(true);
        m_header->m_indicator=indicator;
    }
}

internal::DropIndicator *DataTable::getColumnDropIndicator() const
{
    return m_header->m_indicator;
}

bool DataTable::dragAndDrop_canAcceptPackage(draganddrop::Package *package)
{
    return m_columnsReorderable && package && package->sourceList == m_header
        && package->name == internal::ColumnPackageName;
}

// The gap before the first displayed cell whose middle is right of the point,
// else after the last.
int DataTable::columnGapAt(int headerX) const
{
    const int count=getColumnCount();

    for(int position=0; position < count; ++position)
    {
        const internal::DataTableHeaderCell *cell=m_header->m_cells[static_cast<size_t>(getColumnAt(position))];

        if(headerX < cell->getX()+cell->getWidth()/2)
            return position;
    }
    return count;
}

// A 2-unit bar centred on the gap's edge, the header's height. Only a new gap
// moves it, so a move that keeps the gap writes nothing.
void DataTable::placeColumnIndicator(int gap)
{
    internal::DropIndicator *indicator=m_header->m_indicator;

    if(!indicator || gap == m_columnDropGap)
        return;

    m_columnDropGap=gap;

    const int count=getColumnCount();

    if(gap < 0 || count == 0)
    {
        indicator->setHidden(true);
        return;
    }

    int edge;

    if(gap < count)
        edge=m_header->m_cells[static_cast<size_t>(getColumnAt(gap))]->getX();
    else
    {
        const internal::DataTableHeaderCell *last=m_header->m_cells[static_cast<size_t>(getColumnAt(count-1))];

        edge=last->getX()+last->getWidth();
    }

    const int thickness=Reorderable::IndicatorThickness;

    indicator->place(Rect(edge-thickness/2, 0, thickness, m_header->getHeight()));
    indicator->setHidden(false);
}

void DataTable::dragAndDrop_hoverEnter(draganddrop::Package *package, int x, int y)
{
    m_columnDropGap=-1;
    dragAndDrop_hover(package, x, y);
}

void DataTable::dragAndDrop_hoverLeave(draganddrop::Package * /*package*/)
{
    placeColumnIndicator(-1);
}

void DataTable::dragAndDrop_hover(draganddrop::Package * /*package*/, int x, int y)
{
    placeColumnIndicator(columnGapAt(m_header->canvasPosToLocal(Point(x, y)).x));
}

// The drag core has told the target it left (hoverLeave) before the drop, so
// the gap is read again from the point.
bool DataTable::dragAndDrop_handleDrop(draganddrop::Package *package, int x, int y)
{
    const int column=static_cast<int>(package->key);
    const int from=getColumnPosition(column);

    if(from < 0)
        return false;

    const int gap=columnGapAt(m_header->canvasPosToLocal(Point(x, y)).x);
    const int to=columnDropPosition(from, gap);

    if(!moveColumn(from, to))
        return true;

    event::Info info(this);

    info.integer=static_cast<size_t>(column);
    info.point=Point(from, to);
    onColumnMoved.call(this, info);
    return true;
}

void DataTable::setLastColumnStretch(bool stretch)
{
    if(m_stretchLast == stretch)
        return;

    m_stretchLast=stretch;
    columnsChanged();
}

void DataTable::columnSpans(int width, std::vector<int> &x, std::vector<int> &w) const
{
    const size_t count=m_columns.size();
    int at=0;

    x.resize(count);
    w.resize(count);

    for(int column : m_order)
    {
        const size_t i=static_cast<size_t>(column);

        x[i]=at;
        w[i]=m_columns[i].width;
        at+=w[i];
    }

    if(m_stretchLast && count > 0 && at < width)
        w[static_cast<size_t>(m_order.back())]+=width-at;
}

int DataTable::contentWidth() const
{
    int width=0;

    for(const Column &column : m_columns)
        width+=column.width;
    return width;
}

// The rows' and the header's preferred widths are the columns' sum, and they
// place their cells at the columns: each is laid out again. A row's cells
// before the changed column keep their bounds, so they are not marked.
void DataTable::columnsChanged()
{
    m_header->invalidate();

    for(DataTableRow *row : bodyRows())
        row->invalidate();

    // the content's width, which the source-mode body takes from the columns
    // and not from its rows (an empty table has none)
    if(m_virtualBody)
        m_virtualBody->invalidate();
}

void DataTable::headerCellPressed(int column)
{
    // A reorderable table goes back to its own order after descending: the
    // order the user drags rows into, which a sort column hides.
    if(isReorderable() && column == m_sortColumn && m_sortDirection == SortDirection::Descending)
    {
        setSortColumn(-1, SortDirection::None, true);
        return;
    }

    const SortDirection direction=(column == m_sortColumn && m_sortDirection == SortDirection::Ascending)?
        SortDirection::Descending:SortDirection::Ascending;

    setSortColumn(column, direction, true);
}

namespace
{

// The rows of a row-mode table, as a column's cards, reordered within the
// table only while it has no sort column.
class DataTableRowReorder: public CardReorder
{
public:
    DataTableRowReorder(ScrollControl *body, const DataTable *table): CardReorder(body), m_table(table) {}

protected:
    bool reorderWithinNow() const override { return m_table->getSortColumn() < 0; }

private:
    const DataTable *m_table;
};

// The items of a source-mode table, as a VirtualList's, likewise.
class DataTableItemReorder: public VirtualListReorder
{
public:
    DataTableItemReorder(VirtualList *body, const DataTable *table, KeyOf keyOf, IndexOf indexOf):
        VirtualListReorder(body, std::move(keyOf), std::move(indexOf)), m_table(table)
    {}

protected:
    bool reorderWithinNow() const override { return m_table->getSortColumn() < 0; }

private:
    const DataTable *m_table;
};

}//namespace

Reorderable *DataTable::setRowsReorderable(bool reorderable)
{
    // off in either mode: the body in use drops its Reorderable
    if(!reorderable)
    {
        if(m_body)
            m_body->setReorderable(nullptr);
        return nullptr;
    }

    if(isSourceMode() || !m_rowBody)
        return nullptr;

    if(!m_rowBody->getReorderable())
        m_rowBody->setReorderable(std::make_unique<DataTableRowReorder>(m_rowBody, this));
    return m_rowBody->getReorderable();
}

Reorderable *DataTable::setItemsReorderable(VirtualListReorder::KeyOf keyOf, VirtualListReorder::IndexOf indexOf)
{
    enterSourceMode();
    m_virtualBody->setReorderable(std::make_unique<DataTableItemReorder>(m_virtualBody, this,
        std::move(keyOf), std::move(indexOf)));
    return m_virtualBody->getReorderable();
}

Reorderable *DataTable::getReorderable() const
{
    return m_body ? m_body->getReorderable() : nullptr;
}

void DataTable::setSortColumn(int column, SortDirection direction, bool doEvents)
{
    if(column < 0 || column >= getColumnCount() || direction == SortDirection::None)
    {
        column=-1;
        direction=SortDirection::None;
    }

    if(column == m_sortColumn && direction == m_sortDirection)
        return;

    const std::vector<internal::DataTableHeaderCell *> &cells=m_header->m_cells;

    if(m_sortColumn >= 0 && m_sortColumn < static_cast<int>(cells.size()))
        cells[m_sortColumn]->setSortDirection(SortDirection::None);

    m_sortColumn=column;
    m_sortDirection=direction;

    if(column >= 0)
        cells[column]->setSortDirection(direction);

    // the open edit is the item's at this index: closed before the order moves
    itemsReordering();
    sortOrderChanged();
    if(!doEvents)
        return;

    event::Info info(this);

    info.integer=(column >= 0)?static_cast<size_t>(column):static_cast<size_t>(-1);
    info.point=Point(column, direction == SortDirection::Ascending?1:
        (direction == SortDirection::Descending?-1:0));
    onSortChanged.call(this, info);
}

void DataTable::setStriped(bool striped)
{
    if(m_striped == striped)
        return;

    m_striped=striped;
    restripe();
}

void DataTable::setBorders(DataTableBorders borders)
{
    if(m_borders == borders)
        return;

    m_borders=borders;

    for(DataTableRow *row : bodyRows())
        row->addStateChange(StateChange_Background);
}

bool DataTable::hasRowBorders() const
{
    return (static_cast<int>(m_borders) & static_cast<int>(DataTableBorders::Rows)) != 0;
}

bool DataTable::hasColumnBorders() const
{
    return (static_cast<int>(m_borders) & static_cast<int>(DataTableBorders::Columns)) != 0;
}

// Docked Top in the body's inner panel (a Selectable docks Top), after the
// other rows.
DataTableRow *DataTable::addRow()
{
    if(isSourceMode())
        return nullptr;

    DataTableRow *row=m_rowBody->newChild<DataTableRow>();

    row->m_table=this;
    row->setCellCount(getColumnCount());
    m_selection.add(row);
    m_rows.push_back(row);
    row->setStriped(m_striped && (m_rows.size()%2) == 0);
    return row;
}

void DataTable::removeRow(DataTableRow *row)
{
    auto it=std::find(m_rows.begin(), m_rows.end(), row);

    if(it == m_rows.end())
        return;

    // the edited row going cancels its edit, one above it moves it: commits
    if(m_editing)
    {
        const size_t index=static_cast<size_t>(it-m_rows.begin());

        if(index == m_editItem)
            cancelCellEdit();
        else if(index < m_editItem)
            commitCellEdit();
        it=std::find(m_rows.begin(), m_rows.end(), row);
        if(it == m_rows.end())
            return;
    }

    m_rows.erase(it);
    row->m_table=nullptr;
    // onSelectionChange fires if it was the selected row
    m_selection.remove(row);
    dropPart(row);
    restripe();
}

void DataTable::clear()
{
    std::vector<DataTableRow *> rows;

    cancelCellEdit();
    rows.swap(m_rows);

    if(m_selection.getSelected())
        setSelectedRow(nullptr);

    for(DataTableRow *row : rows)
    {
        row->m_table=nullptr;
        m_selection.remove(row);
        dropPart(row);
    }
}

DataTableRow *DataTable::getRow(int index) const
{
    if(index < 0 || index >= rowCount())
        return nullptr;
    return m_rows[index];
}

int DataTable::getRowIndex(const DataTableRow *row) const
{
    auto it=std::find(m_rows.begin(), m_rows.end(), row);

    return (it == m_rows.end())?-1:static_cast<int>(it-m_rows.begin());
}

// The rows are docked Top in the inner panel, in its child order: each is
// brought to its end in turn, which leaves them in the new order.
void DataTable::setRowOrder(const std::vector<DataTableRow *> &rows)
{
    if(isSourceMode() || rows.size() != m_rows.size() || rows == m_rows)
        return;
    // the commit's handler may edit the rows: they are checked after it
    itemsReordering();
    if(rows.size() != m_rows.size() || rows == m_rows)
        return;

    std::vector<DataTableRow *> mine=m_rows;
    std::vector<DataTableRow *> given=rows;

    std::sort(mine.begin(), mine.end());
    std::sort(given.begin(), given.end());

    if(mine != given)
        return;

    for(DataTableRow *row : rows)
        row->bringToFront();

    m_rows=rows;
    restripe();
}

DataTableRow *DataTable::getSelectedRow() const
{
    if(isSourceMode())
        return rowForItem(getSelectedItem());

    return gweni_cast<DataTableRow>(m_selection.getSelected());
}

void DataTable::setSelectedRow(DataTableRow *row)
{
    if(isSourceMode())
    {
        if(!row)
            setSelectedItem(NoItem);
        else if(row->m_table == this)
            setSelectedItem(itemForRow(row));
        return;
    }

    if(!row)
    {
        if(Selectable *selected=m_selection.getSelected())
            selected->setSelected(false);
        return;
    }

    if(row->m_table == this)
        row->setSelected(true);
}

void DataTable::groupSelectionChanged(event::Info)
{
    syncCellFocus();

    event::Info info(this);

    info.control=getSelectedRow();
    onSelectionChange.call(this, info);
}

// A row deleted outright, not through removeRow(): the group forgets it
// itself (without the event).
void DataTable::rowDeleted(DataTableRow *row)
{
    auto it=std::find(m_rows.begin(), m_rows.end(), row);

    if(it == m_rows.end())
        return;

    m_rows.erase(it);
    restripe();
}

// Every odd row of the row order is filled (in source mode, every row showing
// an odd item); a row whose stripe does not change is not marked.
void DataTable::restripe()
{
    if(m_virtualBody)
    {
        for(DataTableRow *row : bodyRows())
        {
            const size_t item=itemForRow(row);

            row->setStriped(m_striped && item != NoItem && ((item+m_sourceStripePhase)%2) == 1);
        }
        return;
    }

    for(size_t i=0; i < m_rows.size(); ++i)
        m_rows[i]->setStriped(m_striped && (i%2) == 1);
}

///////////////////////////////////////////////////////////////////////////
// Source mode

// The row-mode body goes with its rows (deleted with it once the frame is
// over); the selection they held is dropped first, with its event. The
// VirtualList body takes its place, after the header in the child order as
// the old one was, and makes DataTableRows of the table's columns.
void DataTable::enterSourceMode()
{
    if(m_virtualBody)
        return;

    if(m_selection.getSelected())
        setSelectedRow(nullptr);

    for(DataTableRow *row : m_rows)
    {
        row->m_table=nullptr;
        m_selection.remove(row);
    }
    m_rows.clear();

    dropPart(m_rowBody);
    m_rowBody=nullptr;

    m_virtualBody=newChild<internal::DataTableVirtualBody>();
    m_virtualBody->m_table=this;
    m_virtualBody->setPlacement(Placement::Owner);
    m_virtualBody->setRowHeight(m_rowHeight);
    m_virtualBody->setRowFactory([this](Base *parent) -> Base *
        {
            DataTableRow *row=newSourceRow(parent);

            // the table holds the keyboard focus, not a pooled row, which
            // gives it up when it is bound to another item
            row->setKeyboardInputEnabled(false);
            row->setTabable(false);
            row->m_table=this;
            row->setCellCount(getColumnCount());
            return row;
        });
    m_virtualBody->setRowBinder([this](Base *row, size_t item) { bindRow(row, item); });
    m_body=m_virtualBody;

    // a press on a row focuses the table (its first ancestor taking keys),
    // which takes the row keys
    setKeyboardInputEnabled(true);
    setTabable(true);
}

DataTableRow *DataTable::newSourceRow(Base *parent)
{
    return parent->newChild<DataTableRow>();
}

// The row takes the stripe and the selection of its item, as the row-mode
// rows have them by their place, before the app fills its cells. The binder
// assigns or clears item-owned colour sources; interaction never rebinds.
void DataTable::bindRow(Base *control, size_t item)
{
    DataTableRow *row=gweni_cast<DataTableRow>(control);

    if(!row)
        return;

    row->setStriped(m_striped && ((item+m_sourceStripePhase)%2) == 1);
    row->setSelected(isItemSelected(item), false);
    row->setFocusedCell((hasCellEditors() && item == focusItem()) ? m_focusColumn : -1);

    if(m_rowBinder)
        m_rowBinder(row, item);
}

void DataTable::itemRowPressed(DataTableRow *row)
{
    const size_t item=itemForRow(row);

    if(item == NoItem)
        return;
    if(!isMultiSelect())
    {
        setSelectedItem(item);
        return;
    }
    if(!itemSelectable(item))
        return;

    // Ctrl toggles, Shift the range from the anchor (Ctrl+Shift adding it)
    const uint64_t key=itemKey(item);
    const bool ctrl=input::isControlDown();
    bool changed;

    if(input::isShiftDown())
        changed=m_items.extendTo(key, itemOrder(), ctrl);
    else if(ctrl)
        changed=m_items.toggle(key);
    else
        changed=m_items.select(key);
    selectionGesture(changed);
}

void DataTable::setItemCount(size_t count)
{
    enterSourceMode();
    if(m_editing && m_editItem >= count)
        cancelCellEdit();
    m_virtualBody->setItemCount(count);

    if(m_selectedItem != NoItem && m_selectedItem >= count)
        setSelectedItem(NoItem);

    // with the item index as the key, an item past the end is gone
    if(isMultiSelect() && !m_keyOf)
    {
        std::vector<uint64_t> gone;

        for(uint64_t key : m_items.getSelection())
        {
            if(key >= count)
                gone.push_back(key);
        }

        bool changed=false;

        for(uint64_t key : gone)
            changed=m_items.erase(key) || changed;
        if(changed)
            selectionGesture(true);
    }
}

size_t DataTable::getItemCount() const
{
    return m_virtualBody?m_virtualBody->getItemCount():m_rows.size();
}

void DataTable::setRowBinder(RowBinder binder)
{
    enterSourceMode();
    m_rowBinder=std::move(binder);
    m_virtualBody->refresh();
}

void DataTable::rebind()
{
    itemsReordering();
    if(m_virtualBody)
        m_virtualBody->refresh();
}

void DataTable::rebindItem(size_t item)
{
    if(m_virtualBody)
        m_virtualBody->refreshItem(item);
}

void DataTable::setRowHeight(int height)
{
    m_rowHeight=std::max(height, 1);

    if(m_virtualBody)
        m_virtualBody->setRowHeight(m_rowHeight);
}

int DataTable::sourceScrollOffset()
{
    if(!m_virtualBody)
        return 0;

    m_virtualBody->takeBarScroll();
    return m_virtualBody->getVerticalScrollOffset();
}

void DataTable::syncSourceRows(size_t selected, size_t stripePhase)
{
    if(!m_virtualBody)
        return;

    m_selectedItem=selected < getItemCount()?selected:NoItem;
    m_sourceStripePhase=stripePhase%2;
    for(Base *control : m_virtualBody->getRows())
    {
        DataTableRow *row=gweni_cast<DataTableRow>(control);

        if(!row)
            continue;

        const size_t item=itemForRow(row);

        row->setSelected(item != NoItem && isItemSelected(item), false);
        // A freed row is about to be hidden or bound to its next node. Leave
        // its old stripe until that binding rather than clearing it now and
        // setting it back, which would mark a background that did not change.
        if(item != NoItem)
            row->setStriped(m_striped && ((item+m_sourceStripePhase)%2) == 1);
    }
}

// The selection is the item: the row showing the old one (if it is on
// screen) shows it no more, the row showing the new one does, and a row that
// comes to show either later is bound with it (bindRow). The rows' own
// selection has no group and fires nothing.
void DataTable::setSelectedItem(size_t item, bool doEvents)
{
    if(!m_virtualBody)
        return;

    if(item >= getItemCount())
        item=NoItem;

    if(isMultiSelect())
    {
        if(item != NoItem && !itemSelectable(item))
            return;

        const bool changed=(item == NoItem)?m_items.clear():m_items.select(itemKey(item));

        if(!changed)
            return;
        syncSelectionLooks();
        selectedItemChanged(rowForItem(item), item, doEvents);
        return;
    }

    if(item == m_selectedItem)
        return;

    if(DataTableRow *previous=rowForItem(m_selectedItem))
        previous->setSelected(false, false);

    m_selectedItem=item;

    DataTableRow *row=rowForItem(item);

    if(row)
        row->setSelected(true, false);

    selectedItemChanged(row, item, doEvents);
}

void DataTable::selectedItemChanged(DataTableRow *row, size_t item, bool doEvents)
{
    syncCellFocus();

    if(!doEvents)
        return;

    event::Info info(this);

    info.control=row;
    info.integer=item;
    onSelectionChange.call(this, info);
}

///////////////////////////////////////////////////////////////////////////
// Source mode's row keys

size_t DataTable::pageRows() const
{
    if(!m_virtualBody)
        return 1;

    return static_cast<size_t>(std::max(1, m_virtualBody->getViewportHeight()/m_rowHeight));
}

void DataTable::moveSelectionTo(size_t item)
{
    setSelectedItem(item, true);
    scrollToItem(getSelectedItem());
}

// Up and Down a row, Home and End to the first and the last, PageUp and
// PageDown the rows the viewport shows whole, the selection kept in view. With
// nothing selected every one of them selects the first item but End, which
// selects the last. A release of one of them is taken too, so it does not go
// on to an ancestor; in row mode, on an empty table and from a focused control
// in a cell (a TextBox, whose keys bubble up through the table) they go on.
bool DataTable::rowKey(int key, bool down)
{
    const size_t count=getItemCount();

    if(!m_virtualBody || count == 0 || KeyboardFocus != this)
        return false;
    if(!down)
        return true;

    const size_t last=count-1;
    const size_t at=cursorItem();
    const bool none=(at == NoItem);
    size_t item=none?0:at;

    switch(key)
    {
    case keys::Up:
        if(!none && at > 0)
            item=at-1;
        break;
    case keys::Down:
        if(!none)
            item=std::min(at+1, last);
        break;
    case keys::PageUp:
        if(!none)
            item=(at > pageRows())?at-pageRows():0;
        break;
    case keys::PageDown:
        if(!none)
            item=std::min(at+pageRows(), last);
        break;
    case keys::Home:
        item=0;
        break;
    case keys::End:
        item=last;
        break;
    default:
        return false;
    }

    // an item that is no record: passed over going down, else the one above
    if(isMultiSelect() && !itemSelectable(item))
    {
        const bool down=at != NoItem && at < item && item+1 < count;

        if(!down && item == 0)
            return true;
        item=down?item+1:item-1;
    }
    if(isMultiSelect() && input::isShiftDown())
    {
        selectionGesture(m_items.extendTo(itemKey(item), itemOrder()));
        scrollToItem(item);
        return true;
    }
    if(isMultiSelect())
    {
        // a plain key on the one selected item still moves nothing
        selectionGesture(m_items.select(itemKey(item)));
        scrollToItem(item);
        return true;
    }

    moveSelectionTo(item);
    return true;
}

bool DataTable::onKeyUp(bool down)
{
    return rowKey(keys::Up, down);
}

bool DataTable::onKeyDown(bool down)
{
    return rowKey(keys::Down, down);
}

bool DataTable::onKeyHome(bool down)
{
    return rowKey(keys::Home, down);
}

bool DataTable::onKeyend(bool down)
{
    return rowKey(keys::End, down);
}

bool DataTable::onKeyPageUp(bool down)
{
    return rowKey(keys::PageUp, down);
}

bool DataTable::onKeyPageDown(bool down)
{
    return rowKey(keys::PageDown, down);
}

///////////////////////////////////////////////////////////////////////////
// Source mode's multi-selection

void DataTable::setItemKeys(ItemKeyOf keyOf, ItemIndexOf indexOf)
{
    if(!keyOf || !indexOf)
    {
        keyOf=nullptr;
        indexOf=nullptr;
    }
    m_keyOf=std::move(keyOf);
    m_indexOf=std::move(indexOf);
    syncSelectionLooks();
}

uint64_t DataTable::itemKey(size_t item) const
{
    return m_keyOf?m_keyOf(item):static_cast<uint64_t>(item);
}

size_t DataTable::itemForKey(uint64_t key) const
{
    const size_t count=getItemCount();
    const size_t item=m_indexOf?m_indexOf(key):
        (key < count?static_cast<size_t>(key):NoItem);

    return item < count?item:NoItem;
}

ItemSelection::Order DataTable::itemOrder() const
{
    ItemSelection::Order order;

    order.count=getItemCount();
    order.key=[this](size_t item) { return itemKey(item); };
    order.indexOf=[this](uint64_t key)
        {
            const size_t item=itemForKey(key);

            return item == NoItem?ItemSelection::NoIndex:item;
        };
    return order;
}

void DataTable::setSelectionMode(SelectionMode mode)
{
    if(mode == getSelectionMode())
        return;

    const String ctrlA=acceleratorKey("Ctrl + A");

    if(mode == SelectionMode::Multiple)
    {
        std::vector<uint64_t> keys;

        if(m_selectedItem != NoItem)
            keys.push_back(itemKey(m_selectedItem));
        m_items.setSelectionMode(mode);
        m_items.setSelection(keys);
        m_selectedItem=NoItem;
        addAccelerator("Ctrl + A", &DataTable::onSelectAll);
    }
    else
    {
        m_items.setSelectionMode(mode);

        const ItemSelection::Keys &keys=m_items.getSelection();

        m_selectedItem=keys.empty()?NoItem:itemForKey(*keys.begin());
        m_items.clear();

        AccelMap::iterator found=m_accelerators.find(ctrlA);

        if(found != m_accelerators.end())
        {
            delete found->second;
            m_accelerators.erase(found);
        }
    }
    syncSelectionLooks();
}

ItemSelection::Keys DataTable::getSelection() const
{
    if(isMultiSelect())
        return m_items.getSelection();

    ItemSelection::Keys keys;

    if(m_selectedItem != NoItem)
        keys.insert(itemKey(m_selectedItem));
    return keys;
}

void DataTable::setSelection(const std::vector<uint64_t> &keys)
{
    if(!isMultiSelect())
    {
        setSelectedItem(keys.empty()?NoItem:itemForKey(keys.front()), false);
        return;
    }
    m_items.setSelection(keys);
    syncSelectionLooks();
}

bool DataTable::deselectKey(uint64_t key)
{
    if(!isMultiSelect())
    {
        if(m_selectedItem == NoItem || itemKey(m_selectedItem) != key)
            return false;
        setSelectedItem(NoItem, false);
        return true;
    }
    if(!m_items.erase(key))
        return false;
    syncSelectionLooks();
    return true;
}

bool DataTable::itemSelectable(size_t item) const
{
    return !m_unselectableKey || itemKey(item) != *m_unselectableKey;
}

bool DataTable::isItemSelected(size_t item) const
{
    if(item == NoItem)
        return false;
    if(!isMultiSelect())
        return item == m_selectedItem;
    return m_items.contains(itemKey(item));
}

size_t DataTable::getSelectedItem() const
{
    if(!isMultiSelect())
        return m_selectedItem;

    for(const std::optional<uint64_t> &end : {m_items.focus(), m_items.anchor()})
    {
        if(end && m_items.contains(*end))
        {
            const size_t item=itemForKey(*end);

            if(item != NoItem)
                return item;
        }
    }
    return NoItem;
}

size_t DataTable::cursorItem() const
{
    if(!isMultiSelect())
        return m_selectedItem;
    if(m_items.focus())
        return itemForKey(*m_items.focus());
    return NoItem;
}

void DataTable::syncSelectionLooks()
{
    if(!m_virtualBody)
        return;

    for(Base *control : m_virtualBody->getRows())
    {
        DataTableRow *row=gweni_cast<DataTableRow>(control);
        const size_t item=row?itemForRow(row):NoItem;

        if(item != NoItem)
            row->setSelected(isItemSelected(item), false);
    }
    syncCellFocus();
}

void DataTable::selectionGesture(bool changed)
{
    // a range or Ctrl+A over items that are no record leaves them out
    if(m_unselectableKey)
        m_items.erase(*m_unselectableKey);
    if(!changed)
        return;
    syncSelectionLooks();

    const size_t item=m_items.focus()?itemForKey(*m_items.focus()):NoItem;

    selectedItemChanged(rowForItem(item), item, true);
}

void DataTable::onSelectAll(event::Info)
{
    if(!isMultiSelect() || !m_virtualBody)
        return;
    selectionGesture(m_items.selectAll(itemOrder()));
}

DataTableRow *DataTable::rowForItem(size_t item) const
{
    if(!m_virtualBody || item == NoItem)
        return nullptr;

    return gweni_cast<DataTableRow>(m_virtualBody->rowForItem(item));
}

size_t DataTable::itemForRow(const DataTableRow *row) const
{
    return m_virtualBody?m_virtualBody->itemForRow(row):NoItem;
}

void DataTable::scrollToItem(size_t item)
{
    if(m_virtualBody)
        m_virtualBody->scrollToItem(item);
}

// The header and the body, stacked; with a size asked for that is the size.
void DataTable::calculateSize(skin::Base *skin, Dim dim)
{
    m_header->doCalculateSize(skin, dim);
    m_body->doCalculateSize(skin, dim);

    // the open editor is placed over its cell in arrange; its own subtree is
    // measured here
    if(Base *editor=getCellEditor())
    {
        if(!editor->hidden())
            editor->doCalculateSize(skin, dim);
    }

    const Size header=m_header->hidden()?Size(0, 0):m_header->getPreferredSize();
    const Size &body=m_body->getPreferredSize();
    const Rect &requested=getRequestedBounds();

    if(dim == Dim::X)
    {
        const int content=std::max(header.width, body.width)+m_padding.left+m_padding.right;

        m_preferredSize.width=preferredFromContent(sizedByRequest(Dim::X)?requested.w:content, Dim::X);
    }
    else
    {
        const int content=header.height+body.height+m_padding.top+m_padding.bottom;

        m_preferredSize.height=preferredFromContent(sizedByRequest(Dim::Y)?requested.h:content, Dim::Y);
    }
}

// The header's cells follow the body's content, whose width and scroll
// position the body only knows once it is laid out, and the body lays its
// subtree out in its Y arrange (ScrollControl). So, like a ScrollControl, the
// table leaves its subtree alone in X and does it all in Y, once its own size
// is final: the header and the body placed, the body laid out, then the header
// handed the content's origin and width and laid out X and then Y.
void DataTable::arrange(skin::Base *skin, Dim dim)
{
    if(dim == Dim::X)
        return;

    stampLayoutPass();

    if(needsLayout())
    {
        m_needsLayout=false;
        layout(skin);
    }

    const Rect area(m_padding.left, m_padding.top,
        std::max(0, getWidth()-m_padding.left-m_padding.right),
        std::max(0, getHeight()-m_padding.top-m_padding.bottom));
    const int headerHeight=m_header->hidden()?0:std::min(area.h, m_header->getPreferredSize().height);

    placeChild(m_header, area.x, area.y, area.w, headerHeight);
    placeChild(m_body, area.x, area.y+headerHeight, area.w, area.h-headerHeight);

    m_body->doArrange(skin, Dim::X);
    m_body->doArrange(skin, Dim::Y);

    if(!m_header->hidden())
    {
        const Base *panel=m_body->getInnerPanel();
        const Rect &viewport=m_body->getViewport();

        {
            PlacementScope placement;

            m_header->setTrack(panel->getX(), panel->getWidth(), viewport.x, viewport.w);
        }

        m_header->doArrange(skin, Dim::X);
        m_header->doArrange(skin, Dim::Y);
    }

    // The open editor over its cell, clipped to the body's viewport. A row
    // scrolled out of the viewport (or no longer pooled) leaves it with an
    // empty clip, and the commit is posted: it is not fired inside the pass.
    if(Base *editor=getCellEditor())
    {
        if(m_editing && !editor->hidden())
        {
            const Rect &viewport=m_body->getViewport();
            const Rect view(m_body->getX()+viewport.x, m_body->getY()+viewport.y, viewport.w, viewport.h);
            DataTableRow *row=rowShowing(m_editItem);
            Label *cell=row ? row->getCell(m_editColumn) : nullptr;
            Rect clip;

            if(cell && !cell->hidden() && !row->hidden())
            {
                const Point at=canvasPosToLocal(cell->localPosToCanvas());
                const Rect rect(at.x, at.y, cell->getWidth(), cell->getHeight());

                placeChild(editor, rect);
                editor->doArrange(skin, Dim::X);
                editor->doArrange(skin, Dim::Y);

                const int x0=std::max(rect.x, view.x), y0=std::max(rect.y, view.y);
                const int x1=std::min(rect.x+rect.w, view.x+view.w), y1=std::min(rect.y+rect.h, view.y+view.h);

                if(x1 > x0 && y1 > y0)
                    clip=Rect(x0, y0, x1-x0, y1-y0);
            }

            if(!(clip == m_editorClip))
            {
                m_editorClip=clip;
                editor->addStateChangeRecursive(StateChange_Geometry);
            }

            if(clip.w <= 0 || clip.h <= 0)
                postEditorLeft(false, false);
        }
    }

    postLayout(skin);
}

}//namespace controls
}//namespace gweni

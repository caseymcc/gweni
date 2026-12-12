/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_controls_datatable_h_
#define _gweni_controls_datatable_h_

#include <gweni/controls/button.h>
#include <gweni/controls/itemSelection.h>
#include <gweni/controls/label.h>
#include <gweni/controls/reorderable.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/selectable.h>
#include <gweni/controls/virtualList.h>

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{

class DataTable;

//! A column's sort order, as its header shows it with a chevron.
enum class SortDirection
{
    None,
    Ascending,
    Descending
};

//! The rules a DataTable draws between its body cells: along each row's bottom,
//! between the columns, or both. The header always has its column rules (they
//! are where a column is resized).
enum class DataTableBorders
{
    None=0,
    Rows=1,
    Columns=2,
    All=3
};

namespace internal
{

//! The grab zone at a header cell's right edge: dragging it resizes the
//! column. It draws the column's rule along that edge, lit while hovered or
//! dragged, and shows the resize cursor.
class GWENI_EXPORT DataTableColumnGrip: public controls::Base
{
public:
    GWENI_CONTROL(DataTableColumnGrip, controls::Base);

public:
    //! The zone's width, in units, inside the cell's right edge.
    static constexpr int Width=5;

    void onMouseClickLeft(int x, int y, bool down) override;
    void mousePressCancelled() override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;

    bool isDragging() const { return m_dragging; }
    int getColumn() const { return m_column; }

private:
    friend class controls::DataTable;

    DataTable *m_table=nullptr;
    int m_column=0;
    bool m_dragging=false;
    int m_startX=0;
    int m_startWidth=0;
};

//! A column's header: its caption, and a chevron (up ascending, down
//! descending) in a column it always keeps at its right, so sorting never
//! changes its size. A click outside the grip sorts by the column.
class GWENI_EXPORT DataTableHeaderCell: public Button
{
public:
    GWENI_CONTROL(DataTableHeaderCell, Button);

public:
    //! The chevron's side, and the inset on each side of it: the right text
    //! padding is ChevronInset+ChevronSize+ChevronInset.
    static constexpr int ChevronSize=8;
    static constexpr int ChevronInset=6;

    int getColumn() const { return m_column; }
    SortDirection getSortDirection() const { return m_sort; }
    DataTableColumnGrip *getGrip() const { return m_grip; }

    void onPress(event::Info info) override;

protected:
    void arrangeHorizontal(skin::Base *skin) override;
    void arrangeVertical(skin::Base *skin) override;

private:
    friend class controls::DataTable;

    void setSortDirection(SortDirection direction);

    DataTable *m_table=nullptr;
    DataTableColumnGrip *m_grip=nullptr;
    int m_column=0;
    SortDirection m_sort=SortDirection::None;
};

//! The header strip: one cell per column, placed at the columns of the body's
//! scrolled content (the DataTable hands it the content's origin and width
//! after laying the body out), and clipped to the body's viewport.
class GWENI_EXPORT DataTableHeader: public controls::Base
{
public:
    GWENI_CONTROL(DataTableHeader, controls::Base);

public:
    void calculateSize(skin::Base *skin, Dim dim) override;

    //! The cells are drawn and hit-tested only above the body's viewport.
    const Rect *getChildClipRect(const Base *child) const override;
    bool hasChildClipRects() const override { return true; }

    const std::vector<DataTableHeaderCell *> &getCells() const { return m_cells; }

    //! The column drag's source (DataTable::setColumnsReorderable): a press on
    //! a header cell (not on its grip, which takes the mouse to resize) moved
    //! 5 units drags that cell's column. The package's sourceList is this
    //! header, so the drag core takes the press from the cell (no sort click)
    //! and the target, the table, takes the drop over its header too.
    bool dragAndDrop_draggable() override;
    bool dragAndDrop_takesDescendantDrag(Base *descendant) override;
    void dragAndDrop_pressed(int x, int y) override;
    draganddrop::Package *dragAndDrop_getPackage(int x, int y) override;
    void dragAndDrop_startDragging(draganddrop::Package *package, int x, int y) override;
    void dragAndDrop_endDragging(bool success, int x, int y) override;

    //! The model column a live column drag drags, -1 for none.
    int getDraggedColumn() const { return m_dragColumn; }

protected:
    void arrangeHorizontal(skin::Base *skin) override;
    void arrangeVertical(skin::Base *skin) override;

private:
    friend class controls::DataTable;

    //! The model column of the cell under a canvas point, -1 for none.
    int columnAtCanvas(int x, int y) const;

    //! Where the body's content starts (its inner panel's x, so the scroll
    //! offset is in it), how wide it is, and the viewport's x and width.
    void setTrack(int origin, int width, int clipX, int clipWidth);

    DataTable *m_table=nullptr;
    std::vector<DataTableHeaderCell *> m_cells;
    //! The drop indicator between two header cells (a Reorderable's bar),
    //! made by setColumnsReorderable, hidden while no column drag is over the
    //! table; numbered after the cells, so it is drawn over them.
    DropIndicator *m_indicator=nullptr;
    draganddrop::Package m_package;
    int m_pressedColumn=-1;
    int m_dragColumn=-1;
    int m_origin=0;
    int m_trackWidth=0;
    Rect m_clip;
};

//! The ScrollControl the rows scroll in, with no inset: the rows meet the
//! header and the table's edges.
class GWENI_EXPORT DataTableBody: public ScrollControl
{
public:
    GWENI_CONTROL(DataTableBody, ScrollControl);

public:
    //! A container, as a ScrollControl: its rows and its bars draw.
    GWENI_DRAWS_NOTHING
};

//! The body of a DataTable in source mode: a VirtualList of pooled
//! DataTableRows, which also scrolls sideways when the columns are wider than
//! its viewport. Its rows are owner-placed and do not count in the inner
//! panel's size, so the content's width is the table's columns'. It draws
//! nothing: the table's backdrop shows through, as under the row-mode body.
class GWENI_EXPORT DataTableVirtualBody: public VirtualList
{
public:
    GWENI_CONTROL(DataTableVirtualBody, VirtualList);

protected:
    Size contentSize() const override;

private:
    friend class controls::DataTable;

    DataTable *m_table=nullptr;
};

}//namespace internal

//! A body row of a DataTable: one cell per column, each a Label, placed at the
//! table's columns. It is a Selectable in the table's SelectableGroup, so it
//! highlights while hovered and a click selects it; an idle row is filled only
//! when the table is striped and it is an odd row.
class GWENI_EXPORT DataTableRow: public Selectable
{
public:
    GWENI_CONTROL(DataTableRow, Selectable);

public:
    //! A cell's text padding: CellPaddingX on the left and right, CellPaddingY
    //! above and below.
    static constexpr int CellPaddingX=6;
    static constexpr int CellPaddingY=3;

    ~DataTableRow() override;

    //! The cell's text. Out of range does nothing (an empty string).
    void setCellText(int column, const String &text);
    const String &getCellText(int column) const;
    //! Puts a control in the cell (its parent becomes the cell's Label). The
    //! cell never takes the mouse, the control does as its own
    //! setMouseInputEnabled says: a click on a Button in a cell presses the
    //! Button and does not select the row, while a click on a control with no
    //! mouse input (a Label, an ImagePanel) or elsewhere on the cell does.
    void setCellContents(int column, Base *control);
    //! The cell's Label, or null out of range.
    Label *getCell(int column) const;
    int getCellCount() const { return static_cast<int>(m_cells.size()); }

    //! Application row source, inherited by cells without their own source.
    //! Cell RGBA/roles take precedence. Clearing the row leaves cell choices
    //! intact and immediately restores current skin state colours underneath.
    void setTextColor(const Color &color) override;
    void setSkinTextColor(internal::SkinTextColor role) override;
    void clearTextColor() override;

    //! Whether the row is filled as an odd row of a striped table.
    bool isStriped() const { return m_striped; }
    //! The table the row belongs to, null once it is removed.
    DataTable *getTable() const { return m_table; }

    void calculateSize(skin::Base *skin, Dim dim) override;
    //! Resolves cell source > row source > skin state, with temporary disabled
    //! styling. Unchanged resolved colours mark no text change.
    void updateColors() override;

    //! In a source-mode table a press selects the item the row shows (through
    //! the table, not the row's own selection, which only shows it); in row
    //! mode it is a Selectable's press.
    void onPress(event::Info info) override;
    //! A double-click on a cell with a column editor opens it there
    //! (DataTable::setColumnEditor).
    void onMouseDoubleClickLeft(int x, int y) override;
    //! In row mode, Return on the focused row opens the focused cell's editor
    //! when its column has one, else presses the row as a Selectable.
    bool onKeyReturn(bool down) override;

    //! The model column whose cell shows the table's cell focus (a ring drawn
    //! by the row's renderer), -1 for none. Set by the table on the row
    //! showing its focus item while it has column editors.
    int getFocusedCell() const { return m_focusedCell; }

protected:
    //! Applies this cell's inherited colour/treatment once. TreeTable adds its
    //! placeholder treatment here, without first applying a different colour.
    virtual void updateCellTextColor(int column);

    void arrangeHorizontal(skin::Base *skin) override;
    void arrangeVertical(skin::Base *skin) override;
    //! The last double-click opened a cell's editor (a TreeTableRow then
    //! leaves its node as it is).
    bool doubleClickEdited() const { return m_doubleClickEdited; }

private:
    friend class DataTable;

    void setFocusedCell(int column);
    //! The model column of the cell under a canvas point, -1 for none.
    int cellAtCanvas(int x, int y) const;

    //! Makes or drops cells so there are `count`.
    void setCellCount(int count);
    void setStriped(bool striped);

    DataTable *m_table=nullptr;
    std::vector<Label *> m_cells;
    int m_focusedCell=-1;
    bool m_doubleClickEdited=false;
    bool m_striped=false;
};

//! A table of records (imgui's BeginTable): a header row frozen above a body
//! of rows that scrolls in a ScrollControl, the header following the body's
//! horizontal scroll.
//!
//! Columns have a width (setColumnWidth, at least the column's minimum) and a
//! caption. With setLastColumnStretch (the default) the last column takes what
//! the others leave of the body's width, at least its own width; the stretch is
//! the last column's so that a column's new width moves only it and the columns
//! after it, while the columns fit the body (once they overflow it, every row
//! is as wide as the columns, so a new width changes every row's size, which
//! marks the row alone, not the cells before the column, while the body is
//! scrolled to its left edge). Dragging a header
//! cell's right edge (its grip) resizes the column from the width it is laid
//! out at, so the stretched last column's edge follows the mouse (dragged
//! left, the column still fills the body, at the narrower width it then asks
//! for). A click elsewhere on the cell sorts by it, ascending first and then
//! alternating, shows its chevron and fires onSortChanged. The table does not
//! sort: the app orders its records and shows them, by setting the rows' cells
//! again or by putting the rows in the new order (setRowOrder).
//!
//! The rows (addRow) are DataTableRows, one cell per column, single-selected
//! through the table's SelectableGroup. setStriped fills every odd row (by its
//! place in the row order), setBorders draws rules along the rows and between
//! the columns.
//!
//! Source mode: instead of a row per record, the table is given an item count
//! (setItemCount) and a row binder (setRowBinder), and its body is a
//! VirtualList of pooled DataTableRows, the rows on screen plus one, so a table
//! of 100 000 items has the controls, ids and slots of the rows it shows. The
//! binder fills a pooled row for an item, as the VirtualList's does: its cells'
//! text (setCellText) or contents. The rows are setRowHeight high. Everything
//! but the row API works as in row mode, by item index: the stripes are the
//! odd items', the selection is an item (getSelectedItem, setSelectedItem),
//! shown on whichever pooled row holds it, and a sort leaves the order to the
//! app, which reorders its own data and calls rebind() (only the rows on screen
//! are bound again). The first setItemCount or setRowBinder turns source mode
//! on for good: the rows addRow made are removed, and the row API (addRow,
//! removeRow, setRowOrder) does nothing.
//!
//! Source mode's multi-selection: setSelectionMode(SelectionMode::Multiple)
//! holds the selection in an ItemSelection keyed by the app's ids
//! (setItemKeys, the item index by default), so it is kept across a sort, an
//! edit and a scroll: a click selects, Ctrl+click toggles, Shift+click selects
//! the range in item order from the anchor, Shift with the row keys extends it
//! and Ctrl+A selects every item; onSelectionChange fires once per user change
//! of the set, setSelection fires nothing, and each pooled row is drawn
//! selected from the set, so a change writes only the rows whose look changed.
//! Single (the default) is the item selection above, unchanged.
class GWENI_EXPORT DataTable: public controls::Base
{
public:
    GWENI_CONTROL(DataTable, controls::Base);

public:
    static constexpr int DefaultColumnWidth=100;
    //! A source-mode row's height: a row-mode row's at the default skin's text.
    static constexpr int DefaultRowHeight=21;
    static constexpr size_t NoItem=VirtualList::NoItem;

    //! Fills a pooled row for the item at the given index (source mode).
    using RowBinder=std::function<void(DataTableRow *row, size_t item)>;
    //! Room for a short caption and the header's chevron column.
    static constexpr int DefaultMinColumnWidth=40;

    ~DataTable() override;

    void setColumnCount(int count);
    int getColumnCount() const { return static_cast<int>(m_columns.size()); }

    void setColumnCaption(int column, const String &caption);
    const String &getColumnCaption(int column) const;

    //! The width the column asks for, clamped to its minimum. A new width
    //! moves only this column's cells and the following columns' (and with the
    //! last column stretching, shrinks or grows that one).
    void setColumnWidth(int column, int width);
    int getColumnWidth(int column) const;
    void setColumnMinWidth(int column, int width);
    int getColumnMinWidth(int column) const;
    //! The column's width as the last layout placed it: the stretched last
    //! column's is what the body's width gave it.
    int getColumnLaidOutWidth(int column) const;

    //! The display order: the model columns from left to right. The model
    //! column is what everything else takes (the cells a row binder fills,
    //! setColumnWidth, the sort column, a TreeTable's tree column), so a new
    //! order moves the header's and the rows' cells to their new places and
    //! changes nothing the app binds. setColumnOrder takes a permutation of
    //! 0..getColumnCount()-1 and ignores anything else; setColumnCount keeps
    //! the order of the columns it keeps and puts new ones at the right. No
    //! setter fires an event.
    void setColumnOrder(const std::vector<int> &order);
    const std::vector<int> &getColumnOrder() const { return m_order; }
    //! The model column at a display position, -1 out of range.
    int getColumnAt(int position) const;
    //! The display position of a model column, -1 out of range.
    int getColumnPosition(int column) const;
    //! Moves the column at display position `from` so that it is at `to`,
    //! the columns between them shifting one place. Out of range, or from ==
    //! to, does nothing. Returns whether the order changed.
    bool moveColumn(int from, int to);

    //! The last column in the display order stretches.
    void setLastColumnStretch(bool stretch);

    //! Columns reordered by dragging their header cells: a press on a cell
    //! (not its grip, which still resizes) moved past the drag threshold drags
    //! the column, a drop indicator between the header cells shows where it
    //! would go, and the drop moves it (moveColumn) and fires onColumnMoved.
    //! Escape, or a release off the table, cancels it, moving nothing. A drop
    //! where the column is moves nothing and fires nothing. Off by default.
    void setColumnsReorderable(bool reorderable);
    bool areColumnsReorderable() const { return m_columnsReorderable; }
    //! Fired once per column a user's drag moved (no setter fires it), after
    //! the move: the info's `point` is (from, to), the display positions before
    //! and after, its `integer` the model column.
    gweni::event::Caller onColumnMoved;
    //! A live column drag over the table: the gap the indicator shows (0 before
    //! the first displayed column, getColumnCount() after the last), or -1.
    int getColumnDropGap() const { return m_columnDropGap; }
    //! The column drag's drop indicator, null until columns are reorderable.
    internal::DropIndicator *getColumnDropIndicator() const;
    //! The display position a column dragged from `from` lands at when dropped
    //! at `gap` (the gap's place once the column has left its own).
    static int columnDropPosition(int from, int gap) { return gap > from ? gap-1 : gap; }

    //! The column drag's target: the drop over the header, the body or a row.
    bool dragAndDrop_canAcceptPackage(draganddrop::Package *package) override;
    void dragAndDrop_hoverEnter(draganddrop::Package *package, int x, int y) override;
    void dragAndDrop_hoverLeave(draganddrop::Package *package) override;
    void dragAndDrop_hover(draganddrop::Package *package, int x, int y) override;
    bool dragAndDrop_handleDrop(draganddrop::Package *package, int x, int y) override;
    bool getLastColumnStretch() const { return m_stretchLast; }

    //! Sorts by the column (-1 or SortDirection::None for no sort column):
    //! its header shows the chevron, the previous one's goes, and with
    //! doEvents onSortChanged fires. The same column and direction again does
    //! nothing.
    void setSortColumn(int column, SortDirection direction, bool doEvents=true);
    int getSortColumn() const { return m_sortColumn; }
    SortDirection getSortDirection() const { return m_sortDirection; }

    //! Fired once per change of the sort column or direction: the info's
    //! `integer` is the column, its `point` (column, direction) with direction
    //! 1 ascending, -1 descending and 0 none.
    gweni::event::Caller onSortChanged;

    void setStriped(bool striped);
    bool isStriped() const { return m_striped; }

    void setBorders(DataTableBorders borders);
    DataTableBorders getBorders() const { return m_borders; }
    bool hasRowBorders() const;
    bool hasColumnBorders() const;

    //! A new row at the end, with one empty cell per column.
    DataTableRow *addRow();
    //! The row leaves the table (and the selection, if it was the selected
    //! one: onSelectionChange fires) and is deleted by the canvas.
    void removeRow(DataTableRow *row);
    void clear();
    int rowCount() const { return static_cast<int>(m_rows.size()); }
    //! The row at a place in the row order, or null.
    DataTableRow *getRow(int index) const;
    int getRowIndex(const DataTableRow *row) const;
    const std::vector<DataTableRow *> &getRows() const { return m_rows; }
    //! Puts the rows in this order (the same rows, each once; anything else is
    //! ignored). The stripes follow the new order; the selection stays with
    //! its row.
    void setRowOrder(const std::vector<DataTableRow *> &rows);

    //! The selected row. In source mode, the pooled row showing the selected
    //! item, or null when it is not on screen.
    DataTableRow *getSelectedRow() const;
    //! Selects the row (null: none). In source mode, the item it shows.
    void setSelectedRow(DataTableRow *row);
    //! Fired once per change of the selection, with the row (or null) as the
    //! info's `control`; in source mode the item is its `integer` (NoItem for
    //! none) and the control the row showing it, if any.
    gweni::event::Caller onSelectionChange;

    //! Source mode (see the class comment): how many items there are. It may
    //! change at any time, as a VirtualList's: the rows still showing their
    //! item keep it, the view stays inside the new count, and a selected item
    //! past the end is deselected (onSelectionChange fires).
    void setItemCount(size_t count);
    //! The item count in source mode, the row count in row mode.
    size_t getItemCount() const;
    //! Source mode: the binder that fills a pooled row for an item. Every row
    //! on screen is bound again. Item-owned styles must be assigned or cleared
    //! on every bind: row->clearTextColor() clears the row source only;
    //! row->getCell(c)->clearTextColor() clears an individual cell source.
    //! Sources belong to the physical row until the binder changes them.
    //! Selection/hover never run this binder.
    void setRowBinder(RowBinder binder);
    bool isSourceMode() const { return m_virtualBody != nullptr; }

    //! Source mode: the items changed (a sort reordered them, say): the rows
    //! on screen are bound again by the next layout, and only those.
    //! rebindItem binds only the row showing that item, if any.
    void rebind();
    void rebindItem(size_t item);

    //! Source mode: every row's height, in units (at least 1).
    void setRowHeight(int height);
    int getRowHeight() const { return m_rowHeight; }

    //! Source mode: the selected item, or NoItem. With multi-selection, the
    //! focus's item if it is selected, else the anchor's, else NoItem.
    size_t getSelectedItem() const;
    //! Selects the item (NoItem or past the end: none). With doEvents
    //! onSelectionChange fires if the selection changed.
    void setSelectedItem(size_t item, bool doEvents=true);
    //! Source mode: the pooled row showing the item, null when it is not on
    //! screen; and the item a pooled row shows, NoItem for none.
    DataTableRow *rowForItem(size_t item) const;
    size_t itemForRow(const DataTableRow *row) const;
    //! Source mode: the app's stable ids for its items, which the
    //! multi-selection is keyed by (VirtualListReorder's scheme): keyOf(item)
    //! is unique among the items, indexOf(key) the item showing it now, or
    //! ItemSelection::NoIndex. After a sort the app reorders its data (which
    //! the functions read) and calls rebind(). Without them the key is the
    //! item index, and setItemCount drops the keys past the new count.
    using ItemKeyOf=std::function<uint64_t(size_t item)>;
    using ItemIndexOf=std::function<size_t(uint64_t key)>;
    void setItemKeys(ItemKeyOf keyOf, ItemIndexOf indexOf);
    uint64_t itemKey(size_t item) const;
    //! The item showing the key, NoItem for none.
    size_t itemForKey(uint64_t key) const;

    //! Source mode: Single (the default) or Multiple. A switch fires nothing:
    //! to Multiple the selected item becomes the set, back to Single the set
    //! keeps one key (ItemSelection::setSelectionMode).
    virtual void setSelectionMode(SelectionMode mode);
    SelectionMode getSelectionMode() const { return m_items.getSelectionMode(); }
    bool isMultiSelect() const { return getSelectionMode() == SelectionMode::Multiple; }
    //! The selected keys (in Single, the selected item's key, if any).
    virtual ItemSelection::Keys getSelection() const;
    //! Replaces the selection with these keys, firing nothing (in Single, the
    //! first key's item, if shown).
    void setSelection(const std::vector<uint64_t> &keys);
    //! The app deleted the record with this key: it leaves the selection
    //! (and the anchor and focus), firing nothing. Returns whether the set
    //! changed.
    bool deselectKey(uint64_t key);
    //! Whether the item is drawn selected.
    bool isItemSelected(size_t item) const;
    //! The multi-selection's model (its anchor and focus); in Single it is
    //! not used.
    const ItemSelection &getItemSelection() const { return m_items; }

    //! Source mode: scrolls as little as puts the item fully in view (resolved
    //! by the next layout, VirtualList::scrollToItem).
    void scrollToItem(size_t item);

    //! Rows reordered by drag and drop (Reorderable), the drop reported and
    //! applied by the app (setRowOrder in row mode; its own data and rebind()
    //! in source mode). Row mode: setRowsReorderable(true) keys each row by its
    //! control, the gap from the rows' bounds (a CardReorder over the body).
    //! Source mode: setItemsReorderable() takes the app's key(index) and
    //! indexOf(key), as a VirtualListReorder over the body; turning it on
    //! enters source mode. Either way no reorder within the table is taken
    //! while it has a sort column (no gap, the No cursor), while a drop of its
    //! row into another list still works, and a header click goes ascending,
    //! descending, then back to no sort. Returns the Reorderable (its rules,
    //! its group, setOnItemDropped), null when turned off; getReorderable()
    //! gives it. setRowsReorderable(true) keeps one it made before, while
    //! setItemsReorderable() makes a new one on every call (the key functions
    //! are its), so its rules, group and handler are set again after it.
    //! setRowsReorderable(false) turns reordering off in either mode (the way
    //! off for setItemsReorderable too); setRowsReorderable(true) in source
    //! mode does nothing and returns null. Entering source mode (setItemCount,
    //! setRowBinder, setItemsReorderable) deletes the row-mode body and with it
    //! the Reorderable setRowsReorderable(true) returned: a pointer kept to it
    //! dangles then, and any live drag of its rows is cancelled.
    Reorderable *setRowsReorderable(bool reorderable);
    Reorderable *setItemsReorderable(VirtualListReorder::KeyOf keyOf, VirtualListReorder::IndexOf indexOf);
    Reorderable *getReorderable() const;
    bool isReorderable() const { return getReorderable() != nullptr; }

    internal::DataTableHeader *getHeader() const { return m_header; }
    //! The body the rows scroll in: a DataTableBody in row mode, the
    //! VirtualList in source mode.
    ScrollControl *getBody() const { return m_body; }
    //! The source-mode body, null in row mode.
    VirtualList *getVirtualBody() const { return m_virtualBody; }

    //! Column x offsets and widths across `width` units, indexed by model
    //! column: each column at its width in the display order, the last one
    //! displayed stretched to fill when it stretches. Written to x and w,
    //! which are sized to the column count.
    void columnSpans(int width, std::vector<int> &x, std::vector<int> &w) const;
    //! The width every column asks for together: the content's width.
    int contentWidth() const;

    void calculateSize(skin::Base *skin, Dim dim) override;
    void arrange(skin::Base *skin, Dim dim) override;

    //! Source mode's row keys, the table holding the keyboard focus (a press
    //! on a row focuses it; Tab reaches it): Up and Down move the selection a
    //! row, Home and End to the first and the last item, PageUp and PageDown
    //! by pageRows(), each scrolling the new selection into view and firing
    //! onSelectionChange. With nothing selected they select the first item
    //! (End the last). In row mode, and on an empty table, they do nothing.
    //! With multi-selection they move from the focus, and with Shift extend
    //! the range from the anchor to the new item.
    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    bool onKeyHome(bool down) override;
    bool onKeyend(bool down) override;
    bool onKeyPageUp(bool down) override;
    bool onKeyPageDown(bool down) override;
    //! Source mode: the rows the viewport shows whole, at least 1.
    size_t pageRows() const;

    //! In Multiple the table's accelerators (its Ctrl+A) are its only while
    //! it has the keyboard focus; otherwise an app's fire as on any control.
    bool AccelOnlyFocus() override { return isMultiSelect(); }

    //! In-place cell editing (docs/architecture.md -> "The data table").
    //!
    //! Makes the control a column's cells are edited with: called once, the
    //! first time a cell of the column is edited, with the table as the
    //! parent; the control must be a value editor (Base::asValueEditor(), a
    //! TextBox, a TextBoxNumeric, a DragNumber...) and is kept, hidden while
    //! no cell of the column is edited, and reused. One that picks in a popup
    //! or menu of its own (a ComboBox's list, a DateEdit's calendar, a
    //! ColorEdit's picker) is not supported yet: the keyboard leaving the
    //! editor for it commits the edit, with the value it had, before the pick
    //! (issue #1033). A null factory takes the
    //! column's editing off (its editor is deleted). A table with a column
    //! editor shows a cell focus on its focus item (the selected item, the
    //! multi-selection's focus, the focused or selected row), which Left and
    //! Right move across the displayed columns while the table (or in row
    //! mode a row) has the keyboard focus and no editor is open.
    using CellEditorFactory=std::function<Base *(Base *parent)>;
    void setColumnEditor(int column, CellEditorFactory factory);
    bool hasColumnEditor(int column) const;
    bool hasCellEditors() const { return m_cellEditorCount > 0; }
    //! The text an opened editor is given (ValueEditor::setValueText) for an
    //! item's cell (the item index in source mode, the row's place in row
    //! mode); without one, the cell's text as shown.
    using CellValueText=std::function<String(size_t item, int column)>;
    void setCellValueText(CellValueText text) { m_cellValueText=std::move(text); }

    //! The cell focus's model column (-1 with no column editor).
    int getFocusedColumn() const { return m_focusColumn; }
    void setFocusedColumn(int column);

    //! Opens the column's editor over the item's cell (F2, Return on the
    //! focused table or row, a double-click on the cell), the item scrolled
    //! into view and made the focus item, the column the cell focus, and gives
    //! it the keyboard focus. An open editor is committed first. False, doing
    //! nothing, for a column with no editor or an item out of range. In
    //! source mode with no setCellValueText, an item no row shows yet opens
    //! in the next update, once the layout has bound its row (its text the
    //! cell's).
    bool editCell(size_t item, int column);
    //! Closes the open editor: committing (Return, Tab and Shift+Tab, its
    //! row scrolled out of view in source mode, the focus going elsewhere) or
    //! cancelling (Escape). Nothing when no editor is open.
    void commitCellEdit();
    void cancelCellEdit();
    bool isEditingCell() const { return m_editing; }
    //! The open (or closing, inside onCellEdit) editor's item and model
    //! column, NoItem and -1 for none; the editor control, null for none.
    size_t getEditItem() const { return m_editItem; }
    int getEditColumn() const { return m_editColumn; }
    Base *getCellEditor() const;
    //! The editor a column has made, null until its first edit.
    Base *getColumnEditor(int column) const;

    //! A cell edit's lifecycle (EditPhase in the info's `integer`): Begin as
    //! the editor opens, an Update for each of the editor's own Updates, then
    //! Commit or Cancel as it closes. The info's `point` is (model column,
    //! item), its `string` the editor's valueText(), its `control` the
    //! editor; getEditItem() and getEditColumn() hold the cell meanwhile. The
    //! table applies nothing: the app sets its data on Commit and shows it
    //! (rebindItem, or the row's cell text). No setter fires it.
    gweni::event::Caller onCellEdit;

    bool onKeyReturn(bool down) override;
    bool onKeyEscape(bool down) override;
    bool onKeyF2(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyRight(bool down) override;
    void onDescendantInteraction(Base *control) override;

    //! The open editor is clipped to the body's viewport.
    const Rect *getChildClipRect(const Base *child) const override;
    bool hasChildClipRects() const override { return hasCellEditors(); }

protected:
    //! A model subclass remapped the VirtualList's items: update the selected
    //! item and pooled rows' selection/stripes without events or binding.
    //! stripePhase lets an anchored model keep the stripes on screen when
    //! an odd run was added/removed above them; ordinary tables use zero.
    void syncSourceRows(size_t selected, size_t stripePhase=0);
    //! Takes a vertical bar moved since layout before a model captures its
    //! scroll anchor (at the old content size).
    int sourceScrollOffset();

    //! Source mode: the selection moved to the item (setSelectedItem, the
    //! row showing it or null): fires onSelectionChange with doEvents. A
    //! subclass that selects something else through the item (a TreeTable's
    //! node) tells it here.
    virtual void selectedItemChanged(DataTableRow *row, size_t item, bool doEvents);
    //! The sort column or direction changed (setSortColumn, a header click),
    //! before onSortChanged fires: a subclass that sorts its own items (a
    //! TreeTable) puts them in the new order here, so the app's handler sees
    //! it. Nothing by default: the table leaves the order to the app.
    virtual void sortOrderChanged() {}
    //! The items are about to take other indexes (a sort, setRowOrder,
    //! rebind()): an open edit, which names its item by
    //! index, is committed first, so it lands on the item it was opened on.
    void itemsReordering();
    //! The open edit's item took another index (a subclass that keeps its
    //! edit on its record through a change of order, a TreeTable's splice):
    //! the editor follows it. NoItem, the record no longer shown, cancels the
    //! edit in the next update, as its row scrolled out would commit it.
    void editItemMoved(size_t item);
    //! Source mode: selects the item with events and scrolls it into view, as
    //! a row key does.
    void moveSelectionTo(size_t item);
    //! Multi-selection: the key of items that are no record (a TreeTable's
    //! placeholder rows). A click on one selects nothing, a row key passes
    //! over it, and a range or Ctrl+A leaves it out of the set.
    void setUnselectableKey(uint64_t key) { m_unselectableKey=key; }
    bool itemSelectable(size_t item) const;

    //! A requested size is the table's outer size: the body scrolls inside.
    bool sizedByRequest(Dim dim) const override { return hasRequestedSize(dim); }
    //! Source mode: makes one pooled row in the body's inner panel (the table
    //! then gives it its cells). A subclass makes a subclass of DataTableRow,
    //! so every pooled row has its parts from the start.
    virtual DataTableRow *newSourceRow(Base *parent);

private:
    friend class internal::DataTableColumnGrip;
    friend class internal::DataTableHeaderCell;
    friend class DataTableRow;

    struct Column
    {
        String caption;
        int width=DefaultColumnWidth;
        int minWidth=DefaultMinColumnWidth;
    };

    //! What changes with a column's width: the rows' and the header's sizes.
    void columnsChanged();
    //! The rows a column, border or stripe change reaches: the table's rows
    //! in row mode, the pooled ones in source mode.
    std::vector<DataTableRow *> bodyRows() const;
    //! Turns source mode on: the rows go, the VirtualList body replaces the
    //! row-mode one.
    void enterSourceMode();
    //! The VirtualList's binder: the row's stripe and selection by its item,
    //! then the app's binder.
    void bindRow(controls::Base *row, size_t item);
    void itemRowPressed(DataTableRow *row);
    bool rowKey(int key, bool down);
    void headerCellPressed(int column);
    void rowDeleted(DataTableRow *row);
    void restripe();
    void groupSelectionChanged(event::Info info);
    //! The multi-selection's order: the items, by itemKey and itemForKey.
    ItemSelection::Order itemOrder() const;
    //! The item the keyboard is at: the focus's in Multiple.
    size_t cursorItem() const;
    //! Each pooled row's look from the set (only a row whose look changed
    //! is marked).
    void syncSelectionLooks();
    //! A user change of the set: the looks, then onSelectionChange (with the
    //! focus's item) if the set changed.
    void selectionGesture(bool changed);
    void onSelectAll(event::Info info);

    std::vector<Column> m_columns;
    //! The display order (model columns) and its inverse (display positions).
    std::vector<int> m_order;
    std::vector<int> m_position;
    std::vector<DataTableRow *> m_rows;
    SelectableGroup m_selection;

    internal::DataTableHeader *m_header=nullptr;
    //! The body in use, and which kind it is: the row-mode one until source
    //! mode replaces it with the VirtualList.
    ScrollControl *m_body=nullptr;
    internal::DataTableBody *m_rowBody=nullptr;
    internal::DataTableVirtualBody *m_virtualBody=nullptr;

    RowBinder m_rowBinder;
    size_t m_selectedItem=NoItem;
    ItemSelection m_items;
    ItemKeyOf m_keyOf;
    ItemIndexOf m_indexOf;
    std::optional<uint64_t> m_unselectableKey;
    size_t m_sourceStripePhase=0;
    int m_rowHeight=DefaultRowHeight;

    struct ColumnEditor
    {
        CellEditorFactory factory;
        //! The control the factory made, by id (null until made).
        size_t controlId=0;
    };

    //! The row showing an item (source or row mode), null for none.
    DataTableRow *rowShowing(size_t item) const;
    size_t itemOf(const DataTableRow *row) const;
    //! The focus item (the cell focus's row), NoItem for none.
    size_t focusItem() const;
    //! Makes the item the focus item, as a click on its row does, and scrolls
    //! it into view.
    void focusOnItem(size_t item);
    //! editCell(); an unbound source-mode item waits for its row up to
    //! \p waits updates (a post from input runs before that update's layout).
    bool openCellEditor(size_t item, int column, int waits);
    //! Scrolls the body so the item's cell shows: vertically in row mode
    //! (source mode's scrollToItem does it), horizontally in both.
    void scrollCellIntoView(size_t item, int column);
    //! Every row's cell focus from the focus item and m_focusColumn (only a
    //! row whose cell changed is marked).
    void syncCellFocus();
    //! Left and Right while the table or a row holds the keyboard focus.
    bool cellFocusKey(int step, bool down);
    bool tableHoldsKeyboard() const;
    void editorEdited(event::Info info);
    //! Closes the open editor and fires Commit or Cancel; \p refocus gives
    //! the keyboard back to the table (or the row) when the editor had it.
    void endCellEdit(bool commit, bool refocus);
    //! The next (or previous) editable cell after the open one, in display
    //! order then item order; false at the end.
    bool nextEditableCell(bool backwards, size_t &item, int &column) const;
    //! The posted follow-up of the editor losing the keyboard (a Tab, a click
    //! elsewhere, its row scrolled out of view).
    void editorLeft(unsigned serial, bool tab, bool backwards);
    //! Nothing has the keyboard and the mouse is on the table, not on the
    //! editor: a press there took the keyboard from the editor.
    bool pressedInTable(const Base *editor) const;
    void postEditorLeft(bool tab, bool backwards);
    //! A double-click on a row's cell: true when it opened that cell's editor.
    bool rowDoubleClicked(DataTableRow *row, int x, int y);

    std::vector<ColumnEditor> m_columnEditors;
    int m_cellEditorCount=0;
    CellValueText m_cellValueText;
    int m_focusColumn=-1;
    //! Row mode: the row drawing the cell focus ring, by control id (0 none).
    size_t m_ringRowId=0;
    bool m_editing=false;
    bool m_closingEdit=false;
    bool m_leavePosted=false;
    unsigned m_editSerial=0;
    size_t m_editItem=NoItem;
    int m_editColumn=-1;
    Rect m_editorClip;

    //! The gap the column drag's indicator is at, -1 with none shown.
    int columnGapAt(int headerX) const;
    void placeColumnIndicator(int gap);

    bool m_columnsReorderable=false;
    int m_columnDropGap=-1;

    int m_sortColumn=-1;
    SortDirection m_sortDirection=SortDirection::None;
    bool m_stretchLast=true;
    bool m_striped=true;
    DataTableBorders m_borders=DataTableBorders::None;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_datatable_h_

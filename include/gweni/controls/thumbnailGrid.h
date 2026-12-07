/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_controls_thumbnailgrid_h_
#define _gweni_controls_thumbnailgrid_h_

#include <gweni/controls/scrollControl.h>
#include <gweni/controls/selectable.h>

#include <cstdint>
#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{

class Badge;
class ImagePanel;
class Label;

//! The cell a ThumbnailGrid makes when no cell factory is set: a Selectable
//! (so it highlights while hovered and pressed, and is drawn selected from
//! the grid's selection) holding an image above a one-line caption, and a
//! count Badge on the image's top-right corner made on first use. It never
//! selects itself: it is bound to another item as the grid scrolls.
class GWENI_EXPORT ThumbnailCell: public Selectable
{
public:
    GWENI_CONTROL(ThumbnailCell, Selectable);

public:
    //! Units between the cell's edges and its image and caption, and between
    //! the image and the caption.
    static constexpr int Inset=4;

    //! The caption, under the image.
    void setText(const String &text, bool doEvents=true) override;
    const String &getText() const override;

    //! The image, placed by ImageScaleMode::Fit in the area above the caption.
    ImagePanel *getImagePanel() const { return m_thumb; }
    Label *getLabel() const { return m_label; }

    //! A count on the image's corner, made on first use (setBadgeCount(0)
    //! hides it, as a Badge's count of 0 does). Null until then.
    void setBadgeCount(int count);
    Badge *getBadge() const { return m_badge; }

    //! Where the image goes: the cell less its inset and the caption's line,
    //! as the last X and Y arrange placed it.
    void arrange(skin::Base *skin, Dim dim) override;

    void setTextColor(const Color &color) override;
    //! Button's press (the highlight), then the grid's cellPressed().
    void onPress(event::Info info) override;
    void toggle() override {}

private:
    ImagePanel *m_thumb=nullptr;
    Label *m_label=nullptr;
    Badge *m_badge=nullptr;
};

//! A vertical grid of equal cells bound from an item count, an asset
//! browser's thumbnails: it holds cell controls for the rows on screen plus
//! one, times the column count (a pool), and binds each to the item it shows
//! through the cell binder, so a grid of 100 000 items has the controls,
//! primitive ids and text ids of the cells it shows.
//!
//! The columns are as many cells of getCellWidth() as fit the viewport's
//! width with getGap() between them and around them (at least one); item i
//! is in row i/columns, column i%columns, row-major, at
//! (gap + column*(cellWidth+gap), gap + row*(cellHeight+gap) - offset) in
//! the viewport. The content is gap + rows*(cellHeight+gap) high. It is a
//! ScrollControl with virtual content (setVirtualContentHeight) and a
//! vertical bar that always shows (disabled while everything fits), so the
//! column count never depends on the content's height and a layout is one
//! pass. It does not scroll sideways: a viewport narrower than a cell holds
//! one column, cut at its right edge.
//!
//! Scrolling moves the cells and binds only those whose item came into view;
//! a cell still showing its item is not bound again, wherever it moves. A
//! resize that changes the column count keeps the item at the top-left of
//! the viewport in the top row (as far into it as before) and moves the
//! cells still in view, binding those that take another item, in that
//! layout pass. A cell given another item gives up its press and the
//! keyboard focus, and once the cells moved the hover is hit-tested again
//! (Canvas::hoverMayHaveMoved).
//!
//! Cells are bound in the layout pass that places them (the Y arrange), so
//! the binder only sets a cell's content (its text, image, badge), never
//! moves, resizes or deletes it.
class GWENI_EXPORT ThumbnailGrid: public ScrollControl
{
public:
    GWENI_CONTROL(ThumbnailGrid, ScrollControl);

public:
    //! Makes one pooled cell as a child of the given parent (the grid's inner
    //! panel) and returns it. The grid places it (owner-placed).
    using CellFactory=std::function<Base *(Base *parent)>;
    //! Fills a cell for the item at the given index.
    using CellBinder=std::function<void(Base *cell, size_t index)>;

    static constexpr size_t NoItem=static_cast<size_t>(-1);

    //! Every cell's size, in units (at least 1 each). Default 120x120.
    void setCellSize(int width, int height);
    int getCellWidth() const { return m_cellWidth; }
    int getCellHeight() const { return m_cellHeight; }
    //! Units between two cells and between the cells and the viewport's
    //! edges (at least 0). Default 8.
    void setGap(int gap);
    int getGap() const { return m_gap; }

    //! How many items there are. The cells still showing their item keep it;
    //! the offset is kept inside the new content.
    void setItemCount(size_t count);
    size_t getItemCount() const { return m_itemCount; }
    //! setItemCount(0): the pooled cells, in the inner panel, are kept.
    void clear() override;

    //! Replaces the factory (a null one gives back the default ThumbnailCell);
    //! the pool is made again by the next layout.
    void setCellFactory(CellFactory factory);
    //! Replaces the binder; every cell on screen is bound again.
    void setCellBinder(CellBinder binder);

    //! The items changed: every cell on screen is bound again by the next
    //! layout. refreshItem() binds only the cell showing that item, if any.
    void refresh();
    void refreshItem(size_t index);

    //! The column count the last layout gave (1 before one).
    size_t getColumnCount() const { return m_columns; }
    //! How many rows the items take at that column count.
    size_t getRowCount() const;
    //! One row's height and the gap under it: a wheel notch's and a row
    //! scroll's step.
    int getRowPitch() const { return m_cellHeight+m_gap; }

    //! Scrolls as little as puts the item's row fully in view (its top when
    //! it is above the viewport, its bottom when below), resolved by the next
    //! layout with the columns and viewport that layout gives.
    void scrollToItem(size_t index);
    //! Scrolls by whole rows (getRowPitch()), down for a positive count.
    void scrollByRows(int rows);
    //! Rows a wheel notch scrolls. Default 1.
    void setWheelRows(int rows) { m_wheelRows=rows; }
    bool onMouseWheeled(int iDelta) override;

    //! The first item of the row at the viewport's top (partly scrolled out
    //! or not); 0 for an empty grid.
    size_t firstVisibleItem() const;
    //! The cell showing the item, as the last layout bound it, or null.
    Base *cellForItem(size_t index) const;
    //! The item a pooled cell shows, or NoItem (a hidden spare).
    size_t itemForCell(const Base *cell) const;
    //! The pooled cells, shown or not, in no particular order.
    std::vector<Base *> getCells() const;
    //! A pooled cell was pressed (ThumbnailCell calls it from its press, a
    //! factory's cell does the same): onItemPressed fires with its item.
    void cellPressed(Base *cell);
    //! A cell was pressed: the item's index is the info's `integer`, the cell
    //! its `control`.
    gweni::event::Caller onItemPressed;

    //! How many times the binder has been called (for tests and tools).
    uint64_t getCellBindCount() const { return m_bindCount; }

protected:
    void contentsPlaced(skin::Base *skin) override;

private:
    struct Cell
    {
        Base *control=nullptr;
        size_t item=NoItem;
        bool stale=true;    //!< bind again, even showing the same item
    };

    //! The column count for an inner panel of the given width.
    size_t columnsFor(int width) const;
    //! The content height for the item count at m_columns.
    int contentHeightFor(size_t columns) const;
    void updateContentHeight();
    void clearPool();
    //! The cell shows another item, or none: it gives up the mouse and the focus.
    void releaseCell(Base *control);

    CellFactory m_factory;
    CellBinder m_binder;
    std::vector<Cell> m_cells;
    size_t m_itemCount=0;
    size_t m_columns=1;
    int m_cellWidth=120;
    int m_cellHeight=120;
    int m_gap=8;
    int m_wheelRows=1;
    //! The item a scrollToItem() asked for, resolved by the next layout.
    size_t m_pendingItem=NoItem;
    //! The first item of the top row and how far that row is scrolled out
    //! above, as the last layout left them: a new column count keeps them.
    size_t m_topItem=0;
    int m_topOffset=0;
    uint64_t m_bindCount=0;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_thumbnailgrid_h_

/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_controls_thumbnailgrid_h_
#define _gweni_controls_thumbnailgrid_h_

#include <gweni/controls/scrollControl.h>
#include <gweni/controls/itemSelection.h>
#include <gweni/controls/selectable.h>
#include <gweni/imageHandle.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

namespace gweni
{
namespace controls
{

class Badge;
class ImagePanel;
class Label;

namespace internal
{

//! What stands in for a ThumbnailCell's image until its bytes arrive: the
//! ThumbnailPlaceholder surface in the image's place while shown. Shown and
//! not is a look of its renderer (its one slot drawn or hidden), not the
//! control's hidden flag, so an image arriving lays nothing out.
class GWENI_EXPORT ThumbnailPlaceholder: public Base
{
public:
    GWENI_CONTROL(ThumbnailPlaceholder, Base);

public:
    void setShown(bool shown);
    bool isShown() const { return m_shown; }

private:
    bool m_shown=false;
};

}//namespace internal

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

    //! The image as an ImageHandle the app fills in later (the grid's
    //! resolver's): while it has no bytes (nothing known, a size, failed) the
    //! placeholder shows in the image's place; once it has them the
    //! ImagePanel is given them (kept at getImageMaxSize()) and the
    //! placeholder hides. The cell watches the handle it holds, so a fill
    //! between frames shows in the next. Null takes the image away (the
    //! texture freed) and shows nothing. The same handle again does nothing.
    void setImageHandle(std::shared_ptr<ImageHandle> handle);
    const std::shared_ptr<ImageHandle> &getImageHandle() const { return m_watch.handle(); }
    //! The longest side, in image px, an image is kept at (0: as it is).
    //! Default 256.
    void setImageMaxSize(int size) { m_imageMaxSize=std::max(0, size); }
    int getImageMaxSize() const { return m_imageMaxSize; }
    internal::ThumbnailPlaceholder *getPlaceholder() const { return m_placeholder; }

    //! A count on the image's corner, made on first use (setBadgeCount(0)
    //! hides it, as a Badge's count of 0 does). Null until then.
    void setBadgeCount(int count);
    Badge *getBadge() const { return m_badge; }

    //! Where the image goes: the cell less its inset and the caption's line,
    //! as the last X and Y arrange placed it.
    void arrange(skin::Base *skin, Dim dim) override;

    //! The caption inherits the cell's source and current interaction colour.
    //! An explicit source on getLabel() takes precedence; clearing it reveals
    //! the cell's latest colour. Disabled styling temporarily covers both.
    void setTextColor(const Color &color) override;
    void setSkinTextColor(internal::SkinTextColor role) override;
    void clearTextColor() override;
    void setTextColorFromState(const Color &color, bool force=false) override;
    //! Button's press (the highlight), then the grid's cellPressed().
    void onPress(event::Info info) override;
    //! Button's double-click, then the grid's cellActivated().
    void onMouseDoubleClickLeft(int x, int y) override;
    void toggle() override {}

private:
    //! The handle's state onto the image and the placeholder.
    void applyHandle();

    internal::ThumbnailPlaceholder *m_placeholder=nullptr;
    ImagePanel *m_thumb=nullptr;
    Label *m_label=nullptr;
    Badge *m_badge=nullptr;
    ImageHandle::Watch m_watch;
    //! The handle serial the image was last given bytes at; NoSerial once
    //! the handle changes (a serial counts one handle's changes).
    static constexpr uint64_t NoSerial=~uint64_t(0);
    uint64_t m_shownSerial=NoSerial;
    bool m_shownBytes=false;
    int m_imageMaxSize=256;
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
//! (left + column*(cellWidth+gap), gap + row*(cellHeight+gap) - offset) in
//! the viewport, left being the gap plus half the width the columns leave
//! spare (rounded down), so they are centred. The content is gap + rows*(cellHeight+gap) high. It is a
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
//! Images: setImageResolver's function is asked for an item's ImageHandle as
//! a cell comes into view to show it, and a ThumbnailCell is given it before
//! the binder runs (a factory's cell reads getImageHandle(index) from its
//! binder). The handles are kept for the rows in view and
//! getImageCacheRows() rows each side of them, so a scroll back within that
//! asks nothing again; the ones further out are dropped (the app's handle,
//! if it keeps none itself, freed with its bytes). Only a shown cell holds a
//! texture: a cell given another item takes that item's image, a hidden
//! spare none, so the loaded textures are at most the cells in view, at any
//! item count.
//!
//! Selection: an ItemSelection keyed by the app's ids (setItemKeys, the item
//! index by default) in row-major item order, drawn on whichever pooled cell
//! shows the item (a Selectable cell is set selected from it before the
//! binder runs). A press on a cell selects its item, Ctrl toggles it, Shift
//! selects the range in item order from the anchor (Ctrl+Shift adds it).
//! The grid takes the keyboard focus and one Tab stop (its cells neither):
//! Left and Right move the focus an item, Up and Down a row (a column's
//! step; Down from the row above the last, short one, goes to the last
//! item), PageUp and PageDown the rows the viewport shows whole, Home and
//! End to the first and the last item, Shift extending from the anchor, the
//! item scrolled into view; Ctrl+A selects every item in Multiple. Return
//! and a double-click on a cell fire onItemActivated. onSelectionChange
//! fires once per user change of the set; setSelectedKeys fires nothing.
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
    //! Fills a pooled cell for the item at the given index. Assign or clear
    //! every per-item text source the binder owns on each bind, including
    //! getLabel()'s source if styled directly. Selection is applied first;
    //! hover and selection changes do not call the binder.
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
    //! layout, and the cached image handles are dropped, so the resolver is
    //! asked again. refreshItem() does both for that item alone.
    void refresh();
    void refreshItem(size_t index);

    //! The item's ImageHandle, asked of the resolver and cached; null with no
    //! resolver (or when it gives none).
    using ImageResolver=std::function<std::shared_ptr<ImageHandle>(size_t index)>;
    //! Replaces the resolver: the cache is dropped and every cell on screen
    //! bound again.
    void setImageResolver(ImageResolver resolver);
    //! The cached handle for the item, resolved now if it is not cached (from
    //! a binder, for a factory's cell). Null with no resolver.
    std::shared_ptr<ImageHandle> getImageHandle(size_t index);
    //! Rows each side of those in view whose handles stay cached (at least
    //! 0). Default 2.
    void setImageCacheRows(int rows);
    int getImageCacheRows() const { return m_imageCacheRows; }
    //! How many handles are cached now, and how many times the resolver has
    //! been asked (for tests and tools).
    size_t getImageCacheSize() const { return m_images.size(); }
    uint64_t getImageResolveCount() const { return m_resolveCount; }

    //! The column count the last layout gave (1 before one).
    size_t getColumnCount() const { return m_columns; }
    //! How many rows the items take at that column count.
    size_t getRowCount() const;
    //! One row's height and the gap under it: a wheel notch's and a row
    //! scroll's step.
    int getRowPitch() const { return m_cellHeight+m_gap; }

    //! Scrolls as little as puts the item's row and the gaps above and below
    //! it fully in view (so the first row scrolls to 0 and the last to the
    //! end), resolved by the next layout with the columns and viewport that
    //! layout gives. An item already so in view as the last layout left the
    //! grid, with no layout pending, asks for nothing.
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

    //! A pooled cell was double-clicked (ThumbnailCell calls it): its item
    //! is activated.
    void cellActivated(Base *cell);
    //! Return on the focused grid, or a double-click on a cell: `integer`
    //! the item, `control` the cell showing it, if any.
    gweni::event::Caller onItemActivated;

    //! Single (the default) or Multiple; a switch fires nothing.
    void setSelectionMode(SelectionMode mode);
    SelectionMode getSelectionMode() const { return m_selection.getSelectionMode(); }
    //! The app's stable ids for its items (VirtualList::setItemKeys'
    //! scheme); without them the key is the index.
    using ItemKeyOf=std::function<uint64_t(size_t index)>;
    using ItemIndexOf=std::function<size_t(uint64_t key)>;
    void setItemKeys(ItemKeyOf keyOf, ItemIndexOf indexOf);
    uint64_t itemKey(size_t index) const;
    //! The item showing the key, NoItem for none.
    size_t itemForKey(uint64_t key) const;
    const ItemSelection::Keys &getSelectedKeys() const { return m_selection.getSelection(); }
    const ItemSelection &getItemSelection() const { return m_selection; }
    //! Replaces the selection, firing nothing.
    void setSelectedKeys(const std::vector<uint64_t> &keys);
    //! The app deleted the item with this key: it leaves the selection,
    //! firing nothing. Whether the set changed.
    bool deselectKey(uint64_t key);
    bool isItemSelected(size_t index) const;
    //! The focus's item if it is selected, else the anchor's, else NoItem.
    size_t getSelectedItem() const;
    //! The focus's item (selected or not), NoItem for none.
    size_t getFocusedItem() const;
    //! Fired once per user change of the set: `integer` the focus's item,
    //! `control` the cell showing it, if any.
    gweni::event::Caller onSelectionChange;

    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyRight(bool down) override;
    bool onKeyHome(bool down) override;
    bool onKeyend(bool down) override;
    bool onKeyPageUp(bool down) override;
    bool onKeyPageDown(bool down) override;
    bool onKeyReturn(bool down) override;
    //! Ctrl+A is the focused grid's alone.
    bool AccelOnlyFocus() override { return true; }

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
    ItemSelection::Order itemOrder() const;
    void syncCellSelection(Base *control, size_t item);
    void syncSelectionLooks();
    //! The looks, then onSelectionChange, when the set changed.
    void selectionGesture(bool changed);
    bool selectionKey(int key, bool down);
    void onSelectAll(event::Info info);
    void activate(size_t item);

    //! Drops the cached handles of items outside [begin, end).
    void trimImageCache(size_t begin, size_t end);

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

    ImageResolver m_resolver;
    std::unordered_map<size_t, std::shared_ptr<ImageHandle>> m_images;
    int m_imageCacheRows=2;
    uint64_t m_resolveCount=0;

    ItemSelection m_selection;
    ItemKeyOf m_keyOf;
    ItemIndexOf m_indexOf;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_thumbnailgrid_h_

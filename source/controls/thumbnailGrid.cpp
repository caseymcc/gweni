/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/thumbnailGrid.h>
#include <gweni/controls/badge.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/imagePanel.h>
#include <gweni/controls/label.h>
#include <gweni/inputHandler.h>
#include <gweni/skin.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>

namespace gweni
{
namespace controls
{

///////////////////////////////////////////////////////////////////////////
// ThumbnailPlaceholder

namespace internal
{

// Drawn by its own renderer, in its cell's image area; it takes no mouse.
GWENI_CONTROL_CONSTRUCTOR(ThumbnailPlaceholder)
{
    setMouseInputEnabled(false);
}

void ThumbnailPlaceholder::setShown(bool shown)
{
    if(m_shown == shown)
        return;

    m_shown=shown;
    addStateChange(StateChange_Background);
}

}//namespace internal

///////////////////////////////////////////////////////////////////////////
// ThumbnailCell

// Placed by its grid, so it docks nowhere and takes no Tab stop of its own.
// Selectable's own Text stays empty and hidden: the caption is a Label of
// its own under the image.
GWENI_CONTROL_CONSTRUCTOR(ThumbnailCell)
{
    setDock(DockPosition::None);
    setToggleable(false);
    setKeyboardInputEnabled(false);
    setTabable(false);
    m_text->hide();

    m_placeholder=newChild<internal::ThumbnailPlaceholder>();
    m_placeholder->setPlacement(Placement::Owner);

    m_thumb=newChild<ImagePanel>();
    m_thumb->setPlacement(Placement::Owner);
    m_thumb->setScaleMode(ImageScaleMode::Fit);
    m_thumb->setMouseInputEnabled(false);

    m_label=newChild<Label>();
    m_label->setPlacement(Placement::Owner);
    m_label->setTextAlignment(Alignment::CenterH|Alignment::CenterV);
    m_label->setMouseInputEnabled(false);
    updateColors();
}

void ThumbnailCell::setText(const String &text, bool doEvents)
{
    m_label->setText(text, doEvents);
}

const String &ThumbnailCell::getText() const
{
    return m_label->getText();
}

void ThumbnailCell::setTextColor(const Color &color)
{
    ParentClass::setTextColor(color);
    updateColors();
}

void ThumbnailCell::setSkinTextColor(internal::SkinTextColor role)
{
    ParentClass::setSkinTextColor(role);
    updateColors();
}

void ThumbnailCell::clearTextColor()
{
    ParentClass::clearTextColor();
    updateColors();
}

void ThumbnailCell::setTextColorFromState(const Color &color, bool force)
{
    ParentClass::setTextColorFromState(color, force);
    if(m_label)
        m_label->setTextColorFromState(getTextColor(), force);
}

void ThumbnailCell::setImageHandle(std::shared_ptr<ImageHandle> handle)
{
    if(handle == m_watch.handle())
        return;

    // another handle's bytes are given to the image whatever its serial
    m_shownSerial=NoSerial;
    if(handle)
        m_watch.reset(std::move(handle), [this](ImageHandle &) { applyHandle(); });
    else
        m_watch.reset();
    applyHandle();
}

// Bytes: the image, given them again only when they changed (a refill).
// Anything else: no texture, and the placeholder while there is a handle.
void ThumbnailCell::applyHandle()
{
    const ImageHandle *handle=m_watch.handle().get();
    const bool bytes=handle && handle->state() == ImageHandle::State::Bytes;

    if(bytes)
    {
        if(!m_shownBytes || handle->serial() != m_shownSerial)
            m_thumb->setImageData(handle->bytes().data(), handle->bytes().size(), m_imageMaxSize);
        m_shownSerial=handle->serial();
    }
    else if(m_shownBytes)
        m_thumb->clearImage();
    m_shownBytes=bytes;
    m_placeholder->setShown(handle && !bytes);
}

void ThumbnailCell::setBadgeCount(int count)
{
    if(!m_badge)
    {
        if(count == 0)
            return;
        m_badge=m_thumb->newChild<Badge>();
        // inside the image's corner, so the cell does not cut it
        m_badge->attach(m_thumb, Corner::TopRight, Point(-Badge::DotSize, Badge::DotSize));
    }
    m_badge->setCount(count);
}

void ThumbnailCell::onMouseDoubleClickLeft(int x, int y)
{
    if(isDisabled())
        return;

    Button::onMouseDoubleClickLeft(x, y);

    for(Base *parent=getParent(); parent; parent=parent->getParent())
    {
        if(ThumbnailGrid *grid=gweni_cast<ThumbnailGrid>(parent))
        {
            grid->cellActivated(this);
            break;
        }
    }
}

void ThumbnailCell::onPress(event::Info info)
{
    if(isDisabled())
        return;

    // Button's press, not Selectable's: the selection is the grid's
    Button::onPress(info);

    for(Base *parent=getParent(); parent; parent=parent->getParent())
    {
        if(ThumbnailGrid *grid=gweni_cast<ThumbnailGrid>(parent))
        {
            grid->cellPressed(this);
            break;
        }
    }
}

// The caption is one line at the bottom, the image fills what is above it.
// Each axis is placed in its own arrange, from the size that arrange gives.
void ThumbnailCell::arrange(skin::Base *skin, Dim dim)
{
    if(dim == Dim::X)
    {
        const int width=std::max(0, getWidth()-2*Inset);

        placeChild(m_thumb, Inset, m_thumb->getY(), width, m_thumb->getHeight());
        placeChild(m_placeholder, Inset, m_placeholder->getY(), width, m_placeholder->getHeight());
        placeChild(m_label, Inset, m_label->getY(), width, m_label->getHeight());
    }
    else
    {
        const int labelHeight=m_label->getPreferredSize().height;
        const int labelTop=std::max(Inset, getHeight()-Inset-labelHeight);

        placeChild(m_label, m_label->getX(), labelTop, m_label->getWidth(), labelHeight);
        const int imageHeight=std::max(0, labelTop-2*Inset);

        placeChild(m_thumb, m_thumb->getX(), Inset, m_thumb->getWidth(), imageHeight);
        placeChild(m_placeholder, m_placeholder->getX(), Inset, m_placeholder->getWidth(), imageHeight);
    }
    ParentClass::arrange(skin, dim);
}

///////////////////////////////////////////////////////////////////////////
// ThumbnailGrid

// Vertical scrolling only, over virtual content, with a bar that always
// shows: the column count follows the viewport's width, and an auto-hiding
// bar coming or going with the content's height would change that width.
GWENI_CONTROL_CONSTRUCTOR(ThumbnailGrid)
{
    setScroll(false, true);
    setAutoHideBars(false);
    m_innerPanel->setMargin(Margin(0, 0, 0, 0));
    m_verticalScrollBar->setNudgeAmount(getRowPitch());
    setVirtualContentHeight(0);
    setSize(4*(m_cellWidth+m_gap)+m_gap, 3*getRowPitch()+m_gap);
    // the grid holds the keyboard and the one Tab stop, its cells neither
    setKeyboardInputEnabled(true);
    setTabable(true);
    addAccelerator("Ctrl + A", &ThumbnailGrid::onSelectAll);
}

void ThumbnailGrid::setCellSize(int width, int height)
{
    width=std::max(width, 1);
    height=std::max(height, 1);

    if(m_cellWidth == width && m_cellHeight == height)
        return;

    m_cellWidth=width;
    m_cellHeight=height;
    m_verticalScrollBar->setNudgeAmount(getRowPitch());
    updateContentHeight();
    invalidate();
}

void ThumbnailGrid::setGap(int gap)
{
    gap=std::max(gap, 0);

    if(m_gap == gap)
        return;

    m_gap=gap;
    m_verticalScrollBar->setNudgeAmount(getRowPitch());
    updateContentHeight();
    invalidate();
}

void ThumbnailGrid::setItemCount(size_t count)
{
    if(m_itemCount == count)
        return;

    // with the index as the key, an item past the end is gone
    if(!m_keyOf && count < m_itemCount)
    {
        std::vector<uint64_t> gone;

        for(uint64_t key : m_selection.getSelection())
        {
            if(key >= count)
                gone.push_back(key);
        }

        bool changed=false;

        for(uint64_t key : gone)
            changed=m_selection.erase(key) || changed;
        if(changed)
            selectionGesture(true);
    }

    m_itemCount=count;
    trimImageCache(0, count);
    if(m_pendingItem != NoItem && m_pendingItem >= count)
        m_pendingItem=NoItem;
    // which keeps the offset inside the new content
    updateContentHeight();
    invalidate();
}

void ThumbnailGrid::clear()
{
    setItemCount(0);
}

void ThumbnailGrid::setCellFactory(CellFactory factory)
{
    m_factory=std::move(factory);
    clearPool();
    invalidate();
}

void ThumbnailGrid::setCellBinder(CellBinder binder)
{
    m_binder=std::move(binder);
    refresh();
}

void ThumbnailGrid::refresh()
{
    m_images.clear();
    for(Cell &cell : m_cells)
        cell.stale=true;
    invalidate();
}

void ThumbnailGrid::refreshItem(size_t index)
{
    m_images.erase(index);
    for(Cell &cell : m_cells)
    {
        if(cell.item == index)
        {
            cell.stale=true;
            invalidate();
            return;
        }
    }
}

void ThumbnailGrid::setImageResolver(ImageResolver resolver)
{
    m_resolver=std::move(resolver);
    refresh();
}

std::shared_ptr<ImageHandle> ThumbnailGrid::getImageHandle(size_t index)
{
    if(!m_resolver || index >= m_itemCount)
        return nullptr;

    auto found=m_images.find(index);

    if(found != m_images.end())
        return found->second;

    ++m_resolveCount;

    std::shared_ptr<ImageHandle> handle=m_resolver(index);

    m_images.emplace(index, handle);
    return handle;
}

void ThumbnailGrid::setImageCacheRows(int rows)
{
    m_imageCacheRows=std::max(rows, 0);
    // the next layout trims to the new range
    invalidate();
}

// The cache holds the items in view and a few rows round them, so this goes
// over that many entries whatever the item count.
void ThumbnailGrid::trimImageCache(size_t begin, size_t end)
{
    for(auto it=m_images.begin(); it != m_images.end();)
    {
        if(it->first < begin || it->first >= end)
            it=m_images.erase(it);
        else
            ++it;
    }
}

size_t ThumbnailGrid::columnsFor(int width) const
{
    const int64_t room=static_cast<int64_t>(width)-m_gap;
    const int64_t step=static_cast<int64_t>(m_cellWidth)+m_gap;

    return static_cast<size_t>(std::max<int64_t>(1, room/step));
}

size_t ThumbnailGrid::getRowCount() const
{
    return (m_itemCount+m_columns-1)/m_columns;
}

int ThumbnailGrid::contentHeightFor(size_t columns) const
{
    const uint64_t rows=(static_cast<uint64_t>(m_itemCount)+columns-1)/columns;

    if(rows == 0)
        return 0;

    const uint64_t height=static_cast<uint64_t>(m_gap)+rows*static_cast<uint64_t>(getRowPitch());

    return static_cast<int>(std::min<uint64_t>(height, INT_MAX));
}

void ThumbnailGrid::updateContentHeight()
{
    setVirtualContentHeight(contentHeightFor(m_columns));
}

void ThumbnailGrid::clearPool()
{
    for(Cell &cell : m_cells)
        delete cell.control;    // ~Base takes it out of the children, gives its ids back

    m_cells.clear();
}

void ThumbnailGrid::scrollToItem(size_t index)
{
    if(index >= m_itemCount)
        return;

    // Already in view as the last layout left the grid, with nothing pending
    // that could move it (a new width, count or scroll waits in a dirty
    // layout): nothing to do, so a key that keeps the focus on screen lays
    // nothing out.
    if(m_pendingItem == NoItem && !layoutDirty() && getViewportHeight() > 0)
    {
        const int64_t top=static_cast<int64_t>(index/m_columns)*getRowPitch();
        const int64_t bottom=top+getRowPitch()+m_gap;
        const int64_t offset=getVerticalScrollOffset();

        if(top >= offset && bottom <= offset+getViewportHeight())
            return;
    }

    m_pendingItem=index;
    invalidate();
}

void ThumbnailGrid::scrollByRows(int rows)
{
    m_pendingItem=NoItem;

    const int64_t offset=static_cast<int64_t>(getVerticalScrollOffset())
        +static_cast<int64_t>(rows)*getRowPitch();

    setVerticalScrollOffset(static_cast<int>(gweni::clamp<int64_t>(offset, 0, INT_MAX)));
}

// GLFW's translator gives 60 per wheel notch. A wheel the grid cannot use
// (at its end, or nothing to scroll) goes on to the parent.
bool ThumbnailGrid::onMouseWheeled(int iDelta)
{
    const int before=getVerticalScrollOffset();
    const long delta=std::lround(-static_cast<double>(iDelta)*m_wheelRows*getRowPitch()/60.0);

    setVerticalScrollOffset(static_cast<int>(gweni::clamp<int64_t>(
        static_cast<int64_t>(before)+delta, 0, INT_MAX)));

    if(getVerticalScrollOffset() != before)
    {
        m_pendingItem=NoItem;
        return true;
    }

    return Base::onMouseWheeled(iDelta);
}

size_t ThumbnailGrid::firstVisibleItem() const
{
    if(m_itemCount == 0)
        return 0;

    const int64_t row=std::max(0, getVerticalScrollOffset()-m_gap)/getRowPitch();

    return std::min(static_cast<size_t>(row)*m_columns, m_itemCount-1);
}

Base *ThumbnailGrid::cellForItem(size_t index) const
{
    if(index == NoItem)
        return nullptr;

    for(const Cell &cell : m_cells)
    {
        if(cell.item == index)
            return cell.control;
    }
    return nullptr;
}

size_t ThumbnailGrid::itemForCell(const Base *control) const
{
    for(const Cell &cell : m_cells)
    {
        if(cell.control == control)
            return cell.item;
    }
    return NoItem;
}

std::vector<Base *> ThumbnailGrid::getCells() const
{
    std::vector<Base *> cells;

    cells.reserve(m_cells.size());
    for(const Cell &cell : m_cells)
        cells.push_back(cell.control);
    return cells;
}

void ThumbnailGrid::cellPressed(Base *control)
{
    const size_t item=itemForCell(control);

    if(item == NoItem)
        return;

    // Ctrl toggles, Shift the range from the anchor (Ctrl+Shift adding it)
    const uint64_t key=itemKey(item);
    const bool ctrl=input::isControlDown();
    bool changed;

    if(input::isShiftDown())
        changed=m_selection.extendTo(key, itemOrder(), ctrl);
    else if(ctrl)
        changed=m_selection.toggle(key);
    else
        changed=m_selection.select(key);
    selectionGesture(changed);
    if(KeyboardFocus != this)
        focus();

    event::Info info(control);

    info.integer=item;
    onItemPressed.call(this, info);
}

void ThumbnailGrid::cellActivated(Base *control)
{
    activate(itemForCell(control));
}

void ThumbnailGrid::activate(size_t item)
{
    if(item == NoItem || item >= m_itemCount)
        return;

    event::Info info(cellForItem(item));

    info.integer=item;
    onItemActivated.call(this, info);
}

///////////////////////////////////////////////////////////////////////////
// Selection

void ThumbnailGrid::setSelectionMode(SelectionMode mode)
{
    m_selection.setSelectionMode(mode);
    syncSelectionLooks();
}

void ThumbnailGrid::setItemKeys(ItemKeyOf keyOf, ItemIndexOf indexOf)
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

uint64_t ThumbnailGrid::itemKey(size_t index) const
{
    return m_keyOf?m_keyOf(index):static_cast<uint64_t>(index);
}

size_t ThumbnailGrid::itemForKey(uint64_t key) const
{
    const size_t item=m_indexOf?m_indexOf(key):
        (key < m_itemCount?static_cast<size_t>(key):NoItem);

    return item < m_itemCount?item:NoItem;
}

ItemSelection::Order ThumbnailGrid::itemOrder() const
{
    ItemSelection::Order order;

    order.count=m_itemCount;
    order.key=[this](size_t item) { return itemKey(item); };
    order.indexOf=[this](uint64_t key)
        {
            const size_t item=itemForKey(key);

            return item == NoItem?ItemSelection::NoIndex:item;
        };
    return order;
}

void ThumbnailGrid::setSelectedKeys(const std::vector<uint64_t> &keys)
{
    m_selection.setSelection(keys);
    syncSelectionLooks();
}

bool ThumbnailGrid::deselectKey(uint64_t key)
{
    if(!m_selection.erase(key))
        return false;
    syncSelectionLooks();
    return true;
}

bool ThumbnailGrid::isItemSelected(size_t index) const
{
    return index != NoItem && m_selection.contains(itemKey(index));
}

size_t ThumbnailGrid::getSelectedItem() const
{
    for(const std::optional<uint64_t> &end : {m_selection.focus(), m_selection.anchor()})
    {
        if(end && m_selection.contains(*end))
        {
            const size_t item=itemForKey(*end);

            if(item != NoItem)
                return item;
        }
    }
    return NoItem;
}

size_t ThumbnailGrid::getFocusedItem() const
{
    return m_selection.focus()?itemForKey(*m_selection.focus()):NoItem;
}

void ThumbnailGrid::syncCellSelection(Base *control, size_t item)
{
    if(Selectable *cell=gweni_cast<Selectable>(control))
        cell->setSelected(isItemSelected(item), false);
}

void ThumbnailGrid::syncSelectionLooks()
{
    for(const Cell &cell : m_cells)
    {
        if(cell.item != NoItem)
            syncCellSelection(cell.control, cell.item);
    }
}

void ThumbnailGrid::selectionGesture(bool changed)
{
    if(!changed)
        return;
    syncSelectionLooks();

    const size_t item=getFocusedItem();
    event::Info info(this);

    info.control=cellForItem(item);
    info.integer=item;
    onSelectionChange.call(this, info);
}

void ThumbnailGrid::onSelectAll(event::Info)
{
    selectionGesture(m_selection.selectAll(itemOrder()));
}

// The focus moves in the grid as it is drawn: Left and Right an item, Up and
// Down a row, PageUp and PageDown the rows the viewport shows whole, each in
// the focus's column; Home and End to the first and the last item. A move
// down past the last item lands in the focus's column of the last row, or on
// the last item when that row is short of it. With no focus every key but
// End starts at the first item. A release is taken too; on an empty grid or
// when the grid is not the focus they go on.
bool ThumbnailGrid::selectionKey(int key, bool down)
{
    if(m_itemCount == 0 || KeyboardFocus != this)
        return false;
    if(!down)
        return true;

    const size_t last=m_itemCount-1;
    const size_t columns=m_columns;
    const size_t at=getFocusedItem();
    const bool none=(at == NoItem);
    const size_t pageRows=static_cast<size_t>(std::max(1, getViewportHeight()/getRowPitch()));
    // the item step rows below the focus, or the nearest one in its column
    auto below=[&](size_t rows)
        {
            const uint64_t target=static_cast<uint64_t>(at)+static_cast<uint64_t>(rows)*columns;

            if(target <= last)
                return static_cast<size_t>(target);

            const size_t lastRow=(last/columns)*columns+at%columns;

            // the last row short of the focus's column: its last item (the
            // focus on that row has its column, so this is never above it)
            return std::min(lastRow, last);
        };
    auto above=[&](size_t rows)
        {
            const uint64_t step=static_cast<uint64_t>(rows)*columns;

            return at >= step?static_cast<size_t>(at-step):at%columns;
        };
    size_t item=none?0:at;

    switch(key)
    {
    case keys::Left:
        if(!none && at > 0)
            item=at-1;
        break;
    case keys::Right:
        if(!none)
            item=std::min(at+1, last);
        break;
    case keys::Up:
        if(!none)
            item=above(1);
        break;
    case keys::Down:
        if(!none)
            item=below(1);
        break;
    case keys::PageUp:
        if(!none)
            item=above(pageRows);
        break;
    case keys::PageDown:
        if(!none)
            item=below(pageRows);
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

    const uint64_t itemKeyValue=itemKey(item);

    selectionGesture(input::isShiftDown()?m_selection.extendTo(itemKeyValue, itemOrder())
        :m_selection.select(itemKeyValue));
    scrollToItem(item);
    return true;
}

bool ThumbnailGrid::onKeyUp(bool down)
{
    return selectionKey(keys::Up, down) || ParentClass::onKeyUp(down);
}

bool ThumbnailGrid::onKeyDown(bool down)
{
    return selectionKey(keys::Down, down) || ParentClass::onKeyDown(down);
}

bool ThumbnailGrid::onKeyLeft(bool down)
{
    return selectionKey(keys::Left, down) || ParentClass::onKeyLeft(down);
}

bool ThumbnailGrid::onKeyRight(bool down)
{
    return selectionKey(keys::Right, down) || ParentClass::onKeyRight(down);
}

bool ThumbnailGrid::onKeyHome(bool down)
{
    return selectionKey(keys::Home, down) || ParentClass::onKeyHome(down);
}

bool ThumbnailGrid::onKeyend(bool down)
{
    return selectionKey(keys::End, down) || ParentClass::onKeyend(down);
}

bool ThumbnailGrid::onKeyPageUp(bool down)
{
    return selectionKey(keys::PageUp, down) || ParentClass::onKeyPageUp(down);
}

bool ThumbnailGrid::onKeyPageDown(bool down)
{
    return selectionKey(keys::PageDown, down) || ParentClass::onKeyPageDown(down);
}

// The focus's item, on the press; only the grid's own key, so a dialog's
// default button gets a Return from elsewhere.
bool ThumbnailGrid::onKeyReturn(bool down)
{
    if(KeyboardFocus != this)
        return ParentClass::onKeyReturn(down);

    const size_t item=getFocusedItem();

    if(item == NoItem)
        return ParentClass::onKeyReturn(down);
    if(down)
        activate(item);
    return true;
}

// Whether control is cell or inside it.
static bool inCell(const Base *control, const Base *cell)
{
    for(; control; control=control->getParent())
    {
        if(control == cell)
            return true;
    }
    return false;
}

// A cell that shows another item now, or none: the mouse it holds and the
// keyboard focus are taken from it, so neither acts on the item it shows now.
void ThumbnailGrid::releaseCell(Base *control)
{
    if(MouseFocus && inCell(MouseFocus, control))
    {
        Base *held=MouseFocus;

        MouseFocus=nullptr;
        if(Button *button=gweni_cast<Button>(held))
            button->setDepressed(false);
    }

    if(KeyboardFocus && inCell(KeyboardFocus, control))
        KeyboardFocus->unfocus();
}

// The viewport and the inner panel's width are final here (placeContents),
// and nothing in the inner panel has been laid out yet. The columns follow
// the width; a new count keeps the item at the top-left in the top row,
// unless the offset was scrolled since the last layout, and the content
// height, the bar and the offset are set from it in this pass, as a
// variable-height VirtualList sets them. Then, as VirtualList's pool does: a
// cell still showing an item in view keeps it unbound, the items that came
// into view go to the free cells and are bound, the rest are hidden, and in
// a frame where the pool's size changes (a resize, a new column count) the
// cells the items do not reach are deleted and fresh ones appended, so the
// pool is always the one a grid built at that size holds.
void ThumbnailGrid::contentsPlaced(skin::Base *skin)
{
    const int viewport=getViewportHeight();
    const int width=m_innerPanel->getWidth();
    const int pitch=getRowPitch();
    const size_t columns=columnsFor(width);
    // the bar as placeContents left it, at the range it took it against
    const float amount=m_verticalScrollBar->getScrolledAmount();
    const int range=m_scrollRange[1];
    bool moved=false;
    int64_t position=getVerticalScrollOffset();

    if(columns != m_columns)
    {
        // the top row's first item stays at the top, unless a scroll since
        // the last layout moved the view (it placed the offset at m_topItem)
        const int64_t placed=static_cast<int64_t>(m_topItem/m_columns)*pitch+m_topOffset;

        if(position == placed)
            position=static_cast<int64_t>(m_topItem/columns)*pitch+m_topOffset;
        m_columns=columns;
        moved=true;
    }

    const int content=contentHeightFor(m_columns);
    const bool required=content > viewport;
    const int maxOffset=required?content-viewport:0;

    m_virtualHeight=content;
    m_verticalScrollBar->setContentSize(content);
    setVerticalScrollRequired(required);
    m_scrollRange[1]=maxOffset;

    if(m_pendingItem != NoItem)
    {
        // the item's row and the gaps round it fully in view, scrolling as
        // little as it can (so the first row is at 0, the last at the end)
        const int64_t top=static_cast<int64_t>(m_pendingItem/m_columns)*pitch;
        const int64_t bottom=top+pitch+m_gap;

        if(top < position)
            position=top;
        else if(bottom > position+viewport)
            position=bottom-viewport;
        m_pendingItem=NoItem;
    }

    const int offset=static_cast<int>(gweni::clamp<int64_t>(position, 0, maxOffset));

    // A bar the user moved to between two units keeps its amount while it
    // still rounds to the offset at the same range (#512).
    if(offset == m_scrollOffset[1] && maxOffset == range
        && std::lround(static_cast<double>(amount)*maxOffset) == offset)
        m_shownAmount[1]=amount;
    else
    {
        m_scrollOffset[1]=offset;
        showScrollOffset(Dim::Y);
    }

    m_topItem=static_cast<size_t>(offset/pitch)*m_columns;
    m_topOffset=offset%pitch;

    // The rows the viewport shows any of: row r is [gap+r*pitch,
    // gap+r*pitch+cellHeight). The pool is enough rows for any offset.
    const size_t rows=getRowCount();
    const size_t poolRows=static_cast<size_t>(std::max(0, viewport+pitch-1)/pitch)+1;
    const int64_t below=static_cast<int64_t>(offset)-m_gap-m_cellHeight;
    const size_t firstRow=below < 0?0:static_cast<size_t>(below/pitch)+1;
    const int64_t reach=static_cast<int64_t>(offset)+viewport-m_gap;
    size_t endRow=reach <= 0?0:static_cast<size_t>((reach+pitch-1)/pitch);

    endRow=std::min(std::min(endRow, rows), firstRow+poolRows);

    // the columns centred in the width, the spare split each side of them
    const int64_t used=static_cast<int64_t>(m_columns)*(m_cellWidth+m_gap)+m_gap;
    const int64_t left=m_gap+std::max<int64_t>(0, width-used)/2;
    const size_t first=std::min(firstRow*m_columns, m_itemCount);
    const size_t end=std::min(endRow*m_columns, m_itemCount);
    const size_t inView=end > first?end-first:0;
    const size_t poolSize=poolRows*m_columns;

    std::vector<bool> held(inView, false);
    std::vector<bool> keeps(m_cells.size(), false);
    size_t kept=0;

    // Cells still showing an item in view keep it.
    for(size_t i=0; i < m_cells.size(); ++i)
    {
        const size_t item=m_cells[i].item;

        if(item != NoItem && item >= first && item < end && !held[item-first])
        {
            held[item-first]=true;
            keeps[i]=true;
            ++kept;
        }
    }

    if(m_cells.size() != poolSize)
    {
        // the free cells past the items coming into view are deleted, then
        // the pool is topped up with fresh ones
        const size_t incoming=inView-kept;
        size_t freeSeen=0;
        size_t to=0;

        for(size_t i=0; i < m_cells.size(); ++i)
        {
            if(!keeps[i] && freeSeen++ >= incoming)
            {
                releaseCell(m_cells[i].control);
                delete m_cells[i].control;    // gives its ids back
                moved=true;
                continue;
            }

            m_cells[to]=m_cells[i];
            keeps[to]=keeps[i];
            ++to;
        }
        m_cells.resize(to);
        keeps.resize(to);

        while(m_cells.size() < poolSize)
        {
            Base *control=nullptr;

            {
                // a cell's constructor sets its defaults, as anywhere
                PartScope part;

                control=m_factory?m_factory(m_innerPanel):m_innerPanel->newChild<ThumbnailCell>();
            }

            if(control->getParent() != m_innerPanel)
                control->setParent(m_innerPanel);

            control->setPlacement(Placement::Owner);
            m_cells.push_back({control, NoItem, true});
            keeps.push_back(false);
        }
    }

    std::vector<size_t> previous(m_cells.size());

    for(size_t i=0; i < m_cells.size(); ++i)
    {
        previous[i]=m_cells[i].item;
        if(!keeps[i])
            m_cells[i].item=NoItem;
    }

    // The items that came into view go to the free cells.
    size_t freeCell=0;

    for(size_t i=0; i < inView; ++i)
    {
        if(held[i])
            continue;

        while(m_cells[freeCell].item != NoItem)
            ++freeCell;

        m_cells[freeCell].item=first+i;
        m_cells[freeCell].stale=true;
    }

    for(size_t i=0; i < m_cells.size(); ++i)
    {
        Cell &cell=m_cells[i];
        Base *control=cell.control;

        if(cell.item != previous[i])
        {
            releaseCell(control);
            moved=true;
        }

        if(cell.item == NoItem)
        {
            // bound again whatever it shows when it comes back, and holding
            // no texture meanwhile
            cell.stale=true;
            control->setHidden(true);
            if(ThumbnailCell *thumbnail=gweni_cast<ThumbnailCell>(control))
                thumbnail->setImageHandle(nullptr);
            continue;
        }

        const bool wasHidden=control->hidden();
        const bool bind=cell.stale;

        control->setHidden(false);
        cell.stale=false;

        if(bind)
        {
            syncCellSelection(control, cell.item);
            if(ThumbnailCell *thumbnail=gweni_cast<ThumbnailCell>(control))
                thumbnail->setImageHandle(getImageHandle(cell.item));
            if(m_binder)
            {
                ++m_bindCount;
                m_binder(control, cell.item);
            }
        }

        if(bind || wasHidden)
            control->doCalculateSize(skin, Dim::X);

        const size_t row=cell.item/m_columns;
        const size_t column=cell.item%m_columns;
        const int64_t x=left+static_cast<int64_t>(column)*(m_cellWidth+m_gap);
        const int64_t y=m_gap+static_cast<int64_t>(row)*pitch-offset;

        if(placeChild(control, static_cast<int>(x), static_cast<int>(y), m_cellWidth, m_cellHeight) || wasHidden)
            moved=true;
    }

    // the handles of the rows in view and the cached rows round them stay
    {
        const size_t reach=static_cast<size_t>(m_imageCacheRows);
        const size_t cacheBegin=(firstRow > reach?firstRow-reach:0)*m_columns;
        const size_t cacheEnd=std::min(m_itemCount, (endRow+reach)*m_columns);

        trimImageCache(cacheBegin, cacheEnd);
    }

    if(moved)
    {
        if(Canvas *canvas=getCanvas())
            canvas->hoverMayHaveMoved();
    }
}

}//namespace controls
}//namespace gweni

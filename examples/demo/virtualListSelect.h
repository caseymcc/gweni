/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  VirtualListSelectDemo: a VirtualList of 100 000 items with multiple
 *  selection keyed by the items' own ids, and live inserts and removals at
 *  its top.
 */
#ifndef _gweni_virtualListSelect_example_h_
#define _gweni_virtualListSelect_example_h_

#include <gweni/controls/base.h>

#include <cstddef>
#include <cstdint>
#include <deque>

namespace gweni
{
namespace controls
{
class Label;
class VirtualList;
}

//! A VirtualList whose rows are Selectables (the list's default row) in
//! multiple selection: a click, Ctrl+click, Shift+click, Shift with the keys
//! and Ctrl+A. Each item has an id the list keys the selection by, so the set
//! stays on its items when the buttons insert items at the top or remove the
//! top one. The original items' ids are their first indices; an inserted
//! item's is InsertedBase plus a count that never hands one out twice.
class VirtualListSelectDemo: public controls::Base
{
public:
    GWENI_CONTROL(VirtualListSelectDemo, controls::Base);

public:
    static constexpr size_t ItemCount=100000;
    //! The id of the first item Insert adds; the next ones count up.
    static constexpr uint64_t InsertedBase=1000000000;

    //! The list with `count` original items, no insert or removal, nothing
    //! selected.
    void setItemCount(size_t count);
    //! The id item `index` shows, and the item showing an id (NoItem if none).
    uint64_t idAt(size_t index) const;
    size_t indexOf(uint64_t id) const;

    //! Inserts `count` items at the top; removes the top `count` items.
    void insertAtTop(size_t count);
    void removeTop(size_t count);

    //! Whether the label follows the selection (on by default): a scenario
    //! turns it off to count a selection's own work.
    void setShowSelection(bool show) { m_showSelection=show; }

    controls::VirtualList *m_list=nullptr;
    controls::Label *m_selected=nullptr;

private:
    void onSelectionChange(event::Info info);
    void onInsert(event::Info info);
    void onRemove(event::Info info);
    void onClear(event::Info info);
    void showSelection();

    //! The ids of the inserted items still shown, top first, above the
    //! original items m_firstOriginal .. m_originals-1.
    std::deque<uint64_t> m_insertedIds;
    uint64_t m_nextInserted=InsertedBase;
    size_t m_originals=0;
    size_t m_firstOriginal=0;
    bool m_showSelection=true;
};

}//namespace gweni

#endif//_gweni_virtualListSelect_example_h_

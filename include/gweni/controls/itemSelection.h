/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#ifndef _gweni_controls_itemselection_h_
#define _gweni_controls_itemselection_h_

#include <gweni/export.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <unordered_set>
#include <vector>

namespace gweni
{
namespace controls
{

enum class SelectionMode
{
    Single,
    Multiple
};

//! Selection data for virtual views, keyed by the app's stable ids (including
//! 0 and UINT64_MAX). No controls, input state, drawing or events live here.
//! A view maps a click to select/toggle/extendTo, a navigation key to select
//! or extendTo, and Ctrl+A to selectAll. These return true only when membership
//! changes, so the view can update its pooled rows and fire one user event.
//! Focus/anchor changes alone return false; focus need not be selected after
//! a toggle. Setters and model edits are silent; the view decides when to notify.
//!
//! Sorting, filtering and scrolling need no model update: hidden keys stay
//! selected. Erase a deleted id explicitly, or replace the selection. Orders
//! are borrowed for one operation, never cached, so ranges always use the
//! current visible order. Ordinary selection and toggles ask no order at all;
//! contains and toggles are O(1) on average. Ranges visit only their interval,
//! selectAll visits the visible order, and replacing a selection also releases
//! its old keys. A settled view need only query contains for its pooled rows.
class GWENI_EXPORT ItemSelection
{
public:
    using Key=uint64_t;
    using Keys=std::unordered_set<Key>;
    static constexpr size_t NoIndex=std::numeric_limits<size_t>::max();

    //! Both callbacks are required. key(index) is unique within count items;
    //! indexOf(key) returns NoIndex for an absent/hidden key. The callbacks
    //! must agree and the order must not change during an operation.
    struct Order
    {
        size_t count=0;
        std::function<Key(size_t)> key;
        std::function<size_t(Key)> indexOf;
    };

    SelectionMode getSelectionMode() const { return m_mode; }
    //! Single is the default. Returning to Single keeps the selected focus,
    //! else the selected anchor, else the lowest selected key.
    void setSelectionMode(SelectionMode mode);
    const Keys &getSelection() const { return m_keys; }
    bool contains(Key key) const { return m_keys.count(key) != 0; }
    std::optional<Key> anchor() const { return m_anchor; }
    std::optional<Key> focus() const { return m_focus; }

    //! Replaces the keys, ignoring duplicates. In Multiple the first input
    //! key is the anchor and the last the focus; in Single only the first
    //! is kept. Empty input clears both ends. Does not consult an order.
    void setSelection(const std::vector<Key> &keys);
    bool clear();
    //! A model deletion, including a hidden key. Clears either end on that
    //! key without choosing another id or consulting an order.
    bool erase(Key key);

    //! A plain click or unmodified navigation: replaces the selection and
    //! sets both ends, even if this was already the only selected key.
    bool select(Key key);
    //! Ctrl+click: toggles membership and sets both ends to key, even on
    //! deselection. In Single this is select (no deselection).
    bool toggle(Key key);
    //! Shift+click or Shift+navigation, inclusive of both ends. Keeps the
    //! anchor and moves the focus. A hidden/missing anchor falls back to the
    //! visible focus, then key. A hidden target or incomplete order is a
    //! no-op. additive (Ctrl+Shift) keeps earlier selections as well.
    //! In Single a visible target is simply selected.
    bool extendTo(Key key, const Order &order, bool additive=false);
    //! Selects every visible key, replacing earlier selections. Keeps each
    //! visible end, otherwise uses the first key. An empty order clears the
    //! selection. In Single, or with incomplete callbacks, does nothing.
    bool selectAll(const Order &order);

private:
    bool replace(Keys keys);

    SelectionMode m_mode=SelectionMode::Single;
    Keys m_keys;
    std::optional<Key> m_anchor;
    std::optional<Key> m_focus;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_itemselection_h_

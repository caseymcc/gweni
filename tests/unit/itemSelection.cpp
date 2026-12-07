/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  ItemSelection is headless selection data: Single compatibility, stable
 *  uint64 ids, focus/anchor and change results, toggles, inclusive ranges in
 *  current visible order (including shrink/reverse/additive and hidden ends),
 *  explicit deletion, silent replacement, and select-all. A mutable order
 *  checks that sort, filter and edits do not reinterpret selected ids. Counted
 *  callbacks at 1k and 100k pin local gestures to their interval, never N.
 */

#include <gweni/controls/itemSelection.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <numeric>

using gweni::controls::ItemSelection;
using gweni::controls::SelectionMode;

namespace
{

struct VisibleOrder
{
    std::vector<ItemSelection::Key> keys;
    size_t keyCalls=0;
    size_t indexCalls=0;

    ItemSelection::Order order()
    {
        return {keys.size(),
            [this](size_t i) { ++keyCalls; return keys.at(i); },
            [this](ItemSelection::Key key)
            {
                ++indexCalls;
                const auto found=std::find(keys.begin(), keys.end(), key);
                return found == keys.end()?ItemSelection::NoIndex:
                    static_cast<size_t>(found-keys.begin());
            }};
    }
};

void checkKeys(const ItemSelection &selection, ItemSelection::Keys expected)
{
    CHECK(selection.getSelection().size() == expected.size());
    for(ItemSelection::Key key:expected)
    {
        CAPTURE(key);
        CHECK(selection.contains(key));
    }
}

}//namespace

TEST_CASE("ItemSelection: Single keeps one item under every gesture")
{
    ItemSelection selection;
    VisibleOrder visible{{40, 10, 90}};

    CHECK(selection.getSelectionMode() == SelectionMode::Single);
    CHECK_FALSE(selection.anchor().has_value());
    CHECK_FALSE(selection.focus().has_value());
    CHECK(selection.select(40));
    CHECK_FALSE(selection.select(40));
    CHECK_FALSE(selection.toggle(40));
    checkKeys(selection, {40});
    CHECK(selection.toggle(90));
    CHECK(selection.extendTo(10, visible.order()));
    checkKeys(selection, {10});
    CHECK(selection.anchor() == 10);
    CHECK(selection.focus() == 10);
    CHECK_FALSE(selection.selectAll(visible.order()));
    checkKeys(selection, {10});
    selection.setSelection({90, 40});
    checkKeys(selection, {90});
    CHECK(selection.focus() == 90);
    CHECK(selection.clear());
    CHECK_FALSE(selection.clear());
    CHECK_FALSE(selection.anchor().has_value());
    CHECK_FALSE(selection.focus().has_value());
}

TEST_CASE("ItemSelection: Ctrl toggles membership and moves both ends")
{
    ItemSelection selection;

    selection.setSelectionMode(SelectionMode::Multiple);
    CHECK(selection.select(40));
    CHECK(selection.toggle(90));
    checkKeys(selection, {40, 90});
    CHECK(selection.anchor() == 90);
    CHECK(selection.focus() == 90);
    CHECK(selection.toggle(90));
    checkKeys(selection, {40});
    // An unselected focus remains the starting point for Shift.
    CHECK(selection.anchor() == 90);
    CHECK(selection.focus() == 90);
    CHECK_FALSE(selection.select(40));
    CHECK(selection.anchor() == 40);
    CHECK(selection.focus() == 40);
    CHECK(selection.toggle(40));
    checkKeys(selection, {});
    CHECK(selection.focus() == 40);
}

TEST_CASE("ItemSelection: Shift ranges follow visible order and keep the anchor")
{
    ItemSelection selection;
    VisibleOrder visible{{80, 40, 90, 10, 70, 20}};

    selection.setSelectionMode(SelectionMode::Multiple);
    selection.select(90);
    CHECK(selection.extendTo(20, visible.order()));
    checkKeys(selection, {90, 10, 70, 20});
    CHECK(selection.anchor() == 90);
    CHECK(selection.focus() == 20);
    CHECK_FALSE(selection.extendTo(20, visible.order()));
    // Keyboard targets (arrow/page/home/end) use the same operation.
    CHECK(selection.extendTo(10, visible.order()));
    checkKeys(selection, {90, 10});
    CHECK(selection.extendTo(80, visible.order()));
    checkKeys(selection, {80, 40, 90});
    CHECK(selection.anchor() == 90);
    CHECK(selection.focus() == 80);
    CHECK(selection.extendTo(20, visible.order(), true));
    checkKeys(selection, {80, 40, 90, 10, 70, 20});
    CHECK(selection.extendTo(90, visible.order()));
    checkKeys(selection, {90});
}

TEST_CASE("ItemSelection: missing range ends fall back without selecting hidden items")
{
    ItemSelection selection;
    VisibleOrder visible{{40, 90, 10}};

    selection.setSelectionMode(SelectionMode::Multiple);
    selection.setSelection({999, 90});
    CHECK(selection.extendTo(10, visible.order()));
    checkKeys(selection, {90, 10});
    CHECK(selection.anchor() == 90);
    selection.select(999);
    CHECK(selection.extendTo(40, visible.order()));
    checkKeys(selection, {40});
    CHECK(selection.anchor() == 40);
    CHECK_FALSE(selection.extendTo(888, visible.order()));
    CHECK_FALSE(selection.extendTo(90, {}));
    checkKeys(selection, {40});
    CHECK(selection.anchor() == 40);
    CHECK(selection.focus() == 40);
    selection.clear();
    CHECK(selection.extendTo(10, visible.order()));
    checkKeys(selection, {10});
}

TEST_CASE("ItemSelection: setters deduplicate full width ids and Single keeps the focus")
{
    ItemSelection selection;
    const ItemSelection::Key max=std::numeric_limits<ItemSelection::Key>::max();

    selection.setSelectionMode(SelectionMode::Multiple);
    selection.setSelection({0, max, 7, max});
    checkKeys(selection, {0, max, 7});
    CHECK(selection.anchor() == 0);
    CHECK(selection.focus() == max);
    CHECK(selection.contains(max));
    CHECK_FALSE(selection.contains(8));
    selection.setSelectionMode(SelectionMode::Single);
    checkKeys(selection, {max});
    CHECK(selection.anchor() == max);
    CHECK(selection.focus() == max);
    selection.setSelectionMode(SelectionMode::Multiple);
    selection.setSelection({80, 10, 90});
    selection.toggle(90); // Unselected ends: deterministic lowest key.
    selection.setSelectionMode(SelectionMode::Single);
    checkKeys(selection, {10});
    selection.setSelectionMode(SelectionMode::Multiple);
    selection.setSelection({80, 10, 90});
    selection.erase(90); // Selected anchor is preferred to the lowest key.
    selection.setSelectionMode(SelectionMode::Single);
    checkKeys(selection, {80});
    selection.setSelection({});
    checkKeys(selection, {});
    CHECK_FALSE(selection.anchor().has_value());
    CHECK_FALSE(selection.focus().has_value());
}

TEST_CASE("ItemSelection: ids survive reorder filter and edits until explicitly erased")
{
    ItemSelection selection;
    VisibleOrder visible{{80, 40, 90, 10, 70}};

    selection.setSelectionMode(SelectionMode::Multiple);
    selection.select(40);
    selection.extendTo(10, visible.order());
    std::reverse(visible.keys.begin(), visible.keys.end());
    visible.keys.insert(visible.keys.begin(), 1234);
    visible.keys.erase(std::find(visible.keys.begin(), visible.keys.end(), 80));
    checkKeys(selection, {40, 90, 10});
    CHECK(selection.extendTo(70, visible.order()));
    checkKeys(selection, {70, 10, 90, 40});
    visible.keys={40, 70}; // Filtering and scrolling do not clear hidden ids.
    checkKeys(selection, {70, 10, 90, 40});
    CHECK(selection.erase(90));
    CHECK_FALSE(selection.erase(999));
    checkKeys(selection, {70, 10, 40});
    CHECK(selection.anchor() == 40);
    CHECK(selection.focus() == 70);
    CHECK(selection.erase(40));
    CHECK_FALSE(selection.anchor().has_value());
    CHECK(selection.focus() == 70);
    CHECK(selection.erase(70));
    CHECK_FALSE(selection.focus().has_value());
    CHECK(selection.contains(10));
    CHECK(selection.extendTo(40, visible.order()));
    checkKeys(selection, {40});
}

TEST_CASE("ItemSelection: select all replaces keys and preserves visible ends")
{
    ItemSelection selection;
    VisibleOrder visible{{40, 90, 10}};

    selection.setSelectionMode(SelectionMode::Multiple);
    selection.select(90);
    CHECK(selection.selectAll(visible.order()));
    checkKeys(selection, {40, 90, 10});
    CHECK(selection.anchor() == 90);
    CHECK(selection.focus() == 90);
    CHECK_FALSE(selection.selectAll(visible.order()));
    visible.keys={10, 40};
    CHECK(selection.selectAll(visible.order()));
    checkKeys(selection, {10, 40});
    CHECK(selection.anchor() == 10);
    CHECK(selection.focus() == 10);
    CHECK_FALSE(selection.selectAll({}));
    checkKeys(selection, {10, 40});
    visible.keys.clear();
    CHECK(selection.selectAll(visible.order()));
    CHECK_FALSE(selection.selectAll(visible.order()));
    checkKeys(selection, {});
    CHECK_FALSE(selection.focus().has_value());
}

TEST_CASE("ItemSelection: local gestures query only their interval at 1k and 100k")
{
    for(size_t count:{1000u, 100000u})
    {
        CAPTURE(count);
        ItemSelection selection;
        VisibleOrder visible;

        visible.keys.resize(count);
        std::iota(visible.keys.begin(), visible.keys.end(), 100u);
        selection.setSelectionMode(SelectionMode::Multiple);
        selection.select(110);
        selection.toggle(130);
        selection.toggle(130);
        CHECK(visible.keyCalls == 0);
        CHECK(visible.indexCalls == 0);
        CHECK(selection.extendTo(132, visible.order()));
        CHECK(visible.keyCalls == 3);
        CHECK(visible.indexCalls == 2);
        checkKeys(selection, {130, 131, 132});
        visible.keyCalls=visible.indexCalls=0;
        CHECK(selection.selectAll(visible.order()));
        CHECK(selection.getSelection().size() == count);
        CHECK(visible.keyCalls == count);
        CHECK(visible.indexCalls == 2);
        visible.keyCalls=visible.indexCalls=0;
        // A pooled row just queries membership, even after select-all.
        for(ItemSelection::Key key=120; key < 140; ++key)
            CHECK(selection.contains(key));
        CHECK(selection.toggle(125));
        CHECK_FALSE(selection.contains(125));
        CHECK(visible.keyCalls == 0);
        CHECK(visible.indexCalls == 0);
    }
}

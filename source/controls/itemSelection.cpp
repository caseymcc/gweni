/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#include <gweni/controls/itemSelection.h>

#include <algorithm>
#include <utility>

namespace gweni
{
namespace controls
{

void ItemSelection::setSelectionMode(SelectionMode mode)
{
    if(m_mode == mode)
        return;
    m_mode=mode;
    if(mode != SelectionMode::Single || m_keys.empty())
        return;

    const Key key=(m_focus && contains(*m_focus))?*m_focus:
        (m_anchor && contains(*m_anchor))?*m_anchor:
        *std::min_element(m_keys.begin(), m_keys.end());

    select(key);
}

void ItemSelection::setSelection(const std::vector<Key> &keys)
{
    if(keys.empty())
    {
        clear();
        return;
    }
    m_anchor=keys.front();
    m_focus=(m_mode == SelectionMode::Single)?keys.front():keys.back();
    if(m_mode == SelectionMode::Single)
        replace({keys.front()});
    else
        replace(Keys(keys.begin(), keys.end()));
}

bool ItemSelection::replace(Keys keys)
{
    if(m_keys == keys)
        return false;
    m_keys=std::move(keys);
    return true;
}

bool ItemSelection::clear()
{
    m_anchor.reset();
    m_focus.reset();
    const bool changed=!m_keys.empty();

    m_keys.clear();
    return changed;
}

bool ItemSelection::erase(Key key)
{
    if(m_anchor == key)
        m_anchor.reset();
    if(m_focus == key)
        m_focus.reset();
    return m_keys.erase(key) != 0;
}

bool ItemSelection::select(Key key)
{
    m_anchor=key;
    m_focus=key;
    if(m_keys.size() == 1 && contains(key))
        return false;
    m_keys.clear();
    m_keys.insert(key);
    return true;
}

bool ItemSelection::toggle(Key key)
{
    if(m_mode == SelectionMode::Single)
        return select(key);
    m_anchor=key;
    m_focus=key;
    if(!m_keys.erase(key))
        m_keys.insert(key);
    return true;
}

bool ItemSelection::extendTo(Key key, const Order &order, bool additive)
{
    if(!order.key || !order.indexOf)
        return false;
    const size_t target=order.indexOf(key);

    if(target >= order.count)
        return false;
    if(m_mode == SelectionMode::Single)
        return select(key);

    size_t start=m_anchor?order.indexOf(*m_anchor):NoIndex;

    if(start >= order.count)
    {
        start=m_focus?order.indexOf(*m_focus):NoIndex;
        if(start >= order.count)
            start=target;
        m_anchor=order.key(start);
    }
    m_focus=key;

    Keys keys=additive?m_keys:Keys{};
    const size_t end=std::max(start, target);

    for(size_t i=std::min(start, target); i <= end; ++i)
        keys.insert(order.key(i));
    return replace(std::move(keys));
}

bool ItemSelection::selectAll(const Order &order)
{
    if(m_mode == SelectionMode::Single || !order.key || !order.indexOf)
        return false;
    if(order.count == 0)
        return clear();

    Keys keys;

    keys.reserve(order.count);
    for(size_t i=0; i < order.count; ++i)
        keys.insert(order.key(i));
    if(!m_anchor || order.indexOf(*m_anchor) >= order.count)
        m_anchor=order.key(0);
    if(!m_focus || order.indexOf(*m_focus) >= order.count)
        m_focus=order.key(0);
    return replace(std::move(keys));
}

}//namespace controls
}//namespace gweni

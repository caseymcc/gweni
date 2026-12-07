/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  See license in gweni.h
 */


#include <gweni/controls/filteredList.h>

#include <algorithm>
#include <cstdint>

namespace gweni
{
namespace controls
{

FilteredList::FilteredList():
    m_matcher(substringMatcher())
{
}

String FilteredList::lowerAscii(const String &text)
{
    String lower=text;

    for(char &c : lower)
    {
        if((c >= 'A') && (c <= 'Z'))
            c=static_cast<char>(c-'A'+'a');
    }
    return lower;
}

FilteredList::Matcher FilteredList::substringMatcher()
{
    return [](const FilteredList &list, std::vector<size_t> &matches)
        {
            const String &query=list.lowerQuery();

            for(size_t i=0; i < list.textCount(); ++i)
            {
                if(query.empty() || (list.lowerText(i).find(query) != String::npos))
                    matches.push_back(i);
            }
        };
}

void FilteredList::setMatcher(Matcher matcher)
{
    m_matcher=matcher?std::move(matcher):substringMatcher();
}

void FilteredList::addText(const String &text, size_t category)
{
    if((category != NoCategory) && (category >= MaxCategories))
        category=NoCategory;

    m_lowerTexts.push_back(lowerAscii(text));
    m_categories.push_back(category);

    if(category != NoCategory)
        m_categoryCount=std::max(m_categoryCount, category+1);
}

void FilteredList::clearTexts()
{
    m_lowerTexts.clear();
    m_categories.clear();
    m_categoryCount=0;
    m_grouped.clear();
}

void FilteredList::setQuery(const String &query)
{
    m_query=query;
    m_lowerQuery=lowerAscii(query);
}

void FilteredList::clearQuery()
{
    m_query.clear();
    m_lowerQuery.clear();
}

void FilteredList::match()
{
    m_matches.clear();
    m_matcher(*this, m_matches);
    group();
}

// A counting sort of the matches by category, stable, O(matches+categories).
// Slot 0 is the matches in no category, slot c+1 category c's.
void FilteredList::group()
{
    m_grouped.clear();

    if(m_categoryCount == 0)
        return;

    m_groupStart.assign(m_categoryCount+1, 0);

    for(size_t option : m_matches)
    {
        const size_t category=m_categories[option];

        ++m_groupStart[(category == NoCategory)?0:category+1];
    }

    size_t headers=0;

    for(size_t slot=1; slot <= m_categoryCount; ++slot)
        headers+=(m_groupStart[slot] > 0)?1:0;

    m_grouped.resize(m_matches.size()+headers);

    // each slot's count becomes where its first match goes, a category's
    // header in the row before it
    size_t at=0;

    for(size_t slot=0; slot <= m_categoryCount; ++slot)
    {
        const size_t count=m_groupStart[slot];

        if((slot > 0) && (count > 0))
            m_grouped[at++]=headerKey(slot-1);

        m_groupStart[slot]=at;
        at+=count;
    }

    for(size_t option : m_matches)
    {
        const size_t category=m_categories[option];

        m_grouped[m_groupStart[(category == NoCategory)?0:category+1]++]=option;
    }
}

void FilteredList::clearMatches()
{
    m_matches.clear();
    m_grouped.clear();
    clearTrailingRow();
}

void FilteredList::setTrailingRow(size_t key, bool highlightable, bool alwaysRebind)
{
    m_trailing=true;
    m_trailingKey=key;
    m_trailingHighlightable=highlightable;
    m_trailingRebind=alwaysRebind;
}

void FilteredList::clearTrailingRow()
{
    m_trailing=false;
    m_trailingKey=NoItem;
    m_trailingHighlightable=false;
    m_trailingRebind=false;
}

size_t FilteredList::rowKey(size_t position) const
{
    const std::vector<size_t> &keys=shownKeys();

    if(position < keys.size())
        return keys[position];

    return m_trailingKey;
}

void FilteredList::rowKeys(std::vector<size_t> &keys) const
{
    keys.resize(shownRowCount());

    for(size_t i=0; i < keys.size(); ++i)
        keys[i]=rowKey(i);
}

size_t FilteredList::positionOf(size_t option) const
{
    const std::vector<size_t> &keys=shownKeys();

    for(size_t i=0; i < keys.size(); ++i)
    {
        if(keys[i] == option)
            return i;
    }
    return NoItem;
}

bool FilteredList::isHighlightable(size_t position) const
{
    const std::vector<size_t> &keys=shownKeys();

    if(position < keys.size())
        return !isHeaderKey(keys[position]) && !(m_skip && m_skip(keys[position]));

    return (position == keys.size()) && isTrailingHighlightable() && !(m_skip && m_skip(m_trailingKey));
}

void FilteredList::setSkip(Skip skip)
{
    m_skip=std::move(skip);
}

// A header is always followed by a match, so with no skip this looks at two
// rows at most; skipped rows are passed one by one.
size_t FilteredList::firstHighlightable(size_t position) const
{
    for(const size_t count=shownRowCount(); position < count; ++position)
    {
        if(isHighlightable(position))
            return position;
    }
    return NoItem;
}

void FilteredList::setRows(VirtualList *rows, RowHighlighter highlighter)
{
    m_rows=rows;
    m_highlighter=std::move(highlighter);
}

// The rows still showing what they showed keep their binding; only their
// highlight can have moved.
void FilteredList::rebindChanged(const std::vector<size_t> &previous)
{
    if(!m_rows)
        return;

    const size_t count=shownRowCount();
    const size_t keys=shownKeys().size();

    m_rows->setItemCount(count);

    for(Base *control : m_rows->getRows())
    {
        const size_t item=m_rows->itemForRow(control);

        if((item == NoItem) || (item >= count))
            continue;

        const size_t before=(item < previous.size())?previous[item]:NoItem;
        const size_t now=rowKey(item);

        if((before != now) || (m_trailingRebind && (item >= keys)))
            m_rows->refreshItem(item);
        else if(m_highlighter)
            m_highlighter(control, item == m_highlightPos);
    }
}

void FilteredList::setHighlightState(size_t position)
{
    const std::vector<size_t> &keys=shownKeys();

    m_highlightPos=position;
    m_highlight=((position < keys.size()) && !isHeaderKey(keys[position]))?static_cast<int>(keys[position]):NoOption;
}

void FilteredList::highlight(size_t position, bool scroll)
{
    if(!isHighlightable(position))
        position=NoItem;

    if(position == m_highlightPos)
        return;

    if(m_rows && m_highlighter && (m_highlightPos != NoItem))
    {
        if(Base *row=m_rows->rowForItem(m_highlightPos))
            m_highlighter(row, false);
    }

    setHighlightState(position);

    if(!m_rows || (position == NoItem))
        return;

    if(m_highlighter)
    {
        if(Base *row=m_rows->rowForItem(position))
            m_highlighter(row, true);
    }

    if(scroll)
    {
        // a category's first match: its header comes into view with it
        const size_t top=((position > 0) && isHeaderKey(rowKey(position-1)))?position-1:position;

        if(top != position)
            m_rows->scrollToItem(top);
        m_rows->scrollToItem(position);
    }
}

// Each step one row that takes the highlight, the headers between passed
// over (a header is never last and never next to another, so a step looks
// at two rows).
void FilteredList::step(int step)
{
    const int64_t count=static_cast<int64_t>(shownRowCount());

    if((count == 0) || (highlightableCount() == 0) || (step == 0))
        return;

    const int direction=(step > 0)?1:-1;
    int64_t position;
    int steps=(step > 0)?step:-step;

    if(m_highlightPos == NoItem)
    {
        position=(step > 0)?-1:count;
        steps=1;
    }
    else
        position=static_cast<int64_t>(m_highlightPos);

    // every row skipped: nothing to move to
    for(int64_t tried=0; steps > 0; ++tried)
    {
        if(tried > count)
            return;

        position=((position+direction)%count+count)%count;

        if(isHighlightable(static_cast<size_t>(position)))
        {
            --steps;
            tried=0;
        }
    }
    highlight(static_cast<size_t>(position), true);
}

void FilteredList::page(int pages, size_t pageRows)
{
    const int64_t count=static_cast<int64_t>(shownRowCount());

    if((count == 0) || (highlightableCount() == 0) || (pages == 0))
        return;

    int64_t position;

    if(m_highlightPos == NoItem)
        position=(pages > 0)?0:count-1;
    else
        position=static_cast<int64_t>(m_highlightPos)+static_cast<int64_t>(pages)*static_cast<int64_t>(std::max<size_t>(pageRows, 1));

    position=std::max<int64_t>(0, std::min<int64_t>(position, count-1));

    // onto a row that takes it: on in the move's direction, else back
    const int direction=(pages > 0)?1:-1;

    for(int64_t p=position; (p >= 0) && (p < count); p+=direction)
    {
        if(isHighlightable(static_cast<size_t>(p)))
            return highlight(static_cast<size_t>(p), true);
    }
    for(int64_t p=position; (p >= 0) && (p < count); p-=direction)
    {
        if(isHighlightable(static_cast<size_t>(p)))
            return highlight(static_cast<size_t>(p), true);
    }
}

void FilteredList::rowHovered(const Base *row)
{
    if(!m_rows)
        return;

    const size_t item=m_rows->itemForRow(row);

    if(isHighlightable(item))
        highlight(item, false);
}

}//namespace controls
}//namespace gweni

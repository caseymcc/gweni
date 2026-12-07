/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_controls_filteredlist_h_
#define _gweni_controls_filteredlist_h_

#include <gweni/controls/virtualList.h>

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{

//! The list part a SearchComboBox and a CommandPalette share: not a control,
//! but the data and the bookkeeping behind a VirtualList of pooled rows that
//! shows the options a query matches.
//!
//! - The options as the matcher sees them: one lower-cased text each
//!   (lowerAscii(), so a match is case-insensitive over ASCII letters and
//!   compares every other byte, a UTF-8 sequence's included, as it is). The
//!   owner keeps what else an option is (a label and a name, a command).
//! - The query, kept as typed and lower-cased.
//! - The matches: indices into the options, in the order the list shows them,
//!   which the matcher (setMatcher(); substringMatcher() by default) fills
//!   from the texts and the lower-cased query on match().
//! - Optional categories (one level): an option added with a category
//!   index shows under that category's header row. With any category, the
//!   rows are the matches grouped: those with no category first, then each
//!   category in index order, its header row first, the matches under it in
//!   the matcher's order; a category with no match beneath it shows no
//!   header. A header row is a key of its own (headerKey()), takes no
//!   highlight, and the keys and the mouse pass over it. With none, the rows
//!   are the matches as the matcher gave them (a CommandPalette's).
//! - An optional trailing row after the matches that is no option (a
//!   SearchComboBox's Add row or "No matches" row), with a key of the owner's
//!   and whether it takes the highlight.
//! - The highlight: a position among the rows (NoItem for none) and the
//!   option it shows, moved by the keys (step(), page()) and the mouse, each
//!   move redrawing only the two rows it leaves and reaches through the
//!   owner's row highlighter, and scrolled into view when asked.
//! - rebindChanged(): after the matches changed, the list told the new row
//!   count and only the pooled rows that now show another key bound again
//!   (the binder is the owner's), the others only told their highlight.
class GWENI_EXPORT FilteredList
{
public:
    static constexpr size_t NoItem=VirtualList::NoItem;
    //! No option highlighted.
    static constexpr int NoOption=-1;
    //! An option in no category.
    static constexpr size_t NoCategory=NoItem;
    //! The most categories; a header's key is HeaderKeyBase plus its
    //! category, so it is no option index and none of an owner's own keys
    //! near NoItem.
    static constexpr size_t MaxCategories=size_t(1) << 16;
    static constexpr size_t HeaderKeyBase=(~size_t(0) >> 1)+1;
    static constexpr size_t headerKey(size_t category) { return HeaderKeyBase+category; }
    static constexpr bool isHeaderKey(size_t key) { return (key >= HeaderKeyBase) && (key-HeaderKeyBase < MaxCategories); }
    static constexpr size_t headerCategory(size_t key) { return key-HeaderKeyBase; }

    //! Fills \p matches with the options the list's lower-cased query
    //! matches, in the order they are shown (an empty query: what the owner
    //! lists then).
    using Matcher=std::function<void(const FilteredList &list, std::vector<size_t> &matches)>;
    //! Shows \p row highlighted or not (a change redraws it).
    using RowHighlighter=std::function<void(Base *row, bool highlighted)>;
    //! Whether the row showing \p key (an option's index or the trailing
    //! row's key) takes no highlight now (a SearchComboBox's unpicked rows
    //! at its selection limit).
    using Skip=std::function<bool(size_t key)>;

    FilteredList();

    //! ASCII letters lower-cased, every other byte (a UTF-8 sequence's
    //! included) kept: a substring of the lower-cased text is a substring of
    //! the text.
    static String lowerAscii(const String &text);
    //! Every option whose lower-cased text contains the lower-cased query, in
    //! option order; every option for an empty query.
    static Matcher substringMatcher();

    void setMatcher(Matcher matcher);
    //! The rows besides the headers that take no highlight: the keys and the
    //! mouse pass over them as over a header (none by default; the owner
    //! sets the highlight again when its answer changes).
    void setSkip(Skip skip);

    //! The options' texts, lower-cased as they are added, each in
    //! \p category (below MaxCategories) or NoCategory.
    void addText(const String &text, size_t category=NoCategory);
    void clearTexts();
    size_t textCount() const { return m_lowerTexts.size(); }
    const String &lowerText(size_t option) const { return m_lowerTexts[option]; }
    const std::vector<String> &lowerTexts() const { return m_lowerTexts; }
    //! Option \p option's category, or NoCategory.
    size_t category(size_t option) const { return m_categories[option]; }
    //! Whether any option has a category: the rows are then grouped.
    bool hasCategories() const { return m_categoryCount > 0; }

    //! The query (and its lower-cased form); match() matches it.
    void setQuery(const String &query);
    void clearQuery();
    const String &query() const { return m_query; }
    const String &lowerQuery() const { return m_lowerQuery; }

    //! The matches for the query, through the matcher. The highlight is the
    //! caller's to set again (the positions are now others).
    void match();
    //! No matches and no trailing row (nothing shown).
    void clearMatches();
    const std::vector<size_t> &matches() const { return m_matches; }
    //! The rows before the trailing row, each an option's index or a
    //! header's key: the matches, grouped under their headers when there
    //! are categories.
    const std::vector<size_t> &shownKeys() const { return m_categoryCount?m_grouped:m_matches; }

    //! A row after the matches showing \p key (no option index), taking the
    //! highlight with \p highlightable, bound again by rebindChanged() even
    //! when its key stays with \p alwaysRebind (a row naming the query).
    void setTrailingRow(size_t key, bool highlightable, bool alwaysRebind);
    void clearTrailingRow();
    bool hasTrailingRow() const { return m_trailing; }
    bool isTrailingHighlightable() const { return m_trailing && m_trailingHighlightable; }

    //! The rows shown: the matches, their headers and the trailing row.
    size_t shownRowCount() const { return shownKeys().size()+(m_trailing?1:0); }
    //! How many rows take the highlight: the matches, and the trailing row
    //! when highlightable (a header takes none).
    size_t highlightableCount() const { return m_matches.size()+(isTrailingHighlightable()?1:0); }
    //! Whether the row at \p position takes the highlight: a match, or the
    //! trailing row when highlightable.
    bool isHighlightable(size_t position) const;
    //! The first row at or after \p position that takes the highlight, or
    //! NoItem.
    size_t firstHighlightable(size_t position=0) const;
    //! What the row at \p position shows: an option's index, a header's key,
    //! or the trailing row's key.
    size_t rowKey(size_t position) const;
    void rowKeys(std::vector<size_t> &keys) const;
    //! The position of option \p option among the matches, or NoItem;
    //! O(matches).
    size_t positionOf(size_t option) const;

    //! The VirtualList the rows are pooled in (null while there is none) and
    //! how a row shows the highlight.
    void setRows(VirtualList *rows, RowHighlighter highlighter);
    VirtualList *rows() const { return m_rows; }

    //! The list told the shown row count; the pooled rows whose key differs
    //! from \p previous (each position's rowKey() before the matches
    //! changed) bound again, and the trailing row with alwaysRebind; every
    //! other row only its highlight.
    void rebindChanged(const std::vector<size_t> &previous);

    //! The highlighted row's position (NoItem for none) and the option it
    //! shows (NoOption for none or the trailing row).
    size_t highlightPosition() const { return m_highlightPos; }
    int highlightedOption() const { return m_highlight; }
    //! The highlight set to \p position with no row told (the rows are about
    //! to be bound again).
    void setHighlightState(size_t position);
    //! Highlights the row at \p position (NoItem, or one that takes no
    //! highlight, a header's: none), the row it leaves and the one it reaches told,
    //! scrolling it into view with \p scroll.
    void highlight(size_t position, bool scroll);
    //! Moves the highlight by \p step rows that take it (headers passed
    //! over), wrapping; with none, the first such row for a step down and
    //! the last for one up.
    void step(int step);
    //! Moves the highlight by \p pages pages of \p pageRows rows, held at the
    //! first and last rows that take it (no wrap), a header passed over in
    //! the move's direction (or back, at the end); with none, the first or
    //! last such row.
    void page(int pages, size_t pageRows);
    //! The pooled row at \p row was moved over: its row highlighted, not
    //! scrolled to (it is on screen).
    void rowHovered(const Base *row);

    //! Counts one bind of a row by the owner's binder.
    void countBind() { ++m_binds; }
    size_t bindCount() const { return m_binds; }

private:
    //! m_grouped from the matches, with categories.
    void group();

    Matcher m_matcher;
    Skip m_skip;
    std::vector<String> m_lowerTexts;
    String m_query;
    String m_lowerQuery;
    std::vector<size_t> m_matches;
    //! Each option's category; how many categories there are (one past the
    //! highest given).
    std::vector<size_t> m_categories;
    size_t m_categoryCount=0;
    //! With categories, the shown rows: the matches grouped under their
    //! headers; and the per-category counts grouping them (kept, so a
    //! keystroke allocates nothing once they have grown).
    std::vector<size_t> m_grouped;
    std::vector<size_t> m_groupStart;

    bool m_trailing=false;
    bool m_trailingHighlightable=false;
    bool m_trailingRebind=false;
    size_t m_trailingKey=NoItem;

    VirtualList *m_rows=nullptr;
    RowHighlighter m_highlighter;

    int m_highlight=NoOption;
    size_t m_highlightPos=NoItem;
    size_t m_binds=0;
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_filteredlist_h_

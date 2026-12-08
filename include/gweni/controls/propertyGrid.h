/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_propertygrid_h_
#define _gweni_controls_propertygrid_h_

#include <gweni/controls/collapsiblePanel.h>
#include <gweni/controls/properties.h>
#include <gweni/controls/propertyEditors.h>
#include <gweni/controls/scrollControl.h>

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{
class PropertyGrid;
class Switch;
class TextBox;

namespace internal
{
//! A PropertyGrid's rows' container and the split owner of every row under
//! it, the grid's groups' included: a Properties that tells the grid of each
//! row added under it.
class GWENI_EXPORT PropertyGridBody: public Properties
{
public:
    GWENI_CONTROL(PropertyGridBody, Properties);

public:
    GWENI_DRAWS_NOTHING

    void setGrid(PropertyGrid *grid) { m_grid=grid; }
    PropertyGrid *getGrid() const { return m_grid; }

    void onRowAdded(PropertyRow *row) override;

private:
    PropertyGrid *m_grid=nullptr;
};
//! A PropertyGrid's scroll: its permanent vertical bar counts in its
//! preferred width, so a grid at its preferred width gives its rows theirs.
class GWENI_EXPORT PropertyGridScroll: public ScrollControl
{
public:
    GWENI_CONTROL(PropertyGridScroll, ScrollControl);

public:
    GWENI_DRAWS_NOTHING

    void calculateSize(skin::Base *skin, Dim dim) override;
};
}//namespace internal

//! A headed, folding group of a PropertyGrid's rows: a CollapsiblePanel
//! (its title, description, header actions, expansion and onExpandedChanged
//! are the panel's) whose content holds its rows and the groups nested in
//! it, indented by the content's padding. Every row in it shares the grid's
//! one split, so its values line up with the rows outside it.
//!
//! setRowBuilder() makes its rows on its first expand (the content is a
//! LazyPage): the builder gets the group and adds rows and groups to it.
//! addRow() and addGroup() make them at once, built or not.
//!
//! An enable switch (setEnableSwitch(true)) in the header's action row:
//! off, every row under the group (nested groups' rows included) is disabled
//! (PropertyRow::setDisabledByGroup()), and the switches of the groups
//! nested in it with them. setGroupEnabled() fires nothing; the user's
//! toggle of the switch fires onEnabledChanged once.
class GWENI_EXPORT PropertyGroup: public CollapsiblePanel
{
public:
    GWENI_CONTROL(PropertyGroup, CollapsiblePanel);

public:
    GWENI_DRAWS_NOTHING

    //! A row in this group for \p type (createPropertyEditor()), null for a
    //! type with no factory.
    PropertyRow *addRow(const String &label, const String &type,
        const PropertyEditorHints &hints=PropertyEditorHints());
    //! A row with \p editor (any value editor) as its value.
    PropertyRow *addRow(const String &label, Base *editor);
    //! A group nested in this one.
    PropertyGroup *addGroup(const String &title);

    //! The rows made on the group's first expand (CollapsiblePanel's
    //! setBuilder(), its LazyPage options).
    using RowBuilder=std::function<void(PropertyGroup *group)>;
    void setRowBuilder(RowBuilder builder, LazyPage::Options options=LazyPage::Options());

    //! The enable switch, in the header's action row (made on the first
    //! true, hidden by false).
    void setEnableSwitch(bool shown);
    bool hasEnableSwitch() const;
    Switch *getEnableSwitch() const { return m_switch; }
    //! On, the group's rows are enabled; off, disabled with the nested
    //! groups' switches. Fires nothing, the same state marks nothing.
    void setGroupEnabled(bool enabled);
    bool isGroupEnabled() const { return m_enabled; }
    //! Whether this group and every group above it are enabled.
    bool isEnabledInGroups();

    //! The rows directly in this group, in order.
    std::vector<PropertyRow *> getRows() const;
    //! The groups directly in this group, in order.
    std::vector<PropertyGroup *> getGroups() const;
    //! The row labelled \p label directly in this group, or null.
    PropertyRow *findRow(const String &label) const;

    //! The grid the group is in, or null.
    PropertyGrid *getGrid();

    //! The labels the row builder will make, for the grid's search: while
    //! the group is not built, a query that neither its path nor its path
    //! with one of them holds leaves it unbuilt (and hidden). Without them a
    //! search builds the group to search its rows.
    void setSearchLabels(std::vector<String> labels);
    const std::vector<String> &getSearchLabels() const { return m_searchLabels; }
    bool hasSearchLabels() const { return m_hasSearchLabels; }

    //! Collapsed, its rows still count in its width (measured as if it were
    //! expanded; only the height leaves them out), so a grid at its preferred
    //! width keeps it as a group folds, as a TreeNode does.
    void calculateSize(skin::Base *skin, Dim dim) override;

    //! Fired once per toggle of the enable switch by the user, after the
    //! rows took the new state; info.integer is 1 for on.
    event::Caller onEnabledChanged;

protected:
    void onSwitchToggled(event::Info info);
    //! Every row and nested group under the group given the enabled state
    //! the groups above it say.
    void applyEnabled();
    PropertyRow *adopt(PropertyRow *row);

private:
    Switch *m_switch=nullptr;
    std::vector<String> m_searchLabels;
    bool m_hasSearchLabels=false;
    bool m_enabled=true;
    bool m_settingSwitch=false;
};

//! An inspector's typed property grid (Unity's Inspector, Qt's
//! QtTreePropertyBrowser): rows of any value editor (PropertyRow, made from
//! a type name through the editor registry, propertyEditors.h), in groups
//! (PropertyGroup) that fold, nest and build their rows lazily, every row
//! under one draggable label/value split (setSplitWidth()), scrolling
//! vertically. Each row is a real control: a grid of hundreds of rows is
//! hundreds of controls, the groups not yet expanded holding none.
//!
//! The rows' editors are reached only through their ValueEditor, so the
//! grid knows nothing of particular editors. The user's edits of every row
//! arrive through onEdit, with the row; the grid's setters, and the rows'
//! (PropertyRow::setValueText()), fire nothing on it.
//!
//! Search: the field above the rows (getSearchField(), setSearchVisible())
//! filters them as it is typed into (setFilter() does it from the app): a row
//! shows while its path, its groups' titles and its label joined by " / "
//! ("Transform / Pivot / Offset"), holds the query, ASCII letters folded; a
//! group shows while a row under it shows or its own path holds the query,
//! and every group shown is forced open. A lazy group not built yet is built
//! to be searched, unless its search labels (PropertyGroup::setSearchLabels())
//! say none of its rows could match. Clearing the query gives every group back the expansion it had
//! when the filter began and shows what the filter hid; a row or group the
//! app hid stays hidden whatever the query. A keystroke hides and shows rows
//! and groups, one layout pass.
class GWENI_EXPORT PropertyGrid: public Base
{
public:
    GWENI_CONTROL(PropertyGrid, Base);

public:
    // the textured PropertyGrid renderer paints its panel (a tree's look)

    //! A group at the top level (\p parent null) or nested in \p parent.
    PropertyGroup *addGroup(const String &title, PropertyGroup *parent=nullptr);
    //! A row for \p type at the top level (\p group null) or in \p group;
    //! null for a type with no factory.
    PropertyRow *addRow(PropertyGroup *group, const String &label, const String &type,
        const PropertyEditorHints &hints=PropertyEditorHints());
    //! A row with \p editor (any value editor) as its value.
    PropertyRow *addRow(PropertyGroup *group, const String &label, Base *editor);

    //! The split between the labels and the values, for every row.
    void setSplitWidth(int width);
    int getSplitWidth() const;

    //! The top-level rows' and groups' container (the split owner).
    internal::PropertyGridBody *getBody() const { return m_body; }
    ScrollControl *getScroll() const { return m_scroll; }
    //! The top-level groups, in order.
    std::vector<PropertyGroup *> getGroups() const;
    //! Every row in the grid that has been made, in order (a group's after
    //! the rows before it, nested groups' in place).
    std::vector<PropertyRow *> getRows() const;

    //! Called by the body for each row made under it: the row's edits are
    //! the grid's.
    void rowAdded(PropertyRow *row);

    //! The search: rows and groups not matching \p query hidden (see above);
    //! empty clears it. Fires nothing, and sets the field's text.
    void setFilter(const String &query);
    const String &getFilter() const { return m_filter; }
    void clearFilter() { setFilter(String()); }
    bool isFiltering() const { return !m_filter.empty(); }
    //! The rows the filter shows (every row while not filtering).
    size_t getFilterMatchCount() const { return m_filterMatches; }
    TextBox *getSearchField() const { return m_search; }
    //! The search field shown (the default) or hidden.
    void setSearchVisible(bool visible);
    //! Whether \p text holds \p query, ASCII letters folded.
    static bool filterMatches(const String &text, const String &query);

    //! The user's edits of every row: the phase (EditPhase) in info.integer,
    //! the row in info.control, its valueText() in info.string.
    event::Caller onEdit;

protected:
    void onRowEdit(event::Info info);
    void onSearchChanged(event::Info info);
    //! The filter applied to every row and group under \p container: whether
    //! any shows. \p path is the titles above it, joined.
    bool applyFilter(Base *container, const String &path);
    //! Shows \p control (hidden by the filter) or hides it, recording it.
    void filterShow(Base *control, bool shown);

private:
    TextBox *m_search=nullptr;
    String m_filter;
    String m_foldedFilter;
    size_t m_filterMatches=0;
    //! The groups' expansion when the filter began, by control id.
    std::vector<std::pair<size_t, bool>> m_savedExpansion;
    //! The rows and groups the filter hid, by control id.
    std::vector<size_t> m_filterHidden;
    ScrollControl *m_scroll=nullptr;
    internal::PropertyGridBody *m_body=nullptr;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_propertygrid_h_

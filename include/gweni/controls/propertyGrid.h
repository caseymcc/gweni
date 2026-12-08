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

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{
class PropertyGrid;
class ScrollControl;
class Switch;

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
class GWENI_EXPORT PropertyGrid: public Base
{
public:
    GWENI_CONTROL(PropertyGrid, Base);

public:
    GWENI_DRAWS_NOTHING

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

    //! The user's edits of every row: the phase (EditPhase) in info.integer,
    //! the row in info.control, its valueText() in info.string.
    event::Caller onEdit;

protected:
    void onRowEdit(event::Info info);

private:
    ScrollControl *m_scroll=nullptr;
    internal::PropertyGridBody *m_body=nullptr;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_propertygrid_h_

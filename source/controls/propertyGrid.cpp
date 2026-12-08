/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/propertyGrid.h>

#include <gweni/controls/scrollControl.h>
#include <gweni/controls/switch.h>

namespace gweni
{
namespace controls
{
namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(PropertyGridBody)
{
}

void PropertyGridBody::onRowAdded(PropertyRow *row)
{
    if(m_grid)
        m_grid->rowAdded(row);
}

}//namespace internal

GWENI_CONTROL_CONSTRUCTOR(PropertyGroup)
{
}

PropertyRow *PropertyGroup::addRow(const String &label, const String &type, const PropertyEditorHints &hints)
{
    Base *editor=createPropertyEditor(getContent(), type, hints);

    if(!editor)
        return nullptr;

    PropertyRow *row=getContent()->newChild<PropertyRow>();

    row->setDock(DockPosition::Top);
    row->getLabel()->setText(label);
    row->setType(type);
    row->setEditor(editor);
    return adopt(row);
}

PropertyRow *PropertyGroup::addRow(const String &label, Base *editor)
{
    if(!editor || !editor->asValueEditor())
        return nullptr;

    PropertyRow *row=getContent()->newChild<PropertyRow>();

    row->setDock(DockPosition::Top);
    row->getLabel()->setText(label);
    row->setEditor(editor);
    return adopt(row);
}

// A row made in a disabled group starts disabled; the split owner (the
// grid's body) hooks its edits.
PropertyRow *PropertyGroup::adopt(PropertyRow *row)
{
    row->setDisabledByGroup(!isEnabledInGroups());
    if(Properties *owner=row->getSplitOwner())
        owner->onRowAdded(row);
    return row;
}

PropertyGroup *PropertyGroup::addGroup(const String &title)
{
    PropertyGroup *group=getContent()->newChild<PropertyGroup>();

    group->setTitle(title);
    if(group->m_switch)
        group->m_switch->setDisabled(!isEnabledInGroups());
    return group;
}

void PropertyGroup::setRowBuilder(RowBuilder builder, LazyPage::Options options)
{
    if(!builder)
    {
        setBuilder(nullptr, options);
        return;
    }
    setBuilder([this, builder](LazyPage *) { builder(this); }, options);
}

void PropertyGroup::setEnableSwitch(bool shown)
{
    if(!m_switch)
    {
        if(!shown)
            return;

        m_switch=getHeader()->actionRow()->newChild<Switch>();
        m_switch->setOn(m_enabled, false);
        m_switch->setToolTipText("Enabled");
        m_switch->onToggled.add(this, &PropertyGroup::onSwitchToggled);
        getHeader()->addActionControl(m_switch);
        // an outer group's switch off disables this one
        for(Base *control=getParent(); control; control=control->getParent())
        {
            if(PropertyGroup *outer=gweni_cast<PropertyGroup>(control))
            {
                m_switch->setDisabled(!outer->isEnabledInGroups());
                break;
            }
        }
        return;
    }
    m_switch->setHidden(!shown);
}

bool PropertyGroup::hasEnableSwitch() const
{
    return m_switch && !m_switch->hidden();
}

bool PropertyGroup::isEnabledInGroups()
{
    for(Base *control=this; control; control=control->getParent())
    {
        if(PropertyGroup *group=gweni_cast<PropertyGroup>(control))
        {
            if(!group->m_enabled)
                return false;
        }
    }
    return true;
}

void PropertyGroup::setGroupEnabled(bool enabled)
{
    if(enabled == m_enabled)
        return;

    m_enabled=enabled;
    if(m_switch && (m_switch->isOn() != enabled))
    {
        m_settingSwitch=true;
        m_switch->setOn(enabled, false);
        m_settingSwitch=false;
    }
    applyEnabled();
}

void PropertyGroup::onSwitchToggled(event::Info)
{
    if(m_settingSwitch || (m_switch->isOn() == m_enabled))
        return;

    m_enabled=m_switch->isOn();
    applyEnabled();

    event::Info info(this);

    info.integer=m_enabled?1:0;
    onEnabledChanged.call(this, info);
}

// Every row under the content, nested groups' included, and the nested
// groups' switches: each takes what the groups above it say.
void PropertyGroup::applyEnabled()
{
    std::vector<Base *> pending(getContent()->getChildren().begin(), getContent()->getChildren().end());

    while(!pending.empty())
    {
        Base *control=pending.back();

        pending.pop_back();
        if(PropertyRow *row=gweni_cast<PropertyRow>(control))
        {
            Base *parent=row->getParent();
            PropertyGroup *group=nullptr;

            for(; parent && !group; parent=parent->getParent())
                group=gweni_cast<PropertyGroup>(parent);
            row->setDisabledByGroup(group && !group->isEnabledInGroups());
            continue;
        }
        if(PropertyGroup *group=gweni_cast<PropertyGroup>(control))
        {
            if(group->m_switch)
            {
                PropertyGroup *outer=nullptr;

                for(Base *parent=group->getParent(); parent && !outer; parent=parent->getParent())
                    outer=gweni_cast<PropertyGroup>(parent);
                group->m_switch->setDisabled(outer && !outer->isEnabledInGroups());
            }
            pending.push_back(group->getContent());
            continue;
        }
        for(Base *child : control->getChildren())
            pending.push_back(child);
    }
}

std::vector<PropertyRow *> PropertyGroup::getRows() const
{
    std::vector<PropertyRow *> rows;

    for(Base *child : getContent()->getChildren())
    {
        if(PropertyRow *row=gweni_cast<PropertyRow>(child))
            rows.push_back(row);
    }
    return rows;
}

std::vector<PropertyGroup *> PropertyGroup::getGroups() const
{
    std::vector<PropertyGroup *> groups;

    for(Base *child : getContent()->getChildren())
    {
        if(PropertyGroup *group=gweni_cast<PropertyGroup>(child))
            groups.push_back(group);
    }
    return groups;
}

PropertyRow *PropertyGroup::findRow(const String &label) const
{
    for(PropertyRow *row : getRows())
    {
        if(row->getLabel()->getText() == label)
            return row;
    }
    return nullptr;
}

PropertyGrid *PropertyGroup::getGrid()
{
    for(Base *control=getParent(); control; control=control->getParent())
    {
        if(auto *body=gweni_cast<internal::PropertyGridBody>(control))
            return body->getGrid();
    }
    return nullptr;
}

// The body scrolls vertically behind a permanent bar, so its width (and the
// rows') does not depend on how many rows show.
GWENI_CONTROL_CONSTRUCTOR(PropertyGrid)
{
    m_scroll=newChild<ScrollControl>();
    m_scroll->setDock(DockPosition::Center);
    m_scroll->setScroll(false, true);
    m_scroll->setAutoHideBars(false);
    m_body=m_scroll->newChild<internal::PropertyGridBody>();
    m_body->setDock(DockPosition::Top);
    m_body->setGrid(this);
}

PropertyGroup *PropertyGrid::addGroup(const String &title, PropertyGroup *parent)
{
    if(parent)
        return parent->addGroup(title);

    PropertyGroup *group=m_body->newChild<PropertyGroup>();

    group->setTitle(title);
    return group;
}

PropertyRow *PropertyGrid::addRow(PropertyGroup *group, const String &label, const String &type,
    const PropertyEditorHints &hints)
{
    if(group)
        return group->addRow(label, type, hints);
    return m_body->addEditor(label, type, hints);
}

PropertyRow *PropertyGrid::addRow(PropertyGroup *group, const String &label, Base *editor)
{
    if(group)
        return group->addRow(label, editor);
    if(!editor || !editor->asValueEditor())
        return nullptr;
    return m_body->add(label, editor);
}

void PropertyGrid::setSplitWidth(int width)
{
    m_body->setSplitWidth(width);
}

int PropertyGrid::getSplitWidth() const
{
    return m_body->getRequestedSplitWidth();
}

std::vector<PropertyGroup *> PropertyGrid::getGroups() const
{
    std::vector<PropertyGroup *> groups;

    for(Base *child : m_body->getChildren())
    {
        if(PropertyGroup *group=gweni_cast<PropertyGroup>(child))
            groups.push_back(group);
    }
    return groups;
}

// Preorder: each group's content in place.
std::vector<PropertyRow *> PropertyGrid::getRows() const
{
    std::vector<PropertyRow *> rows;
    std::function<void(Base *)> walk=[&](Base *container) {
        for(Base *child : container->getChildren())
        {
            if(PropertyRow *row=gweni_cast<PropertyRow>(child))
                rows.push_back(row);
            else if(PropertyGroup *group=gweni_cast<PropertyGroup>(child))
                walk(group->getContent());
        }
    };

    walk(m_body);
    return rows;
}

void PropertyGrid::rowAdded(PropertyRow *row)
{
    row->onEdit.add(this, &PropertyGrid::onRowEdit);
}

void PropertyGrid::onRowEdit(event::Info info)
{
    event::Info edit(info.control);

    edit.integer=info.integer;
    edit.string=info.string;
    onEdit.call(this, edit);
}

}//namespace controls
}//namespace gweni

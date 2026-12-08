/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/propertyGrid.h>

#include <gweni/controls/scrollControl.h>
#include <gweni/controls/switch.h>
#include <gweni/controls/textBox.h>

#include <algorithm>

namespace gweni
{
namespace controls
{
namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(PropertyGridBody)
{
}

GWENI_CONTROL_CONSTRUCTOR(PropertyGridScroll)
{
}

void PropertyGridScroll::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if((dim == Dim::X) && m_canScrollVertical && !m_autoHideBars && !sizedByRequest(Dim::X))
    {
        const Margin &margin=m_verticalScrollBar->getMargin();

        m_preferredSize.width=preferredFromContent(m_preferredSize.width+m_barSize.width
            +margin.left+margin.right, Dim::X);
    }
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

void PropertyGroup::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    controls::Base *content=getContent();

    if((dim == Dim::X) && content->hidden() && (content->numChildren() != 0))
    {
        content->doCalculateSize(skin, dim);

        const Padding &padding=getPadding();

        m_preferredSize.width=std::max(m_preferredSize.width, preferredFromContent(
            content->getPreferredSize().width+padding.left+padding.right, Dim::X));
    }
}

void PropertyGroup::setSearchLabels(std::vector<String> labels)
{
    m_searchLabels=std::move(labels);
    m_hasSearchLabels=true;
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
    m_search=newChild<TextBox>();
    m_search->setDock(DockPosition::Top);
    m_search->setMargin(Margin(0, 0, 0, 4));
    m_search->setPlaceholder("Search");
    // across the grid, not a TextBox's requested width
    m_search->setSizeFlags({SizeFlag::Expand, m_search->getSizeFlags().vertical});
    m_search->onTextChangedCaller.add(this, &PropertyGrid::onSearchChanged);
    m_scroll=newChild<internal::PropertyGridScroll>();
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
            else if(gweni_cast<Properties>(child))
                walk(child);
        }
    };

    walk(m_body);
    return rows;
}

void PropertyGrid::setSearchVisible(bool visible)
{
    m_search->setHidden(!visible);
}

namespace
{
String foldCase(const String &text)
{
    String folded(text);

    for(char &c : folded)
    {
        if((c >= 'A') && (c <= 'Z'))
            c=static_cast<char>(c-'A'+'a');
    }
    return folded;
}
}//namespace

bool PropertyGrid::filterMatches(const String &text, const String &query)
{
    return foldCase(text).find(foldCase(query)) != String::npos;
}

void PropertyGrid::onSearchChanged(event::Info)
{
    setFilter(m_search->getText());
}

void PropertyGrid::filterShow(Base *control, bool shown)
{
    const size_t id=control->getControlId();
    auto hidden=std::find(m_filterHidden.begin(), m_filterHidden.end(), id);

    if(shown)
    {
        if(hidden == m_filterHidden.end())
            return;
        m_filterHidden.erase(hidden);
        control->show();
        return;
    }
    // hidden by the app: left as it is
    if((hidden != m_filterHidden.end()) || control->hidden())
        return;
    m_filterHidden.push_back(id);
    control->hide();
}

// Depth first, each group forced open (its rows built) before its content is
// searched; a group shows while its own path matches or anything under it
// shows.
bool PropertyGrid::applyFilter(Base *container, const String &path)
{
    bool any=false;
    std::vector<Base *> children(container->getChildren().begin(), container->getChildren().end());

    for(Base *child : children)
    {
        if(PropertyRow *row=gweni_cast<PropertyRow>(child))
        {
            const String rowPath=path.empty()?row->getLabel()->getText():path+" / "+row->getLabel()->getText();
            const bool match=m_foldedFilter.empty() || (foldCase(rowPath).find(m_foldedFilter) != String::npos);

            filterShow(row, match);
            if(match && !row->hidden())
            {
                ++m_filterMatches;
                any=true;
            }
            continue;
        }

        PropertyGroup *group=gweni_cast<PropertyGroup>(child);

        // a Properties in a group (a PropertyTree's category) is searched in
        // place, its rows at the group's path
        if(!group)
        {
            if(gweni_cast<Properties>(child) && applyFilter(child, path))
                any=true;
            continue;
        }

        const String groupPath=path.empty()?group->getTitle():path+" / "+group->getTitle();

        const bool titleMatch=!m_foldedFilter.empty()
            && (foldCase(groupPath).find(m_foldedFilter) != String::npos);

        // a lazy group not built yet: built now (even while the filter hides
        // it) so its rows are searched, unless the labels it says it will make
        // (setSearchLabels()) show none of them would match
        if(!m_foldedFilter.empty() && group->getContent()->hasBuilder() && !group->getContent()->isBuilt())
        {
            bool mayMatch=titleMatch || !group->hasSearchLabels();

            for(const String &label : group->getSearchLabels())
            {
                if(mayMatch)
                    break;
                mayMatch=foldCase(groupPath+" / "+label).find(m_foldedFilter) != String::npos;
            }
            if(mayMatch)
                group->getContent()->build();
        }

        const bool shown=applyFilter(group->getContent(), groupPath) || titleMatch;

        // a group shown while filtering is forced open; one the filter hides
        // keeps its state (opening it would build it to no purpose)
        if(shown && !m_foldedFilter.empty())
            group->setExpanded(true);
        filterShow(group, shown || m_foldedFilter.empty());
        any=any || (shown && !group->hidden());
    }
    return any;
}

void PropertyGrid::setFilter(const String &query)
{
    if(query == m_filter)
        return;

    const bool began=m_filter.empty() && !query.empty();
    const bool ended=!m_filter.empty() && query.empty();

    // every group's expansion as it was, before the filter forces them open
    if(began)
    {
        m_savedExpansion.clear();

        std::vector<Base *> pending{m_body};

        while(!pending.empty())
        {
            Base *control=pending.back();

            pending.pop_back();
            for(Base *child : control->getChildren())
            {
                if(PropertyGroup *group=gweni_cast<PropertyGroup>(child))
                {
                    m_savedExpansion.push_back({group->getControlId(), group->isExpanded()});
                    pending.push_back(group->getContent());
                }
            }
        }
    }

    m_filter=query;
    m_foldedFilter=foldCase(query);
    if(m_search->getText() != query)
        m_search->setText(query, false);

    m_filterMatches=0;
    applyFilter(m_body, String());

    if(ended)
    {
        for(const auto &saved : m_savedExpansion)
        {
            if(PropertyGroup *group=gweni_cast<PropertyGroup>(getControlById(saved.first)))
                group->setExpanded(saved.second);
        }
        m_savedExpansion.clear();
        m_filterHidden.clear();
    }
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

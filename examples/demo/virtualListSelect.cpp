/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include "demo/virtualListSelect.h"
#include "gweni/controls/button.h"
#include "gweni/controls/label.h"
#include "gweni/controls/virtualList.h"

#include <algorithm>
#include <string>

namespace gweni
{

namespace
{

std::string itemText(uint64_t id)
{
    return id >= VirtualListSelectDemo::InsertedBase?
        "New "+std::to_string(id-VirtualListSelectDemo::InsertedBase+1):"Item "+std::to_string(id);
}

}//namespace

// The list docked Left as VirtualListDemo's, its rows the default Selectables,
// in multiple selection keyed by id; a label counting the selection and the
// focused item, and buttons inserting an item at the top, removing the top one
// and clearing the selection.
GWENI_CONTROL_CONSTRUCTOR(VirtualListSelectDemo)
{
    setDock(DockPosition::Center);

    controls::Label *title=newChild<controls::Label>();

    title->setText("Click, Ctrl+click, Shift+click, Shift+arrows, Ctrl+A");
    title->setPos(10, 10);

    m_list=newChild<controls::VirtualList>();
    m_list->setDock(DockPosition::Left);
    m_list->setWidth(260);
    m_list->setMargin(Margin(10, 34, 0, 10));
    m_list->setRowBinder([this](controls::Base *row, size_t index)
        {
            if(controls::Label *label=gweni_cast<controls::Label>(row))
                label->setText(itemText(idAt(index)));
        });
    m_list->setItemKeys([this](size_t index) { return idAt(index); },
        [this](uint64_t id) { return indexOf(id); });
    m_list->setSelectionMode(controls::SelectionMode::Multiple);
    m_list->onSelectionChange.add(this, &VirtualListSelectDemo::onSelectionChange);

    controls::Button *insert=newChild<controls::Button>();

    insert->setText("Insert at the top");
    insert->setBounds(290, 34, 140, 20);
    insert->onPressCaller.add(this, &VirtualListSelectDemo::onInsert);

    controls::Button *remove=newChild<controls::Button>();

    remove->setText("Remove the top");
    remove->setBounds(290, 62, 140, 20);
    remove->onPressCaller.add(this, &VirtualListSelectDemo::onRemove);

    controls::Button *clear=newChild<controls::Button>();

    clear->setText("Select none");
    clear->setBounds(290, 90, 140, 20);
    clear->onPressCaller.add(this, &VirtualListSelectDemo::onClear);

    m_selected=newChild<controls::Label>();
    m_selected->setPos(290, 122);

    setItemCount(ItemCount);
}

void VirtualListSelectDemo::setItemCount(size_t count)
{
    m_insertedIds.clear();
    m_nextInserted=InsertedBase;
    m_originals=count;
    m_firstOriginal=0;
    m_list->setSelectedKeys({});
    m_list->setItemCount(count);
    m_list->refresh();
    showSelection();
}

uint64_t VirtualListSelectDemo::idAt(size_t index) const
{
    if(index < m_insertedIds.size())
        return m_insertedIds[index];
    return m_firstOriginal+(index-m_insertedIds.size());
}

size_t VirtualListSelectDemo::indexOf(uint64_t id) const
{
    if(id >= InsertedBase)
    {
        const auto it=std::find(m_insertedIds.begin(), m_insertedIds.end(), id);

        return it == m_insertedIds.end()?controls::VirtualList::NoItem
            :static_cast<size_t>(it-m_insertedIds.begin());
    }
    if(id < m_firstOriginal || id >= m_originals)
        return controls::VirtualList::NoItem;
    return m_insertedIds.size()+static_cast<size_t>(id-m_firstOriginal);
}

void VirtualListSelectDemo::insertAtTop(size_t count)
{
    for(size_t i=0; i < count; ++i)
        m_insertedIds.push_front(m_nextInserted++);
    m_list->insertItems(0, count);
}

// The removed items' ids leave the selection: the list cannot know them.
void VirtualListSelectDemo::removeTop(size_t count)
{
    count=std::min(count, m_list->getItemCount());

    bool changed=false;

    for(size_t i=0; i < count; ++i)
    {
        changed|=m_list->deselectKey(idAt(0));
        if(!m_insertedIds.empty())
            m_insertedIds.pop_front();
        else
            ++m_firstOriginal;
    }
    m_list->removeItems(0, count);
    if(changed)
        showSelection();
}

void VirtualListSelectDemo::onSelectionChange(event::Info)
{
    showSelection();
}

void VirtualListSelectDemo::onInsert(event::Info)
{
    insertAtTop(1);
}

void VirtualListSelectDemo::onRemove(event::Info)
{
    removeTop(1);
}

void VirtualListSelectDemo::onClear(event::Info)
{
    if(m_list->getSelectedKeys().empty())
        return;
    m_list->setSelectedKeys({});
    showSelection();
}

void VirtualListSelectDemo::showSelection()
{
    if(!m_showSelection)
        return;

    const size_t count=m_list->getSelectedKeys().size();
    const size_t focus=m_list->getSelectedItem();
    String text="Selected: "+std::to_string(count)+(count == 1?" item":" items");

    if(focus != controls::VirtualList::NoItem)
        text+=", "+itemText(idAt(focus));
    m_selected->setText(text);
}

}//namespace gweni

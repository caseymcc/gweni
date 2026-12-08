/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/gweni.h>
#include <gweni/controls/propertyTree.h>
#include <gweni/skin.h>

namespace gweni
{
namespace controls
{

Properties *PropertyTree::add(const String &text)
{
    PropertyGroup *group=addGroup(text);
    Properties *props=group->getContent()->newChild<Properties>();

    props->setDock(DockPosition::Top);
    return props;
}

PropertyGroup *PropertyTree::findGroup(const String &text)
{
    for(PropertyGroup *group : getGroups())
    {
        if(group->getTitle() == text)
            return group;
    }
    return nullptr;
}

Properties *PropertyTree::find(const String &text)
{
    PropertyGroup *group=findGroup(text);

    if(!group)
        return nullptr;

    for(Base *child : group->getContent()->getChildren())
    {
        if(Properties *properties=gweni_cast<Properties>(child))
            return properties;
    }
    return nullptr;
}

void PropertyTree::expandAll()
{
    for(PropertyGroup *group : getGroups())
        group->setExpanded(true);
}

void PropertyTree::collapseAll()
{
    for(PropertyGroup *group : getGroups())
        group->setExpanded(false);
}

} // namespace controls
} // namespace gweni

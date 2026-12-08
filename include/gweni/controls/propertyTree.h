/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_propertytree_h_
#define _gweni_controls_propertytree_h_

#include <gweni/controls/base.h>
#include <gweni/controls/label.h>
#include <gweni/gweni.h>
#include <gweni/skin.h>
#include <gweni/controls/treeControl.h>
#include <gweni/controls/properties.h>
#include <gweni/controls/propertyGrid.h>


namespace gweni
{
namespace controls
{
//! A tree node whose title is a category's (the ThemeEditor's nodes until it
//! moves onto PropertyGrid): a PropertyTree's categories are PropertyGroups.
class PropertyTreeNode: public TreeNode
{
public:

    GWENI_CONTROL_INLINE(PropertyTreeNode, TreeNode)
    {
        m_title->setTextColorOverride(getSkin()->Colors.Properties.Title);
        // a category's selection means nothing: its title only hovers
        setSelectable(false);
    }
};


//! GWEN's PropertyTree on the PropertyGrid: each category (add()) is a
//! PropertyGroup holding a Properties, whose rows share the grid's one split
//! (a nested Properties' split owner is the grid's body), are searched by the
//! grid's field and report the user's edits through the grid's onEdit.
class GWENI_EXPORT PropertyTree: public PropertyGrid
{
public:

    GWENI_CONTROL_INLINE(PropertyTree, PropertyGrid)
    {}

public:
    //! A category titled \p text, expanded, and the Properties its rows go in.
    Properties *add(const String &text);
    //! The Properties of the first category titled \p text, or null.
    Properties *find(const String &text);
    //! The first category titled \p text, or null.
    PropertyGroup *findGroup(const String &text);
    //! Every category expanded, or collapsed (setExpanded(), firing nothing).
    void expandAll();
    void collapseAll();
};


}
}
#endif//_gweni_controls_propertytree_h_

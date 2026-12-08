/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_propertyGrid_example_h_
#define _gweni_propertyGrid_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class Label;
class PropertyGrid;
class PropertyGroup;
class PropertyRow;
}

//! A PropertyGrid an inspector would show: every built-in row type (float,
//! int, a ranged float and int, bool as a Switch and as a CheckBox, vec2..4,
//! color, enum, string), a Transform group with a description, a header
//! action and a nested Pivot group, a Rendering group with an enable switch,
//! a Physics group built lazily on its first expand, row actions (resets
//! where a default is set, a favourite and a keyframe action, an overridden
//! row) and a States group of a mixed, a read-only and an inherited row. The
//! grid's search field filters it. A label under the grid tells the last
//! edit (setFollowEdits()).
class PropertyGridDemo: public controls::Base
{
public:
    GWENI_CONTROL(PropertyGridDemo, controls::Base);

public:
    controls::PropertyGrid *grid() const { return m_grid; }
    controls::PropertyGroup *transformGroup() const { return m_transform; }
    controls::PropertyGroup *pivotGroup() const { return m_pivot; }
    controls::PropertyGroup *renderingGroup() const { return m_rendering; }
    controls::PropertyGroup *physicsGroup() const { return m_physics; }
    controls::PropertyGroup *statesGroup() const { return m_states; }
    //! A row of the grid by its label, or null (a lazy group's before it is
    //! built).
    controls::PropertyRow *row(const String &label) const;
    controls::Label *statusLabel() const { return m_status; }
    //! How many times the Physics group's rows were built.
    int physicsBuilds() const { return m_physicsBuilds; }
    //! Whether the status label follows the grid's edits (default true); a
    //! test turns it off, so an edit's frame writes nothing outside its row.
    void setFollowEdits(bool follow) { m_follow=follow; }

private:
    void onEdit(event::Info info);
    void onResetTransform(event::Info info);

    controls::PropertyGrid *m_grid=nullptr;
    controls::PropertyGroup *m_transform=nullptr;
    controls::PropertyGroup *m_pivot=nullptr;
    controls::PropertyGroup *m_rendering=nullptr;
    controls::PropertyGroup *m_physics=nullptr;
    controls::PropertyGroup *m_states=nullptr;
    controls::Label *m_status=nullptr;
    int m_physicsBuilds=0;
    bool m_follow=true;
};

}//namespace gweni

#endif//_gweni_propertyGrid_example_h_

/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 */
#ifndef _gweni_transformeditor_example_h_
#define _gweni_transformeditor_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class CheckBoxWithLabel;
class Label;
class PropertyGrid;
class PropertyRow;
class TransformEditor;
}

//! A TransformEditor with World, Local and Parent spaces, a check box
//! switching its rotation between Euler angles and a quaternion (the demo
//! converting, as an app does), a label naming the last edit, and a
//! PropertyGrid holding a "transform" row.
class TransformEditorDemo: public controls::Base
{
public:
    GWENI_CONTROL(TransformEditorDemo, controls::Base);

public:
    GWENI_DRAWS_NOTHING

    //! The rotation shown as a quaternion (true) or Euler angles, converted
    //! from the other: what the check box does.
    void setQuaternion(bool quaternion);
    //! Whether the label follows the edits (on by default; a test turns it
    //! off so a label's text is not in its frames).
    void setFollowEdits(bool follow) { m_follow=follow; }

    controls::TransformEditor *m_editor=nullptr;
    controls::CheckBoxWithLabel *m_mode=nullptr;
    controls::Label *m_status=nullptr;
    controls::PropertyGrid *m_grid=nullptr;
    controls::PropertyRow *m_row=nullptr;

private:
    void onModeChanged(event::Info info);
    void onEdited(event::Info info);
    void onSpace(event::Info info);

    bool m_follow=true;
};

}//namespace gweni

#endif//_gweni_transformeditor_example_h_

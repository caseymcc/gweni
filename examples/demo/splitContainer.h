/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_splitContainer_example_h_
#define _gweni_splitContainer_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class Button;
class SplitContainer;
}

//! An editor's panes in SplitContainers: a sidebar of a fixed width on the
//! left, and on its right a vertical split of two editors side by side (a
//! horizontal split nested in it) over an output pane that a double-click on
//! its bar, or the sidebar's button, folds away and gives back.
class SplitContainerDemo: public controls::Base
{
public:
    GWENI_CONTROL(SplitContainerDemo, controls::Base);

public:
    //! The sidebar's fixed width, and the panes' least sizes.
    static constexpr int SidebarWidth=180;
    static constexpr int SidebarMinimum=120;
    static constexpr int EditorMinimum=100;
    static constexpr int OutputMinimum=60;

    //! The parts a test drives.
    controls::SplitContainer *outerSplit() const { return m_outer; }
    controls::SplitContainer *outputSplit() const { return m_output; }
    controls::SplitContainer *editorSplit() const { return m_editors; }
    controls::Button *outputButton() const { return m_toggle; }

private:
    void onToggleOutput(event::Info info);

    controls::SplitContainer *m_outer=nullptr;
    controls::SplitContainer *m_output=nullptr;
    controls::SplitContainer *m_editors=nullptr;
    controls::Button *m_toggle=nullptr;
};

}//namespace gweni

#endif//_gweni_splitContainer_example_h_

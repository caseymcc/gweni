/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_dockSpace_example_h_
#define _gweni_dockSpace_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class Button;
class DockPanel;
class DockSpace;
class Label;
}

//! An editor's workspace in a DockSpace: five panels (Scene and Game tabbed
//! in the middle, Hierarchy on the left, Inspector on the right at 160 to 320
//! units wide, a closable Console under the Scene) and two workspaces kept
//! by the space, Editing (as built) and Debugging (the Game shown beside the
//! Scene, the Console floating, the Hierarchy hidden), switched by the
//! buttons above it. Every panel's tab or title drags it to the compass's
//! targets or out into a window of its own.
class DockSpaceDemo: public controls::Base
{
public:
    GWENI_CONTROL(DockSpaceDemo, controls::Base);

public:
    //! The Inspector's least and largest widths.
    static constexpr int InspectorMinimum=160;
    static constexpr int InspectorMaximum=320;

    //! The parts a test drives.
    controls::DockSpace *space() const { return m_space; }
    controls::DockPanel *panel(const char *id) const;
    controls::Button *editingButton() const { return m_editing; }
    controls::Button *debuggingButton() const { return m_debugging; }

    //! Makes a fresh panel for \p id, as a restore's factory does (null for
    //! an id the demo does not know).
    static controls::DockPanel *makePanel(controls::DockSpace *space, const String &id);

private:
    void onEditing(event::Info info);
    void onDebugging(event::Info info);

    controls::DockSpace *m_space=nullptr;
    controls::Button *m_editing=nullptr;
    controls::Button *m_debugging=nullptr;
    controls::Label *m_status=nullptr;
};

}//namespace gweni

#endif//_gweni_dockSpace_example_h_

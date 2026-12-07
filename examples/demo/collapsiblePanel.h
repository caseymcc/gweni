/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_collapsiblePanel_example_h_
#define _gweni_collapsiblePanel_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class Accordion;
class Button;
class CollapsiblePanel;
class Label;
}

//! CollapsiblePanels: one with a description and two header actions, one
//! holding two nested panels, one built lazily on its first expand, one whose
//! state is kept in the app's storage, an animated one, and an Accordion with
//! single expand. A label under the left column tells the last header action
//! or toggle.
class CollapsiblePanelDemo: public controls::Base
{
public:
    GWENI_CONTROL(CollapsiblePanelDemo, controls::Base);

public:
    //! The storage key of the persisted panel.
    static constexpr const char *StateKey="collapsible-panel-demo/persisted";

    //! Whether the persisted panel keeps its state (setStateKey): only an app
    //! that has a storage file (OpenGLCore's window) turns it on, so a capture
    //! neither reads an earlier run's state nor reports that its storage is
    //! in memory. Read when the demo is built.
    static void setPersistence(bool persist);
    static bool persistence();

    //! The parts a test drives.
    controls::CollapsiblePanel *transformPanel() const { return m_transform; }
    controls::Button *resetAction() const { return m_reset; }
    controls::Button *copyAction() const { return m_copy; }
    controls::CollapsiblePanel *objectPanel() const { return m_object; }
    controls::CollapsiblePanel *meshPanel() const { return m_mesh; }
    controls::CollapsiblePanel *materialPanel() const { return m_material; }
    controls::CollapsiblePanel *lazyPanel() const { return m_lazy; }
    controls::CollapsiblePanel *persistedPanel() const { return m_persisted; }
    controls::CollapsiblePanel *animatedPanel() const { return m_animated; }
    controls::Accordion *accordion() const { return m_accordion; }
    controls::Label *statusLabel() const { return m_status; }
    //! How many times the lazy panel's builder ran, and the header actions
    //! were pressed.
    int lazyBuilds() const { return m_lazyBuilds; }
    int resetPresses() const { return m_resetPresses; }
    int copyPresses() const { return m_copyPresses; }

private:
    void onReset(event::Info info);
    void onCopy(event::Info info);
    void onToggled(event::Info info);

    controls::CollapsiblePanel *m_transform=nullptr;
    controls::Button *m_reset=nullptr;
    controls::Button *m_copy=nullptr;
    controls::CollapsiblePanel *m_object=nullptr;
    controls::CollapsiblePanel *m_mesh=nullptr;
    controls::CollapsiblePanel *m_material=nullptr;
    controls::CollapsiblePanel *m_lazy=nullptr;
    controls::CollapsiblePanel *m_persisted=nullptr;
    controls::CollapsiblePanel *m_animated=nullptr;
    controls::Accordion *m_accordion=nullptr;
    controls::Label *m_status=nullptr;
    controls::Label *m_lazyCount=nullptr;
    int m_lazyBuilds=0;
    int m_resetPresses=0;
    int m_copyPresses=0;
};

}//namespace gweni

#endif//_gweni_collapsiblePanel_example_h_

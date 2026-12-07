/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_overlayPanel_example_h_
#define _gweni_overlayPanel_example_h_

#include <gweni/controls/base.h>

#include <vector>

namespace gweni
{
namespace controls
{
class Button;
class Label;
class Menu;
class OverlayPanel;
class Popup;
}

//! OverlayPanels over an app's viewport: a row of buttons (Popup, Menu,
//! Dialog, which open over the panels) and a status label above a viewport,
//! and four panels anchored inside the viewport (OverlayPanel::setAnchor with
//! a corner or an edge): View settings in its top-right corner, auto-hiding
//! after AutoHideSeconds; Gizmo in its top-left corner, pass-through and at
//! 0.8 opacity, over the viewport's "Under the panel" Button, whose part in
//! the panel's gaps takes its own click; Statistics in its bottom-left corner,
//! a header that folds it away; and Notifications at its bottom edge's
//! centre. The panels are canvas children in the floating band; the demo
//! hides them while it is not visible() and deletes them with itself.
class OverlayPanelDemo: public controls::Base
{
public:
    GWENI_CONTROL(OverlayPanelDemo, controls::Base);
    ~OverlayPanelDemo() override;

public:
    static constexpr double AutoHideSeconds=3.0;

    void onVisibleChanged() override;

    controls::Base *viewport() const { return m_viewport; }
    controls::OverlayPanel *viewPanel() const { return m_view; }
    controls::OverlayPanel *gizmoPanel() const { return m_gizmo; }
    controls::OverlayPanel *statsPanel() const { return m_stats; }
    controls::OverlayPanel *notesPanel() const { return m_notes; }
    controls::Button *underButton() const { return m_under; }
    controls::Button *gizmoMove() const { return m_move; }
    controls::Button *popupButton() const { return m_popupButton; }
    controls::Button *menuButton() const { return m_menuButton; }
    controls::Button *dialogButton() const { return m_dialogButton; }
    controls::Popup *popup() const { return m_popup; }
    controls::Menu *menu() const { return m_menu; }
    controls::Label *status() const { return m_status; }
    //! The panels, in the order they were made.
    std::vector<controls::OverlayPanel *> panels() const;

private:
    void onPressed(event::Info info);
    void onOpen(event::Info info);

    controls::Base *m_viewport=nullptr;
    controls::OverlayPanel *m_view=nullptr;
    controls::OverlayPanel *m_gizmo=nullptr;
    controls::OverlayPanel *m_stats=nullptr;
    controls::OverlayPanel *m_notes=nullptr;
    controls::Button *m_under=nullptr;
    controls::Button *m_move=nullptr;
    controls::Button *m_popupButton=nullptr;
    controls::Button *m_menuButton=nullptr;
    controls::Button *m_dialogButton=nullptr;
    controls::Popup *m_popup=nullptr;
    controls::Menu *m_menu=nullptr;
    controls::Label *m_status=nullptr;
    std::vector<size_t> m_panelIds;
};

}//namespace gweni

#endif//_gweni_overlayPanel_example_h_

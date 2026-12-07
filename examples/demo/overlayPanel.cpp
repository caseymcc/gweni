/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/overlayPanel.h"
#include "gweni/controls/button.h"
#include "gweni/controls/canvas.h"
#include "gweni/controls/checkBox.h"
#include "gweni/controls/dialogs/query.h"
#include "gweni/controls/label.h"
#include "gweni/controls/menu.h"
#include "gweni/controls/overlayPanel.h"
#include "gweni/controls/popup.h"

namespace gweni
{

namespace
{
controls::OverlayPanel *makePanel(controls::Base *anchor, const char *title, int w, int h)
{
    auto *panel=anchor->getCanvas()->newChild<controls::OverlayPanel>();
    panel->setTitle(title);
    panel->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    panel->setSize(w, h);
    return panel;
}

controls::Label *addLabel(controls::Base *parent, const char *text)
{
    auto *label=parent->newChild<controls::Label>();
    label->setText(text);
    label->setDock(DockPosition::Top);
    return label;
}
}//namespace

GWENI_CONTROL_CONSTRUCTOR(OverlayPanelDemo)
{
    setDock(DockPosition::Center);

    controls::Base *row=newChild<controls::Base>();
    row->setDock(DockPosition::Top);
    row->setHeight(30);
    row->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
    auto button=[&](const char *text)
    {
        auto *b=row->newChild<controls::Button>();
        b->setText(text);
        b->setDock(DockPosition::Left);
        b->setMargin(Margin(0, 2, 6, 4));
        b->onPressCaller.add(this, &OverlayPanelDemo::onOpen);
        return b;
    };
    m_popupButton=button("Popup");
    m_menuButton=button("Menu");
    m_dialogButton=button("Dialog");
    m_status=row->newChild<controls::Label>();
    m_status->setDock(DockPosition::Center);
    m_status->setText("Click a control under or on a panel");
    m_status->setTextAlignment(Alignment::Left|Alignment::CenterV);

    m_viewport=newChild<controls::Base>();
    m_viewport->setDock(DockPosition::Center);
    for(const char *text : {"Viewport"})
    {
        auto *label=m_viewport->newChild<controls::Label>();
        label->setText(text);
        label->setTextAlignment(Alignment::Center);
        label->setDock(DockPosition::Center);
    }

    // under the Gizmo panel's lower part, which passes the input through
    m_under=m_viewport->newChild<controls::Button>();
    m_under->setText("Under the panel");
    m_under->setBounds(20, 96, 150, 24);
    m_under->onPressCaller.add(this, &OverlayPanelDemo::onPressed);

    m_view=makePanel(m_viewport, "View settings", 190, 118);
    m_view->setAnchor(m_viewport, Corner::TopRight, Point(-8, 8));
    for(const char *text : {"Show grid", "Wireframe", "Shadows"})
    {
        auto *check=m_view->newChild<controls::CheckBoxWithLabel>();
        check->label()->setText(text);
        check->setDock(DockPosition::Top);
    }
    m_view->setAutoHide(AutoHideSeconds);

    m_gizmo=makePanel(m_viewport, "Gizmo", 170, 128);
    m_gizmo->setAnchor(m_viewport, Corner::TopLeft, Point(8, 8));
    m_gizmo->setPassThrough(true);
    m_gizmo->setOpacity(0.8f);
    m_move=m_gizmo->newChild<controls::Button>();
    m_move->setText("Move");
    m_move->setDock(DockPosition::Top);
    m_move->onPressCaller.add(this, &OverlayPanelDemo::onPressed);
    auto *rotate=m_gizmo->newChild<controls::Button>();
    rotate->setText("Rotate");
    rotate->setDock(DockPosition::Top);
    rotate->setMargin(Margin(0, 4, 0, 0));
    rotate->onPressCaller.add(this, &OverlayPanelDemo::onPressed);

    m_stats=makePanel(m_viewport, "Statistics", 170, 96);
    m_stats->setAnchor(m_viewport, Corner::BottomLeft, Point(8, -8));
    addLabel(m_stats, "Objects: 128");
    addLabel(m_stats, "Draw calls: 42");
    addLabel(m_stats, "Frame: 16.6 ms");

    m_notes=makePanel(m_viewport, "Notifications", 260, 64);
    m_notes->setAnchor(m_viewport, controls::OverlayEdge::Bottom, Point(0, -8));
    addLabel(m_notes, "Build finished: 3 warnings");

    // built into a hidden page, as the shell's pages after the first are
    // with --eager-pages: no onVisibleChanged() comes until it is shown
    for(controls::OverlayPanel *panel : panels())
    {
        m_panelIds.push_back(panel->getControlId());
        panel->setHidden(!visible());
    }

    m_popup=createPopup();
    addLabel(m_popup, "A Popup draws over the panels");
    m_menu=createContextMenu();
    m_menu->addItem("A Menu draws over the panels");
    m_menu->addItem("Second item");
}

// The panels are the canvas's children: they go with this page.
OverlayPanelDemo::~OverlayPanelDemo()
{
    for(size_t id : m_panelIds)
    {
        controls::Base *panel=controls::Base::getControlById(id);
        if(!panel)
            continue;
        controls::Canvas *canvas=panel->getCanvas();
        if(canvas && canvas->releasingChildren())
            continue;
        panel->hide();
        panel->delayedDelete();
    }
}

std::vector<controls::OverlayPanel *> OverlayPanelDemo::panels() const
{
    return {m_view, m_gizmo, m_stats, m_notes};
}

void OverlayPanelDemo::onVisibleChanged()
{
    ParentClass::onVisibleChanged();
    for(size_t id : m_panelIds)
    {
        if(controls::Base *panel=controls::Base::getControlById(id))
            panel->setHidden(!visible());
    }
}

void OverlayPanelDemo::onPressed(event::Info info)
{
    if(info.controlCaller == m_under)
        m_status->setText("Pressed: under the panel");
    else if(auto *button=gweni_cast<controls::Button>(info.controlCaller))
        m_status->setText("Pressed: "+button->getText());
}

void OverlayPanelDemo::onOpen(event::Info info)
{
    if(info.controlCaller == m_popupButton)
        m_popup->open(m_popupButton);
    else if(info.controlCaller == m_menuButton)
        m_menu->openNextTo(m_menuButton, controls::PopupPlacement::Below, 1);
    else if(info.controlCaller == m_dialogButton)
        dialogs::message(getCanvas(), "Dialog",
            "A dialog draws over the floating panels, which take no input under it.");
}

}//namespace gweni

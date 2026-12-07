/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/dockSpace.h"
#include "gweni/controls/button.h"
#include "gweni/controls/dockSpace.h"
#include "gweni/controls/label.h"

namespace gweni
{

namespace
{

struct PanelText
{
    const char *id;
    const char *title;
    std::initializer_list<const char *> lines;
};

const PanelText Panels[]={
    {"scene", "Scene", {"The scene view.", "Drag a tab to the compass to dock it,", "or out to float it."}},
    {"game", "Game", {"The game view."}},
    {"hierarchy", "Hierarchy", {"Camera", "Light", "Player", "Terrain"}},
    {"inspector", "Inspector", {"160 to 320 units wide.", "Double-click a title to fold it."}},
    {"console", "Console", {"Closable: its title's x closes it."}},
};

}//namespace

controls::DockPanel *DockSpaceDemo::makePanel(controls::DockSpace *space, const String &id)
{
    for(const PanelText &text : Panels)
    {
        if(id != text.id)
            continue;

        controls::DockPanel *panel=space->newPanel(text.id, text.title);

        if(!panel)
            return nullptr;
        for(const char *line : text.lines)
        {
            controls::Label *label=panel->newChild<controls::Label>();

            label->setText(line);
            label->setDock(DockPosition::Top);
        }
        if(id == "inspector")
        {
            panel->setMinimumSize(Point(InspectorMinimum, 0));
            panel->setMaximumSize(Point(InspectorMaximum, 0));
        }
        if(id == "console")
            panel->setClosable(true);
        return panel;
    }
    return nullptr;
}

GWENI_CONTROL_CONSTRUCTOR(DockSpaceDemo)
{
    setDock(DockPosition::Center);

    controls::Base *bar=newChild<controls::Base>("bar");

    bar->setDock(DockPosition::Top);
    bar->setHeight(24);
    bar->setMargin(Margin(0, 0, 0, 4));

    m_editing=bar->newChild<controls::Button>("editing");
    m_editing->setText("Editing");
    m_editing->setDock(DockPosition::Left);
    m_editing->onPressCaller.add(this, &DockSpaceDemo::onEditing);

    m_debugging=bar->newChild<controls::Button>("debugging");
    m_debugging->setText("Debugging");
    m_debugging->setDock(DockPosition::Left);
    m_debugging->setMargin(Margin(4, 0, 0, 0));
    m_debugging->onPressCaller.add(this, &DockSpaceDemo::onDebugging);

    m_status=bar->newChild<controls::Label>("status");
    m_status->setDock(DockPosition::Left);
    m_status->setMargin(Margin(8, 0, 0, 0));
    m_status->setAlignment(Alignment::CenterV|Alignment::Left);

    m_space=newChild<controls::DockSpace>("space");
    m_space->setDock(DockPosition::Center);
    m_space->setPanelFactory(&DockSpaceDemo::makePanel);
    for(const PanelText &text : Panels)
        makePanel(m_space, text.id);

    using controls::DockArea;

    // Debugging: the game beside the scene, the console floating, the
    // hierarchy hidden; kept, then Editing built and kept as the current one
    m_space->dock(panel("scene"), nullptr, DockArea::Center);
    m_space->dock(panel("game"), panel("scene"), DockArea::Right);
    m_space->dock(panel("hierarchy"), nullptr, DockArea::Left, 0.2f);
    m_space->dock(panel("inspector"), nullptr, DockArea::Right, 0.25f);
    m_space->floatPanel(panel("console"), Rect(60, 220, 280, 140));
    m_space->hide(panel("hierarchy"));
    m_space->saveWorkspace("Debugging");

    m_space->restoreLayout("{\"version\":1,\"root\":null}");
    m_space->dock(panel("scene"), nullptr, DockArea::Center);
    m_space->dock(panel("game"), panel("scene"), DockArea::Center);
    m_space->activate(panel("scene"));
    m_space->dock(panel("console"), panel("scene"), DockArea::Bottom, 0.3f);
    m_space->dock(panel("hierarchy"), nullptr, DockArea::Left, 0.2f);
    m_space->dock(panel("inspector"), nullptr, DockArea::Right, 0.25f);
    m_space->saveWorkspace("Editing");
    m_status->setText("Workspace: Editing");
}

controls::DockPanel *DockSpaceDemo::panel(const char *id) const
{
    return m_space->findPanel(id);
}

void DockSpaceDemo::onEditing(event::Info /*info*/)
{
    if(m_space->switchWorkspace("Editing"))
        m_status->setText("Workspace: Editing");
}

void DockSpaceDemo::onDebugging(event::Info /*info*/)
{
    if(m_space->switchWorkspace("Debugging"))
        m_status->setText("Workspace: Debugging");
}

}//namespace gweni

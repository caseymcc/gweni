/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/drawer.h"
#include "gweni/controls/button.h"
#include "gweni/controls/checkBox.h"
#include "gweni/controls/drawer.h"
#include "gweni/controls/label.h"

namespace gweni
{

namespace
{
controls::Label *addLabel(controls::Base *parent, const String &text)
{
    auto *label=parent->newChild<controls::Label>();
    label->setText(text);
    label->setDock(DockPosition::Top);
    label->setMargin(Margin(8, 4, 8, 0));
    return label;
}
}//namespace

// The drawers before the viewport, so their docks take their edges first:
// the left one the page's whole height, the bottom one what is left of its
// width, the right one what is left above the timeline.
GWENI_CONTROL_CONSTRUCTOR(DrawerDemo)
{
    setDock(DockPosition::Center);

    m_assets=newChild<controls::Drawer>();
    m_assets->setEdge(controls::OverlayEdge::Left);
    m_assets->setMode(controls::DrawerMode::Overlay);
    m_assets->setOpenSize(220);
    m_assets->setCollapsedSize(28);
    m_assets->addStripButton("A")->setToolTipText("Assets");
    m_assets->addStripButton("S")->setToolTipText("Scenes");
    addLabel(m_assets->getContent(), "Asset browser");
    for(const char *text : {"Textures", "Meshes", "Materials", "Sounds"})
    {
        auto *button=m_assets->getContent()->newChild<controls::Button>();
        button->setText(text);
        button->setDock(DockPosition::Top);
        button->setMargin(Margin(8, 4, 8, 0));
    }

    m_timeline=newChild<controls::Drawer>();
    m_timeline->setEdge(controls::OverlayEdge::Bottom);
    m_timeline->setTitle("Timeline");
    m_timeline->setOpenSize(120);
    addLabel(m_timeline->getContent(), "0s ........ 1s ........ 2s ........ 3s ........ 4s");
    addLabel(m_timeline->getContent(), "Camera      [=====]        [===]");
    addLabel(m_timeline->getContent(), "Light            [=========]");

    m_inspector=newChild<controls::Drawer>();
    m_inspector->setEdge(controls::OverlayEdge::Right);
    m_inspector->setOpenSize(200);
    m_inspector->setOpen(true);
    addLabel(m_inspector->getContent(), "Inspector");
    for(const char *text : {"Visible", "Cast shadows", "Static"})
    {
        auto *check=m_inspector->getContent()->newChild<controls::CheckBoxWithLabel>();
        check->label()->setText(text);
        check->setDock(DockPosition::Top);
        check->setMargin(Margin(8, 4, 8, 0));
    }

    for(controls::Drawer *drawer : {m_assets, m_timeline, m_inspector})
        drawer->onOpenChanged.add(this, &DrawerDemo::onToggled);

    m_viewport=newChild<controls::Base>();
    m_viewport->setDock(DockPosition::Center);
    m_status=m_viewport->newChild<controls::Label>();
    m_status->setText("Toggle a drawer by its strip or header");
    m_status->setTextAlignment(Alignment::Center);
    m_status->setDock(DockPosition::Center);
    auto *button=m_viewport->newChild<controls::Button>();
    button->setText("In the viewport");
    button->setBounds(60, 20, 130, 24);
}

void DrawerDemo::onToggled(event::Info info)
{
    auto *drawer=gweni_cast<controls::Drawer>(info.controlCaller);
    if(!drawer)
        return;
    const char *name=drawer == m_assets ? "Assets" : drawer == m_timeline ? "Timeline" : "Inspector";
    m_status->setText(String(name)+(drawer->isOpen() ? " opened" : " closed"));
}

}//namespace gweni

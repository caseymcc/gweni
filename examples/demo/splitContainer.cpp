/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/splitContainer.h"
#include "gweni/controls/button.h"
#include "gweni/controls/groupBox.h"
#include "gweni/controls/label.h"
#include "gweni/controls/splitContainer.h"

namespace gweni
{

namespace
{

// A titled frame filling a pane, a few lines of text in it.
controls::GroupBox *panel(controls::Base *pane, const char *title, std::initializer_list<const char *> lines)
{
    controls::GroupBox *box=pane->newChild<controls::GroupBox>();

    box->setText(title);
    box->setDock(DockPosition::Center);
    box->setMargin(Margin(4, 4, 4, 4));
    for(const char *line : lines)
    {
        controls::Label *label=box->newChild<controls::Label>();

        label->setText(line);
        label->setDock(DockPosition::Top);
    }
    return box;
}

}//namespace

GWENI_CONTROL_CONSTRUCTOR(SplitContainerDemo)
{
    setDock(DockPosition::Center);

    // the sidebar keeps its width as the page resizes
    m_outer=newChild<controls::SplitContainer>("outer");
    m_outer->setDock(DockPosition::Center);
    m_outer->setFixedSize(0, SidebarWidth);
    m_outer->setMinimumSize(0, SidebarMinimum);
    m_outer->setMinimumSize(1, 2*EditorMinimum);

    controls::GroupBox *sidebar=panel(m_outer->getFirst(), "Sidebar",
        {"Scene", "Assets", "Materials", "Settings"});

    m_toggle=sidebar->newChild<controls::Button>("toggle-output");
    m_toggle->setText("Toggle output");
    m_toggle->setDock(DockPosition::Bottom);
    m_toggle->onPressCaller.add(this, &SplitContainerDemo::onToggleOutput);

    // the editors over the output pane, which a double-click on its bar folds
    m_output=newChild<controls::SplitContainer>("output");
    m_output->setOrientation(controls::SplitContainer::Orientation::Vertical);
    m_output->setSplitFraction(0.7f);
    m_output->setMinimumSize(0, EditorMinimum);
    m_output->setMinimumSize(1, OutputMinimum);
    m_output->setCollapseOnDoubleClick(1);
    m_outer->setPane(1, m_output);

    m_editors=newChild<controls::SplitContainer>("editors");
    m_editors->setMinimumSize(0, EditorMinimum);
    m_editors->setMinimumSize(1, EditorMinimum);
    m_output->setPane(0, m_editors);

    panel(m_editors->getFirst(), "scene.cpp", {"Drag a bar to resize the panes,", "Escape during a drag to cancel it."});
    panel(m_editors->getSecond(), "scene.h", {"Tab to a bar, then the arrow keys", "move it (Shift: larger steps)."});
    panel(m_output->getSecond(), "Output", {"Double-click the bar above to fold", "this pane away, and again to restore it."});
}

void SplitContainerDemo::onToggleOutput(event::Info /*info*/)
{
    m_output->setCollapsed(1, !m_output->isCollapsed(1));
}

}//namespace gweni

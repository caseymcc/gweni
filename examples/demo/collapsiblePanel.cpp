/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/collapsiblePanel.h"
#include "gweni/controls/accordion.h"
#include "gweni/controls/button.h"
#include "gweni/controls/collapsiblePanel.h"
#include "gweni/controls/label.h"

#include <string>

namespace gweni
{

namespace
{

bool g_persistence=false;

// A line of the content, docked Top.
controls::Label *line(controls::Base *content, const char *text)
{
    controls::Label *label=content->newChild<controls::Label>();

    label->setText(text);
    label->setDock(DockPosition::Top);
    label->setMargin(Margin(0, 1, 0, 1));
    return label;
}

// A column of panels at x, its height its panels'.
controls::Base *column(controls::Base *parent, int x)
{
    controls::Base *column=parent->newChild<controls::Base>();

    column->setSizeFlags({SizeFlag::Fixed, SizeFlag::Shrink});
    column->setPos(x, 6);
    column->setWidth(400);
    return column;
}

// A gap between two panels of a column.
void spaced(controls::Base *control)
{
    control->setMargin(Margin(0, 6, 0, 0));
}

}//namespace

void CollapsiblePanelDemo::setPersistence(bool persist)
{
    g_persistence=persist;
}

bool CollapsiblePanelDemo::persistence()
{
    return g_persistence;
}

GWENI_CONTROL_CONSTRUCTOR(CollapsiblePanelDemo)
{
    setDock(DockPosition::Center);

    controls::Base *left=column(this, 10);

    m_transform=left->newChild<controls::CollapsiblePanel>();
    m_transform->setTitle("Transform");
    m_transform->setDescription("Position, rotation and scale of the object");
    m_reset=m_transform->addHeaderAction("Reset");
    m_copy=m_transform->addHeaderAction("Copy");
    m_reset->onPressCaller.add(this, &CollapsiblePanelDemo::onReset);
    m_copy->onPressCaller.add(this, &CollapsiblePanelDemo::onCopy);
    line(m_transform, "Position   0.0, 1.5, -2.0");
    line(m_transform, "Rotation   0, 45, 0");
    line(m_transform, "Scale      1, 1, 1");

    m_object=left->newChild<controls::CollapsiblePanel>();
    m_object->setTitle("Object (nested panels)");
    spaced(m_object);
    m_mesh=m_object->newChild<controls::CollapsiblePanel>();
    m_mesh->setTitle("Mesh");
    line(m_mesh, "Vertices   2 048");
    line(m_mesh, "Triangles  4 092");
    m_material=m_object->newChild<controls::CollapsiblePanel>();
    m_material->setTitle("Material");
    line(m_material, "Shader     Standard");
    line(m_material, "Albedo     #c0caf5");
    m_material->setExpanded(false);

    m_lazy=left->newChild<controls::CollapsiblePanel>();
    m_lazy->setTitle("Lazy (built on its first expand)");
    spaced(m_lazy);
    m_lazy->setExpanded(false);
    m_lazy->setBuilder([this](controls::LazyPage *page) {
        ++m_lazyBuilds;
        line(page, "Made by the panel's builder,");
        line(page, "the first time it was expanded.");
        m_lazyCount=line(page, "");
        m_lazyCount->setText("Built "+std::to_string(m_lazyBuilds)+" time"+(m_lazyBuilds == 1?"":"s"));
    });

    m_status=left->newChild<controls::Label>();
    m_status->setDock(DockPosition::Top);
    m_status->setMargin(Margin(0, 10, 0, 0));
    m_status->setText("Last: nothing yet");

    controls::Base *right=column(this, 430);

    m_persisted=right->newChild<controls::CollapsiblePanel>();
    m_persisted->setTitle("Persisted");
    line(m_persisted, "Fold it and run the demo again:");
    line(m_persisted, "it comes back as you left it.");
    if(g_persistence)
    {
        m_persisted->setDescription("Its state is kept in the app's storage");
        m_persisted->setStateKey(StateKey);
    }
    else
        m_persisted->setDescription("Kept where the app has storage (OpenGLCore)");

    m_animated=right->newChild<controls::CollapsiblePanel>();
    m_animated->setTitle("Animated");
    m_animated->setAnimated(true);
    spaced(m_animated);
    line(m_animated, "It folds and unfolds over");
    line(m_animated, "a fifth of a second,");
    line(m_animated, "and the panels below");
    line(m_animated, "move with it.");

    controls::Label *caption=right->newChild<controls::Label>();

    caption->setText("Accordion, one panel open at a time:");
    caption->setDock(DockPosition::Top);
    caption->setMargin(Margin(0, 10, 0, 4));

    m_accordion=right->newChild<controls::Accordion>();
    m_accordion->setSingleExpand(true);

    controls::CollapsiblePanel *general=m_accordion->addPanel("General");

    line(general, "Name       Cube");
    line(general, "Layer      Default");

    controls::CollapsiblePanel *display=m_accordion->addPanel("Display");

    line(display, "Visible    yes");
    line(display, "Shadows    cast and receive");

    controls::CollapsiblePanel *advanced=m_accordion->addPanel("Advanced");

    line(advanced, "Static     no");
    line(advanced, "Tag        untagged");

    for(controls::CollapsiblePanel *panel : {m_transform, m_object, m_mesh, m_material, m_lazy, m_persisted,
        m_animated, general, display, advanced})
        panel->onExpandedChanged.add(this, &CollapsiblePanelDemo::onToggled);
}

void CollapsiblePanelDemo::onReset(event::Info /*info*/)
{
    ++m_resetPresses;
    m_status->setText("Last: Reset pressed");
}

void CollapsiblePanelDemo::onCopy(event::Info /*info*/)
{
    ++m_copyPresses;
    m_status->setText("Last: Copy pressed");
}

void CollapsiblePanelDemo::onToggled(event::Info info)
{
    controls::CollapsiblePanel *panel=gweni_cast<controls::CollapsiblePanel>(info.control);

    if(!panel)
        return;
    m_status->setText("Last: "+panel->getTitle()+(panel->isExpanded()?" expanded":" collapsed"));
}

}//namespace gweni

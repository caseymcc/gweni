/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/propertyGrid.h"

#include <gweni/controls/label.h>
#include <gweni/controls/propertyGrid.h>
#include <gweni/controls/valueEditor.h>

namespace gweni
{

namespace
{
const char *phaseName(size_t phase)
{
    switch(static_cast<controls::EditPhase>(phase))
    {
    case controls::EditPhase::Begin:  return "Begin";
    case controls::EditPhase::Update: return "Update";
    case controls::EditPhase::Commit: return "Commit";
    case controls::EditPhase::Cancel: return "Cancel";
    }
    return "?";
}

// A row of \p type with \p value, and \p value as its default too.
controls::PropertyRow *addValueRow(controls::PropertyGrid *grid, controls::PropertyGroup *group, const String &label,
    const String &type, const String &value, const controls::PropertyEditorHints &hints=controls::PropertyEditorHints(),
    bool withDefault=true)
{
    controls::PropertyRow *row=grid->addRow(group, label, type, hints);

    row->setValueText(value);
    if(withDefault)
        row->setDefaultValueText(value);
    return row;
}
}//namespace

GWENI_CONTROL_CONSTRUCTOR(PropertyGridDemo)
{
    setDock(DockPosition::Center);

    m_status=newChild<controls::Label>();
    m_status->setDock(DockPosition::Bottom);
    m_status->setMargin(Margin(4, 4, 0, 0));
    m_status->setText("Last edit: none yet");

    m_grid=newChild<controls::PropertyGrid>();
    m_grid->setDock(DockPosition::Center);
    m_grid->setSplitWidth(130);
    m_grid->onEdit.add(this, &PropertyGridDemo::onEdit);

    addValueRow(m_grid, nullptr, "Name", "string", "Lantern");

    m_transform=m_grid->addGroup("Transform");
    m_transform->setDescription("Position, rotation and scale of the object");
    m_transform->addHeaderAction("Reset")->onPressCaller.add(this, &PropertyGridDemo::onResetTransform);
    controls::PropertyRow *position=addValueRow(m_grid, m_transform, "Position", "vec3", "0, 1.5, -2");
    position->addAction("\xe2\x98\x85")->setToolTipText("Favourite");
    position->addAction("\xe2\x97\x86")->setToolTipText("Keyframe");
    addValueRow(m_grid, m_transform, "Rotation", "vec3", "0, 45, 0");
    controls::PropertyRow *scale=addValueRow(m_grid, m_transform, "Scale", "vec3", "1, 1, 1");
    scale->setValueText("2, 2, 2");
    scale->setOverridden(true);
    m_pivot=m_grid->addGroup("Pivot", m_transform);
    addValueRow(m_grid, m_pivot, "Offset", "vec2", "0, 0");
    addValueRow(m_grid, m_pivot, "Weight", "vec4", "1, 0, 0, 1");

    m_rendering=m_grid->addGroup("Rendering");
    m_rendering->setEnableSwitch(true);
    addValueRow(m_grid, m_rendering, "Visible", "bool", "1");
    controls::PropertyEditorHints check;
    check.checkBox=true;
    addValueRow(m_grid, m_rendering, "Cast shadows", "bool", "0", check);
    addValueRow(m_grid, m_rendering, "Opacity", "float", "0.8", controls::PropertyEditorHints::range(0, 1));
    addValueRow(m_grid, m_rendering, "Layer", "int", "0");
    addValueRow(m_grid, m_rendering, "Quality", "int", "3", controls::PropertyEditorHints::range(0, 5));
    addValueRow(m_grid, m_rendering, "Tint", "color", "#E0AF68FF");
    addValueRow(m_grid, m_rendering, "Blend", "enum", "Normal",
        controls::PropertyEditorHints::choices({"Normal", "Additive", "Multiply", "Screen"}));

    m_physics=m_grid->addGroup("Physics");
    m_physics->setDescription("Built on its first expand");
    m_physics->setExpanded(false);
    m_physics->setSearchLabels({"Mass", "Drag", "Kinematic"});
    m_physics->setRowBuilder([this](controls::PropertyGroup *group) {
        ++m_physicsBuilds;
        addValueRow(m_grid, group, "Mass", "float", "1");
        addValueRow(m_grid, group, "Drag", "float", "0.05");
        addValueRow(m_grid, group, "Kinematic", "bool", "0");
    });

    m_states=m_grid->addGroup("States");
    controls::PropertyRow *mixed=addValueRow(m_grid, m_states, "Mixed", "float", "4", controls::PropertyEditorHints(), false);
    mixed->getValueEditor()->setMixed(true);
    controls::PropertyRow *locked=addValueRow(m_grid, m_states, "Read-only", "string", "locked", controls::PropertyEditorHints(), false);
    locked->getValueEditor()->setReadOnly(true);
    controls::PropertyRow *inherited=addValueRow(m_grid, m_states, "Inherited", "int", "12", controls::PropertyEditorHints(), false);
    inherited->getValueEditor()->setInherited(true);
}

controls::PropertyRow *PropertyGridDemo::row(const String &label) const
{
    for(controls::PropertyRow *candidate : m_grid->getRows())
    {
        if(candidate->getLabel()->getText() == label)
            return candidate;
    }
    return nullptr;
}

void PropertyGridDemo::onEdit(event::Info info)
{
    auto *edited=gweni_cast<controls::PropertyRow>(info.control);

    if(!m_follow || !edited)
        return;
    m_status->setText("Last edit: "+edited->getLabel()->getText()+" "+phaseName(info.integer)+" "+info.string);
}

void PropertyGridDemo::onResetTransform(event::Info)
{
    for(controls::PropertyRow *candidate : m_grid->getRows())
    {
        for(controls::Base *at=candidate; at; at=at->getParent())
        {
            if(at == m_transform)
            {
                candidate->resetToDefault();
                break;
            }
        }
    }
}

}//namespace gweni

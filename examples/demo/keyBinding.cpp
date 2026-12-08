/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/keyBinding.h"

#include "gweni/controls/keyBindingEditor.h"
#include "gweni/controls/label.h"
#include "gweni/controls/layout/layout.h"
#include "gweni/controls/properties.h"
#include "gweni/controls/propertyEditors.h"
#include "gweni/controls/propertyGrid.h"
#include "gweni/controls/valueEditor.h"

#include <algorithm>

namespace gweni
{

namespace
{

struct Command
{
    const char *name;
    const char *binding;
    bool captureMouse;
};

const Command Commands[]=
{
    {"Command palette", "Ctrl+Shift+P", false},
    {"Save", "Ctrl+S", false},
    {"Build", "F5", false},
    {"Pan view", "Middle mouse", true},
    {"Toggle comment", "None", false}
};

const char *const GridCommand="Screenshot";

KeyBinding parsed(const char *text)
{
    return KeyBinding::fromText(text).value_or(KeyBinding());
}

}//namespace

GWENI_CONTROL_CONSTRUCTOR(KeyBindingDemo)
{
    setDock(DockPosition::Center);

    controls::Base *column=newChild<controls::Base>();

    column->setDock(DockPosition::Top);
    column->setSizeFlags({SizeFlag::Bloat, SizeFlag::Shrink});
    column->setMargin(Margin(10, 4, 10, 0));

    controls::Label *hint=column->newChild<controls::Label>();

    hint->setText("Click a field (or Return, Space), then press a key; Esc cancels, Backspace clears");
    hint->setDock(DockPosition::Top);
    hint->setMargin(Margin(0, 0, 0, 6));

    for(const Command &command : Commands)
    {
        controls::Base *row=column->newChild<controls::Base>();
        controls::HorizontalLayout *layout=new controls::HorizontalLayout();

        layout->setSpacing(8);
        row->setLayout(layout);
        row->setDock(DockPosition::Top);
        row->setMargin(Margin(0, 0, 0, 2));

        controls::Label *name=row->newChild<controls::Label>();

        name->setText(command.name);
        // the field's height, its text on the field's line (the field's
        // message line below it)
        name->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        name->setSize(120, 20);
        name->setTextAlignment(Alignment::Left|Alignment::CenterV);

        controls::KeyBindingEditor *field=row->newChild<controls::KeyBindingEditor>();

        field->setWidth(200);
        field->setReserveMessageLine(true);
        field->setCaptureMouse(command.captureMouse);
        field->setBinding(parsed(command.binding));
        field->onBindingChanged.add(this, &KeyBindingDemo::onBindingChanged);
        m_fields.push_back(field);
        m_names.push_back(command.name);

        controls::Base *rest=row->newChild<controls::Base>();

        rest->setSizeFlags({SizeFlag::Bloat, SizeFlag::Fixed});
        rest->setHeight(1);
    }

    m_last=column->newChild<controls::Label>();
    m_last->setText("Last change: none yet");
    m_last->setDock(DockPosition::Top);
    m_last->setMargin(Margin(0, 6, 0, 6));

    m_grid=newChild<controls::PropertyGrid>();
    m_grid->setDock(DockPosition::Center);
    m_grid->setMargin(Margin(10, 0, 10, 4));
    m_grid->setSplitWidth(130);
    m_grid->onEdit.add(this, &KeyBindingDemo::onGridEdit);

    controls::PropertyGroup *group=m_grid->addGroup("Capture");

    m_gridRow=m_grid->addRow(group, GridCommand, "key");
    if(auto *gridField=gweni_cast<controls::KeyBindingEditor>(m_gridRow->getEditor()))
    {
        gridField->setReserveMessageLine(true);
        gridField->setBinding(parsed("Ctrl+F12"));
        m_fields.push_back(gridField);
        m_names.push_back(GridCommand);
    }

    m_stamps.assign(m_fields.size(), 0);
    for(size_t i=0; i < m_fields.size(); ++i)
    {
        controls::KeyBindingEditor *field=m_fields[i];

        m_stamps[i]=++m_clock;
        field->setConflictCheck([this, field](const KeyBinding &binding) -> String {
            if(binding.isNone())
                return String();

            const size_t self=std::find(m_fields.begin(), m_fields.end(), field)-m_fields.begin();

            for(size_t j=0; j < m_fields.size(); ++j)
            {
                // the earlier holder keeps it; the later one is in error
                if((j != self) && (m_fields[j]->getBinding() == binding) && (m_stamps[j] < m_stamps[self]))
                    return "Already bound to "+m_names[j];
            }
            return String();
        });
    }
}

void KeyBindingDemo::stamp(controls::KeyBindingEditor *field)
{
    auto found=std::find(m_fields.begin(), m_fields.end(), field);

    if(found != m_fields.end())
        m_stamps[found-m_fields.begin()]=++m_clock;
}

void KeyBindingDemo::recheck()
{
    for(controls::KeyBindingEditor *field : m_fields)
        field->checkConflict();
}

void KeyBindingDemo::onBindingChanged(event::Info info)
{
    auto *field=gweni_cast<controls::KeyBindingEditor>(info.controlCaller);

    if(!field)
        return;

    stamp(field);
    recheck();
    if(!m_labelFollows)
        return;

    auto found=std::find(m_fields.begin(), m_fields.end(), field);

    m_last->setText("Last change: "+m_names[found-m_fields.begin()]+" = "+field->getBinding().toText());
}

// The grid's row: its edits arrive here, a commit once its binding changed.
void KeyBindingDemo::onGridEdit(event::Info info)
{
    if(static_cast<controls::EditPhase>(info.integer) != controls::EditPhase::Commit)
        return;

    auto *field=gweni_cast<controls::KeyBindingEditor>(m_gridRow->getEditor());

    if(!field)
        return;

    stamp(field);
    recheck();
    if(m_labelFollows)
        m_last->setText(String("Last change: ")+GridCommand+" = "+field->getBinding().toText());
}

}//namespace gweni

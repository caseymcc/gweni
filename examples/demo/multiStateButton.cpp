/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#include "demo/multiStateButton.h"

#include "gweni/controls/label.h"
#include "gweni/controls/layout/layout.h"
#include "gweni/controls/multiStateButton.h"

namespace gweni
{

namespace
{

// A section's caption, docked Top in the column.
void caption(controls::Base *column, const char *text)
{
    controls::Label *label=column->newChild<controls::Label>();

    label->setText(text);
    label->setDock(DockPosition::Top);
    label->setMargin(Margin(0, 8, 0, 4));
}

// A row of controls side by side, docked Top in the column.
controls::Base *line(controls::Base *column)
{
    controls::Base *row=column->newChild<controls::Base>();
    controls::HorizontalLayout *layout=new controls::HorizontalLayout();

    layout->setSpacing(16);
    row->setLayout(layout);
    row->setDock(DockPosition::Top);
    return row;
}

// The rest of a row's width, after its controls, so they stay packed.
void endLine(controls::Base *row)
{
    controls::Base *rest=row->newChild<controls::Base>();

    rest->setSizeFlags({SizeFlag::Bloat, SizeFlag::Fixed});
    rest->setHeight(1);
}

}//namespace

GWENI_CONTROL_CONSTRUCTOR(MultiStateButtonDemo)
{
    setDock(DockPosition::Center);

    controls::Base *column=newChild<controls::Base>();

    column->setSizeFlags({SizeFlag::Fixed, SizeFlag::Shrink});
    column->setPos(10, 4);
    column->setWidth(500);

    caption(column, "Visibility (click or Space: next; Shift: previous)");
    {
        controls::Base *row=line(column);

        m_visibility=row->newChild<controls::MultiStateButton>();
        m_visibility->addState({"Shown", "MultiStateShown.png", "MultiStateAccent", "Shown in the viewport"});
        m_visibility->addState({"Hidden", "MultiStateHidden.png", "", "Hidden in the viewport"});
        m_visibility->addState({"Locked", "MultiStateLocked.png", "MultiStateWarning",
            "Shown, and not selectable"});
        endLine(row);
    }

    caption(column, "Snapping mode, text only");
    {
        controls::Base *row=line(column);

        m_snap=row->newChild<controls::MultiStateButton>();
        m_snap->addState({"Snap: off", "", "", "Moves freely"});
        m_snap->addState({"Snap: grid", "", "MultiStateAccent", "Snaps to the grid"});
        m_snap->addState({"Snap: vertex", "", "MultiStateAccent", "Snaps to the nearest vertex"});
        m_snap->addState({"Snap: edge", "", "MultiStateAccent", "Snaps to the nearest edge"});
        endLine(row);
    }

    caption(column, "Disabled");
    {
        controls::Base *row=line(column);

        m_pivot=row->newChild<controls::MultiStateButton>();
        m_pivot->addState({"Pivot: centre", "", "", "Rotates about the selection's centre"});
        m_pivot->addState({"Pivot: origin", "", "MultiStateDanger", "Rotates about each object's origin"});
        m_pivot->setState(1);
        m_pivot->setDisabled(true);
        endLine(row);
    }
}

}//namespace gweni

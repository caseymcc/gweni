/*
 * Gweni
 * Copyright (c) 2010 Facepunch Studios
 * MIT License, see LICENSE
 */
#include "demo/transformEditor.h"

#include <gweni/controls/checkBox.h>
#include <gweni/controls/label.h>
#include <gweni/controls/propertyGrid.h>
#include <gweni/controls/properties.h>
#include <gweni/controls/transformEditor.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/vectorField.h>

#include <cmath>

namespace gweni
{

namespace
{

constexpr double Pi=3.14159265358979323846;

// Euler angles in degrees (X, then Y, then Z, applied in that order) to a
// quaternion (x, y, z, w), and back: the app's conversions, not the editor's.
std::array<double, 4> eulerToQuaternion(const std::array<double, 3> &degrees)
{
    const double hx=degrees[0]*Pi/360.0, hy=degrees[1]*Pi/360.0, hz=degrees[2]*Pi/360.0;
    const double cx=std::cos(hx), sx=std::sin(hx);
    const double cy=std::cos(hy), sy=std::sin(hy);
    const double cz=std::cos(hz), sz=std::sin(hz);

    return {sx*cy*cz-cx*sy*sz, cx*sy*cz+sx*cy*sz, cx*cy*sz-sx*sy*cz, cx*cy*cz+sx*sy*sz};
}

std::array<double, 3> quaternionToEuler(const std::array<double, 4> &q)
{
    const double x=q[0], y=q[1], z=q[2], w=q[3];
    const double sinY=std::max(-1.0, std::min(1.0, 2.0*(w*y-x*z)));

    return {std::atan2(2.0*(w*x+y*z), 1.0-2.0*(x*x+y*y))*180.0/Pi, std::asin(sinY)*180.0/Pi,
        std::atan2(2.0*(w*z+x*y), 1.0-2.0*(y*y+z*z))*180.0/Pi};
}

// Three decimals, as the fields show them: a conversion's rounding noise
// stays out of the values.
double rounded(double value)
{
    const double r=std::round(value*1000.0)/1000.0;

    return (r == 0.0)?0.0:r;
}

}//namespace

GWENI_CONTROL_CONSTRUCTOR(TransformEditorDemo)
{
    setDock(DockPosition::Center);

    controls::Label *title=newChild<controls::Label>();
    title->setText("Transform editor: the scale is linked (the chain toggles it); right-click a field to reset it");
    title->setPos(10, 10);
    title->sizeToContents();

    m_editor=newChild<controls::TransformEditor>();
    m_editor->setPos(10, 36);
    m_editor->setWidth(380);
    m_editor->setSizeFlags({SizeFlag::Fixed, SizeFlag::Elastic});
    m_editor->setSpaces({"World", "Local", "Parent"});
    m_editor->setSpace(1);
    m_editor->setPosition({1.5, 0.0, -2.25});
    m_editor->setEuler({0.0, 45.0, 0.0});
    m_editor->setScale({1.0, 2.0, 1.0});
    for(int i=0; i < controls::TransformEditor::RowCount; ++i)
    {
        const auto row=static_cast<controls::TransformEditor::Row>(i);
        const double one=(row == controls::TransformEditor::Row::Scale)?1.0:0.0;

        m_editor->getRow(row)->setDefault({one, one, one, 0.0});
    }
    m_editor->asValueEditor()->onEdit.add(this, &TransformEditorDemo::onEdited);
    m_editor->onSpaceChanged.add(this, &TransformEditorDemo::onSpace);

    m_mode=newChild<controls::CheckBoxWithLabel>();
    m_mode->label()->setText("Quaternion rotation");
    m_mode->setPos(10, 154);
    m_mode->checkBox()->onCheckChanged.add(this, &TransformEditorDemo::onModeChanged);

    m_status=newChild<controls::Label>();
    m_status->setText("Drag a field, or right-click it to reset");
    m_status->setPos(10, 180);
    m_status->setSize(380, 20);

    m_grid=newChild<controls::PropertyGrid>();
    m_grid->setPos(410, 36);
    m_grid->setSize(420, 200);

    controls::PropertyGroup *group=m_grid->addGroup("Camera");

    controls::PropertyRow *nameRow=m_grid->addRow(group, "Name", "string");
    if(nameRow)
        nameRow->getValueEditor()->setValueText("Main camera");
    m_row=m_grid->addRow(group, "Transform", "transform");
    if(m_row)
        m_row->getValueEditor()->setValueText("0, 1.6, -5; 10, 0, 0; 1, 1, 1");
}

void TransformEditorDemo::setQuaternion(bool quaternion)
{
    using Mode=controls::TransformEditor::RotationMode;

    if(quaternion == (m_editor->getRotationMode() == Mode::Quaternion))
        return;

    if(quaternion)
    {
        std::array<double, 4> q=eulerToQuaternion(m_editor->getEuler());

        for(double &v : q)
            v=rounded(v);
        m_editor->setQuaternion(q);
        m_editor->setRotationMode(Mode::Quaternion);
    }
    else
    {
        std::array<double, 3> e=quaternionToEuler(m_editor->getQuaternion());

        for(double &v : e)
            v=rounded(v);
        m_editor->setEuler(e);
        m_editor->setRotationMode(Mode::Euler);
    }
    m_mode->checkBox()->setChecked(quaternion, false);
}

void TransformEditorDemo::onModeChanged(event::Info)
{
    setQuaternion(m_mode->checkBox()->isChecked());
}

void TransformEditorDemo::onEdited(event::Info info)
{
    if(!m_follow || static_cast<controls::EditPhase>(info.integer) != controls::EditPhase::Commit)
        return;

    controls::TransformEditor::Row row;

    if(m_editor->rowOf(info.control, row))
        m_status->setText(String("Edited ")+controls::TransformEditor::rowName(row)+": "
            +m_editor->getRow(row)->asValueEditor()->valueText());
}

void TransformEditorDemo::onSpace(event::Info info)
{
    if(m_follow)
        m_status->setText("Space: "+m_editor->getSpaces().at(info.integer));
}

}//namespace gweni

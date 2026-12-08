/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/transformEditor.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/label.h>
#include <gweni/controls/segmentedButtons.h>
#include <gweni/controls/vectorField.h>

#include <algorithm>

namespace gweni
{
namespace controls
{

namespace
{

//! \p text's comma-separated numbers into \p values; false unless there are
//! exactly \p count of them.
bool parseNumbers(const String &text, int count, std::array<double, 4> &values)
{
    size_t start=0;

    for(int i=0; i < count; ++i)
    {
        const size_t comma=text.find(',', start);
        const bool last=(i == count-1);

        if(last != (comma == String::npos))
            return false;
        if(!DragNumber::parseNumber(text.substr(start, last?String::npos:comma-start), values[size_t(i)]))
            return false;
        start=comma+1;
    }
    return true;
}

}//namespace

GWENI_CONTROL_CONSTRUCTOR(TransformEditor)
{
    // its rows' size
    setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});

    for(int i=0; i < RowCount; ++i)
    {
        Label *label=newChild<Label>();

        label->setPlacement(Placement::Owner);
        label->setText(rowName(static_cast<Row>(i)));
        m_labels[i]=label;

        VectorField *field=newChild<VectorField>();

        field->setPlacement(Placement::Owner);
        // its fields' minimum wide, as high as a row
        field->setSizeFlags({SizeFlag::Elastic, SizeFlag::Fixed});
        field->setHeight(RowHeight);
        field->setComponentCount(3);
        field->setAxisTags(true);
        field->onChanged.add(this, &TransformEditor::onFieldChanged);
        field->asValueEditor()->onEdit.add(this, &TransformEditor::onFieldEdit);
        m_fields[i]=field;
    }
    // scale linked
    m_fields[static_cast<int>(Row::Scale)]->setValues({1.0, 1.0, 1.0, 0.0}, false);
    m_fields[static_cast<int>(Row::Scale)]->setLinked(true);
    m_fields[static_cast<int>(Row::Scale)]->setShowLinkToggle(true);

    m_edits.setFormatter([this]() {
        String text;

        for(int i=0; i < RowCount; ++i)
        {
            if(i)
                text+="; ";
            text+=m_fields[i]->asValueEditor()->valueText();
        }
        return text;
    });
    m_edits.setParser([this](const String &text) {
        std::array<double, 4> values[RowCount];
        size_t start=0;

        for(int i=0; i < RowCount; ++i)
        {
            const size_t semicolon=text.find(';', start);
            const bool last=(i == RowCount-1);

            if(last != (semicolon == String::npos))
                return false;
            values[i]={0.0, 0.0, 0.0, 0.0};
            if(!parseNumbers(text.substr(start, last?String::npos:semicolon-start),
                m_fields[i]->getComponentCount(), values[i]))
                return false;
            start=semicolon+1;
        }

        // the setters fire nothing: a paste, the user's, fires onChanged
        const bool pasting=m_edits.isPasting();

        for(int i=0; i < RowCount; ++i)
        {
            if(pasting)
                m_fields[i]->asValueEditor()->setMixed(false);
            m_fields[i]->setValues(values[i], pasting);
        }
        keepRotation();
        syncMixed();
        return true;
    });
    m_edits.setStateHandler([this](ValueEditor::State state) {
        for(int i=0; i < RowCount; ++i)
        {
            ValueEditor *row=m_fields[i]->asValueEditor();

            if(state == ValueEditor::State::ReadOnly)
                row->setReadOnly(m_edits.isReadOnly());
            else if(state == ValueEditor::State::Inherited)
                row->setInherited(m_edits.isInherited());
            else if(!m_syncingMixed)
                row->setMixed(m_edits.isMixed());
        }
        if(m_spaces && (state == ValueEditor::State::ReadOnly))
            m_spaces->asValueEditor()->setReadOnly(m_edits.isReadOnly());
    });
}

const char *TransformEditor::rowName(Row row)
{
    switch(row)
    {
    case Row::Position:
        return "Position";
    case Row::Rotation:
        return "Rotation";
    case Row::Scale:
        return "Scale";
    }
    return "";
}

void TransformEditor::setPosition(const std::array<double, 3> &position)
{
    m_fields[static_cast<int>(Row::Position)]->setValues({position[0], position[1], position[2], 0.0}, false);
}

std::array<double, 3> TransformEditor::getPosition() const
{
    const std::array<double, 4> values=m_fields[static_cast<int>(Row::Position)]->getValues();

    return {values[0], values[1], values[2]};
}

void TransformEditor::setScale(const std::array<double, 3> &scale)
{
    m_fields[static_cast<int>(Row::Scale)]->setValues({scale[0], scale[1], scale[2], 0.0}, false);
}

std::array<double, 3> TransformEditor::getScale() const
{
    const std::array<double, 4> values=m_fields[static_cast<int>(Row::Scale)]->getValues();

    return {values[0], values[1], values[2]};
}

void TransformEditor::setEuler(const std::array<double, 3> &degrees)
{
    m_euler=degrees;
    if(m_mode == RotationMode::Euler)
        showRotation();
}

std::array<double, 3> TransformEditor::getEuler() const
{
    return m_euler;
}

void TransformEditor::setQuaternion(const std::array<double, 4> &quaternion)
{
    m_quaternion=quaternion;
    if(m_mode == RotationMode::Quaternion)
        showRotation();
}

std::array<double, 4> TransformEditor::getQuaternion() const
{
    return m_quaternion;
}

void TransformEditor::setRotationMode(RotationMode mode)
{
    if(mode == m_mode)
        return;

    VectorField *rotation=m_fields[static_cast<int>(Row::Rotation)];

    // an edit in progress keeps what it reached
    if(m_edits.editPart() == rotation)
        m_edits.commit();
    m_mode=mode;
    rotation->setComponentCount(mode == RotationMode::Euler?3:4);
    showRotation();
}

void TransformEditor::showRotation()
{
    VectorField *rotation=m_fields[static_cast<int>(Row::Rotation)];

    if(m_mode == RotationMode::Euler)
        rotation->setValues({m_euler[0], m_euler[1], m_euler[2], 0.0}, false);
    else
        rotation->setValues(m_quaternion, false);
}

void TransformEditor::keepRotation()
{
    const std::array<double, 4> values=m_fields[static_cast<int>(Row::Rotation)]->getValues();

    if(m_mode == RotationMode::Euler)
        m_euler={values[0], values[1], values[2]};
    else
        m_quaternion=values;
}

void TransformEditor::setSpaces(const std::vector<String> &names)
{
    if(names == m_spaceNames)
        return;

    m_spaceNames=names;
    if(names.empty())
    {
        delete m_spaces;
        m_spaces=nullptr;
        invalidate();
        return;
    }

    if(!m_spaces)
    {
        m_spaces=newChild<SegmentedButtons>();
        m_spaces->setPlacement(Placement::Owner);
        m_spaces->setDisabled(isDisabled());
        m_spaces->asValueEditor()->setReadOnly(m_edits.isReadOnly());
        m_spaces->asValueEditor()->onEdit.add(this, &TransformEditor::onSpaceEdit);
        // first, above the rows
        m_spaces->sendToBack();
    }

    const int selected=std::max(0, m_spaces->getSelectedIndex());
    const int count=static_cast<int>(names.size());

    // the segments there renamed, the rest added or removed
    while(m_spaces->segmentCount() > count)
        m_spaces->removeSegment(m_spaces->segmentCount()-1);
    for(int i=0; i < count; ++i)
    {
        if(i < m_spaces->segmentCount())
            m_spaces->getSegment(i)->setText(names[size_t(i)]);
        else
            m_spaces->addSegment(names[size_t(i)]);
    }
    m_spaces->setSelected(std::min(selected, count-1), true);
    invalidate();
}

void TransformEditor::setSpace(int index)
{
    if(m_spaces && (index >= 0) && (index < m_spaces->segmentCount()))
        m_spaces->setSelected(index, true);
}

int TransformEditor::getSpace() const
{
    return m_spaces?m_spaces->getSelectedIndex():-1;
}

int TransformEditor::rowIndex(const Base *control) const
{
    for(const Base *at=control; at; at=at->getParent())
    {
        for(int i=0; i < RowCount; ++i)
        {
            if(m_fields[i] == at)
                return i;
        }
        if(at == this)
            break;
    }
    return -1;
}

bool TransformEditor::rowOf(const Base *control, Row &row) const
{
    const int index=rowIndex(control);

    if(index < 0)
        return false;
    row=static_cast<Row>(index);
    return true;
}

void TransformEditor::setDisabled(bool active)
{
    if(active == isDisabled())
        return;

    ParentClass::setDisabled(active);
    for(int i=0; i < RowCount; ++i)
    {
        m_labels[i]->setDisabled(active);
        m_fields[i]->setDisabled(active);
    }
    if(m_spaces)
        m_spaces->setDisabled(active);
}

void TransformEditor::syncMixed()
{
    bool all=true;
    bool any=false;

    for(int i=0; i < RowCount; ++i)
    {
        ValueEditor *row=m_fields[i]->asValueEditor();
        const bool mixed=row->isMixed() || row->isPartlyMixed();

        all=all && row->isMixed();
        any=any || mixed;
    }

    m_syncingMixed=true;
    m_edits.setMixed(all);
    m_syncingMixed=false;
    m_edits.setPartlyMixed(any && !all);
}

void TransformEditor::onFieldChanged(event::Info info)
{
    const int index=rowIndex(info.controlCaller);

    if(index < 0)
        return;
    if(index == static_cast<int>(Row::Rotation))
        keepRotation();

    event::Info changed(m_fields[index]);

    changed.integer=static_cast<size_t>(index);
    onChanged.call(this, changed);
}

void TransformEditor::onFieldEdit(event::Info info)
{
    Base *row=info.controlCaller;

    switch(static_cast<EditPhase>(info.integer))
    {
    case EditPhase::Begin:
        m_edits.begin(row);
        break;
    case EditPhase::Update:
        syncMixed();
        m_edits.update(row);
        break;
    case EditPhase::Commit:
        syncMixed();
        m_edits.commit();
        break;
    case EditPhase::Cancel:
        // the row has put its values back
        keepRotation();
        syncMixed();
        m_edits.cancel();
        break;
    }
}

// The segments' own edit is a discrete one after the user's choice: its
// Commit is the choice made.
void TransformEditor::onSpaceEdit(event::Info info)
{
    if(static_cast<EditPhase>(info.integer) != EditPhase::Commit)
        return;

    event::Info changed(m_spaces);

    changed.integer=static_cast<size_t>(std::max(0, m_spaces->getSelectedIndex()));
    onSpaceChanged.call(this, changed);
}

void TransformEditor::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    const Padding &padding=getPadding();

    if(dim == Dim::X)
    {
        // the rotation row at its quaternion's four components in either
        // mode, so a mode switch keeps the editor's width
        const int quaternion=4*(VectorField::MinFieldWidth+VectorField::TagWidth)+3*VectorField::Gap;
        int width=LabelWidth+LabelGap+quaternion;

        for(int i=0; i < RowCount; ++i)
            width=std::max(width, LabelWidth+LabelGap+m_fields[i]->getPreferredSize().width);
        if(m_spaces)
            width=std::max(width, m_spaces->getPreferredSize().width);
        m_preferredSize.width=preferredFromContent(width+padding.left+padding.right, Dim::X);
        return;
    }

    int height=RowCount*RowHeight+(RowCount-1)*RowGap;

    if(m_spaces)
        height+=m_spaces->getPreferredSize().height+RowGap;
    m_preferredSize.height=preferredFromContent(height+padding.top+padding.bottom, Dim::Y);
}

void TransformEditor::layout(skin::Base *skin)
{
    ParentClass::layout(skin);

    const Padding &padding=getPadding();
    const int width=std::max(0, getWidth()-padding.left-padding.right);
    int y=padding.top;

    if(m_spaces)
    {
        const Size size=m_spaces->getPreferredSize();

        placeChild(m_spaces, padding.left, y, std::min(size.width, width), size.height);
        y+=size.height+RowGap;
    }
    for(int i=0; i < RowCount; ++i)
    {
        placeChild(m_labels[i], padding.left, y, std::min(LabelWidth, width), RowHeight);
        placeChild(m_fields[i], padding.left+LabelWidth+LabelGap, y,
            std::max(0, width-LabelWidth-LabelGap), RowHeight);
        y+=RowHeight+RowGap;
    }
}

}//namespace controls
}//namespace gweni

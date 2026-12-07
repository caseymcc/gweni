/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/gweni.h>
#include <gweni/utility.h>
#include <gweni/skin.h>
#include <gweni/controls/numericUpDown.h>
#include <gweni/inputHandler.h>
#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace gweni
{
namespace controls
{


GWENI_CONTROL_CONSTRUCTOR(NumericUpDown)
{
    setSize(100, 20);
    controls::Base *splitter=newChild<controls::Base>();
    splitter->setDock(DockPosition::Right);
    splitter->setWidth(13);
    NumericUpDownButton_Up *buttonUp=splitter->newChild<NumericUpDownButton_Up>();
    buttonUp->onPressCaller.add(this, &NumericUpDown::onButtonUp);
    buttonUp->setTabable(false);
    buttonUp->setDock(DockPosition::Top);
    // the top half of the 16 inside the 20 high box's padding
    buttonUp->setHeight(8);
    NumericUpDownButton_Down *buttonDown=splitter->newChild<NumericUpDownButton_Down>();
    buttonDown->onPressCaller.add(this, &NumericUpDown::onButtonDown);
    buttonDown->setTabable(false);
    buttonDown->setDock(DockPosition::Center);
    buttonDown->setHeight(8);
    buttonUp->setPadding(Padding(0, 1, 1, 0));
    m_max=100;
    m_min=0;
    m_lastNumber=0;
    setText("0");

    m_edits.setFormatter([this]() { return toString(getIntValue()); });
    m_edits.setParser([this](const String &text) {
        const char *start=text.c_str();
        char *end=nullptr;

        errno=0;
        const long value=std::strtol(start, &end, 10);
        while(end && *end == ' ')
            ++end;
        if(end == start || errno == ERANGE || !end || *end != '\0')
            return false;
        setIntValue(static_cast<int>(value));
        return true;
    });
}

void NumericUpDown::stepBy(int direction)
{
    // read-only (not editable) or disabled, the buttons and keys step nothing
    if(!isEditable() || isDisabled())
        return;

    // a step from mixed starts at the value beneath, shown again
    const bool unmixed=m_edits.isMixed();

    m_edits.setMixed(false);

    const int before=getIntValue();
    const int step=input::isShiftDown()?10:1;

    setIntValue(getIntValueUnclamped()+direction*step);
    if(getIntValue() != before || unmixed)
        m_edits.discrete();
}

void NumericUpDown::onButtonUp(event::Info)
{
    stepBy(1);
}

void NumericUpDown::onButtonDown(event::Info)
{
    stepBy(-1);
}

int NumericUpDown::getIntValueUnclamped()
{
    // mixed, the box shows no text: the value beneath
    if(m_edits.isMixed())
        return m_lastNumber;
    return static_cast<int>(std::lround(GetFloatFromText()));
}

int NumericUpDown::getIntValue()
{
    return clamp(getIntValueUnclamped(), m_min, m_max);
}

void NumericUpDown::setMin(int i)
{
    m_min=i;
}

void NumericUpDown::setMax(int i)
{
    m_max=i;
}

void NumericUpDown::setIntValue(int i)
{
    i=clamp(i, m_min, m_max);

    setText(toString(i));

    if(m_lastNumber != i)
    {
        m_lastNumber=i;
        onChange();
    }
}

void NumericUpDown::onChange()
{
    onChanged.call(this);
}

void NumericUpDown::onEnter()
{
    const String before=getText();

    setIntValue(getIntValueUnclamped());
    // the typed value clamped: one more change of the edit Return commits
    if(m_edits.isEditing() && getText() != before)
        m_edits.update();
    ParentClass::onEnter();
}

}//namespace controls
}//namespace gweni

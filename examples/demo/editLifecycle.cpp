/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/editLifecycle.h"
#include "gweni/controls/button.h"
#include "gweni/controls/checkBox.h"
#include "gweni/controls/colorEdit.h"
#include "gweni/controls/comboBox.h"
#include "gweni/controls/dateEdit.h"
#include "gweni/controls/dragNumber.h"
#include "gweni/controls/horizontalSlider.h"
#include "gweni/controls/knob.h"
#include "gweni/controls/label.h"
#include "gweni/controls/numericUpDown.h"
#include "gweni/controls/rangeSlider.h"
#include "gweni/controls/segmentedButtons.h"
#include "gweni/controls/switch.h"
#include "gweni/controls/textBox.h"
#include "gweni/controls/timeEdit.h"
#include "gweni/controls/valueEditor.h"
#include "gweni/controls/vectorField.h"
#include "gweni/gweni.h"

namespace gweni
{

namespace
{
const char *const PhaseNames[]={"Begin", "Update", "Commit", "Cancel"};

//! Where the column's editors start, and the log.
constexpr int EditorX=110;
constexpr int LogX=440;
}

// Each editor at a fixed place after its caption, its onEdit logged; the
// log, a Label a line, right of them.
GWENI_CONTROL_CONSTRUCTOR(EditLifecycleDemo)
{
    setDock(DockPosition::Center);

    int y=10;
    auto add=[&](const char *caption, controls::Base *editor, int width, int height)
    {
        controls::Label *label=newChild<controls::Label>();

        label->setText(caption);
        label->setPos(10, y+3);
        editor->setPos(EditorX, y);
        if(width > 0)
            editor->setSize(width, height);
        if(controls::ValueEditor *edits=editor->asValueEditor())
            edits->onEdit.add(this, &EditLifecycleDemo::edited);
        m_editors.push_back(editor);
        m_names.push_back(caption);
        y+=std::max(height, 20)+8;
    };

    auto *number=newChild<controls::DragNumber>();
    number->setNumber(1.5);
    add("DragNumber", number, 120, 20);

    auto *slider=newChild<controls::HorizontalSlider>();
    slider->setRange(0, 100);
    slider->setFloatValue(40);
    add("Slider", slider, 200, 20);

    auto *range=newChild<controls::RangeSlider>();
    range->setRange(0, 100);
    range->setValues(20, 70);
    add("RangeSlider", range, 200, 24);

    auto *vector=newChild<controls::VectorField>();
    vector->setComponentCount(3);
    vector->setAxisTags(true);
    vector->setValues({1.0, 2.0, 3.0, 0.0}, false);
    add("VectorField", vector, 300, 20);

    auto *numeric=newChild<controls::NumericUpDown>();
    numeric->setMax(100);
    numeric->setIntValue(5);
    add("NumericUpDown", numeric, 80, 20);

    auto *text=newChild<controls::TextBox>();
    text->setText("Type here");
    text->setEscapeCancelsEdit(true);
    add("TextBox", text, 200, 20);

    auto *toggle=newChild<controls::Switch>();
    toggle->setText("Enabled");
    add("Switch", toggle, 0, 20);

    auto *check=newChild<controls::CheckBoxWithLabel>();
    check->label()->setText("Visible");
    add("CheckBox", check, 200, 19);

    auto *segments=newChild<controls::SegmentedButtons>();
    for(const char *name : {"Day", "Week", "Month"})
        segments->addSegment(name);
    add("Segments", segments, 0, 24);

    auto *combo=newChild<controls::ComboBox>();
    for(const char *name : {"Linear", "Smooth", "Constant"})
        combo->addItem(name);
    add("ComboBox", combo, 140, 20);

    auto *color=newChild<controls::ColorEdit>();
    color->setColor(Color(122, 162, 247, 255), false);
    add("ColorEdit", color, 0, 20);

    auto *date=newChild<controls::DateEdit>();
    date->setDate(Date(2026, 12, 7));
    add("DateEdit", date, 0, 20);

    auto *time=newChild<controls::TimeEdit>();
    time->setTime(TimeOfDay(14, 30));
    add("TimeEdit", time, 0, 20);

    auto *knob=newChild<controls::Knob>();
    knob->setRange(0, 10);
    knob->setNumber(4);
    add("Knob", knob, 0, 80);

    // the app's own sets: they log nothing
    auto *resetButton=newChild<controls::Button>();
    resetButton->setText("Reset (the app's sets)");
    resetButton->setPos(10, y);
    resetButton->setSize(180, 22);
    resetButton->onPressCaller.add(this, &EditLifecycleDemo::reset);

    controls::Label *heading=newChild<controls::Label>();
    heading->setText("onEdit, newest last:");
    heading->setPos(LogX, 10);
    for(size_t i=0; i < m_log.size(); ++i)
    {
        m_log[i]=newChild<controls::Label>();
        m_log[i]->setText(" ");
        m_log[i]->setPos(LogX, 32+int(i)*18);
    }
}

std::string EditLifecycleDemo::logLine(size_t i) const
{
    return (i < m_log.size())?m_log[i]->getText():std::string();
}

void EditLifecycleDemo::log(const std::string &line)
{
    for(size_t i=0; i+1 < m_log.size(); ++i)
        m_log[i]->setText(m_log[i+1]->getText());
    m_log.back()->setText(line);
}

void EditLifecycleDemo::edited(event::Info info)
{
    std::string line;

    for(size_t i=0; i < m_editors.size(); ++i)
    {
        if(m_editors[i] == info.controlCaller)
            line=m_names[i];
    }
    line+=": ";
    line+=PhaseNames[std::min<size_t>(info.integer, 3)];
    // a composite's part
    if(info.control && (info.control != info.controlCaller))
        line+=std::string(" (")+info.control->getTypeName()+")";
    if(info.integer == size_t(controls::EditPhase::Commit))
        line+=" = "+info.controlCaller->asValueEditor()->valueText();
    log(line);
}

void EditLifecycleDemo::reset(event::Info)
{
    // the app's sets: each fires its change event as it always has, and no
    // onEdit
    for(controls::Base *editor : m_editors)
    {
        if(auto *number=gweni_cast<controls::DragNumber>(editor))
            number->setNumber(1.5);
        else if(auto *slider=gweni_cast<controls::HorizontalSlider>(editor))
            slider->setFloatValue(40);
        else if(auto *knob=gweni_cast<controls::Knob>(editor))
            knob->setNumber(4);
        else if(auto *toggle=gweni_cast<controls::Switch>(editor))
            toggle->setOn(false);
    }
    log("Reset: the app's sets, no onEdit");
}

}//namespace gweni

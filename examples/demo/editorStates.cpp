/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/editorStates.h"
#include "gweni/controls/checkBox.h"
#include "gweni/controls/colorEdit.h"
#include "gweni/controls/comboBox.h"
#include "gweni/controls/dragNumber.h"
#include "gweni/controls/horizontalSlider.h"
#include "gweni/controls/knob.h"
#include "gweni/controls/label.h"
#include "gweni/controls/numericUpDown.h"
#include "gweni/controls/searchComboBox.h"
#include "gweni/controls/switch.h"
#include "gweni/controls/textBox.h"
#include "gweni/controls/valueEditor.h"
#include "gweni/controls/vectorField.h"
#include "gweni/gweni.h"

namespace gweni
{

namespace
{
const char *const RowNames[]={"DragNumber", "Slider", "Knob", "NumericUpDown", "VectorField", "CheckBox", "Switch",
    "ComboBox", "SearchComboBox", "ColorEdit", "TextBox"};
const char *const ColumnNames[]={"As it is", "Mixed", "Read-only", "Inherited", "Disabled"};

//! The captions' column, then a column per state.
constexpr int CaptionX=10;
constexpr int FirstColumnX=124;
constexpr int ColumnWidth=150;
//! The editors' width in a column, where they take one.
constexpr int EditorWidth=136;
constexpr int HeaderY=10;
constexpr int FirstRowY=34;
constexpr int RowGap=8;
}

const char *EditorStatesDemo::rowName(int row)
{
    return (row >= 0 && row < RowCount)?RowNames[row]:"";
}

// One editor of a row, its value set by the app; a row's editors are made
// alike, so only the state tells them apart.
controls::Base *EditorStatesDemo::makeEditor(int row)
{
    switch(row)
    {
    case DragNumberRow:
    {
        auto *number=newChild<controls::DragNumber>();
        number->setRange(0, 100);
        number->setNumber(42.5, false);
        number->setSize(EditorWidth, 20);
        return number;
    }
    case SliderRow:
    {
        auto *slider=newChild<controls::HorizontalSlider>();
        slider->setRange(0, 100);
        slider->setFloatValue(40);
        // its value as text, which the inherited look dims
        slider->setValueFormat("%.0f");
        slider->setSize(EditorWidth, 20);
        return slider;
    }
    case KnobRow:
    {
        auto *knob=newChild<controls::Knob>();
        knob->setDiameter(32);
        knob->setRange(0, 10);
        knob->setNumber(4, false);
        return knob;
    }
    case NumericRow:
    {
        auto *numeric=newChild<controls::NumericUpDown>();
        numeric->setMax(100);
        numeric->setIntValue(5);
        numeric->setSize(80, 20);
        return numeric;
    }
    case VectorRow:
    {
        auto *vector=newChild<controls::VectorField>();
        vector->setComponentCount(3);
        vector->setValues({1.0, 2.0, 3.0, 0.0}, false);
        vector->setSize(EditorWidth, 20);
        return vector;
    }
    case CheckBoxRow:
    {
        auto *check=newChild<controls::CheckBoxWithLabel>();
        check->label()->setText("Visible");
        check->checkBox()->setChecked(true, false);
        check->setSize(EditorWidth, 19);
        return check;
    }
    case SwitchRow:
    {
        auto *toggle=newChild<controls::Switch>();
        toggle->setText("Enabled");
        toggle->setOn(true, false);
        return toggle;
    }
    case ComboBoxRow:
    {
        auto *combo=newChild<controls::ComboBox>();
        combo->addItem("Linear");
        controls::MenuItem *smooth=combo->addItem("Smooth");
        combo->addItem("Constant");
        combo->selectItem(smooth, false);
        combo->setSize(EditorWidth, 20);
        return combo;
    }
    case SearchComboRow:
    {
        auto *search=newChild<controls::SearchComboBox>();
        for(const char *name : {"Alpha", "Beta", "Gamma"})
            search->addOption(name);
        search->setSelectedIndex(1);
        search->setSize(EditorWidth, 20);
        return search;
    }
    case ColorEditRow:
    {
        auto *color=newChild<controls::ColorEdit>();
        color->setMode(controls::ColorEditMode::Hex);
        color->setColor(Color(122, 162, 247, 255), false);
        return color;
    }
    case TextBoxRow:
    default:
    {
        auto *text=newChild<controls::TextBox>();
        text->setText("Untitled");
        text->setSize(EditorWidth, 20);
        return text;
    }
    }
}

// The headers, then each row: its caption and an editor per state.
GWENI_CONTROL_CONSTRUCTOR(EditorStatesDemo)
{
    setDock(DockPosition::Center);

    for(int column=0; column < ColumnCount; ++column)
    {
        controls::Label *header=newChild<controls::Label>();

        header->setText(ColumnNames[column]);
        header->setPos(FirstColumnX+column*ColumnWidth, HeaderY);
    }

    int y=FirstRowY;

    for(int row=0; row < RowCount; ++row)
    {
        controls::Label *caption=newChild<controls::Label>();
        int height=20;

        caption->setText(RowNames[row]);
        caption->setPos(CaptionX, y+3);
        for(int column=0; column < ColumnCount; ++column)
        {
            controls::Base *editor=makeEditor(row);

            editor->setPos(FirstColumnX+column*ColumnWidth, y);
            m_editors[row][column]=editor;

            controls::ValueEditor *edits=editor->asValueEditor();

            switch(column)
            {
            case Mixed:     edits->setMixed(true); break;
            case ReadOnly:  edits->setReadOnly(true); break;
            case Inherited: edits->setInherited(true); break;
            case Disabled:  editor->setDisabled(true); break;
            default: break;
            }
            // a Knob's height is its dial's and its value text's
            if(row == KnobRow)
                height=56;
        }
        y+=height+RowGap;
    }
}

}//namespace gweni

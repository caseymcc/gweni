/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_editor_states_example_h_
#define _gweni_editor_states_example_h_

#include <gweni/controls/base.h>

#include <array>
#include <vector>

namespace gweni
{

//! The value editors' states (docs/architecture.md -> "Editor states"): a
//! grid with a row per editor (DragNumber, Slider, Knob, NumericUpDown,
//! VectorField, CheckBox, Switch, ComboBox, SearchComboBox, ColorEdit and
//! TextBox) and a column per state, the editor as it is, mixed (ValueEditor::
//! setMixed: "—" or an indeterminate look, the value beneath kept), read-only,
//! inherited (its family's dimmer look) and disabled. Every editor of a row
//! holds the same value. ControlTest's --list, not the shell; --scenario
//! editor-states sets and clears each state on the first column.
class EditorStatesDemo: public controls::Base
{
public:
    GWENI_CONTROL(EditorStatesDemo, controls::Base);

public:
    enum Column { Normal, Mixed, ReadOnly, Inherited, Disabled, ColumnCount };

    //! The rows' editors, top to bottom.
    enum Row { DragNumberRow, SliderRow, KnobRow, NumericRow, VectorRow, CheckBoxRow, SwitchRow, ComboBoxRow,
        SearchComboRow, ColorEditRow, TextBoxRow, RowCount };

    //! The editor of a row in a column (asValueEditor() is never null).
    controls::Base *editor(int row, int column) const { return m_editors[row][column]; }
    //! The row's name, as its caption shows it.
    static const char *rowName(int row);

private:
    controls::Base *makeEditor(int row);

    std::array<std::array<controls::Base *, ColumnCount>, RowCount> m_editors={};
};

}//namespace gweni

#endif//_gweni_editor_states_example_h_

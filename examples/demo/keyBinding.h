/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_keybinding_example_h_
#define _gweni_keybinding_example_h_

#include <gweni/controls/base.h>

#include <vector>

namespace gweni
{
namespace controls
{
class KeyBindingEditor;
class Label;
class PropertyGrid;
class PropertyRow;
}

//! KeyBindingEditors: a few commands' shortcuts (Pan view's with the mouse),
//! each conflict-checked against the others, and a PropertyGrid with a `key`
//! row checked against them too. A binding another command already holds is
//! an error on the field that took it later ("Already bound to Save"), so a
//! conflict shown or cleared writes that field alone; each field reserves
//! its message line, so a message moves nothing. A label names the last
//! change.
class KeyBindingDemo: public controls::Base
{
public:
    GWENI_CONTROL(KeyBindingDemo, controls::Base);

public:
    //! The command fields, in order: Command palette (Ctrl+Shift+P), Save
    //! (Ctrl+S), Build (F5), Pan view (Middle mouse, captureMouse) and
    //! Toggle comment (None).
    const std::vector<controls::KeyBindingEditor *> &fields() const { return m_fields; }
    controls::KeyBindingEditor *field(size_t i) const { return m_fields[i]; }
    controls::PropertyGrid *grid() const { return m_grid; }
    //! The grid's Screenshot row, a `key` row (Ctrl+F12), the last field.
    controls::PropertyRow *gridRow() const { return m_gridRow; }
    //! Whether the last-change label follows the user's changes (true): a
    //! test turns it off to see a change's writes alone.
    void setLabelFollows(bool follows) { m_labelFollows=follows; }

private:
    void onBindingChanged(event::Info info);
    void onGridEdit(event::Info info);
    //! Asks every field's conflict check again.
    void recheck();
    //! The fields checked against each other, the grid's included.
    std::vector<controls::KeyBindingEditor *> checked() const;
    //! When each field last took its binding, for which of two holders is
    //! the later one.
    void stamp(controls::KeyBindingEditor *field);

    std::vector<controls::KeyBindingEditor *> m_fields;
    std::vector<String> m_names;
    controls::PropertyGrid *m_grid=nullptr;
    controls::PropertyRow *m_gridRow=nullptr;
    controls::Label *m_last=nullptr;
    std::vector<unsigned int> m_stamps;
    unsigned int m_clock=0;
    bool m_labelFollows=true;
};

}//namespace gweni

#endif//_gweni_keybinding_example_h_

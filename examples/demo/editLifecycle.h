/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_edit_lifecycle_example_h_
#define _gweni_edit_lifecycle_example_h_

#include <gweni/controls/base.h>

#include <array>
#include <string>
#include <vector>

namespace gweni
{
namespace controls
{
class Label;
}

//! The user-edit lifecycle to watch by hand (docs/architecture.md -> "The
//! edit lifecycle"): a column of value editors, each after a Label naming it,
//! and a log of every phase their onEdit fires ("Knob: Begin", "ColorEdit:
//! Update (TextBoxNumeric)"), newest last. A drag is a Begin, Updates and a
//! Commit, Escape during it a Cancel, a key step or a pick the three in one;
//! the app's own sets (the Reset button) log nothing. ControlTest's --list,
//! not the shell.
class EditLifecycleDemo: public controls::Base
{
public:
    GWENI_CONTROL(EditLifecycleDemo, controls::Base);

public:
    static constexpr int LogLines=16;

    //! The editors, in the column's order.
    const std::vector<controls::Base *> &editors() const { return m_editors; }
    //! The log's lines, oldest first.
    std::string logLine(size_t i) const;

    void log(const std::string &line);

private:
    void edited(event::Info info);
    void reset(event::Info info);

    std::vector<controls::Base *> m_editors;
    std::vector<std::string> m_names;
    std::array<controls::Label *, LogLines> m_log={};
};

}//namespace gweni

#endif//_gweni_edit_lifecycle_example_h_

/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_terminal_example_h_
#define _gweni_terminal_example_h_

#include <gweni/controls/terminal.h>

namespace gweni
{

//! A Terminal (controls::Terminal) filling the demo, fed a byte stream of its
//! own: the 16 colours as foregrounds and backgrounds, each attribute, the
//! 256-colour cube and greys, a 24-bit ramp and a prompt with the cursor.
class TerminalDemo: public controls::Base
{
public:
    GWENI_CONTROL(TerminalDemo, controls::Base);

public:
    controls::Terminal *terminal() const { return m_terminal; }

    //! The sample's bytes
    static std::string sampleStream();

private:
    controls::Terminal *m_terminal=nullptr;
};

}//namespace gweni

#endif//_gweni_terminal_example_h_

/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */

#ifndef _gweni_multistatebutton_example_h_
#define _gweni_multistatebutton_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class MultiStateButton;
}

//! MultiStateButtons: a visibility button with icons (shown, hidden,
//! locked), a text-only snapping mode button and a disabled pivot button.
class MultiStateButtonDemo: public controls::Base
{
public:
    GWENI_CONTROL(MultiStateButtonDemo, controls::Base);

public:
    //! The parts a test drives.
    controls::MultiStateButton *visibilityButton() const { return m_visibility; }
    controls::MultiStateButton *snapButton() const { return m_snap; }
    controls::MultiStateButton *pivotButton() const { return m_pivot; }

private:
    controls::MultiStateButton *m_visibility=nullptr;
    controls::MultiStateButton *m_snap=nullptr;
    controls::MultiStateButton *m_pivot=nullptr;
};

}//namespace gweni

#endif//_gweni_multistatebutton_example_h_

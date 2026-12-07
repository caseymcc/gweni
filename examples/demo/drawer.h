/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_drawer_example_h_
#define _gweni_drawer_example_h_

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{
class Button;
class Drawer;
class Label;
}

//! Drawers on three edges of an editor's page: an asset browser on the left
//! in Overlay mode (an icon strip of two buttons; its content slides over the
//! viewport), a timeline at the bottom and an inspector on the right in Push
//! mode (a header and a strip: opening one lays the viewport out again). The
//! viewport in the middle has a Button and a label saying the last toggle.
class DrawerDemo: public controls::Base
{
public:
    GWENI_CONTROL(DrawerDemo, controls::Base);

public:
    controls::Drawer *assets() const { return m_assets; }
    controls::Drawer *timeline() const { return m_timeline; }
    controls::Drawer *inspector() const { return m_inspector; }
    controls::Base *viewport() const { return m_viewport; }
    controls::Label *status() const { return m_status; }

private:
    void onToggled(event::Info info);

    controls::Drawer *m_assets=nullptr;
    controls::Drawer *m_timeline=nullptr;
    controls::Drawer *m_inspector=nullptr;
    controls::Base *m_viewport=nullptr;
    controls::Label *m_status=nullptr;
};

}//namespace gweni

#endif//_gweni_drawer_example_h_

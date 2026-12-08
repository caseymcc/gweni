/*
 *  Gweni
 *  See license in gweni.h
 */

#ifndef _gweni_controls_iconButton_h_
#define _gweni_controls_iconButton_h_

#include <gweni/gweni.h>
#include <gweni/controls/button.h>

namespace gweni
{
namespace controls
{

//! A button that shows one renderer::Base::drawIcon glyph (setIcon: its kind
//! and direction) and no text: a panel header's collapse chevron, a row's
//! reset, an eye or a pin. The textured skin draws no surface at rest, the
//! hover or press surface under the pointer, ButtonOn while a toggle is on, and
//! the glyph in the button's text colours (its toggle-on glyph in ButtonOn's
//! border colour, the accent), centred, its side the button's shorter side
//! less a fifth (at least 3 units) on each side. Its size is fixed (no text to
//! shrink to): it keeps the size it is given.
class GWENI_EXPORT IconButton: public Button
{
    GWENI_CONTROL_INLINE(IconButton, Button)
    {
        setSize(20, 20);
        setText("");
        setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    }

public:
    //! The glyph: a drawIcon kind and direction (0 down, 1 up, 2 left, 3
    //! right). A change redraws the button; the same glyph again marks nothing.
    void setIcon(int kind, int direction=0)
    {
        if((m_icon == kind) && (m_iconDirection == direction))
            return;
        m_icon=kind;
        m_iconDirection=direction;
        addStateChange(StateChange_Background);
    }

    int icon() const { return m_icon; }
    int iconDirection() const { return m_iconDirection; }

protected:
    int m_icon=1;
    int m_iconDirection=0;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_iconButton_h_

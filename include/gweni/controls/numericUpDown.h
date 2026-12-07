/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_numericupdown_h_
#define _gweni_controls_numericupdown_h_

#include <gweni/controls/base.h>
#include <gweni/controls/button.h>
#include <gweni/controls/textBox.h>

namespace gweni
{
namespace controls
{
class GWENI_EXPORT NumericUpDownButton_Up: public Button
{
    GWENI_CONTROL_INLINE(NumericUpDownButton_Up, Button)
    {
        // No caption: its size is its own, not its empty Text's line.
        setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        setSize(7, 7);
    }
};


class GWENI_EXPORT NumericUpDownButton_Down: public Button
{
    GWENI_CONTROL_INLINE(NumericUpDownButton_Down, Button)
    {
        // No caption: its size is its own, not its empty Text's line.
        setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        setSize(7, 7);
    }
};


class GWENI_EXPORT NumericUpDown: public TextBoxNumeric
{
public:

    GWENI_CONTROL(NumericUpDown, TextBoxNumeric);

public:
    virtual void setMin(int i);
    virtual void setMax(int i);
    virtual void setIntValue(int i);
    virtual int getIntValue();

    event::Caller onChanged;

    //! A press of either button and Up and Down step the value by one, ten
    //! with Shift, each a discrete edit (asValueEditor(), its value as text
    //! the whole number, set back through setIntValue()).
    //!
    //! Mixed it is a mixed TextBox (the dash, no text), getIntValue() the value
    //! beneath; a button or key step starts from that value and clears it.

private:

    //! A user's step of \p direction (1 or -1), Shift's ten applied.
    void stepBy(int direction);

    void onEnter() override;
    virtual void onChange();

    virtual void onButtonUp(event::Info);
    virtual void onButtonDown(event::Info);

    bool onKeyUp(bool down) override
    {
        if(down)
            onButtonUp(nullptr);

        return true;
    }

    bool onKeyDown(bool down) override
    {
        if(down)
            onButtonDown(nullptr);

        return true;
    }

    virtual int getIntValueUnclamped();

    int m_max;
    int m_min;
    int m_lastNumber;
};


}
}
#endif//_gweni_controls_numericupdown_h_

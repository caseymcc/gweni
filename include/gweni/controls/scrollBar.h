/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_scrollbar_h_
#define _gweni_controls_scrollbar_h_

#include <algorithm>

#include <gweni/controls/base.h>
#include <gweni/controls/scrollBarBar.h>
#include <gweni/controls/scrollBarButton.h>
#include <gweni/gweni.h>


#define SCROLL_BUTTON_UP 0
#define SCROLL_BUTTON_LEFT 0
#define SCROLL_BUTTON_DOWN 1
#define SCROLL_BUTTON_RIGHT 1
#define NUDGE_DIST 10

namespace gweni
{
namespace controls
{

class GWENI_EXPORT BaseScrollBar: public Base
{
public:

    GWENI_CONTROL(BaseScrollBar, Base);

public:
    //void render(skin::Base *skin) override;

    virtual void setBarSize(int size) {};
    virtual int  getBarSize() { return 0; }
    virtual int  getBarPos() { return 0; }

    virtual void onBarMoved(event::Info);
    void onMouseClickLeft(int /*x*/, int /*y*/, bool /*down*/) override {}

    virtual void scrollToLeft() {}
    virtual void scrollToRight() {}
    virtual void scrollToTop() {}
    virtual void scrollToBottom() {}

    //! A nudge (a button, a wheel notch's share) as a share of how far the
    //! content scrolls, which the scrolled amount is: it moves the content the
    //! nudge's units whatever the content's length, so content that overflows
    //! by a little moves as far a notch as long content does, and reaches its
    //! end sooner.
    virtual float getNudgeAmount()
    {
        return shareOfRange(m_nudgeAmount);
    }

    //! \a units of content as a share of how far it scrolls (at most all of it).
    float shareOfRange(float units) const
    {
        const float range=m_contentSize-m_viewableContentSize;

        return (range > 0.0f)?std::min(units/range, 1.0f):1.0f;
    }

    virtual void setNudgeAmount(float nudge)
    {
        m_nudgeAmount=nudge;
    }

    virtual void barMovedNotification();

    virtual float calculateScrolledAmount()
    {
        return 0;
    }

    virtual int calculateBarSize()
    {
        return 0;
    }

    virtual bool setScrolledAmount(float amount, bool forceUpdate);

    virtual void setContentSize(float size);
    virtual void setViewableContentSize(float size);

    //! The bar's thickness T, its skin's Metrics.ScrollBarThickness: the bar
    //! is T across, and each arrow button TxT at one end. Read when it is
    //! called, so the bar follows a new skin.
    int getButtonSize();

    //! T across the bar, two buttons along it: what the bar asks for whatever
    //! its children, which it places itself.
    void calculateSize(skin::Base *skin, Dim dim) override;

    virtual float getScrolledAmount()
    {
        return m_scrolledAmount;
    }

    virtual bool isHorizontal()
    {
        return false;
    }

    event::Caller onBarMovedCaller;

protected:

    //! Moves the thumb to where the scrolled amount puts it, and nothing else:
    //! no invalidation, no onBarMoved. layout() uses it, so laying the bar out
    //! does not ask for another layout pass.
    virtual void placeBar() {}

    internal::ScrollBarButton *m_scrollButton[2];
    internal::ScrollBarBar *m_bar;

    bool m_depressed;
    float m_scrolledAmount;
    float m_contentSize;
    float m_viewableContentSize;
    float m_nudgeAmount;
};


}//namespace controls
}//namespace gweni

#endif//_gweni_controls_scrollbar_h_

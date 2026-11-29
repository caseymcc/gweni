/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/lazyPage.h>

#include <utility>
#include <vector>

namespace gweni
{
namespace controls
{

GWENI_CONTROL_CONSTRUCTOR(LazyPage)
{
}

void LazyPage::setBuilder(Callback builder)
{
    m_builder=std::move(builder);
    if(!m_built && visible())
        build();
}

void LazyPage::setReleaser(Callback releaser)
{
    m_releaser=std::move(releaser);
}

void LazyPage::setOptions(Options options)
{
    m_releaser=std::move(options.releaser);
    m_releaseDelay=(options.releaseDelay > 0.0) ? options.releaseDelay : 0.0;
    setRelease(options.release);
}

void LazyPage::setRelease(Release release)
{
    m_release=release;
    if(m_inCallback)
        return;
    if((m_release == Release::WhenHidden) && m_built && !visible())
    {
        if(!releasePending())
            scheduleRelease();
    }
    else
        cancelRelease();
}

void LazyPage::setReleaseDelay(double seconds)
{
    m_releaseDelay=(seconds > 0.0) ? seconds : 0.0;
    if(releasePending())
        scheduleRelease();
}

bool LazyPage::build()
{
    if(m_built || !m_builder || m_inCallback)
        return false;

    cancelRelease();
    m_built=true;
    ++m_buildCount;
    m_inCallback=true;
    // a copy: the builder may set another one
    Callback builder=m_builder;
    builder(this);
    m_inCallback=false;
    settle();
    return true;
}

bool LazyPage::release()
{
    if(!m_built || m_inCallback)
        return false;

    cancelRelease();
    m_inCallback=true;
    if(m_releaser)
    {
        Callback releaser=m_releaser;
        releaser(this);
    }

    // Each child goes with the next delayed deletes: a release may come from
    // a handler of a control on the page. Until then a child still shown (a
    // release() of a shown page) is hidden, so nothing draws it or hits it,
    // and a build before the deletes adds beside it what replaces it.
    std::vector<Base *> children(getChildren().begin(), getChildren().end());

    for(Base *child : children)
    {
        if(child->visible())
            child->setHidden(true);
        child->delayedDelete();
    }

    m_built=false;
    ++m_releaseCount;
    m_inCallback=false;
    return true;
}

void LazyPage::onVisibleChanged()
{
    // a builder or releaser hiding or showing the page: settle() looks at
    // where it ended once it returns
    if(m_inCallback)
        return;
    if(visible())
    {
        cancelRelease();
        if(!m_built)
            build();
    }
    else if(m_built && (m_release == Release::WhenHidden))
        scheduleRelease();
}

void LazyPage::settle()
{
    if(visible())
    {
        cancelRelease();
        if(!m_built)
            build();
    }
    else if(m_built && (m_release == Release::WhenHidden))
    {
        if(!releasePending())
            scheduleRelease();
    }
    else
        cancelRelease();
}

void LazyPage::scheduleRelease()
{
    cancelRelease();

    Canvas *canvas=getCanvas();

    if(!canvas)
        return;

    const uint64_t serial=++m_releaseSerial;

    m_releaseCanvas=canvas;
    // owned by the page: deleting it cancels the timer, so a deleted page
    // releases nothing
    m_releaseTimer=canvas->after(m_releaseDelay, [this, serial]()
        {
            if(serial != m_releaseSerial)
                return;
            m_releaseCanvas=nullptr;
            m_releaseTimer=TimerHandle();
            if(m_built && (m_release == Release::WhenHidden) && !visible() && !deletePending())
                release();
        }, this);
}

bool LazyPage::deletePending()
{
    Canvas *canvas=getCanvas();

    if(!canvas)
        return false;
    for(const Base *control=this; control; control=control->getActualParent())
    {
        if(canvas->isPendingDelete(control))
            return true;
    }
    return false;
}

void LazyPage::cancelRelease()
{
    if(!m_releaseCanvas)
        return;
    // a timer on a canvas the page has left is not cancelled there (that
    // canvas may be gone), only made stale by the serial
    if(m_releaseCanvas == getCanvas())
        m_releaseCanvas->cancel(m_releaseTimer);
    ++m_releaseSerial;
    m_releaseCanvas=nullptr;
    m_releaseTimer=TimerHandle();
}

}//namespace controls
}//namespace gweni

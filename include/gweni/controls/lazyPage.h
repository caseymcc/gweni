/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_lazyPage_h_
#define _gweni_controls_lazyPage_h_

#include <gweni/controls/base.h>
#include <gweni/controls/canvas.h>

#include <cstdint>
#include <functional>

namespace gweni
{
namespace controls
{

//! A page whose controls are made when it is first shown: its builder runs
//! the first time visible() is true with the page on a builder, adding the
//! page's controls to it (docs/architecture.md → "Lazy pages"). Put it where a
//! page goes (a TabControl's, a PageControl's or a Stepper's page, a
//! DockPanel's content, a Window's content): every container hides and shows
//! its pages, and that is all it reacts to.
//!
//! - Build: in onVisibleChanged() when visible() turns true, or in
//!   setBuilder() when the page is visible already (a first tab, a page under
//!   a shown parent, which get no onVisibleChanged()). A page shown from
//!   input, a post, a timer or an animation builds before that frame's layout
//!   and z renumber, so its controls are laid out and drawn in that frame. A
//!   page that is not on a canvas builds on the same rule (visible() counts
//!   the ancestors it has), as an eager page filled before it is attached.
//! - Keep (Release::Never, the default): once built it keeps its controls,
//!   hidden or shown, until it is deleted.
//! - Release::WhenHidden: once it has been not visible() (its own hide or an
//!   ancestor's) for getReleaseDelay() seconds of the canvas clock (0: the
//!   next update), the releaser runs and every child is delayedDelete()d, in
//!   that update, before its layout (a Canvas::after() timer the page owns).
//!   Shown again before then, nothing is released. Shown after, the builder
//!   runs again. A release waits for a canvas: a hidden page on none keeps
//!   its controls.
//! - Deleting the page (its tab closed, its container or canvas deleted,
//!   outright or delayed) deletes its controls with it and calls neither the
//!   releaser nor the builder.
//!
//! A builder or releaser may hide or show the page: neither runs inside the
//! other, nor inside itself. The containers are not re-entrant from a builder
//! (issue #929): one selecting another tab or step leaves it current with the
//! outer call's scroll or onStepChanged after the inner one's, and a
//! PageControl::showPage() from it leaves no page shown.
//! A page shown inside a layout pass would build in the pass and dirty it
//! again; no page container shows a page from its layout.
class GWENI_EXPORT LazyPage: public Base
{
public:

    GWENI_CONTROL(LazyPage, Base);

public:

    //! A plain container: what it holds draws.
    GWENI_DRAWS_NOTHING

    using Callback=std::function<void(LazyPage *page)>;

    enum class Release
    {
        Never,      //!< keep the controls once built (the default)
        WhenHidden  //!< delete them once hidden for the release delay
    };

    //! What a container's builder overload takes besides the builder.
    struct Options
    {
        Release release=Release::Never;
        double releaseDelay=0.0;
        //! Called before a release deletes the controls (none by default).
        Callback releaser;
    };

    //! Sets what builds the page's controls (newChild()s on the page). Builds
    //! at once if the page is visible and not built.
    void setBuilder(Callback builder);
    //! Sets what runs before a release deletes the page's controls: the place
    //! to keep their state in the app's model.
    void setReleaser(Callback releaser);
    //! setRelease(), setReleaseDelay() and setReleaser() at once.
    void setOptions(Options options);

    void setRelease(Release release);
    Release getRelease() const { return m_release; }
    //! Seconds on the canvas clock the page stays hidden before a release
    //! (WhenHidden); below 0 reads as 0. A release already waiting starts
    //! again from now.
    void setReleaseDelay(double seconds);
    double getReleaseDelay() const { return m_releaseDelay; }

    //! Whether its builder has run since it was made or last released.
    bool isBuilt() const { return m_built; }
    //! Whether it has a builder (setBuilder()).
    bool hasBuilder() const { return static_cast<bool>(m_builder); }
    //! How many times the builder has run.
    int getBuildCount() const { return m_buildCount; }
    //! How many releases it has made.
    int getReleaseCount() const { return m_releaseCount; }
    //! Whether a release is waiting for its delay.
    bool releasePending() const { return m_releaseCanvas != nullptr; }

    //! Runs the builder now unless the page is built, has no builder or is
    //! inside its builder or releaser. Returns whether it ran.
    bool build();
    //! Runs the releaser and delayedDelete()s every child now (a shown page
    //! stays shown and empty until it is shown again or build() is called),
    //! unless it is not built or is inside its builder or releaser. Returns
    //! whether it released.
    bool release();

    void onVisibleChanged() override;

private:
    //! Starts the release timer, or starts it again from now.
    void scheduleRelease();
    void cancelRelease();
    //! Whether the page or an ancestor waits for its delayed delete (a closed
    //! tab's page is hidden as it is closed): deletion releases nothing.
    bool deletePending();
    //! What follows a builder's run: a release if the page is hidden now and
    //! releases, a build if it is shown now and unbuilt. Nothing follows a
    //! releaser's run: a page it showed stays empty, as after release() of a
    //! shown page.
    void settle();

    Callback m_builder;
    Callback m_releaser;
    Release m_release=Release::Never;
    double m_releaseDelay=0.0;
    bool m_built=false;
    //! inside the builder or the releaser
    bool m_inCallback=false;
    int m_buildCount=0;
    int m_releaseCount=0;
    //! the canvas the release timer waits on (never dereferenced unless it is
    //! the page's canvas), null with none waiting
    Canvas *m_releaseCanvas=nullptr;
    TimerHandle m_releaseTimer;
    //! which scheduled release a firing timer is
    uint64_t m_releaseSerial=0;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_lazyPage_h_

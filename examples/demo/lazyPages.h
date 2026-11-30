/*
 *  Gweni demo
 *  See license in gweni.h
 */
#ifndef _gweni_lazyPages_example_h_
#define _gweni_lazyPages_example_h_

#include <gweni/controls/base.h>

#include <array>

namespace gweni
{
namespace controls
{
class Label;
class LazyPage;
class TabControl;
}

//! controls::LazyPage in a TabControl (TabControl::addPage(text, builder)):
//! each tab's controls are made the first time it is shown, and a line per
//! page above the tabs counts its builds and releases.
//!
//! - Kept (the first, shown): keeps its controls once built (the default).
//! - Released: releases them in the update after it is hidden (delay 0), so
//!   the text typed into it is gone when it comes back.
//! - Delayed: releases them once hidden for ReleaseDelay seconds; back
//!   before that, it keeps them.
//! - Nested: a TabControl of two lazy tabs, the second releasing at delay 0,
//!   also when the Nested tab is hidden with it shown (a hidden ancestor).
//! - Switch away: releasing at delay 0, with a button that selects Kept, so
//!   the page is released after a click on its own button.
//!
//! With eager(true) set before it is made, every page is a plain page filled
//! at once with the same controls (the scenario's reference).
class LazyPagesDemo: public controls::Base
{
public:
    GWENI_CONTROL(LazyPagesDemo, controls::Base);

public:
    //! The pages with a counter, in its lines' order.
    enum Page
    {
        Kept,
        Released,
        Delayed,
        Nested,
        SwitchAway,
        NestedReleased,     //!< the Nested tab's second inner tab
        PageCount
    };

    //! The Delayed page's release delay, seconds.
    static constexpr double ReleaseDelay=2.0;

    //! Whether demos made from now on fill every page up front.
    static void eager(bool eager);
    static bool eager();

    controls::TabControl *tabs() const { return m_tabs; }
    //! The Nested page's TabControl, once that page is built.
    controls::TabControl *nestedTabs() const { return m_nestedTabs; }
    //! The page, null for an eager demo's.
    controls::LazyPage *page(Page page) const { return m_pages[page]; }
    int builds(Page page) const { return m_builds[page]; }
    int releases(Page page) const { return m_releases[page]; }

private:
    //! The page's controls, built on \p page.
    void fill(Page page, controls::Base *target);
    void countBuild(Page page);
    void countRelease(Page page);
    void showCount(Page page);
    //! The Switch away page's button: selects Kept.
    void onShowKept(event::Info info);

    bool m_eager=false;
    controls::TabControl *m_tabs=nullptr;
    controls::TabControl *m_nestedTabs=nullptr;
    std::array<controls::LazyPage *, PageCount> m_pages{};
    std::array<controls::Label *, PageCount> m_lines{};
    std::array<int, PageCount> m_builds{};
    std::array<int, PageCount> m_releases{};
};

}//namespace gweni

#endif//_gweni_lazyPages_example_h_

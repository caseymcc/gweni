/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/lazyPages.h"
#include "gweni/controls/button.h"
#include "gweni/controls/label.h"
#include "gweni/controls/lazyPage.h"
#include "gweni/controls/tabControl.h"
#include "gweni/controls/textBox.h"

#include <string>

namespace gweni
{

namespace
{

bool g_eager=false;

const char *const pageNames[]={"Kept", "Released", "Delayed", "Nested", "Switch away",
    "Nested > Released"};

}//namespace

void LazyPagesDemo::eager(bool eager)
{
    g_eager=eager;
}

bool LazyPagesDemo::eager()
{
    return g_eager;
}

// The counters, a line a page, above a TabControl of lazy pages (see
// lazyPages.h). The first tab is Kept, so the demo hidden and shown again
// (a page switched away from in the shell) keeps what it shows.
GWENI_CONTROL_CONSTRUCTOR(LazyPagesDemo)
{
    setDock(DockPosition::Center);
    setPadding(Padding(8, 8, 8, 8));

    for(int i=0; i < PageCount; ++i)
    {
        m_lines[i]=newChild<controls::Label>();
        m_lines[i]->setDock(DockPosition::Top);
        showCount(static_cast<Page>(i));
    }

    m_tabs=newChild<controls::TabControl>();
    m_tabs->setDock(DockPosition::Center);
    m_tabs->setMargin(Margin(0, 6, 0, 0));

    m_eager=g_eager;

    auto add=[this](Page page, const char *caption, controls::LazyPage::Release release,
        double delay)
        {
            if(m_eager)
            {
                controls::TabButton *tab=m_tabs->addPage(caption);

                fill(page, tab->getPage());
                return;
            }

            controls::LazyPage::Options options;

            options.release=release;
            options.releaseDelay=delay;
            options.releaser=[this, page](controls::LazyPage *) { countRelease(page); };

            controls::TabButton *tab=m_tabs->addPage(caption,
                [this, page](controls::LazyPage *target) { fill(page, target); }, options);

            m_pages[page]=static_cast<controls::LazyPage *>(tab->getPage());
        };

    add(Kept, "Kept", controls::LazyPage::Release::Never, 0.0);
    add(Released, "Released", controls::LazyPage::Release::WhenHidden, 0.0);
    add(Delayed, "Delayed", controls::LazyPage::Release::WhenHidden, ReleaseDelay);
    add(Nested, "Nested", controls::LazyPage::Release::Never, 0.0);
    add(SwitchAway, "Switch away", controls::LazyPage::Release::WhenHidden, 0.0);
}

void LazyPagesDemo::fill(Page page, controls::Base *target)
{
    countBuild(page);

    static const char *const about[]=
    {
        "Built the first time it is shown, kept once built.",
        "Released in the update after it is hidden: what is typed here is gone when it comes back.",
        "Released once hidden for 2 s: back sooner, it keeps its controls.",
        "Two lazy tabs of its own; the second is released when hidden, the Nested tab with it.",
        "Released at once when hidden, also by its own button.",
        "The inner tab released when hidden."
    };

    controls::Label *label=target->newChild<controls::Label>();

    label->setText(about[page]);
    label->setDock(DockPosition::Top);
    label->setMargin(Margin(0, 0, 0, 6));

    if(page == Nested)
    {
        // the first inner tab is the Nested page's own content, counted on
        // its line
        auto fillInner=[](controls::Base *inner)
            {
                controls::Label *text=inner->newChild<controls::Label>();

                text->setText("Built with the Nested page, in the same frame.");
                text->setDock(DockPosition::Top);
            };

        m_nestedTabs=target->newChild<controls::TabControl>();
        m_nestedTabs->setDock(DockPosition::Center);
        if(m_eager)
        {
            fillInner(m_nestedTabs->addPage("Inner kept")->getPage());
            fill(NestedReleased, m_nestedTabs->addPage("Inner released")->getPage());
            return;
        }
        m_nestedTabs->addPage("Inner kept", [fillInner](controls::LazyPage *inner) { fillInner(inner); });

        controls::LazyPage::Options options;

        options.release=controls::LazyPage::Release::WhenHidden;
        options.releaser=[this](controls::LazyPage *) { countRelease(NestedReleased); };
        m_pages[NestedReleased]=static_cast<controls::LazyPage *>(m_nestedTabs->addPage("Inner released",
            [this](controls::LazyPage *inner) { fill(NestedReleased, inner); }, options)->getPage());
        return;
    }

    controls::TextBox *text=target->newChild<controls::TextBox>();

    text->setText("Type here");
    text->setDock(DockPosition::Top);
    text->setMargin(Margin(0, 0, 0, 6));

    if(page == SwitchAway)
    {
        controls::Base *row=target->newChild<controls::Base>();
        controls::Button *button=row->newChild<controls::Button>();

        row->setDock(DockPosition::Top);
        row->setHeight(22);
        button->setText("Show Kept");
        button->setDock(DockPosition::Left);
        button->setWidth(100);
        // selects Kept, hiding this page from its own button's click: the
        // release comes in the next update, after the click has returned
        button->onPressCaller.add(this, &LazyPagesDemo::onShowKept);
    }
}

void LazyPagesDemo::onShowKept(event::Info)
{
    m_tabs->getTab(Kept)->doAction();
}

void LazyPagesDemo::countBuild(Page page)
{
    ++m_builds[page];
    showCount(page);
}

void LazyPagesDemo::countRelease(Page page)
{
    ++m_releases[page];
    if(page == Nested)
    {
        m_nestedTabs=nullptr;
        m_pages[NestedReleased]=nullptr;
    }
    showCount(page);
}

void LazyPagesDemo::showCount(Page page)
{
    m_lines[page]->setText(String(pageNames[page])+": built "+std::to_string(m_builds[page])
        +", released "+std::to_string(m_releases[page]));
}

}//namespace gweni

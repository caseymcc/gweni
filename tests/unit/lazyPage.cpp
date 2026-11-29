/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::LazyPage on a stepped clock (setTimeSource, 1/60 s a frame), its
 *  builder making two StubTexts (a primitive and a text id each once drawn):
 *
 *    unbuilt      a page with a builder that is never visible has no child,
 *                 has not run its builder and holds no id beyond its own.
 *    at once      a builder set on a visible page builds in the call, once.
 *    first show   a page under a hidden parent builds when the parent shows,
 *                 not before; a hide or show of the page under the hidden
 *                 parent builds nothing.
 *    keep         by default, hidden and shown again it keeps its children
 *                 (the same controls), gives no id back and builds once.
 *    release 0    WhenHidden at delay 0: the update after the hide runs the
 *                 releaser once and deletes the children in that update,
 *                 every id back; shown again the builder runs again.
 *    delay        WhenHidden at 0.5 s: nothing is released before the delay,
 *                 a show before it keeps everything, and a second hide counts
 *                 the delay from itself.
 *    ancestor     a hidden ancestor releases the page as its own hide does.
 *    deletion     deleting the page, built or not, with a release waiting or
 *                 not, its parent or its canvas, calls no releaser.
 *    moves        a built page moved between two hidden parents keeps its
 *                 children, and a WhenHidden page moved through a hidden
 *                 parent into a shown one within an update releases nothing.
 *    re-entry     a builder that hides its page or calls build() runs once;
 *                 a releaser calling release() releases once.
 *    own handler  a release() from a child's own code leaves the child alive
 *                 until the next update's delayed deletes.
 *    nested       an outer builder making a visible inner LazyPage builds
 *                 both in one call.
 *    release()    on a shown page it hides and deletes the children, leaves
 *                 the page unbuilt until build() or its next show.
 *
 *  And the containers' builder overloads (TabControl::addPage(text, builder),
 *  PageControl::addPage(builder), Stepper::addStep(title, subtitle,
 *  builder)): the shown page builds at once and another when selected, a
 *  releasing tab releases once another is selected, the old overloads
 *  (addPage(text, nullptr), addPage("name"), addPage(), addStep(title,
 *  subtitle)) still make plain pages, closeTab() on a lazy tab calls no
 *  releaser, a lazy tab's TabControl with a lazy first tab builds both in one
 *  call, and a built releasing tab moved to another TabControl keeps its
 *  controls.
 */
#include "headlessFixture.h"

#include <gweni/controls/lazyPage.h>
#include <gweni/controls/pageControl.h>
#include <gweni/controls/stepper.h>
#include <gweni/controls/tabControl.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <type_traits>
#include <vector>

using namespace gweni;
using controls::LazyPage;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;
    controls::Base *host;
    int frameNumber=0;
    int builds=0;
    int releases=0;

    Scene()
    {
        platform::setTimeSource([this]() { return 10.0+double(frameNumber)*(1.0/60.0); });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(400, 300);
        host=canvas->newChild<controls::Base>();
        host->setSize(200, 200);
        frame();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    //! Steps the clock 1/60 s and runs an update and a render.
    void step()
    {
        ++frameNumber;
        frame();
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    //! A page under \p parent counting its builds and releases, its builder
    //! making two StubTexts.
    LazyPage *page(controls::Base *parent, LazyPage::Release release=LazyPage::Release::Never,
        double delay=0.0)
    {
        LazyPage *p=parent->newChild<LazyPage>();

        p->setSize(100, 100);
        p->setRelease(release);
        p->setReleaseDelay(delay);
        p->setReleaser([this](LazyPage *) { ++releases; });
        p->setBuilder([this](LazyPage *target)
            {
                ++builds;
                target->newChild<test::StubText>()->setSize(20, 10);
                target->newChild<test::StubText>()->setSize(20, 10);
            });
        return p;
    }
};

std::vector<controls::Base *> children(controls::Base *control)
{
    return std::vector<controls::Base *>(control->getChildren().begin(), control->getChildren().end());
}

} // namespace

TEST_CASE("LazyPage: a page that is never visible has no children, has not built and holds no id beyond its own")
{
    Scene scene;
    controls::Base *hidden=scene.host->newChild<controls::Base>();

    hidden->hide();
    scene.step();

    // what a plain empty control there takes
    test::IdBankCounts before=test::IdBankCounts::now();

    hidden->newChild<controls::Base>()->setSize(100, 100);
    scene.step();

    const size_t ownPrimitives=test::IdBankCounts::now().livePrimitives()-before.livePrimitives();
    const size_t ownTexts=test::IdBankCounts::now().liveTexts()-before.liveTexts();

    before=test::IdBankCounts::now();

    LazyPage *p=scene.page(hidden);

    scene.step();
    scene.step();
    CHECK(scene.builds == 0);
    CHECK_FALSE(p->isBuilt());
    CHECK(p->getBuildCount() == 0);
    CHECK(p->getChildren().empty());
    // its own ids, as a plain control's, and none for children
    CHECK(test::IdBankCounts::now().livePrimitives()-before.livePrimitives() == ownPrimitives);
    CHECK(test::IdBankCounts::now().liveTexts()-before.liveTexts() == ownTexts);
}

TEST_CASE("LazyPage: a builder set on a visible page builds in the call, once")
{
    Scene scene;
    LazyPage *p=scene.page(scene.host);

    CHECK(scene.builds == 1);
    CHECK(p->isBuilt());
    CHECK(p->getChildren().size() == 2);
    scene.step();
    scene.step();
    CHECK(scene.builds == 1);
    CHECK(p->getBuildCount() == 1);
}

TEST_CASE("LazyPage: a page under a hidden parent builds when the parent is shown, not before")
{
    Scene scene;
    controls::Base *parent=scene.host->newChild<controls::Base>();

    parent->hide();

    LazyPage *p=scene.page(parent);

    // its own hide and show under the hidden parent change no visible()
    p->hide();
    p->show();
    scene.step();
    CHECK(scene.builds == 0);
    CHECK(p->getChildren().empty());

    parent->show();
    CHECK(scene.builds == 1);
    CHECK(p->getChildren().size() == 2);
    scene.step();
    CHECK(scene.builds == 1);
}

TEST_CASE("LazyPage: by default a page hidden and shown again keeps its controls and builds once")
{
    Scene scene;
    LazyPage *p=scene.page(scene.host);

    scene.step();

    const std::vector<controls::Base *> built=children(p);
    const test::IdBankCounts before=test::IdBankCounts::now();

    p->hide();
    for(int i=0; i < 30; ++i)
        scene.step();
    CHECK(children(p) == built);
    CHECK(test::IdBankCounts::now().livePrimitives() == before.livePrimitives());
    CHECK(test::IdBankCounts::now().liveTexts() == before.liveTexts());

    p->show();
    scene.step();
    CHECK(children(p) == built);
    CHECK(scene.builds == 1);
    CHECK(p->getBuildCount() == 1);
    CHECK(scene.releases == 0);
    CHECK(p->getReleaseCount() == 0);
}

TEST_CASE("LazyPage: WhenHidden at delay 0 releases in the next update, every id back, and builds again when shown")
{
    Scene scene;
    controls::Base *parent=scene.host->newChild<controls::Base>();

    parent->setSize(200, 200);
    parent->hide();

    LazyPage *p=scene.page(parent, LazyPage::Release::WhenHidden);

    scene.step();

    const test::IdBankCounts unbuilt=test::IdBankCounts::now();

    parent->show();
    scene.step();
    REQUIRE(p->isBuilt());
    CHECK(test::IdBankCounts::now().liveTexts() == unbuilt.liveTexts()+2);

    p->hide();
    CHECK(p->releasePending());
    CHECK(scene.releases == 0);
    // the update after the hide releases and deletes, before its layout
    scene.canvas->updateCanvas();
    CHECK(scene.releases == 1);
    CHECK(p->getReleaseCount() == 1);
    CHECK_FALSE(p->isBuilt());
    CHECK(p->getChildren().empty());
    scene.canvas->renderCanvas();
    CHECK(test::IdBankCounts::now().livePrimitives() == unbuilt.livePrimitives());
    CHECK(test::IdBankCounts::now().liveTexts() == unbuilt.liveTexts());

    scene.step();
    CHECK(scene.releases == 1);

    p->show();
    CHECK(scene.builds == 2);
    CHECK(p->getChildren().size() == 2);
    scene.step();
    CHECK(test::IdBankCounts::now().liveTexts() == unbuilt.liveTexts()+2);
}

TEST_CASE("LazyPage: WhenHidden with a delay waits for it, a show before it keeps everything, and a second hide counts from itself")
{
    Scene scene;
    LazyPage *p=scene.page(scene.host, LazyPage::Release::WhenHidden, 0.5);

    scene.step();

    const std::vector<controls::Base *> built=children(p);

    p->hide();
    // 0.25 s: not yet
    for(int i=0; i < 15; ++i)
        scene.step();
    CHECK(scene.releases == 0);
    CHECK(children(p) == built);

    p->show();
    CHECK_FALSE(p->releasePending());
    // past the first hide's deadline
    for(int i=0; i < 30; ++i)
        scene.step();
    CHECK(scene.releases == 0);
    CHECK(children(p) == built);
    CHECK(scene.builds == 1);

    p->hide();
    // 0.25 s after the second hide, past 0.5 s after the first
    for(int i=0; i < 15; ++i)
        scene.step();
    CHECK(scene.releases == 0);
    for(int i=0; i < 16; ++i)
        scene.step();
    CHECK(scene.releases == 1);
    CHECK(p->getChildren().empty());
}

TEST_CASE("LazyPage: a hidden ancestor releases a WhenHidden page as its own hide does")
{
    Scene scene;
    controls::Base *window=scene.host->newChild<controls::Base>();

    window->setSize(200, 200);

    controls::Base *content=window->newChild<controls::Base>();
    LazyPage *p=scene.page(content, LazyPage::Release::WhenHidden);

    scene.step();
    REQUIRE(p->isBuilt());

    window->hide();
    scene.step();
    CHECK(scene.releases == 1);
    CHECK(p->getChildren().empty());
    CHECK(p->hidden() == false);

    window->show();
    CHECK(scene.builds == 2);
}

TEST_CASE("LazyPage: deleting the page, its parent or its canvas calls no releaser")
{
    SUBCASE("a built page")
    {
        Scene scene;
        LazyPage *p=scene.page(scene.host, LazyPage::Release::WhenHidden);

        scene.step();
        delete p;
        scene.step();
        CHECK(scene.releases == 0);
    }
    SUBCASE("a page with a release waiting")
    {
        Scene scene;
        LazyPage *p=scene.page(scene.host, LazyPage::Release::WhenHidden, 0.5);

        scene.step();
        p->hide();
        scene.step();
        p->delayedDelete();
        for(int i=0; i < 60; ++i)
            scene.step();
        CHECK(scene.releases == 0);
    }
    SUBCASE("an unbuilt page")
    {
        Scene scene;
        controls::Base *parent=scene.host->newChild<controls::Base>();

        parent->hide();
        scene.page(parent, LazyPage::Release::WhenHidden);
        scene.step();
        delete parent;
        scene.step();
        CHECK(scene.releases == 0);
        CHECK(scene.builds == 0);
    }
    SUBCASE("its parent, with a release waiting")
    {
        Scene scene;
        controls::Base *parent=scene.host->newChild<controls::Base>();
        LazyPage *p=scene.page(parent, LazyPage::Release::WhenHidden);

        scene.step();
        p->hide();
        delete parent;
        scene.step();
        CHECK(scene.releases == 0);
    }
    SUBCASE("its canvas, with a release waiting")
    {
        int releases=0;

        {
            Scene scene;
            LazyPage *p=scene.page(scene.host, LazyPage::Release::WhenHidden);

            p->setReleaser([&releases](LazyPage *) { ++releases; });
            scene.step();
            p->hide();
        }
        CHECK(releases == 0);
    }
}

TEST_CASE("LazyPage: a built page moved between hidden parents keeps its children")
{
    Scene scene;
    controls::Base *a=scene.host->newChild<controls::Base>();
    controls::Base *b=scene.host->newChild<controls::Base>();
    LazyPage *p=scene.page(a);

    scene.step();

    const std::vector<controls::Base *> built=children(p);

    a->hide();
    b->hide();
    scene.step();
    p->setParent(b);
    scene.step();
    b->show();
    scene.step();
    CHECK(children(p) == built);
    CHECK(scene.builds == 1);

    // a WhenHidden page through a hidden parent into a shown one, within
    // an update, releases nothing
    p->setRelease(LazyPage::Release::WhenHidden);
    p->setParent(a);
    CHECK(p->releasePending());
    p->setParent(b);
    CHECK_FALSE(p->releasePending());
    for(int i=0; i < 5; ++i)
        scene.step();
    CHECK(children(p) == built);
    CHECK(scene.releases == 0);
}

TEST_CASE("LazyPage: a builder that hides its page or calls build() runs once, a releaser calling release() releases once")
{
    Scene scene;
    int builds=0;
    int releases=0;
    LazyPage *p=scene.host->newChild<LazyPage>();

    p->setRelease(LazyPage::Release::WhenHidden);
    bool nestedRelease=true;

    // on its first call only, so a nested release that were let through
    // shows as a count rather than as unbounded recursion
    p->setReleaser([&releases, &nestedRelease](LazyPage *page)
        {
            if(++releases == 1)
                nestedRelease=page->release();
        });
    p->setBuilder([&builds](LazyPage *page)
        {
            ++builds;
            page->newChild<test::StubText>();
            CHECK_FALSE(page->build());
            page->hide();
        });
    CHECK(builds == 1);
    CHECK(p->getChildren().size() == 1);
    // hidden by its builder: its release waits for the next update
    CHECK(p->releasePending());
    scene.step();
    CHECK(releases == 1);
    CHECK_FALSE(nestedRelease);
    CHECK(p->getReleaseCount() == 1);
    CHECK(p->getChildren().empty());
    CHECK(builds == 1);
}

TEST_CASE("LazyPage: a release from a child's own code leaves the child alive until the next delayed deletes")
{
    Scene scene;
    LazyPage *p=scene.page(scene.host, LazyPage::Release::WhenHidden);

    scene.step();
    REQUIRE_FALSE(p->getChildren().empty());

    controls::Base *child=p->getChildren().front();

    // as a click handler of a button on the page would: release, then go on
    // using the button
    CHECK(p->release());
    CHECK(child->getParent() == p);
    CHECK(child->hidden());
    CHECK(scene.canvas->isPendingDelete(child));
    child->setSize(30, 10);
    scene.step();
    CHECK(p->getChildren().empty());
}

TEST_CASE("LazyPage: an outer builder making a visible inner LazyPage builds both in one call")
{
    Scene scene;
    int inner=0;
    LazyPage *outer=scene.host->newChild<LazyPage>();

    outer->setBuilder([&inner](LazyPage *page)
        {
            LazyPage *nested=page->newChild<LazyPage>();

            nested->setBuilder([&inner](LazyPage *target)
                {
                    ++inner;
                    target->newChild<test::StubText>();
                });
        });
    REQUIRE(outer->getChildren().size() == 1);

    LazyPage *nested=gweni_cast<LazyPage>(outer->getChildren().front());

    REQUIRE(nested);
    CHECK(inner == 1);
    CHECK(nested->getChildren().size() == 1);
}

TEST_CASE("LazyPage: release() of a shown page leaves it unbuilt until build()")
{
    Scene scene;
    LazyPage *p=scene.page(scene.host);

    scene.step();
    CHECK(p->release());
    CHECK(scene.releases == 1);
    CHECK_FALSE(p->isBuilt());
    scene.step();
    CHECK(p->getChildren().empty());
    CHECK(scene.builds == 1);
    CHECK_FALSE(p->release());

    CHECK(p->build());
    CHECK(scene.builds == 2);
    CHECK(p->getChildren().size() == 2);
}

// The containers' builder overloads.

namespace
{

//! A builder counting into \p count and making one StubText.
LazyPage::Callback counting(int &count)
{
    return [&count](LazyPage *page)
        {
            ++count;
            page->newChild<test::StubText>()->setSize(20, 10);
        };
}

} // namespace

TEST_CASE("LazyPage: TabControl::addPage(text, builder) builds the first tab at once and another when it is selected")
{
    Scene scene;
    controls::TabControl *tabs=scene.host->newChild<controls::TabControl>();
    int first=0;
    int second=0;
    int third=0;
    int thirdReleases=0;

    tabs->setSize(200, 200);

    controls::TabButton *a=tabs->addPage("A", counting(first));
    controls::TabButton *b=tabs->addPage("B", counting(second));
    LazyPage::Options releasing;

    releasing.release=LazyPage::Release::WhenHidden;
    releasing.releaser=[&thirdReleases](LazyPage *) { ++thirdReleases; };

    controls::TabButton *c=tabs->addPage("C", counting(third), releasing);

    REQUIRE(gweni_cast<LazyPage>(a->getPage()));
    CHECK(first == 1);
    CHECK(second == 0);
    CHECK(third == 0);
    CHECK(gweni_cast<LazyPage>(c->getPage())->getRelease() == LazyPage::Release::WhenHidden);
    scene.step();

    b->onPress(event::Info(b));
    CHECK(second == 1);
    CHECK(b->getPage()->getChildren().size() == 1);
    c->onPress(event::Info(c));
    CHECK(third == 1);
    a->onPress(event::Info(a));
    scene.step();
    // A and B keep, C releases
    CHECK(first == 1);
    CHECK(a->getPage()->getChildren().size() == 1);
    CHECK(b->getPage()->getChildren().size() == 1);
    CHECK(thirdReleases == 1);
    CHECK(c->getPage()->getChildren().empty());
}

TEST_CASE("LazyPage: PageControl::addPage(builder) builds the current page at once and another when it is shown")
{
    Scene scene;
    controls::PageControl *pages=scene.host->newChild<controls::PageControl>();
    int first=0;
    int second=0;

    pages->setSize(200, 200);

    LazyPage *p0=pages->addPage(counting(first));
    LazyPage *p1=pages->addPage(counting(second));

    CHECK(pages->getPage(0) == p0);
    CHECK(p0->isBuilt());
    CHECK(first == 1);
    CHECK(second == 0);
    pages->showPage(1);
    CHECK(second == 1);
    CHECK(p1->getChildren().size() == 1);
    pages->showPage(0);
    scene.step();
    CHECK(first == 1);
    CHECK(p1->getChildren().size() == 1);
}

TEST_CASE("LazyPage: Stepper::addStep(title, subtitle, builder) builds the current step's page at once and another when it is current")
{
    Scene scene;
    controls::Stepper *stepper=scene.host->newChild<controls::Stepper>();
    int first=0;
    int second=0;

    stepper->setSize(300, 200);

    LazyPage *p0=stepper->addStep("One", "", counting(first));
    LazyPage *p1=stepper->addStep("Two", "", counting(second));

    CHECK(stepper->getStepCount() == 2);
    CHECK(p0->isBuilt());
    CHECK(first == 1);
    CHECK(second == 0);
    stepper->setCurrentStep(1);
    CHECK(second == 1);
    CHECK(p1->getChildren().size() == 1);
    stepper->setCurrentStep(0);
    scene.step();
    CHECK(first == 1);
    CHECK(p1->isBuilt());
}

TEST_CASE("LazyPage: the containers' old overloads still make plain pages")
{
    Scene scene;
    controls::TabControl *tabs=scene.host->newChild<controls::TabControl>();
    controls::PageControl *pages=scene.host->newChild<controls::PageControl>();
    controls::Stepper *stepper=scene.host->newChild<controls::Stepper>();
    const String text="Tab";

    // a null page is the Base * overload's: a standard conversion beats
    // std::function's user-defined one
    CHECK_FALSE(gweni_cast<LazyPage>(tabs->addPage(text, nullptr)->getPage()));
    CHECK_FALSE(gweni_cast<LazyPage>(tabs->addPage(text)->getPage()));

    controls::Base *own=tabs->newChild<controls::Base>();

    CHECK(tabs->addPage(text, own)->getPage() == own);

    static_assert(std::is_same<decltype(pages->addPage("name")), controls::Base *>::value,
        "addPage(\"name\") is the string overload");
    static_assert(std::is_same<decltype(pages->addPage()), controls::Base *>::value,
        "addPage() is the string overload");
    static_assert(std::is_same<decltype(pages->addPage(LazyPage::Callback())), LazyPage *>::value,
        "addPage(builder) is the builder overload");
    static_assert(std::is_same<decltype(stepper->addStep("a", "b")), controls::Base *>::value,
        "addStep(title, subtitle) is the plain overload");

    controls::Base *named=pages->addPage("name");

    CHECK_FALSE(gweni_cast<LazyPage>(named));
    CHECK(named->getName() == "name");
    CHECK_FALSE(gweni_cast<LazyPage>(pages->addPage()));
    CHECK_FALSE(gweni_cast<LazyPage>(stepper->addStep("a", "b")));
    CHECK_FALSE(gweni_cast<LazyPage>(stepper->addStep("c")));
}

TEST_CASE("LazyPage: a lazy tab closed with closeTab calls no releaser")
{
    Scene scene;
    controls::TabControl *tabs=scene.host->newChild<controls::TabControl>();
    int builds=0;
    int releases=0;
    LazyPage::Options releasing;

    tabs->setSize(200, 200);
    releasing.release=LazyPage::Release::WhenHidden;
    releasing.releaser=[&releases](LazyPage *) { ++releases; };
    tabs->addPage("A", counting(builds));

    controls::TabButton *b=tabs->addPage("B", counting(builds), releasing);
    controls::TabButton *c=tabs->addPage("C", counting(builds), releasing);

    b->onPress(event::Info(b));
    scene.step();
    REQUIRE(builds == 2);
    // the selected one, and one never built
    tabs->closeTab(b);
    tabs->closeTab(c);
    for(int i=0; i < 5; ++i)
        scene.step();
    CHECK(releases == 0);
    CHECK(tabs->tabCount() == 1);
}

TEST_CASE("LazyPage: a lazy tab whose builder makes a TabControl with a lazy first tab builds both in one call")
{
    Scene scene;
    controls::TabControl *tabs=scene.host->newChild<controls::TabControl>();
    int inner=0;
    controls::TabControl *nested=nullptr;

    tabs->setSize(200, 200);
    tabs->addPage("Outer", [&inner, &nested](LazyPage *page)
        {
            nested=page->newChild<controls::TabControl>();
            nested->addPage("Inner", counting(inner));
            nested->addPage("Other", counting(inner));
        });
    REQUIRE(nested);
    CHECK(inner == 1);
    CHECK(nested->getTab(0)->getPage()->getChildren().size() == 1);
    CHECK(nested->getTab(1)->getPage()->getChildren().empty());
}

TEST_CASE("LazyPage: a built releasing tab moved to another TabControl, where it is shown, keeps its controls")
{
    Scene scene;
    controls::TabControl *from=scene.host->newChild<controls::TabControl>();
    controls::TabControl *to=scene.host->newChild<controls::TabControl>();
    int builds=0;
    int releases=0;
    LazyPage::Options releasing;

    from->setSize(200, 200);
    to->setSize(200, 200);
    releasing.release=LazyPage::Release::WhenHidden;
    releasing.releaser=[&releases](LazyPage *) { ++releases; };

    controls::TabButton *moved=from->addPage("Moved", counting(builds), releasing);

    from->addPage("Stays", counting(builds));
    scene.step();
    REQUIRE(builds == 1);

    const std::vector<controls::Base *> built=children(moved->getPage());

    // as a DockedTabControl's drop does: the tab leaves its strip and joins
    // the other, whose only tab it becomes (so shown, in the same call)
    from->removePage(moved);
    to->addPage(moved);
    CHECK(moved->getPage()->visible());
    for(int i=0; i < 5; ++i)
        scene.step();
    CHECK(children(moved->getPage()) == built);
    CHECK(releases == 0);
    CHECK(builds == 1);
}

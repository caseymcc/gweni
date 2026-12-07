/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::CollapsiblePanel on a real Canvas, driven through the input
 *  handler, with the textured CollapsiblePanelHeader renderer on a recording
 *  StubRenderer:
 *  - a new panel is expanded and docked Top, its title the header's title
 *    Label's text, and
 *    a child made on the panel goes into its content (getContent());
 *  - setExpanded() hides or shows the content and fires nothing, and the
 *    state it has marks nothing; collapsed, the panel is its header's height,
 *    expanded its header's and its content's;
 *  - a click on the header, and Space and Return on their release (not on
 *    their press) while the header has the focus, toggle it, each firing
 *    onExpandedChanged once; the header is a Tab stop and a click focuses it;
 *  - disabled, a click, Space and Return toggle nothing and fire nothing, and
 *    the header is no Tab stop and gives up the focus;
 *  - the chevron is drawn at the header's z+1, right while collapsed and down
 *    while expanded, a settled frame writes no slot, and a hover writes no
 *    glyph slot of the title or the description;
 *  - panels nest: a collapsed inner panel stays collapsed when its outer one
 *    is collapsed and expanded again;
 *  - a toggle lays out in one pass, entering neither the header nor the
 *    subtree of a sibling below the panel, which only moves; a collapse
 *    enters nothing of the content;
 *  - a toggle, including a first lazy expand and an Accordion's single
 *    expand, and each animated step refresh the hover after layout, so
 *    controls moved under a resting mouse take the hover;
 *  - setDescription() shows a second line under the title, growing the
 *    header, in the Description colour (TitleDisabled while disabled), and
 *    "" hides it, giving the height back;
 *  - a header action is a Button right of the title column whose click fires
 *    its own onPressCaller once and toggles nothing; a disabled panel's
 *    actions are disabled without overwriting their own disabled flags,
 *    including actions added or changed while the panel is disabled;
 *  - setBuilder(): a collapsed panel builds nothing until its first expand,
 *    which builds once into the content; an expanded one builds at once; with
 *    Release::WhenHidden a collapse releases it and the next expand builds
 *    again;
 *  - setStateKey(): with nothing stored it writes the current state; each
 *    change, the user's or setExpanded()'s, is written; a second canvas's
 *    panel under the same key takes the stored state and fires nothing, a
 *    stored "expanded" opens a collapsed panel; an empty key stops the
 *    writes;
 *  - setAnimated(true): a fold and a reveal move the panel's height along
 *    the half-cosine ease over RevealSeconds on the clock, the content shown
 *    for the whole move and hidden at a fold's end; each step is one pass
 *    entering neither the content nor what the sibling below holds, the
 *    sibling only moving with the panel's bottom; the animation is registered
 *    only while it moves, and once arrived a frame runs none and writes
 *    nothing; a change mid-move turns round from where it is; a panel not
 *    visible(), not laid out yet or no longer animated jumps to its end, and
 *    one hidden mid-move ends in the next update;
 *  - Accordion: addPanel() stacks titled panels docked Top, Gap apart, and
 *    without single expand they open and close on their own; with it, a
 *    user's open collapses the other expanded panels, each firing
 *    onExpandedChanged once before the opened one's, an app's
 *    setExpanded(true) collapses them firing nothing, turning it on keeps the
 *    first expanded panel alone, a panel added while one is expanded starts
 *    collapsed; setAnimated() reaches every panel, those added later too.
 */
#include "headlessFixture.h"

#include <gweni/controls/accordion.h>
#include <gweni/controls/collapsiblePanel.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedControls.h>

#include <doctest/doctest.h>

#include <cmath>
#include <memory>
#include <vector>

using namespace gweni;

namespace
{

//! Records each icon the renderers emit.
class DrawRecorder: public test::StubRenderer
{
public:
    struct Icon
    {
        size_t id;
        int kind;
        int direction;
        int z;
    };

    void drawIcon(size_t primitiveId, Rect rect, int kind, int direction, Color color, int zIndex) override
    {
        icons.push_back({primitiveId, kind, direction, zIndex});
        StubRenderer::drawIcon(primitiveId, rect, kind, direction, color, zIndex);
    }

    std::vector<Icon> icons;
};

//! The textured skin's header and Text renderers, a StubControl for the rest.
class PanelSkin: public test::StubSkin
{
public:
    explicit PanelSkin(test::StubRenderer *renderer): StubSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        if(typeName == "CollapsiblePanelHeader")
            return std::make_unique<skin::textured::CollapsiblePanelHeader>();
        if(typeName == "Text")
            return std::make_unique<skin::textured::Text>();
        return StubSkin::getControlRenderer(typeName);
    }
};

//! Counts a Caller's calls.
class Counter: public event::Handler
{
public:
    void count(event::Info)
    {
        ++calls;
    }

    void listen(event::Caller &caller)
    {
        caller.add(this, &Counter::count);
    }

    int calls=0;
};

//! A control that counts the layout steps a pass entered it in, its own
//! size `want` when it has no children.
class Probe: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Probe, controls::Base)
    {
        setDock(DockPosition::Top);
    }

    GWENI_DRAWS_NOTHING

    Size want{50, 20};
    int entered=0;

    void calculateSize(skin::Base *skin, Dim dim) override
    {
        ++entered;
        if(!getActualChildren().empty())
        {
            ParentClass::calculateSize(skin, dim);
            return;
        }
        m_preferredSize=want;
    }

    void arrange(skin::Base *skin, Dim dim) override
    {
        ++entered;
        ParentClass::arrange(skin, dim);
    }
};

struct Scene
{
    DrawRecorder renderer;
    PanelSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    double clock=10.0;

    Scene()
    {
        platform::setTimeSource([this]() { return clock; });
        // colours of their own, so a check tells them apart
        skin.Colors.CollapsiblePanel.Title=Color(0xc0, 0xca, 0xf5);
        skin.Colors.CollapsiblePanel.TitleDisabled=Color(0x56, 0x5f, 0x89);
        skin.Colors.CollapsiblePanel.Description=Color(0xa9, 0xb1, 0xd6);
        canvas=new controls::Canvas(&skin);
        canvas->setSize(300, 400);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        // the hovered control, the focus and the button state are process-global
        input::onMouseClicked(canvas, 0, false);
        input::onKeyEvent(canvas, keys::Space, false);
        input::onKeyEvent(canvas, keys::Return, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        input::resetPointerState();
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        renderer.icons.clear();
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    //! A whole left click at the control's centre, then a frame; the pointer
    //! state is forgotten first, so two clicks are never a double click.
    void click(controls::Base *control)
    {
        input::resetPointerState();
        const Point at=control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));

        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        canvas->inputMouseButton(0, true);
        canvas->inputMouseButton(0, false);
        frame();
    }

    void key(int key, bool down)
    {
        input::onKeyEvent(canvas, key, down);
    }

    //! The key down and up, then a frame.
    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        frame();
    }

    //! The chevron drawn this frame, if it was.
    const DrawRecorder::Icon *chevron(controls::CollapsiblePanel *panel) const
    {
        const size_t id=panel->getHeader()->getSkinControl()->getPrimitives().at(1);
        const DrawRecorder::Icon *found=nullptr;

        for(const DrawRecorder::Icon &icon : renderer.icons)
        {
            if(icon.id == id)
                found=&icon;
        }
        return found;
    }
};

} //namespace

TEST_CASE("CollapsiblePanel: a new panel is expanded, docked Top, and holds what is made on it")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();

    panel->setTitle("Transform");
    controls::Base *child=panel->newChild<Probe>();
    scene.frame();

    CHECK(panel->isExpanded());
    CHECK((panel->getDock() == DockPosition::Top));
    CHECK(panel->getTitle() == "Transform");
    CHECK(panel->getHeader()->getTitleLabel()->getText() == "Transform");
    CHECK(child->getActualParent() == panel->getContent());
    CHECK(panel->getContent()->visible());
    CHECK(panel->getHeader()->isTabable());
}

TEST_CASE("CollapsiblePanel: setExpanded hides and shows the content and fires nothing")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    Counter changed;

    changed.listen(panel->onExpandedChanged);
    panel->setTitle("Panel");
    panel->newChild<Probe>()->want=Size(50, 60);
    scene.frame();

    const int header=panel->getHeader()->getHeight();
    const int expanded=panel->getHeight();

    CHECK(header >= controls::internal::CollapsiblePanelHeader::MinHeight);
    CHECK(expanded == header+panel->getContent()->getHeight());
    CHECK(panel->getContent()->getHeight() >= 60);

    panel->setExpanded(false);
    scene.frame();
    CHECK_FALSE(panel->isExpanded());
    CHECK_FALSE(panel->getContent()->visible());
    CHECK(panel->getHeight() == header);
    CHECK(changed.calls == 0);

    // the state it has: nothing pending on the header or the content
    panel->setExpanded(false);
    CHECK(panel->getHeader()->getStateChange() == controls::StateChange_Nothing);
    CHECK(panel->getContent()->getStateChange() == controls::StateChange_Nothing);

    panel->setExpanded(true);
    scene.frame();
    CHECK(panel->getContent()->visible());
    CHECK(panel->getHeight() == expanded);
    CHECK(changed.calls == 0);
}

TEST_CASE("CollapsiblePanel: a click, Space and Return toggle it, each firing onExpandedChanged once")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    Counter changed;

    changed.listen(panel->onExpandedChanged);
    panel->setTitle("Panel");
    panel->newChild<Probe>();
    scene.frame();

    scene.click(panel->getHeader());
    CHECK_FALSE(panel->isExpanded());
    CHECK(changed.calls == 1);
    CHECK(KeyboardFocus == panel->getHeader());

    scene.click(panel->getHeader());
    CHECK(panel->isExpanded());
    CHECK(changed.calls == 2);

    // the press alone does nothing: a key held repeats its press
    scene.key(keys::Space, true);
    CHECK(panel->isExpanded());
    CHECK(changed.calls == 2);
    scene.key(keys::Space, false);
    scene.frame();
    CHECK_FALSE(panel->isExpanded());
    CHECK(changed.calls == 3);

    scene.key(keys::Return, true);
    CHECK_FALSE(panel->isExpanded());
    scene.key(keys::Return, false);
    scene.frame();
    CHECK(panel->isExpanded());
    CHECK(changed.calls == 4);
}

TEST_CASE("CollapsiblePanel: the header is a Tab stop")
{
    Scene scene;
    controls::Base *first=scene.canvas->newChild<Probe>();
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();

    first->setKeyboardInputEnabled(true);
    first->setTabable(true);
    scene.frame();
    first->focus();
    scene.key(keys::Tab);
    CHECK(KeyboardFocus == panel->getHeader());
}

TEST_CASE("CollapsiblePanel: a toggle refreshes hover under a resting mouse")
{
    Scene scene;
    auto *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    auto *below=scene.canvas->newChild<controls::Button>();

    below->setDock(DockPosition::Top);
    SUBCASE("collapse")
    {
        panel->newChild<Probe>()->want=Size(50, 80);
    }
    SUBCASE("first lazy expand")
    {
        panel->setExpanded(false);
        panel->setBuilder([](controls::LazyPage *page) {
            page->newChild<Probe>()->want=Size(50, 80);
        });
    }
    scene.frame();
    panel->getHeader()->focus();

    const Point mouse=below->localPosToCanvas(Point(4, 4));

    scene.canvas->inputMouseMoved(mouse.x, mouse.y, 0, 0);
    scene.frame();
    REQUIRE(HoveredControl == below);
    scene.key(keys::Space);
    REQUIRE(scene.canvas->getControlAt(mouse.x, mouse.y) != below);
    CHECK(HoveredControl == scene.canvas->getControlAt(mouse.x, mouse.y));
    CHECK_FALSE(below->isHovered());

    scene.frame();
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
}

TEST_CASE("CollapsiblePanel: disabled, nothing toggles it and its header takes no focus")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    Counter changed;

    changed.listen(panel->onExpandedChanged);
    scene.frame();
    panel->getHeader()->focus();
    REQUIRE(KeyboardFocus == panel->getHeader());

    panel->setDisabled(true);
    CHECK(panel->getHeader()->isDisabled());
    CHECK_FALSE(panel->getHeader()->isTabable());
    CHECK(KeyboardFocus != panel->getHeader());

    scene.click(panel->getHeader());
    CHECK(panel->isExpanded());
    CHECK(KeyboardFocus != panel->getHeader());
    panel->getHeader()->onKeySpace(false);
    panel->getHeader()->onKeyReturn(false);
    CHECK(panel->isExpanded());
    CHECK(changed.calls == 0);

    panel->setDisabled(false);
    CHECK(panel->getHeader()->isTabable());
    scene.click(panel->getHeader());
    CHECK_FALSE(panel->isExpanded());
    CHECK(changed.calls == 1);
}

TEST_CASE("CollapsiblePanel: the chevron points right while collapsed and down while expanded")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();

    panel->setTitle("Panel");
    scene.frame();

    const DrawRecorder::Icon *icon=scene.chevron(panel);

    REQUIRE(icon);
    CHECK(icon->kind == 1);
    CHECK(icon->direction == 0);
    CHECK(icon->z == panel->getHeader()->getZIndex()+1);

    scene.frame();
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);

    panel->setExpanded(false);
    scene.frame();
    icon=scene.chevron(panel);
    REQUIRE(icon);
    CHECK(icon->direction == 3);

    scene.frame();
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);

    // a hover repaints the band, not the title's glyphs
    panel->setDescription("A second line");
    scene.frame();
    const Point at=panel->getHeader()->localPosToCanvas(Point(4, 4));
    scene.canvas->inputMouseMoved(at.x, at.y, 0, 0);
    scene.frame();
    CHECK(HoveredControl == panel->getHeader());
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten > 0);
    CHECK(scene.renderer.frameStats().textSlotsWritten == 0);
}

TEST_CASE("CollapsiblePanel: panels nest, an inner panel keeping its own state")
{
    Scene scene;
    controls::CollapsiblePanel *outer=scene.canvas->newChild<controls::CollapsiblePanel>();
    controls::CollapsiblePanel *inner=outer->newChild<controls::CollapsiblePanel>();

    inner->newChild<Probe>();
    scene.frame();
    CHECK(inner->getActualParent() == outer->getContent());

    inner->setExpanded(false);
    outer->setExpanded(false);
    scene.frame();
    CHECK_FALSE(inner->visible());

    outer->setExpanded(true);
    scene.frame();
    CHECK(inner->visible());
    CHECK_FALSE(inner->isExpanded());
    CHECK_FALSE(inner->getContent()->visible());
    CHECK(inner->getHeight() == inner->getHeader()->getHeight());
}

TEST_CASE("CollapsiblePanel: a toggle lays out in one pass, the siblings below only moving")
{
    Scene scene;
    controls::Base *column=scene.canvas->newChild<Probe>();
    controls::CollapsiblePanel *panel=column->newChild<controls::CollapsiblePanel>();
    Probe *content=panel->newChild<Probe>();
    Probe *below=column->newChild<Probe>();
    Probe *belowChild=below->newChild<Probe>();

    column->setDock(DockPosition::Center);
    content->want=Size(50, 80);
    scene.frame();
    scene.frame();

    const int y=below->getY();
    const controls::LayoutStats &stats=scene.canvas->getLayoutStats();

    content->entered=0;
    belowChild->entered=0;
    panel->setExpanded(false);
    scene.frame();
    CHECK(stats.passes == 1);
    CHECK(content->entered == 0);
    CHECK(belowChild->entered == 0);
    CHECK(below->getY() == y-panel->getContent()->getHeight());
    // the canvas, the column and the panel, each in the four steps, and the
    // sibling it moved, in two: entering the header would add three more
    CHECK(stats.visited == 14);

    belowChild->entered=0;
    panel->setExpanded(true);
    scene.frame();
    CHECK(stats.passes == 1);
    CHECK(belowChild->entered == 0);
    CHECK(below->getY() == y);
}

TEST_CASE("CollapsiblePanel: setDescription shows a second line under the title, and empty hides it")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();

    panel->setTitle("Lighting");
    scene.frame();

    controls::internal::CollapsiblePanelHeader *header=panel->getHeader();
    const int oneLine=header->getHeight();

    CHECK(header->getDescriptionLabel() == nullptr);
    CHECK(panel->getDescription().empty());

    panel->setDescription("Shadows and ambient occlusion");
    scene.frame();

    controls::Label *description=header->getDescriptionLabel();

    REQUIRE(description);
    CHECK(panel->getDescription() == "Shadows and ambient occlusion");
    CHECK(description->visible());
    CHECK(header->getHeight() > oneLine);
    // under the title, in the header's own units
    const Rect title=header->getTitleLabel()->getBounds();
    CHECK(description->getY() >= title.y+title.h);
    CHECK((description->getTextColor() == scene.skin.Colors.CollapsiblePanel.Description));
    CHECK((header->getTitleLabel()->getTextColor() == scene.skin.Colors.CollapsiblePanel.Title));

    panel->setDisabled(true);
    CHECK((description->getTextColor() == scene.skin.Colors.CollapsiblePanel.TitleDisabled));
    CHECK((header->getTitleLabel()->getTextColor() == scene.skin.Colors.CollapsiblePanel.TitleDisabled));
    panel->setDisabled(false);

    panel->setDescription("");
    scene.frame();
    CHECK_FALSE(description->visible());
    CHECK(panel->getDescription().empty());
    CHECK(header->getHeight() == oneLine);
}

TEST_CASE("CollapsiblePanel: a header action takes its own click and toggles nothing")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    Counter changed, first, second;

    changed.listen(panel->onExpandedChanged);
    panel->setTitle("Material");
    controls::Button *reset=panel->addHeaderAction("Reset");
    controls::Button *more=panel->addHeaderAction("More");

    first.listen(reset->onPressCaller);
    second.listen(more->onPressCaller);
    panel->newChild<Probe>();
    scene.frame();

    controls::internal::CollapsiblePanelHeader *header=panel->getHeader();

    REQUIRE(header->getActions());
    CHECK(reset->getParent() == header->getActions());
    CHECK(reset->getText() == "Reset");
    // the row at the header's right, the actions in the order they came
    const Point resetAt=reset->localPosToCanvas(Point(0, 0));
    const Point moreAt=more->localPosToCanvas(Point(0, 0));
    const Point titleEnd=header->getTitleLabel()->localPosToCanvas(Point(header->getTitleLabel()->getWidth(), 0));
    CHECK(resetAt.x >= titleEnd.x);
    CHECK(moreAt.x > resetAt.x);
    CHECK(more->localPosToCanvas(Point(more->getWidth(), 0)).x <= header->localPosToCanvas(Point(header->getWidth(), 0)).x);
    CHECK(reset->getHeight() > 0);

    scene.click(reset);
    CHECK(first.calls == 1);
    CHECK(second.calls == 0);
    CHECK(panel->isExpanded());
    CHECK(changed.calls == 0);

    scene.click(more);
    CHECK(second.calls == 1);
    CHECK(panel->isExpanded());
    CHECK(changed.calls == 0);

    // the header itself still toggles
    scene.click(header->getTitleLabel());
    CHECK_FALSE(panel->isExpanded());
    CHECK(changed.calls == 1);

    panel->setDisabled(true);
    CHECK(reset->isDisabled());
    CHECK(more->isDisabled());
    panel->setDisabled(false);
    CHECK_FALSE(reset->isDisabled());
}

TEST_CASE("CollapsiblePanel: disabling the header preserves each action's own disabled state")
{
    Scene scene;
    scene.skin.Colors.Button.Normal=Color(0xc0, 0xca, 0xf5);
    scene.skin.Colors.Button.Disabled=Color(0x56, 0x5f, 0x89);
    auto *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    controls::Button *enabled=nullptr;
    controls::Button *disabled=nullptr;

    SUBCASE("existing actions, including repeated setters")
    {
        enabled=panel->addHeaderAction("Reset");
        disabled=panel->addHeaderAction("Copy");
        disabled->setDisabled(true);
        scene.frame();
        // Setting the panel to the state it already has must preserve Copy.
        panel->setDisabled(false);
        CHECK(disabled->isDisabled());
        panel->setDisabled(true);
        panel->setDisabled(true);
    }
    SUBCASE("actions added while the panel is disabled")
    {
        panel->setDisabled(true);
        enabled=panel->addHeaderAction("Reset");
        disabled=panel->addHeaderAction("Copy");
        disabled->setDisabled(true);
    }
    SUBCASE("app changes while the panel is disabled")
    {
        enabled=panel->addHeaderAction("Reset");
        disabled=panel->addHeaderAction("Copy");
        enabled->setDisabled(true);
        panel->setDisabled(true);
        // The app may change availability while the whole header is disabled.
        enabled->setDisabled(false);
        disabled->setDisabled(true);
    }
    Counter pressed, blocked, changed;

    pressed.listen(enabled->onPressCaller);
    blocked.listen(disabled->onPressCaller);
    changed.listen(panel->onExpandedChanged);
    CHECK(enabled->isDisabled());
    CHECK(disabled->isDisabled());
    scene.frame();
    CHECK((enabled->getTextColor() == scene.skin.Colors.Button.Disabled));
    CHECK((disabled->getTextColor() == scene.skin.Colors.Button.Disabled));
    scene.click(enabled);
    CHECK(pressed.calls == 0);

    // Re-enable only what the app left enabled, across repeated cycles.
    for(int cycle=0; cycle < 2; ++cycle)
    {
        panel->setDisabled(false);
        scene.frame();
        CHECK_FALSE(enabled->isDisabled());
        CHECK(disabled->isDisabled());
        CHECK_FALSE((enabled->getTextColor() == scene.skin.Colors.Button.Disabled));
        CHECK((disabled->getTextColor() == scene.skin.Colors.Button.Disabled));
        scene.click(disabled);
        CHECK(blocked.calls == 0);
        scene.click(enabled);
        CHECK(pressed.calls == cycle+1);
        CHECK(panel->isExpanded());
        CHECK(changed.calls == 0);
        scene.frame();
        CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
        if(cycle == 0)
            panel->setDisabled(true);
    }
}

TEST_CASE("CollapsiblePanel: setBuilder builds the content on the first expand")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    int builds=0;

    panel->setExpanded(false);
    panel->setBuilder([&builds](controls::LazyPage *page) {
        ++builds;
        page->newChild<Probe>();
    });
    scene.frame();
    CHECK(builds == 0);
    CHECK(panel->getContent()->getChildren().empty());

    panel->setExpanded(true);
    scene.frame();
    CHECK(builds == 1);
    CHECK(panel->getContent()->getChildren().size() == 1);
    CHECK(panel->getContent()->isBuilt());

    // kept (Release::Never): no second build
    panel->setExpanded(false);
    scene.frame();
    panel->setExpanded(true);
    scene.frame();
    CHECK(builds == 1);

    // an expanded, shown panel builds at once
    controls::CollapsiblePanel *shown=scene.canvas->newChild<controls::CollapsiblePanel>();
    int shownBuilds=0;

    shown->setBuilder([&shownBuilds](controls::LazyPage *) { ++shownBuilds; });
    CHECK(shownBuilds == 1);
}

TEST_CASE("CollapsiblePanel: a builder with Release::WhenHidden is released on collapse and built again")
{
    Scene scene;
    controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
    controls::LazyPage::Options options;
    int builds=0, releases=0;

    options.release=controls::LazyPage::Release::WhenHidden;
    options.releaseDelay=0.0;
    options.releaser=[&releases](controls::LazyPage *) { ++releases; };
    panel->setBuilder([&builds](controls::LazyPage *page) {
        ++builds;
        page->newChild<Probe>();
    }, options);
    scene.frame();
    CHECK(builds == 1);

    panel->setExpanded(false);
    scene.frame();
    scene.frame();
    CHECK(releases == 1);
    CHECK_FALSE(panel->getContent()->isBuilt());
    CHECK(panel->getContent()->getChildren().empty());

    panel->setExpanded(true);
    scene.frame();
    CHECK(builds == 2);
    CHECK(panel->getContent()->getChildren().size() == 1);
}

TEST_CASE("CollapsiblePanel: setStateKey keeps the expansion in the platform's storage")
{
    platform::setStorageFile("");
    {
        Scene scene;
        controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();

        // nothing stored: the current state is written
        panel->setStateKey("inspector/transform");
        CHECK(panel->getStateKey() == "inspector/transform");
        CHECK(platform::storageGet("inspector/transform") == std::optional<String>("expanded"));
        scene.frame();

        scene.click(panel->getHeader());
        CHECK_FALSE(panel->isExpanded());
        CHECK(platform::storageGet("inspector/transform") == std::optional<String>("collapsed"));

        panel->setExpanded(true);
        CHECK(platform::storageGet("inspector/transform") == std::optional<String>("expanded"));
        panel->setExpanded(false);
        CHECK(platform::storageGet("inspector/transform") == std::optional<String>("collapsed"));
    }
    {
        // a second canvas reads it back, firing nothing
        Scene scene;
        controls::CollapsiblePanel *panel=scene.canvas->newChild<controls::CollapsiblePanel>();
        Counter changed;

        changed.listen(panel->onExpandedChanged);
        REQUIRE(panel->isExpanded());
        panel->setStateKey("inspector/transform");
        CHECK_FALSE(panel->isExpanded());
        CHECK_FALSE(panel->getContent()->visible());
        CHECK(changed.calls == 0);

        // a stored "expanded" opens a collapsed one
        controls::CollapsiblePanel *other=scene.canvas->newChild<controls::CollapsiblePanel>();

        other->setExpanded(false);
        REQUIRE(platform::storageSet("inspector/material", "expanded"));
        other->setStateKey("inspector/material");
        CHECK(other->isExpanded());

        // an empty key stops the writes
        panel->setStateKey("");
        panel->setExpanded(true);
        CHECK(platform::storageGet("inspector/transform") == std::optional<String>("collapsed"));
    }
    platform::setStorageFile("");
}

namespace
{

//! The half-cosine ease.
float eased(double t)
{
    return float(0.5-0.5*std::cos(3.14159265358979323846*t));
}

//! A column holding an animated panel over an 80-unit probe and a sibling
//! below it holding a probe of its own.
struct AnimatedScene: Scene
{
    Probe *column=nullptr;
    controls::CollapsiblePanel *panel=nullptr;
    Probe *content=nullptr;
    Probe *below=nullptr;
    Probe *belowChild=nullptr;
    int header=0;

    AnimatedScene()
    {
        column=canvas->newChild<Probe>();
        column->setDock(DockPosition::Center);
        panel=column->newChild<controls::CollapsiblePanel>();
        panel->setAnimated(true);
        content=panel->newChild<Probe>();
        content->want=Size(50, 80);
        below=column->newChild<Probe>();
        belowChild=below->newChild<Probe>();
        frame();
        frame();
        header=panel->getHeader()->getHeight();
    }

    //! The content's height (its probe and its padding) shown at \p reveal.
    int shown(float reveal) const
    {
        return int(std::floor(float(panel->getContent()->getPreferredSize().height)*reveal+0.5f));
    }

    //! One frame a sixtieth of a second on.
    void step()
    {
        clock+=1.0/60.0;
        frame();
    }
};

} //namespace

TEST_CASE("CollapsiblePanel: each animated height change refreshes hover under a resting mouse")
{
    AnimatedScene scene;
    bool expand=false;

    SUBCASE("fold") {}
    SUBCASE("reveal")
    {
        scene.panel->setAnimated(false);
        scene.panel->setExpanded(false);
        scene.frame();
        scene.panel->setAnimated(true);
        expand=true;
    }

    const Point mouse=scene.below->localPosToCanvas(Point(4, 4));

    scene.canvas->inputMouseMoved(mouse.x, mouse.y, 0, 0);
    scene.frame();
    REQUIRE(HoveredControl == scene.belowChild);
    scene.panel->setExpanded(expand);
    // Consume the toggle's notification before the first step moves anything:
    // every later height change must request its own hover update.
    scene.frame();

    int frames=0;

    while(scene.panel->isMoving() && frames < 60)
    {
        scene.step();
        CAPTURE(frames);
        CAPTURE(scene.panel->getHeight());
        CHECK(HoveredControl == scene.canvas->getControlAt(mouse.x, mouse.y));
        ++frames;
    }
    CHECK_FALSE(scene.panel->isMoving());
    CHECK(HoveredControl != scene.belowChild);
    scene.step();
    CHECK(scene.canvas->getUpdateStats().animsRun == 0);
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
}

TEST_CASE("Accordion: single expand refreshes hover after moving the clicked header")
{
    Scene scene;
    auto *accordion=scene.canvas->newChild<controls::Accordion>();

    accordion->setSingleExpand(true);
    auto *first=accordion->addPanel("First");
    auto *second=accordion->addPanel("Second");

    first->newChild<Probe>()->want=Size(50, 80);
    second->newChild<Probe>()->want=Size(50, 80);
    scene.frame();

    const Point mouse=second->getHeader()->localPosToCanvas(Point(4, 4));

    scene.canvas->inputMouseMoved(mouse.x, mouse.y, 0, 0);
    scene.frame();
    REQUIRE(HoveredControl == second->getHeader());
    scene.canvas->inputMouseButton(0, true);
    scene.canvas->inputMouseButton(0, false);
    scene.frame();

    REQUIRE(second->isExpanded());
    REQUIRE_FALSE(first->isExpanded());
    REQUIRE(scene.canvas->getControlAt(mouse.x, mouse.y) != second->getHeader());
    CHECK(HoveredControl == scene.canvas->getControlAt(mouse.x, mouse.y));
    CHECK_FALSE(second->getHeader()->isHovered());

    scene.frame();
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
}

TEST_CASE("CollapsiblePanel: an animated fold moves the height along the ease and hides the content at its end")
{
    AnimatedScene scene;
    const controls::LayoutStats &stats=scene.canvas->getLayoutStats();
    const int contentHeight=scene.panel->getContent()->getPreferredSize().height;
    const double start=scene.clock;

    REQUIRE(scene.panel->getHeight() == scene.header+contentHeight);
    scene.panel->setExpanded(false);
    CHECK(scene.panel->isMoving());
    CHECK_FALSE(scene.panel->isExpanded());

    int frames=0;

    while(scene.panel->isMoving() && frames < 60)
    {
        scene.content->entered=0;
        scene.belowChild->entered=0;
        scene.step();
        ++frames;

        const double t=(scene.clock-start)/controls::CollapsiblePanel::RevealSeconds;

        if(!scene.panel->isMoving())
            break;
        CHECK(scene.panel->getContent()->visible());
        CHECK(scene.panel->getReveal() == doctest::Approx(1.0f-eased(t)));
        CHECK(scene.panel->getHeight() == scene.header+scene.shown(scene.panel->getReveal()));
        CHECK(scene.below->getY() == scene.panel->getY()+scene.panel->getHeight());
        CHECK(stats.passes <= 1);
        // the canvas, the column and the panel in the four steps, the
        // header's and the content's Y arrange (the panel's new height
        // invalidates its children) and the sibling's: nothing under them
        if(stats.passes == 1)
            CHECK(stats.visited == 15);
        CHECK(scene.content->entered == 0);
        CHECK(scene.belowChild->entered == 0);
    }
    // RevealSeconds at 60 frames a second, and the arrival
    CHECK(frames == int(std::ceil(controls::CollapsiblePanel::RevealSeconds*60.0-1e-9)));
    CHECK_FALSE(scene.panel->isMoving());
    CHECK(scene.panel->getReveal() == 0.0f);
    CHECK_FALSE(scene.panel->getContent()->visible());

    scene.step();
    CHECK(scene.panel->getHeight() == scene.header);
    CHECK(scene.below->getY() == scene.panel->getY()+scene.header);

    // arrived: nothing runs and nothing is written
    scene.step();
    CHECK(scene.canvas->getUpdateStats().animsRun == 0);
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
    CHECK(stats.passes == 0);
}

TEST_CASE("CollapsiblePanel: an animated reveal shows the content at once and grows to its height")
{
    AnimatedScene scene;
    const int contentHeight=scene.panel->getContent()->getPreferredSize().height;

    scene.panel->setAnimated(false);
    scene.panel->setExpanded(false);
    scene.frame();
    scene.panel->setAnimated(true);
    REQUIRE(scene.panel->getHeight() == scene.header);

    const double start=scene.clock;

    scene.panel->setExpanded(true);
    CHECK(scene.panel->isMoving());
    CHECK(scene.panel->getContent()->visible());

    int last=scene.panel->getHeight();

    while(scene.panel->isMoving())
    {
        scene.step();
        if(!scene.panel->isMoving())
            break;
        const double t=(scene.clock-start)/controls::CollapsiblePanel::RevealSeconds;

        CHECK(scene.panel->getReveal() == doctest::Approx(eased(t)));
        CHECK(scene.panel->getHeight() >= last);
        last=scene.panel->getHeight();
    }
    scene.step();
    CHECK(scene.panel->getReveal() == 1.0f);
    CHECK(scene.panel->getHeight() == scene.header+contentHeight);
    CHECK(scene.panel->getContent()->visible());
}

TEST_CASE("CollapsiblePanel: a change mid-move turns round from where the reveal is")
{
    AnimatedScene scene;

    scene.panel->setExpanded(false);
    for(int i=0; i < 6; ++i)
        scene.step();
    REQUIRE(scene.panel->isMoving());

    const float from=scene.panel->getReveal();
    const double start=scene.clock;

    REQUIRE(from > 0.0f);
    REQUIRE(from < 1.0f);
    scene.panel->setExpanded(true);
    CHECK(scene.panel->isMoving());
    CHECK(scene.panel->getReveal() == from);

    // the part of the way left takes its share of RevealSeconds
    const double length=controls::CollapsiblePanel::RevealSeconds*(1.0-from);

    scene.step();
    const double t=(scene.clock-start)/length;
    CHECK(scene.panel->getReveal() == doctest::Approx(from+(1.0f-from)*eased(t)));

    while(scene.panel->isMoving())
        scene.step();
    CHECK(scene.panel->getReveal() == 1.0f);
    CHECK(scene.panel->getContent()->visible());
}

TEST_CASE("CollapsiblePanel: an animated panel not visible, not laid out or no longer animated jumps to its end")
{
    AnimatedScene scene;

    // under a hidden parent
    scene.column->hide();
    scene.panel->setExpanded(false);
    CHECK_FALSE(scene.panel->isMoving());
    CHECK(scene.panel->getReveal() == 0.0f);
    CHECK(scene.panel->getContent()->hidden());
    scene.column->show();
    scene.frame();
    CHECK(scene.panel->getHeight() == scene.header);

    // hidden mid-move: the next update ends it
    scene.panel->setExpanded(true);
    scene.step();
    REQUIRE(scene.panel->isMoving());
    scene.column->hide();
    scene.step();
    CHECK_FALSE(scene.panel->isMoving());
    CHECK(scene.panel->getReveal() == 1.0f);
    scene.column->show();

    // turned off mid-move
    scene.frame();
    scene.panel->setExpanded(false);
    scene.step();
    REQUIRE(scene.panel->isMoving());
    scene.panel->setAnimated(false);
    CHECK_FALSE(scene.panel->isMoving());
    CHECK(scene.panel->getReveal() == 0.0f);
    CHECK(scene.panel->getContent()->hidden());

    // not laid out yet
    controls::CollapsiblePanel *fresh=scene.column->newChild<controls::CollapsiblePanel>();

    fresh->setAnimated(true);
    fresh->setExpanded(false);
    CHECK_FALSE(fresh->isMoving());
    CHECK(fresh->getContent()->hidden());
}

namespace
{

//! Records which panel fired onExpandedChanged, in order.
class OrderRecorder: public event::Handler
{
public:
    void record(event::Info info)
    {
        order.push_back(static_cast<controls::Base *>(info.control));
    }

    void listen(controls::CollapsiblePanel *panel)
    {
        panel->onExpandedChanged.add(this, &OrderRecorder::record);
    }

    std::vector<controls::Base *> order;
};

} //namespace

TEST_CASE("Accordion: addPanel stacks titled panels, which open and close on their own")
{
    Scene scene;
    controls::Accordion *accordion=scene.canvas->newChild<controls::Accordion>();
    controls::CollapsiblePanel *a=accordion->addPanel("A");
    controls::CollapsiblePanel *b=accordion->addPanel("B");

    a->newChild<Probe>();
    b->newChild<Probe>();
    scene.frame();

    CHECK((accordion->getDock() == DockPosition::Top));
    REQUIRE(accordion->getPanels().size() == 2);
    CHECK(accordion->getPanels()[0] == a);
    CHECK(accordion->getPanels()[1] == b);
    CHECK(a->getTitle() == "A");
    CHECK(b->getY() == a->getY()+a->getHeight()+controls::Accordion::Gap);
    CHECK(accordion->getHeight() == b->getY()+b->getHeight());

    CHECK_FALSE(accordion->isSingleExpand());
    CHECK(a->isExpanded());
    CHECK(b->isExpanded());
    scene.click(a->getHeader());
    CHECK_FALSE(a->isExpanded());
    CHECK(b->isExpanded());
    scene.click(a->getHeader());
    CHECK(a->isExpanded());
    CHECK(b->isExpanded());
}

TEST_CASE("Accordion: with single expand a user's open collapses the others, one onExpandedChanged each")
{
    Scene scene;
    controls::Accordion *accordion=scene.canvas->newChild<controls::Accordion>();

    accordion->setSingleExpand(true);

    controls::CollapsiblePanel *a=accordion->addPanel("A");
    controls::CollapsiblePanel *b=accordion->addPanel("B");
    controls::CollapsiblePanel *c=accordion->addPanel("C");
    OrderRecorder events;

    events.listen(a);
    events.listen(b);
    events.listen(c);
    scene.frame();
    // added while A was expanded
    CHECK(a->isExpanded());
    CHECK_FALSE(b->isExpanded());
    CHECK_FALSE(c->isExpanded());

    scene.click(b->getHeader());
    CHECK_FALSE(a->isExpanded());
    CHECK(b->isExpanded());
    CHECK_FALSE(c->isExpanded());
    REQUIRE(events.order.size() == 2);
    CHECK(events.order[0] == a);
    CHECK(events.order[1] == b);

    // closing the open one opens nothing
    events.order.clear();
    scene.click(b->getHeader());
    CHECK_FALSE(a->isExpanded());
    CHECK_FALSE(b->isExpanded());
    CHECK_FALSE(c->isExpanded());
    REQUIRE(events.order.size() == 1);
    CHECK(events.order[0] == b);

    // Space on a focused header, from all collapsed
    events.order.clear();
    c->getHeader()->focus();
    scene.key(keys::Space);
    CHECK(c->isExpanded());
    REQUIRE(events.order.size() == 1);
    CHECK(events.order[0] == c);

    // an app's open collapses the others and fires nothing
    events.order.clear();
    a->setExpanded(true);
    CHECK(a->isExpanded());
    CHECK_FALSE(c->isExpanded());
    CHECK(events.order.empty());
}

TEST_CASE("Accordion: turning single expand on keeps the first expanded panel alone")
{
    Scene scene;
    controls::Accordion *accordion=scene.canvas->newChild<controls::Accordion>();
    controls::CollapsiblePanel *a=accordion->addPanel("A");
    controls::CollapsiblePanel *b=accordion->addPanel("B");
    controls::CollapsiblePanel *c=accordion->addPanel("C");
    OrderRecorder events;

    events.listen(a);
    events.listen(b);
    events.listen(c);
    a->setExpanded(false);
    accordion->setSingleExpand(true);
    CHECK_FALSE(a->isExpanded());
    CHECK(b->isExpanded());
    CHECK_FALSE(c->isExpanded());
    CHECK(events.order.empty());

    // none expanded: a new panel opens
    b->setExpanded(false);
    controls::CollapsiblePanel *d=accordion->addPanel("D");
    CHECK(d->isExpanded());
    controls::CollapsiblePanel *e=accordion->addPanel("E");
    CHECK_FALSE(e->isExpanded());
}

TEST_CASE("Accordion: setAnimated reaches every panel, those added later too")
{
    Scene scene;
    controls::Accordion *accordion=scene.canvas->newChild<controls::Accordion>();
    controls::CollapsiblePanel *a=accordion->addPanel("A");

    CHECK_FALSE(a->isAnimated());
    accordion->setAnimated(true);
    CHECK(a->isAnimated());
    CHECK(accordion->addPanel("B")->isAnimated());
    accordion->setAnimated(false);
    CHECK_FALSE(a->isAnimated());
}

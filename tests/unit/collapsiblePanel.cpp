/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  controls::CollapsiblePanel on a real Canvas, driven through the input
 *  handler, with the textured CollapsiblePanelHeader renderer on a recording
 *  StubRenderer:
 *  - a new panel is expanded and docked Top, its title the header's text, and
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
 *    while expanded, and a settled frame writes no slot;
 *  - panels nest: a collapsed inner panel stays collapsed when its outer one
 *    is collapsed and expanded again;
 *  - a toggle lays out in one pass, entering neither the header nor the
 *    subtree of a sibling below the panel, which only moves; a collapse
 *    enters nothing of the content.
 */
#include "headlessFixture.h"

#include <gweni/controls/collapsiblePanel.h>
#include <gweni/inputHandler.h>
#include <gweni/skins/textured/texturedControls.h>

#include <doctest/doctest.h>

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

//! The textured skin's header renderer, a StubControl for the rest.
class PanelSkin: public test::StubSkin
{
public:
    explicit PanelSkin(test::StubRenderer *renderer): StubSkin(renderer) {}

    std::unique_ptr<skin::Control> getControlRenderer(std::string typeName) override
    {
        if(typeName == "CollapsiblePanelHeader")
            return std::make_unique<skin::textured::CollapsiblePanelHeader>();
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

    Scene()
    {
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
    CHECK(panel->getHeader()->getText() == "Transform");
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

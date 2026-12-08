/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A DockSpace's saved layouts and workspaces: a layout saved and restored
 *  on a fresh canvas gives the same JSON and the same listing of every
 *  shown control's type and canvas bounds (a floating window, a hidden and
 *  a folded panel included). A restore moves the panels the space holds,
 *  asks the factory once for each id it does not hold (once for an id named
 *  twice), leaves out the ones the factory does not know, undocks a held
 *  panel the layout does not name, fires nothing, and refuses text that is
 *  no layout with nothing changed. saveWorkspace() keeps a layout under a
 *  name; a switch keeps the current one's first, so a switch and a switch
 *  back give the first listing again; an unknown name is refused. The app
 *  can keep them (workspacesJson(), loadWorkspaces()), or the platform's
 *  storage does under a key, which a fresh space reads back, restoring the
 *  workspace that was current.
 */
#include "headlessFixture.h"

#include <gweni/controls/dockSpace.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <map>
#include <set>
#include <sstream>
#include <string>

using namespace gweni;
using controls::DockArea;
using controls::DockPanel;
using controls::DockSpace;

namespace
{

const char *const Ids[]={"scene", "game", "hierarchy", "inspector", "console"};

//! Every shown control on the canvas but the canvas: its depth, type and
//! canvas bounds, in tree order.
void list(controls::Base *control, int depth, std::ostringstream &out)
{
    for(controls::Base *child:control->getChildren())
    {
        if(!child->visible())
            continue;

        const Rect r=child->getCanvasBounds();

        out<<std::string(depth*2, ' ')<<child->getTypeName()<<" ("<<r.x<<", "<<r.y<<", "<<r.w<<", "<<r.h<<")\n";
        list(child, depth+1, out);
    }
}

struct Counter: public event::Handler
{
    int count=0;
    void changed(event::Info) { ++count; }
};

//! A 640x480 canvas filled by a DockSpace; with \p panels, the five panels
//! made (undocked).
struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    DockSpace *space=nullptr;
    Counter changes;

    explicit Scene(bool panels=true)
    {
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
        space=canvas->newChild<DockSpace>("space");
        space->setDock(DockPosition::Center);
        space->onLayoutChanged.add(&changes, &Counter::changed);
        if(panels)
        {
            for(const char *id:Ids)
                make(id);
        }
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
    }

    DockPanel *make(const std::string &id)
    {
        DockPanel *panel=space->newPanel(id, "Title of "+id);
        controls::Label *label=panel->newChild<controls::Label>();

        label->setText("content of "+id);
        label->setDock(DockPosition::Top);
        return panel;
    }

    DockPanel *panel(const std::string &id) { return space->findPanel(id); }

    //! An editor's layout: scene and game tabbed, hierarchy left, inspector
    //! right (folded), console floating, game hidden.
    void build()
    {
        space->dock(panel("scene"), nullptr, DockArea::Center);
        space->dock(panel("game"), panel("scene"), DockArea::Center);
        space->dock(panel("hierarchy"), nullptr, DockArea::Left, 0.2f);
        space->dock(panel("inspector"), nullptr, DockArea::Right, 0.3f);
        space->floatPanel(panel("console"), Rect(200, 260, 300, 160));
        space->collapse(panel("inspector"));
        space->hide(panel("game"));
    }

    void settle()
    {
        for(int i=0; i<10; ++i)
        {
            canvas->updateCanvas();
            canvas->renderCanvas();
            if(canvas->getLayoutStats().passes == 0)
                break;
        }
    }

    std::string listing()
    {
        settle();

        std::ostringstream out;
        list(canvas, 0, out);
        return out.str();
    }
};

}//namespace

TEST_CASE("DockSpace layout: a layout saved and restored on a fresh canvas gives the same listing")
{
    std::string json;
    std::string listing;
    {
        Scene first;
        first.build();
        listing=first.listing();
        json=first.space->saveLayout();
    }
    REQUIRE(listing.find("DockFloatWindow") != std::string::npos);

    Scene second;
    REQUIRE(second.space->restoreLayout(json));
    CHECK(second.space->saveLayout() == json);
    CHECK(second.listing() == listing);
    CHECK(second.space->isPanelHidden(second.panel("game")));
    CHECK(second.space->isCollapsed(second.panel("inspector")));
    CHECK(second.space->getWindow(second.panel("console")) != nullptr);
    CHECK(second.changes.count == 0);
}

TEST_CASE("DockSpace layout: a restore asks the factory once for a missing id and leaves out an unknown one")
{
    std::string json;
    {
        Scene first;
        first.build();
        json=first.space->saveLayout();
    }
    // console named a second time, in another group: kept where it comes first
    const std::string twice=json.substr(0, json.find("\"hierarchy\""))+"\"console\",\"hierarchy\""+
        json.substr(json.find("\"hierarchy\"")+std::string("\"hierarchy\"").size());

    Scene second(false);
    second.make("scene");
    second.make("hierarchy");
    second.make("unused");
    second.space->dock(second.panel("unused"), nullptr, DockArea::Center);

    std::map<std::string, int> asked;
    const bool restored=second.space->restoreLayout(twice, [&](DockSpace *space, const String &id) -> DockPanel *
        {
            ++asked[id];
            // the factory knows the console and the inspector, not the game
            if((id == "console") || (id == "inspector"))
                return second.make(id);
            (void)space;
            return nullptr;
        });
    REQUIRE(restored);
    CHECK(asked == std::map<std::string, int>{{"console", 1}, {"game", 1}, {"inspector", 1}});
    CHECK_FALSE(second.space->getLayout().contains("game"));
    CHECK(second.space->getLayout().contains("console"));
    CHECK(second.space->getLayout().contains("inspector"));
    CHECK(second.space->getLayout().contains("scene"));
    // the panel it held that the layout does not name is undocked
    CHECK_FALSE(second.space->isDocked(second.panel("unused")));
    CHECK(second.panel("unused")->hidden());
    second.settle();
}

TEST_CASE("DockSpace layout: text that is no layout is refused, nothing changed")
{
    Scene scene;
    scene.build();

    const std::string before=scene.space->saveLayout();
    CHECK_FALSE(scene.space->restoreLayout("{\"version\":7}"));
    CHECK_FALSE(scene.space->restoreLayout("not json"));
    CHECK(scene.space->saveLayout() == before);
}

TEST_CASE("DockSpace layout: a workspace switch and a switch back give the first listing again")
{
    Scene scene;
    scene.build();

    const std::string first=scene.listing();
    REQUIRE(scene.space->saveWorkspace("Editing"));
    CHECK(scene.space->currentWorkspace() == "Editing");

    // a second arrangement, kept as Debugging
    scene.space->show(scene.panel("game"));
    scene.space->dock(scene.panel("console"), scene.panel("scene"), DockArea::Bottom);
    scene.space->collapse(scene.panel("inspector"), false);
    const std::string second=scene.listing();
    REQUIRE(second != first);
    REQUIRE(scene.space->saveWorkspace("Debugging"));
    CHECK(scene.space->workspaceNames() == std::vector<String>{"Debugging", "Editing"});

    REQUIRE(scene.space->switchWorkspace("Editing"));
    CHECK(scene.listing() == first);
    CHECK(scene.space->currentWorkspace() == "Editing");
    REQUIRE(scene.space->switchWorkspace("Debugging"));
    CHECK(scene.listing() == second);

    // a change in the current workspace is kept by the next switch
    scene.space->hide(scene.panel("hierarchy"));
    const std::string changed=scene.listing();
    REQUIRE(scene.space->switchWorkspace("Editing"));
    REQUIRE(scene.space->switchWorkspace("Debugging"));
    CHECK(scene.listing() == changed);

    // a switch to the current one changes nothing, shown or kept
    scene.space->hide(scene.panel("console"));
    const std::string live=scene.listing();
    const String liveLayout=scene.space->saveLayout();
    REQUIRE(scene.space->switchWorkspace("Debugging"));
    CHECK(scene.listing() == live);
    CHECK(scene.space->workspaceLayout("Debugging") == std::optional<String>(liveLayout));
    scene.space->show(scene.panel("console"));
    CHECK(scene.listing() == changed);

    CHECK_FALSE(scene.space->switchWorkspace("Nowhere"));
    CHECK(scene.listing() == changed);
    CHECK(scene.changes.count == 0);

    CHECK(scene.space->removeWorkspace("Debugging"));
    CHECK(scene.space->currentWorkspace().empty());
    CHECK(scene.space->workspaceNames() == std::vector<String>{"Editing"});
}

TEST_CASE("DockSpace layout: the workspaces kept by the app or the platform's storage come back")
{
    std::string listing;
    std::string kept;
    platform::setStorageFile("");
    {
        Scene first;
        first.build();
        first.space->setWorkspaceStorageKey("dock-test/workspaces");
        first.space->saveWorkspace("Editing");
        first.space->show(first.panel("game"));
        first.space->saveWorkspace("Debugging");
        first.space->switchWorkspace("Editing");
        listing=first.listing();
        kept=first.space->workspacesJson();
    }

    SUBCASE("the platform's storage, restoring the one that was current")
    {
        Scene second;
        CHECK(second.space->setWorkspaceStorageKey("dock-test/workspaces"));
        CHECK(second.space->currentWorkspace() == "Editing");
        CHECK(second.space->workspaceNames() == std::vector<String>{"Debugging", "Editing"});
        CHECK(second.listing() == listing);
    }
    SUBCASE("the app's")
    {
        Scene second;
        CHECK(second.space->loadWorkspaces(kept));
        CHECK(second.listing() == listing);
        CHECK_FALSE(second.space->loadWorkspaces("{\"current\":\"x\",\"workspaces\":{}}"));
        CHECK(second.space->currentWorkspace() == "Editing");
    }
    platform::storageRemove("dock-test/workspaces");
    platform::setStorageFile("");
}

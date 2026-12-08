/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A PropertyGrid's search.
 *
 *  A query shows the rows whose path (their groups' titles and their label,
 *  joined by " / ") holds it, ASCII letters folded, and the groups above
 *  them; a group whose own path holds it shows with every row in it. Every
 *  group is forced open while filtering, a lazy one building its rows so they
 *  are searched (a collapsed, never-built group's row is found, one added
 *  under a group the filter hid included). Clearing the
 *  query (setFilter(""), or the field emptied) gives each group back the
 *  expansion it had when the filter began and shows every row and group the
 *  filter hid; a row the app hid stays hidden through it all. Typing into the
 *  search field filters as setFilter() does, and each keystroke's frame lays
 *  out in one pass.
 */
#include "headlessFixture.h"

#include <gweni/controls/propertyGrid.h>
#include <gweni/controls/textBox.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;
    controls::PropertyGrid *grid;
    controls::PropertyRow *name;
    controls::PropertyGroup *transform;
    controls::PropertyRow *position;
    controls::PropertyRow *rotation;
    controls::PropertyGroup *pivot;
    controls::PropertyRow *offset;
    controls::PropertyGroup *light;
    controls::PropertyRow *intensity;
    controls::PropertyRow *tint;
    controls::PropertyGroup *physics;
    int physicsBuilds=0;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(500, 700);
        grid=canvas->newChild<controls::PropertyGrid>();
        grid->setDock(DockPosition::Center);

        name=grid->addRow(nullptr, "Name", "string");
        transform=grid->addGroup("Transform");
        position=grid->addRow(transform, "Position", "vec3");
        rotation=grid->addRow(transform, "Rotation", "vec3");
        pivot=grid->addGroup("Pivot", transform);
        offset=grid->addRow(pivot, "Offset", "float");
        light=grid->addGroup("Light");
        intensity=grid->addRow(light, "Intensity", "float");
        tint=grid->addRow(light, "Tint", "color");
        light->setExpanded(false);
        physics=grid->addGroup("Physics");
        physics->setExpanded(false);
        physics->setRowBuilder([this](controls::PropertyGroup *group) {
            ++physicsBuilds;
            group->addRow("Mass", "float");
            group->addRow("Drag", "float");
        });
        frame();
    }

    ~Scene()
    {
        delete canvas;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }
};

} // namespace

TEST_CASE("PropertyGrid search shows the rows whose path holds the query and their groups, forced open")
{
    Scene s;

    s.grid->setFilter("pos");
    CHECK(s.grid->isFiltering());
    CHECK(s.grid->getFilterMatchCount() == 1);
    CHECK_FALSE(s.position->hidden());
    CHECK(s.rotation->hidden());
    CHECK(s.pivot->hidden());
    CHECK(s.light->hidden());
    CHECK(s.name->hidden());
    CHECK_FALSE(s.transform->hidden());
    CHECK(s.transform->isExpanded());
    CHECK(s.grid->getSearchField()->getText() == "pos");

    // a lazy, collapsed group is built and searched
    s.grid->setFilter("MASS");
    CHECK(s.physicsBuilds == 1);
    CHECK_FALSE(s.physics->hidden());
    CHECK(s.physics->isExpanded());
    REQUIRE(s.physics->findRow("Mass") != nullptr);
    CHECK_FALSE(s.physics->findRow("Mass")->hidden());
    CHECK(s.physics->findRow("Drag")->hidden());
    CHECK(s.transform->hidden());
    CHECK(s.grid->getFilterMatchCount() == 1);

    // a group's title: every row in it, the group forced open
    s.grid->setFilter("light");
    CHECK_FALSE(s.light->hidden());
    CHECK(s.light->isExpanded());
    CHECK_FALSE(s.intensity->hidden());
    CHECK_FALSE(s.tint->hidden());
    CHECK(s.grid->getFilterMatchCount() == 2);

    // the path across groups
    s.grid->setFilter("pivot / off");
    CHECK_FALSE(s.offset->hidden());
    CHECK_FALSE(s.pivot->hidden());
    CHECK_FALSE(s.transform->hidden());
    CHECK(s.position->hidden());
    CHECK(s.grid->getFilterMatchCount() == 1);

    s.grid->setFilter("nothing like it");
    CHECK(s.grid->getFilterMatchCount() == 0);
    CHECK(s.transform->hidden());
    CHECK(s.light->hidden());
    CHECK(s.physics->hidden());
}

TEST_CASE("clearing the PropertyGrid search restores each group's expansion and shows what the filter hid, not what the app hid")
{
    Scene s;

    s.rotation->hide();
    s.grid->setFilter("i");
    CHECK(s.light->isExpanded());
    CHECK(s.physics->isExpanded());
    CHECK(s.rotation->hidden());

    s.grid->setFilter("in");
    s.grid->clearFilter();
    CHECK_FALSE(s.grid->isFiltering());
    CHECK(s.transform->isExpanded());
    CHECK(s.pivot->isExpanded());
    CHECK_FALSE(s.light->isExpanded());
    CHECK_FALSE(s.physics->isExpanded());
    for(controls::Base *control : {static_cast<controls::Base *>(s.name), static_cast<controls::Base *>(s.transform),
            static_cast<controls::Base *>(s.position), static_cast<controls::Base *>(s.pivot),
            static_cast<controls::Base *>(s.offset), static_cast<controls::Base *>(s.light),
            static_cast<controls::Base *>(s.intensity), static_cast<controls::Base *>(s.tint),
            static_cast<controls::Base *>(s.physics)})
        CHECK_FALSE(control->hidden());
    CHECK(s.rotation->hidden());
    CHECK(s.grid->getSearchField()->getText().empty());
}

TEST_CASE("typing into the PropertyGrid's search field filters, each keystroke one layout pass")
{
    Scene s;

    s.frame();
    s.grid->getSearchField()->setText("t");
    s.frame();
    CHECK(s.grid->getFilter() == "t");
    CHECK(s.canvas->getLayoutStats().passes == 1);

    s.grid->getSearchField()->setText("ti");
    s.frame();
    CHECK(s.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(s.position->hidden());

    s.grid->getSearchField()->setText("tin");
    s.frame();
    CHECK(s.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(s.tint->hidden());
    CHECK(s.position->hidden());
    CHECK(s.rotation->hidden());

    s.frame();
    CHECK(s.canvas->getLayoutStats().passes == 0);

    s.grid->getSearchField()->setText("");
    s.frame();
    CHECK(s.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(s.grid->isFiltering());
    CHECK_FALSE(s.position->hidden());
    CHECK_FALSE(s.light->isExpanded());
}

TEST_CASE("a lazy group added under a group the PropertyGrid search hid is built and searched by the next query")
{
    Scene s;

    s.grid->setFilter("pos");
    REQUIRE(s.light->hidden());

    controls::PropertyGroup *shadow=s.grid->addGroup("Shadow", s.light);
    int builds=0;

    shadow->setExpanded(false);
    shadow->setRowBuilder([&builds](controls::PropertyGroup *group) {
        ++builds;
        group->addRow("Bias", "float");
    });
    CHECK(builds == 0);

    s.grid->setFilter("bias");
    CHECK(builds == 1);
    CHECK(s.grid->getFilterMatchCount() == 1);
    CHECK_FALSE(s.light->hidden());
    CHECK_FALSE(shadow->hidden());
    REQUIRE(shadow->findRow("Bias") != nullptr);
    CHECK_FALSE(shadow->findRow("Bias")->hidden());
}

TEST_CASE("a lazy group's search labels keep it unbuilt for a query none of them matches")
{
    Scene s;
    controls::PropertyGroup *audio=s.grid->addGroup("Audio");
    int builds=0;

    audio->setExpanded(false);
    audio->setRowBuilder([&builds](controls::PropertyGroup *group) {
        ++builds;
        group->addRow("Volume", "float");
        group->addRow("Pitch", "float");
    });
    audio->setSearchLabels({"Volume", "Pitch"});
    REQUIRE(audio->hasSearchLabels());

    s.grid->setFilter("pos");
    CHECK(builds == 0);
    CHECK(audio->hidden());
    CHECK_FALSE(audio->isExpanded());

    s.grid->setFilter("pitch");
    CHECK(builds == 1);
    CHECK_FALSE(audio->hidden());
    CHECK(audio->isExpanded());
    REQUIRE(audio->findRow("Pitch") != nullptr);
    CHECK_FALSE(audio->findRow("Pitch")->hidden());
    CHECK(audio->findRow("Volume")->hidden());

    s.grid->clearFilter();
    CHECK_FALSE(audio->isExpanded());
}

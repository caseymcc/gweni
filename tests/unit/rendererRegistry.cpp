/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The textured renderer registry (skin::textured::ControlFactory,
 *  controlRenderer.h) is deterministic and reports its edges (#942):
 *  - two static renderers (ControlRegister) under one name are a duplicate,
 *    recorded in duplicateRenderers();
 *  - registerRenderer<R>() adds a name, and one already taken (by a static
 *    renderer or an explicit one) is a recorded duplicate that keeps its
 *    renderer, while registering the same renderer again changes nothing;
 *  - replaceRenderer<R>() replaces a name's renderer, a static one included
 *    (explicit beats static), the last replace winning, with no report;
 *  - a replace of a name with no renderer is recorded in
 *    unknownRendererReplacements() and still takes the name;
 *  - a replace after the name's renderer was handed to a control is recorded
 *    in lateRendererReplacements(): that control keeps the old renderer and
 *    a control made after it gets the new one.
 *
 *  Every name is this file's own and the lists are process-global, so each
 *  case checks the lists hold (or do not hold) its names, never their sizes.
 *  The controls are on a Canvas drawn by a real, un-init()'d TexturedSkin
 *  over the StubRenderer, as tests/unit/staticInitOnce.cpp's are.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/skins/textured/controlRenderer.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace gweni;
using skin::textured::ControlFactory;
using skin::textured::ControlRegister;
using skin::textured::ControlRenderer;
using skin::textured::TexturedSkin;

namespace
{

bool holds(const std::vector<std::string> &list, const std::string &name)
{
    return std::find(list.begin(), list.end(), name) != list.end();
}

//! A renderer on \p RendererBase named \p Name that draws nothing.
#define REGISTRY_PROBE(Class, RendererBase, Name)                                     \
class Class: public RendererBase<Class>                                             \
{                                                                             \
public:                                                                       \
    static void staticInit(TexturedSkin *) {}                                 \
    size_t requiredPrimitives() override { return 0; }                        \
    void update(renderer::Base *, controls::Base *) override {}               \
    inline static const std::string_view name=Name;                           \
};

// two static renderers under one name
REGISTRY_PROBE(StaticTwinA, ControlRegister, "RegistryStaticTwin")
REGISTRY_PROBE(StaticTwinB, ControlRegister, "RegistryStaticTwin")

REGISTRY_PROBE(NewProbe, ControlRenderer, "RegistryNew")
REGISTRY_PROBE(NewTaker, ControlRenderer, "RegistryNew")

// a static renderer an explicit one cannot take and an explicit one replaces
REGISTRY_PROBE(StaticHeld, ControlRegister, "RegistryStaticHeld")
REGISTRY_PROBE(StaticTaker, ControlRenderer, "RegistryStaticHeld")
REGISTRY_PROBE(StaticReplacement, ControlRenderer, "RegistryStaticHeld")
REGISTRY_PROBE(StaticLastReplacement, ControlRenderer, "RegistryStaticHeld")

REGISTRY_PROBE(UnknownReplacement, ControlRenderer, "RegistryUnknown")

REGISTRY_PROBE(LateOld, ControlRenderer, "RegistryLateProbe")
REGISTRY_PROBE(LateNew, ControlRenderer, "RegistryLateProbe")

#undef REGISTRY_PROBE

//! A control drawn by the "RegistryLateProbe" renderer.
class RegistryLateProbe: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(RegistryLateProbe, controls::Base) {}
};

template<typename R>
bool makes(TexturedSkin &skin, const char *name)
{
    std::unique_ptr<skin::Control> control=ControlFactory::create(&skin, name);

    return dynamic_cast<R *>(control.get()) != nullptr;
}

}//namespace

TEST_CASE("Renderer registry: two static renderers under one name are a recorded duplicate")
{
    test::StubRenderer renderer;
    TexturedSkin skin(&renderer);

    CHECK(holds(skin::textured::duplicateRenderers(), "RegistryStaticTwin"));
    // the one registered first keeps the name, whichever static initializer ran first
    CHECK((makes<StaticTwinA>(skin, "RegistryStaticTwin") || makes<StaticTwinB>(skin, "RegistryStaticTwin")));
}

TEST_CASE("Renderer registry: registerRenderer adds a name, and a taken one is a duplicate that keeps its renderer")
{
    test::StubRenderer renderer;
    TexturedSkin skin(&renderer);

    REQUIRE_FALSE(makes<NewProbe>(skin, "RegistryNew"));

    skin::textured::registerRenderer<NewProbe>();
    CHECK(makes<NewProbe>(skin, "RegistryNew"));
    // the same renderer again is no duplicate
    skin::textured::registerRenderer<NewProbe>();
    CHECK_FALSE(holds(skin::textured::duplicateRenderers(), "RegistryNew"));

    skin::textured::registerRenderer<NewTaker>();
    CHECK(holds(skin::textured::duplicateRenderers(), "RegistryNew"));
    CHECK(makes<NewProbe>(skin, "RegistryNew"));

    // a static renderer's name is taken the same way
    skin::textured::registerRenderer<StaticTaker>();
    CHECK(holds(skin::textured::duplicateRenderers(), "RegistryStaticHeld"));
}

TEST_CASE("Renderer registry: replaceRenderer replaces a static renderer, the last replace winning, with no report")
{
    test::StubRenderer renderer;
    TexturedSkin skin(&renderer);

    // nothing has asked for the name's renderer yet, so no replace is late
    skin::textured::replaceRenderer<StaticReplacement>();
    skin::textured::replaceRenderer<StaticLastReplacement>();
    CHECK(makes<StaticLastReplacement>(skin, "RegistryStaticHeld"));

    CHECK_FALSE(holds(skin::textured::unknownRendererReplacements(), "RegistryStaticHeld"));
    CHECK_FALSE(holds(skin::textured::lateRendererReplacements(), "RegistryStaticHeld"));
}

TEST_CASE("Renderer registry: replacing a name with no renderer is recorded and takes the name")
{
    test::StubRenderer renderer;
    TexturedSkin skin(&renderer);

    REQUIRE_FALSE(makes<UnknownReplacement>(skin, "RegistryUnknown"));

    skin::textured::replaceRenderer<UnknownReplacement>();
    CHECK(holds(skin::textured::unknownRendererReplacements(), "RegistryUnknown"));
    CHECK(makes<UnknownReplacement>(skin, "RegistryUnknown"));
}

TEST_CASE("Renderer registry: a replace after a control got the renderer is recorded, and only later controls get the new one")
{
    test::StubRenderer renderer;
    TexturedSkin skin(&renderer);
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(300, 200);

    skin::textured::registerRenderer<LateOld>();
    RegistryLateProbe *before=canvas->newChild<RegistryLateProbe>();
    REQUIRE(dynamic_cast<const LateOld *>(before->getSkinControl()) != nullptr);
    REQUIRE_FALSE(holds(skin::textured::lateRendererReplacements(), "RegistryLateProbe"));

    skin::textured::replaceRenderer<LateNew>();
    CHECK(holds(skin::textured::lateRendererReplacements(), "RegistryLateProbe"));

    RegistryLateProbe *after=canvas->newChild<RegistryLateProbe>();
    CHECK(dynamic_cast<const LateOld *>(before->getSkinControl()) != nullptr);
    CHECK(dynamic_cast<const LateNew *>(after->getSkinControl()) != nullptr);

    delete canvas;
}

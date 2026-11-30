/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni_cast tells apart two classes whose GWENI_CONTROL pairs are spelled
 *  the same (#933): internal::Text is GWENI_CONTROL(Text, Base) and
 *  property::Text GWENI_CONTROL_INLINE(Text, Base), so a class's identity
 *  taken from the literal "Base:Text" was one address for both wherever the
 *  compiler or the linker merged identical literals (every optimised build,
 *  and within one translation unit even at -O0), and gweni_cast<internal::Text>
 *  returned a property row, which the theme editor's refreshColors() then
 *  wrote past. On real instances on a Canvas drawn by the StubSkin: a
 *  property::Text and a property::ColorSelector are no internal::Text, an
 *  internal::Text is no property::Text, and each still casts to itself and to
 *  its own bases (ColorSelector to property::Text to property::Base). Two
 *  test-local classes declared GWENI_CONTROL_INLINE(Twin, controls::Base) in
 *  two namespaces of this one translation unit each cast to themselves and not
 *  to the other. gweni_cast<controls::Base> is null by design and not asserted.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/controls/property/colorSelector.h>
#include <gweni/controls/property/text.h>
#include <gweni/controls/text.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{

namespace one
{
class Twin: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Twin, controls::Base) {}
};
}

namespace two
{
class Twin: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Twin, controls::Base) {}
};
}

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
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
};

} // namespace

TEST_CASE("gweni_cast: a property::Text is no internal::Text")
{
    Scene scene;
    controls::Base *row=scene.canvas->newChild<controls::property::Text>();

    CHECK(gweni_cast<controls::internal::Text>(row) == nullptr);
    CHECK(gweni_cast<controls::property::Text>(row) == row);
    CHECK(gweni_cast<controls::property::Base>(row) == row);
    CHECK(gweni_cast<controls::property::ColorSelector>(row) == nullptr);
}

TEST_CASE("gweni_cast: a property::ColorSelector is no internal::Text")
{
    Scene scene;
    controls::Base *row=scene.canvas->newChild<controls::property::ColorSelector>();

    CHECK(gweni_cast<controls::internal::Text>(row) == nullptr);
    CHECK(gweni_cast<controls::property::ColorSelector>(row) == row);
    CHECK(gweni_cast<controls::property::Text>(row) == row);
    CHECK(gweni_cast<controls::property::Base>(row) == row);
}

TEST_CASE("gweni_cast: an internal::Text is no property::Text")
{
    Scene scene;
    controls::Base *text=scene.canvas->newChild<controls::internal::Text>();

    CHECK(gweni_cast<controls::internal::Text>(text) == text);
    CHECK(gweni_cast<controls::property::Text>(text) == nullptr);
    CHECK(gweni_cast<controls::property::ColorSelector>(text) == nullptr);
    CHECK(gweni_cast<controls::property::Base>(text) == nullptr);
}

TEST_CASE("gweni_cast: two classes spelled alike in one translation unit are two")
{
    Scene scene;
    controls::Base *first=scene.canvas->newChild<one::Twin>();
    controls::Base *second=scene.canvas->newChild<two::Twin>();

    CHECK(gweni_cast<one::Twin>(first) == first);
    CHECK(gweni_cast<two::Twin>(second) == second);
    CHECK(gweni_cast<two::Twin>(first) == nullptr);
    CHECK(gweni_cast<one::Twin>(second) == nullptr);
}

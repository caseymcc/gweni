/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni_cast tells apart two control classes whose GWENI_CONTROL arguments
 *  are spelled the same: property::Text and internal::Text are both declared
 *  (Text, Base), and an identity made of those words (the literal "Base:Text",
 *  merged by the compiler and the linker in optimised builds) cast a
 *  property::Text row to an internal::Text, which the theme editor's
 *  refreshColors then wrote past (#933). Real instances on the StubRenderer: a
 *  property::Text and a property::ColorSelector are no internal::Text, an
 *  internal::Text is no property::Text, ColorSelector or property::Base, and
 *  each still casts to itself and to its own bases. Two test-local classes
 *  declared GWENI_CONTROL_INLINE(Twin, controls::Base) in two namespaces of
 *  this one translation unit (whose literals the compiler pools even at -O0)
 *  each cast to itself and not to the other.
 */
#include "headlessFixture.h"

#include <gweni/controls/property/baseProperty.h>
#include <gweni/controls/property/colorSelector.h>
#include <gweni/controls/property/text.h>
#include <gweni/controls/text.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{

namespace one
{

class Twin: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Twin, controls::Base)
    {}
};

}//namespace one

namespace two
{

class Twin: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Twin, controls::Base)
    {}
};

}//namespace two

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
    }

    ~Scene()
    {
        delete canvas;
    }
};

}//namespace

TEST_CASE("gweni_cast: a property Text row and a ColorSelector row are no internal Text")
{
    Scene scene;
    controls::property::Text *row=scene.canvas->newChild<controls::property::Text>();
    controls::property::ColorSelector *color=scene.canvas->newChild<controls::property::ColorSelector>();

    CHECK(gweni_cast<controls::property::Text>(row) == row);
    CHECK(gweni_cast<controls::property::Base>(row) == row);
    CHECK(gweni_cast<controls::internal::Text>(row) == nullptr);
    CHECK(gweni_cast<controls::property::ColorSelector>(row) == nullptr);

    CHECK(gweni_cast<controls::property::ColorSelector>(color) == color);
    CHECK(gweni_cast<controls::property::Text>(color) == color);
    CHECK(gweni_cast<controls::property::Base>(color) == color);
    CHECK(gweni_cast<controls::internal::Text>(color) == nullptr);
}

TEST_CASE("gweni_cast: an internal Text is no property Text")
{
    Scene scene;
    controls::internal::Text *text=scene.canvas->newChild<controls::internal::Text>();

    CHECK(gweni_cast<controls::internal::Text>(text) == text);
    CHECK(gweni_cast<controls::property::Text>(text) == nullptr);
    CHECK(gweni_cast<controls::property::ColorSelector>(text) == nullptr);
    CHECK(gweni_cast<controls::property::Base>(text) == nullptr);
}

TEST_CASE("gweni_cast: two classes declared alike in one translation unit keep apart")
{
    Scene scene;
    one::Twin *first=scene.canvas->newChild<one::Twin>();
    two::Twin *second=scene.canvas->newChild<two::Twin>();

    CHECK(gweni_cast<one::Twin>(first) == first);
    CHECK(gweni_cast<two::Twin>(second) == second);
    CHECK(gweni_cast<two::Twin>(first) == nullptr);
    CHECK(gweni_cast<one::Twin>(second) == nullptr);
}

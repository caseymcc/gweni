/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Two control classes under one type name are reported (#942): setSkin()
 *  records the type name of the first control of each class with the class's
 *  identity, and a second class arriving under a recorded name is listed in
 *  controls::typeNameClashes(). Two test-local classes, both
 *  GWENI_CONTROL_INLINE(ClashTwin, ...) in two namespaces of this file, are a
 *  clash once a control of each is on a canvas; many controls of one class are
 *  not. A GWENI_CONTROL_INLINE_NAMED class reports its own type name and is no
 *  clash with the class whose name it shares: property::Text is PropertyText,
 *  property::CheckBox PropertyCheckBox, property::ComboBox PropertyComboBox and
 *  property::Base PropertyBase, so skinning them beside internal::Text,
 *  CheckBox, ComboBox and a plain Base lists none of those names.
 *
 *  The list is process-global and other files skin same-named local classes
 *  (Block, Probe, ...), so each check is about this file's names alone. The
 *  canvas is drawn by the StubSkin.
 */
#include "headlessFixture.h"

#include <gweni/controls/canvas.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/comboBox.h>
#include <gweni/controls/property/checkBox.h>
#include <gweni/controls/property/comboBox.h>
#include <gweni/controls/property/text.h>
#include <gweni/controls/text.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace gweni;

namespace
{

namespace one
{
class ClashTwin: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(ClashTwin, controls::Base) {}
};

class ClashSingle: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(ClashSingle, controls::Base) {}
};
}

namespace two
{
class ClashTwin: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(ClashTwin, controls::Base) {}
};
}

bool clashes(const std::string &name)
{
    const std::vector<std::string> names=controls::typeNameClashes();
    return std::find(names.begin(), names.end(), name) != names.end();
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
        delete canvas;
    }
};

} // namespace

TEST_CASE("Type name clash: two classes under one type name are listed once both are skinned")
{
    Scene scene;

    scene.canvas->newChild<one::ClashTwin>();
    CHECK_FALSE(clashes("ClashTwin"));

    scene.canvas->newChild<two::ClashTwin>();
    CHECK(clashes("ClashTwin"));
}

TEST_CASE("Type name clash: many controls of one class are no clash")
{
    Scene scene;

    for(int i=0; i<3; ++i)
        scene.canvas->newChild<one::ClashSingle>();
    CHECK_FALSE(clashes("ClashSingle"));
}

TEST_CASE("Type name clash: the property controls have type names of their own and clash with nothing")
{
    Scene scene;

    controls::Base *plain=scene.canvas->newChild<controls::Base>();
    controls::property::Text *propertyText=scene.canvas->newChild<controls::property::Text>();
    controls::property::CheckBox *propertyCheck=scene.canvas->newChild<controls::property::CheckBox>();
    controls::property::ComboBox *propertyCombo=scene.canvas->newChild<controls::property::ComboBox>();
    scene.canvas->newChild<controls::internal::Text>();
    scene.canvas->newChild<controls::CheckBox>();
    scene.canvas->newChild<controls::ComboBox>();

    CHECK(std::string(plain->getTypeName()) == "Base");
    CHECK(std::string(propertyText->getTypeName()) == "PropertyText");
    CHECK(std::string(propertyCheck->getTypeName()) == "PropertyCheckBox");
    CHECK(std::string(propertyCombo->getTypeName()) == "PropertyComboBox");
    CHECK(std::string(propertyText->getParentTypeName()) == "PropertyBase");

    for(const char *name : {"Base", "Text", "CheckBox", "ComboBox",
        "PropertyBase", "PropertyText", "PropertyCheckBox", "PropertyComboBox"})
    {
        INFO(name);
        CHECK_FALSE(clashes(name));
    }
    // they draw nothing themselves, so no skin renderer is missed for them
    CHECK(propertyText->drawsNothing());
    CHECK(propertyCheck->drawsNothing());
    CHECK(propertyCombo->drawsNothing());
}

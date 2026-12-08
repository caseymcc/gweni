/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  The property editor registry and a PropertyRow holding any value editor.
 *
 *  createPropertyEditor() makes each built-in type's editor (float and int a
 *  DragNumber, or a PropertySlider with a range, whole values for int at any
 *  range, a track press and a paste rounded; bool a
 *  Switch, or a CheckBoxWithLabel with no label when asked; vec2..4 a VectorField of that many
 *  components; color a ColorEdit; enum a SearchComboBox of the options; string
 *  a TextBox whose Escape cancels; key a KeyBindingEditor; path a FilePathEditor whose Escape cancels,
 *  its mode and exists-validator from the hints), each a value editor whose setValueText()
 *  and valueText() round-trip its value. registerPropertyEditor() adds an
 *  app's type, replaces a built-in one and, with no factory, removes one; an
 *  unknown type, or a factory making no value editor, gives null and leaves
 *  no control behind.
 *
 *  A PropertyRow takes any value editor (setEditor(); a control that is none
 *  is refused, the row keeping its editor) and places it in its value column;
 *  a legacy property::Base is a value editor too (its value text). Every row
 *  under one Properties, nested Properties included, shares its split: a
 *  nested row's label column is short by its indent and its value starts at
 *  the same x as the outer rows', the nested Properties' own bar has no
 *  width, and setSplitWidth() on either moves every row's value column.
 */
#include "headlessFixture.h"

#include <gweni/controls/checkBox.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/filePathEditor.h>
#include <gweni/controls/keyBindingEditor.h>
#include <gweni/controls/properties.h>
#include <gweni/controls/propertyEditors.h>
#include <gweni/controls/propertySlider.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/switch.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/vectorField.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

#include <cmath>
#include <memory>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 400);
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

struct ChangeCount: event::Handler
{
    int count=0;
    String value;

    void changed(event::Info info)
    {
        ++count;
        value=info.string;
    }
};

// The x of a control's left edge in the canvas.
int canvasX(controls::Base *control)
{
    return control->localPosToCanvas(Point(0, 0)).x;
}

} // namespace

TEST_CASE("the built-in property types make their editors, each a value editor that round-trips its value")
{
    Scene scene;

    struct Case
    {
        const char *type;
        controls::PropertyEditorHints hints;
        const char *value;
        const char *expected;
        bool (*isType)(controls::Base *);
    };

    const Case cases[]={
        {"float", {}, "1.5", "1.5", [](controls::Base *e) { return gweni_cast<controls::DragNumber>(e) != nullptr; }},
        {"int", {}, "7", "7", [](controls::Base *e) {
            auto *number=gweni_cast<controls::DragNumber>(e);
            return number && number->isInteger();
        }},
        {"float", controls::PropertyEditorHints::range(0, 10), "2.5", "2.5",
            [](controls::Base *e) { return gweni_cast<controls::PropertySlider>(e) != nullptr; }},
        {"int", controls::PropertyEditorHints::range(0, 10), "4", "4",
            [](controls::Base *e) {
                auto *slider=gweni_cast<controls::PropertySlider>(e);
                return slider && slider->getField()->isInteger();
            }},
        {"bool", {}, "1", "1", [](controls::Base *e) { return gweni_cast<controls::Switch>(e) != nullptr; }},
        {"vec2", {}, "1, 2", "1, 2", [](controls::Base *e) {
            auto *field=gweni_cast<controls::VectorField>(e);
            return field && field->getComponentCount() == 2;
        }},
        {"vec3", {}, "1, 2, 3", "1, 2, 3", [](controls::Base *e) {
            auto *field=gweni_cast<controls::VectorField>(e);
            return field && field->getComponentCount() == 3;
        }},
        {"vec4", {}, "1, 2, 3, 4", "1, 2, 3, 4", [](controls::Base *e) {
            auto *field=gweni_cast<controls::VectorField>(e);
            return field && field->getComponentCount() == 4;
        }},
        {"color", {}, "#11223344", "#11223344", [](controls::Base *e) { return gweni_cast<controls::ColorEdit>(e) != nullptr; }},
        {"enum", controls::PropertyEditorHints::choices({"Low", "Medium", "High"}), "Medium", "Medium",
            [](controls::Base *e) { return gweni_cast<controls::SearchComboBox>(e) != nullptr; }},
        {"string", {}, "hello", "hello", [](controls::Base *e) {
            auto *box=gweni_cast<controls::TextBox>(e);
            return box && box->getEscapeCancelsEdit();
        }},
        {"key", {}, "ctrl+shift+p", "Ctrl+Shift+P", [](controls::Base *e) {
            auto *field=gweni_cast<controls::KeyBindingEditor>(e);
            return field && !field->getCaptureMouse();
        }},
        {"path", {}, "/data/scene.json", "/data/scene.json", [](controls::Base *e) {
            auto *field=gweni_cast<controls::FilePathEditor>(e);
            return field && field->getEscapeCancelsEdit() && (field->getMode() == controls::FilePathEditor::Mode::OpenFile)
                && !field->hasValidator();
        }},
    };

    for(const Case &c : cases)
    {
        CAPTURE(c.type);
        CAPTURE(c.hints.hasRange);
        controls::Base *editor=controls::createPropertyEditor(scene.canvas, c.type, c.hints);

        REQUIRE(editor != nullptr);
        CHECK(c.isType(editor));
        REQUIRE(editor->asValueEditor() != nullptr);
        CHECK(editor->asValueEditor()->setValueText(c.value));
        CHECK(editor->asValueEditor()->valueText() == c.expected);
        delete editor;
    }
}

TEST_CASE("a path property takes its mode and exists-validator from the hints")
{
    Scene scene;
    controls::PropertyEditorHints hints;

    hints.pathMode="folder";
    hints.pathMustExist=true;

    std::unique_ptr<controls::Base> folder(controls::createPropertyEditor(scene.canvas, "path", hints));
    auto *field=gweni_cast<controls::FilePathEditor>(folder.get());

    REQUIRE(field != nullptr);
    CHECK((field->getMode() == controls::FilePathEditor::Mode::Folder));
    CHECK(field->hasValidator());

    hints.pathMode="save";
    hints.pathMustExist=false;

    std::unique_ptr<controls::Base> save(controls::createPropertyEditor(scene.canvas, "path", hints));
    field=gweni_cast<controls::FilePathEditor>(save.get());
    REQUIRE(field != nullptr);
    CHECK((field->getMode() == controls::FilePathEditor::Mode::SaveFile));
    CHECK_FALSE(field->hasValidator());
}

TEST_CASE("a bool property with checkBox hints is a CheckBoxWithLabel, and an int slider's value is whole")
{
    Scene scene;
    controls::PropertyEditorHints hints;

    hints.checkBox=true;

    std::unique_ptr<controls::Base> check(controls::createPropertyEditor(scene.canvas, "bool", hints));
    CHECK(gweni_cast<controls::CheckBoxWithLabel>(check.get()) != nullptr);

    std::unique_ptr<controls::Base> slider(controls::createPropertyEditor(scene.canvas, "int",
        controls::PropertyEditorHints::range(0, 10)));
    REQUIRE(slider != nullptr);
    CHECK(slider->asValueEditor()->setValueText("3.7"));
    CHECK(slider->asValueEditor()->valueText() == "4");
}

TEST_CASE("an int slider row's value is whole for any range, a track press and a paste included")
{
    for(const auto &range : {std::pair<double, double>(0, 10), std::pair<double, double>(0, 1000),
                             std::pair<double, double>(-3, 2500.5)})
    {
        INFO("range " << range.first << ".." << range.second);
        Scene scene;
        auto *slider=gweni_cast<controls::PropertySlider>(controls::createPropertyEditor(scene.canvas, "int",
            controls::PropertyEditorHints::range(range.first, range.second)));

        REQUIRE(slider != nullptr);
        slider->setBounds(10, 10, 400, 30);
        scene.frame();

        controls::Base *track=slider->getSlider();
        const Point at=track->localPosToCanvas(Point(track->getWidth()/3, track->getHeight()/2));

        input::resetPointerState();
        scene.canvas->inputMouseMoved(at.x, at.y, 0, 0);
        scene.canvas->inputMouseButton(0, true);
        scene.canvas->inputMouseButton(0, false);
        scene.frame();

        const float value=slider->getFloatValue();
        CHECK(value > range.first);
        CHECK(value == std::round(value));
        CHECK(slider->asValueEditor()->valueText() == controls::ValueEditor::numberText(double(std::round(value))));

        CHECK(slider->asValueEditor()->setValueText("329.4"));
        CHECK(slider->getFloatValue() == (range.second >= 329.4 ? 329.0f : float(std::floor(range.second))));
        input::resetPointerState();
    }
}

TEST_CASE("registerPropertyEditor adds, replaces and removes a type, and an unknown type or a non-editor gives null")
{
    Scene scene;
    const size_t children=scene.canvas->getChildren().size();

    CHECK_FALSE(controls::hasPropertyEditor("percent"));
    CHECK(controls::createPropertyEditor(scene.canvas, "percent") == nullptr);
    CHECK(scene.canvas->getChildren().size() == children);

    CHECK_FALSE(controls::registerPropertyEditor("percent", [](controls::Base *parent, const controls::PropertyEditorHints &) {
        auto *number=parent->newChild<controls::DragNumber>();
        number->setRange(0, 100);
        return number;
    }));
    CHECK(controls::hasPropertyEditor("percent"));

    const auto types=controls::propertyEditorTypes();
    CHECK(std::find(types.begin(), types.end(), "percent") != types.end());
    CHECK(std::is_sorted(types.begin(), types.end()));

    std::unique_ptr<controls::Base> percent(controls::createPropertyEditor(scene.canvas, "percent"));
    CHECK(gweni_cast<controls::DragNumber>(percent.get()) != nullptr);
    percent.reset();

    // a factory that makes no value editor: its control is deleted, null given
    CHECK(controls::registerPropertyEditor("percent", [](controls::Base *parent, const controls::PropertyEditorHints &) {
        return parent->newChild<controls::Label>();
    }));
    CHECK(controls::createPropertyEditor(scene.canvas, "percent") == nullptr);
    CHECK(scene.canvas->getChildren().size() == children);

    CHECK(controls::registerPropertyEditor("percent", nullptr));
    CHECK_FALSE(controls::hasPropertyEditor("percent"));

    // a built-in replaced and put back
    CHECK(controls::registerPropertyEditor("string", [](controls::Base *parent, const controls::PropertyEditorHints &) {
        return parent->newChild<controls::DragNumber>();
    }));
    std::unique_ptr<controls::Base> replaced(controls::createPropertyEditor(scene.canvas, "string"));
    CHECK(gweni_cast<controls::DragNumber>(replaced.get()) != nullptr);
    replaced.reset();
    controls::registerPropertyEditor("string", [](controls::Base *parent, const controls::PropertyEditorHints &) -> controls::Base * {
        auto *box=parent->newChild<controls::TextBox>();
        box->setEscapeCancelsEdit(true);
        return box;
    });
}

TEST_CASE("a PropertyRow holds any value editor, refuses a control that is none, and a legacy property is one")
{
    Scene scene;
    auto *properties=scene.canvas->newChild<controls::Properties>();
    properties->setDock(DockPosition::Top);

    controls::PropertyRow *row=properties->addEditor("Speed", "float");
    REQUIRE(row != nullptr);
    controls::Base *editor=row->getEditor();
    REQUIRE(editor != nullptr);
    CHECK((row->getProperty() == nullptr));
    CHECK((row->getValueEditor() == editor->asValueEditor()));
    CHECK((editor->getParent() == row));

    CHECK(properties->addEditor("Nothing", "no such type") == nullptr);

    // a Label is no value editor: refused, the row keeps its editor
    auto *label=scene.canvas->newChild<controls::Label>();
    row->setEditor(label);
    CHECK((row->getEditor() == editor));
    CHECK((label->getParent() == scene.canvas));

    controls::PropertyRow *legacy=properties->add("Name", "abc");
    REQUIRE(legacy->getValueEditor() != nullptr);
    CHECK((legacy->getEditor() == legacy->getProperty()));
    CHECK(legacy->getValueEditor()->valueText() == "abc");

    ChangeCount changes;
    legacy->onChange.add(&changes, &ChangeCount::changed);
    CHECK(legacy->getValueEditor()->setValueText("xyz"));
    CHECK(legacy->getProperty()->getPropertyValue() == "xyz");
    CHECK(changes.count == 1);
    CHECK(changes.value == "xyz");

    scene.frame();
    // the value column starts past the split
    CHECK(editor->getX() >= properties->getSplitWidth());
    CHECK(editor->getWidth() > 0);

    // the editor's focus is the row's Editing look
    CHECK_FALSE(row->isEditing());
    editor->focus();
    CHECK(row->isEditing());
    editor->unfocus();
    CHECK_FALSE(row->isEditing());
}

TEST_CASE("rows of a nested Properties share the outer split: their values line up and follow setSplitWidth")
{
    Scene scene;
    auto *outer=scene.canvas->newChild<controls::Properties>();
    outer->setDock(DockPosition::Top);

    controls::PropertyRow *top=outer->addEditor("Top", "float");

    // an indented container holding a nested Properties, as a group's content
    auto *group=outer->newChild<controls::Base>();
    group->setDock(DockPosition::Top);
    group->setPadding(Padding(16, 0, 0, 0));
    group->setSizeFlags({SizeFlag::Expand, SizeFlag::Shrink});
    auto *inner=group->newChild<controls::Properties>();
    inner->setDock(DockPosition::Top);
    controls::PropertyRow *nested=inner->addEditor("Nested", "float");

    CHECK((inner->getSplitOwner() == outer));
    CHECK((nested->getSplitOwner() == outer));
    CHECK((top->getSplitOwner() == outer));

    scene.frame();

    CHECK(canvasX(nested->getEditor()) == canvasX(top->getEditor()));
    CHECK(nested->getLabel()->getWidth() == top->getLabel()->getWidth()-16);

    // a drag of either split moves both
    inner->setSplitWidth(150);
    CHECK(outer->getRequestedSplitWidth() == 150);
    scene.frame();
    CHECK(canvasX(top->getEditor()) == canvasX(outer)+150+top->getLabel()->getX());
    CHECK(canvasX(nested->getEditor()) == canvasX(top->getEditor()));
}

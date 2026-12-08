/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/controls/propertyEditors.h>

#include <gweni/controls/base.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/filePathEditor.h>
#include <gweni/controls/keyBindingEditor.h>
#include <gweni/controls/propertySlider.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/switch.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/transformEditor.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/vectorField.h>

#include <algorithm>
#include <cmath>
#include <map>

namespace gweni
{
namespace controls
{
namespace
{

// The number rows: a DragNumber, or a PropertySlider over a range. An int's
// slider is whole (PropertySlider::setWhole(): every value it takes rounded)
// and its field rounds; its track is notched at every unit too, when there
// are few enough to tell apart.
Base *numberEditor(Base *parent, const PropertyEditorHints &hints, bool integer)
{
    if(hints.hasRange && (hints.max > hints.min))
    {
        PropertySlider *slider=parent->newChild<PropertySlider>();

        slider->setRange(static_cast<float>(hints.min), static_cast<float>(hints.max));
        if(hints.hasHardRange)
            slider->setHardRange(static_cast<float>(hints.hardMin), static_cast<float>(hints.hardMax));
        if(integer)
        {
            slider->setWhole(true);
            slider->getField()->setInteger(true);
            slider->setFormat("%.0f");

            const double units=hints.max-hints.min;

            if(units <= 100 && units == std::floor(units))
            {
                slider->getSlider()->setNotchCount(static_cast<int>(units));
                slider->getSlider()->setClampToNotches(true);
            }
        }
        if(!hints.format.empty())
            slider->setFormat(hints.format);
        return slider;
    }

    DragNumber *number=parent->newChild<DragNumber>();

    number->setInteger(integer);
    if(hints.hasRange)
        number->setRange(hints.min, hints.max);
    if(hints.hasHardRange)
        number->setHardRange(hints.hardMin, hints.hardMax);
    if(!hints.format.empty())
        number->setFormat(hints.format);
    return number;
}

Base *vectorEditor(Base *parent, const PropertyEditorHints &hints, int components)
{
    VectorField *field=parent->newChild<VectorField>();

    field->setComponentCount(components);
    if(hints.hasRange)
        field->setRange(hints.min, hints.max);
    if(!hints.format.empty())
        field->setFormat(hints.format);
    return field;
}

std::map<String, PropertyEditorFactory> &registry()
{
    static std::map<String, PropertyEditorFactory> factories={
        {"float", [](Base *parent, const PropertyEditorHints &hints) { return numberEditor(parent, hints, false); }},
        {"int", [](Base *parent, const PropertyEditorHints &hints) { return numberEditor(parent, hints, true); }},
        {"bool", [](Base *parent, const PropertyEditorHints &hints) -> Base * {
            // with no label, so its box sits at the value column's left and
            // the rest of the column is the row's
            if(hints.checkBox)
            {
                CheckBoxWithLabel *check=parent->newChild<CheckBoxWithLabel>();

                check->label()->hide();
                return check;
            }
            return parent->newChild<Switch>();
        }},
        {"vec2", [](Base *parent, const PropertyEditorHints &hints) { return vectorEditor(parent, hints, 2); }},
        {"vec3", [](Base *parent, const PropertyEditorHints &hints) { return vectorEditor(parent, hints, 3); }},
        {"vec4", [](Base *parent, const PropertyEditorHints &hints) { return vectorEditor(parent, hints, 4); }},
        {"color", [](Base *parent, const PropertyEditorHints &hints) -> Base * {
            ColorEdit *edit=parent->newChild<ColorEdit>();

            edit->setAlphaEnabled(hints.alpha);
            return edit;
        }},
        {"enum", [](Base *parent, const PropertyEditorHints &hints) -> Base * {
            SearchComboBox *box=parent->newChild<SearchComboBox>();

            for(const String &option : hints.options)
                box->addOption(option);
            return box;
        }},
        {"key", [](Base *parent, const PropertyEditorHints &hints) -> Base * {
            KeyBindingEditor *field=parent->newChild<KeyBindingEditor>();

            field->setCaptureMouse(hints.captureMouse);
            return field;
        }},
        {"transform", [](Base *parent, const PropertyEditorHints &) -> Base * {
            return parent->newChild<TransformEditor>();
        }},
        {"string", [](Base *parent, const PropertyEditorHints &) -> Base * {
            TextBox *box=parent->newChild<TextBox>();

            box->setEscapeCancelsEdit(true);
            return box;
        }},
        {"path", [](Base *parent, const PropertyEditorHints &hints) -> Base * {
            FilePathEditor *field=parent->newChild<FilePathEditor>();

            if(hints.pathMode == "save")
                field->setMode(FilePathEditor::Mode::SaveFile);
            else if(hints.pathMode == "folder")
                field->setMode(FilePathEditor::Mode::Folder);
            field->setExistsValidation(hints.pathMustExist);
            field->setEscapeCancelsEdit(true);
            return field;
        }},
    };

    return factories;
}

}//namespace

bool registerPropertyEditor(const String &type, PropertyEditorFactory factory)
{
    auto &factories=registry();
    const bool existed=(factories.find(type) != factories.end());

    if(factory)
        factories[type]=std::move(factory);
    else
        factories.erase(type);
    return existed;
}

bool hasPropertyEditor(const String &type)
{
    return registry().count(type) != 0;
}

std::vector<String> propertyEditorTypes()
{
    std::vector<String> types;

    for(const auto &entry : registry())
        types.push_back(entry.first);
    // a std::map's keys are sorted already
    return types;
}

Base *createPropertyEditor(Base *parent, const String &type, const PropertyEditorHints &hints)
{
    auto &factories=registry();
    auto found=factories.find(type);

    if(!parent || (found == factories.end()))
        return nullptr;

    Base *editor=found->second(parent, hints);

    if(editor && !editor->asValueEditor())
    {
        delete editor;
        return nullptr;
    }
    return editor;
}

}//namespace controls
}//namespace gweni

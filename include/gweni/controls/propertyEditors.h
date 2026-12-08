/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_controls_propertyeditors_h_
#define _gweni_controls_propertyeditors_h_

#include <gweni/export.h>
#include <gweni/platforms/platformTypes.h>

#include <functional>
#include <vector>

namespace gweni
{
namespace controls
{
class Base;

//! What a property row says about its value, for the factory that makes its
//! editor (createPropertyEditor()). A factory reads what applies to its type
//! and ignores the rest.
struct GWENI_EXPORT PropertyEditorHints
{
    //! A range: float and int rows get a PropertySlider over it, vec rows'
    //! components are held to it. Without one, float and int are DragNumbers.
    bool hasRange=false;
    double min=0;
    double max=1;
    //! Limits a typed value may reach past the range (PropertySlider's and
    //! DragNumber's hard range).
    bool hasHardRange=false;
    double hardMin=0;
    double hardMax=1;
    //! A number format (Slider::validValueFormat()'s rule); empty keeps the
    //! editor's own.
    String format;
    //! An enum row's options, in order: their labels are its values.
    std::vector<String> options;
    //! A bool row as a check box (a CheckBoxWithLabel with no label), not a
    //! Switch.
    bool checkBox=false;
    //! A color row's alpha field (on by default).
    bool alpha=true;
    //! A key row's capture of the mouse buttons too
    //! (KeyBindingEditor::setCaptureMouse).
    bool captureMouse=false;
    //! A path row's FilePathEditor::Mode: "open" (OpenFile, also for any other
    //! text), "save" or "folder"; with pathMustExist its exists-validator on.
    //! Its filters and browse handler are the app's, set on the row's editor.
    String pathMode;
    bool pathMustExist=false;

    //! The range as hints, for an addRow() call.
    static PropertyEditorHints range(double min, double max)
    {
        PropertyEditorHints hints;
        hints.hasRange=true;
        hints.min=min;
        hints.max=max;
        return hints;
    }
    static PropertyEditorHints choices(std::vector<String> options)
    {
        PropertyEditorHints hints;
        hints.options=std::move(options);
        return hints;
    }
};

//! Makes a row's editor as a child of \p parent: a control whose
//! asValueEditor() is not null. Null when it cannot.
using PropertyEditorFactory=std::function<Base *(Base *parent, const PropertyEditorHints &hints)>;

//! The editor registry: a property type name to the factory of its editor.
//! The built-in types (docs/architecture.md -> "The property grid"):
//! - "float", "int": a DragNumber (an integer one for int), or with a range
//!   a PropertySlider over it (whole steps for int);
//! - "bool": a Switch, or with PropertyEditorHints::checkBox a
//!   CheckBoxWithLabel with no label (its box at the column's left);
//! - "vec2", "vec3", "vec4": a VectorField of that many components;
//! - "color": a ColorEdit (RGBA, or RGB without PropertyEditorHints::alpha);
//! - "enum": a SearchComboBox of PropertyEditorHints::options;
//! - "string": a TextBox whose Escape cancels its edit;
//! - "key": a KeyBindingEditor (capturing the mouse buttons too with
//!   PropertyEditorHints::captureMouse);
//! - "path": a FilePathEditor (PropertyEditorHints::pathMode and
//!   pathMustExist), its Escape cancelling its edit too;
//! - "transform": a TransformEditor (Position, Rotation and Scale rows).
//!
//! Registers \p factory for \p type, an app's own or in place of a built-in
//! one; a null factory removes the type. Returns whether a factory was there
//! before. Call it from the UI thread.
GWENI_EXPORT bool registerPropertyEditor(const String &type, PropertyEditorFactory factory);
//! Whether \p type has a factory.
GWENI_EXPORT bool hasPropertyEditor(const String &type);
//! The types with a factory, sorted.
GWENI_EXPORT std::vector<String> propertyEditorTypes();
//! \p type's editor, made under \p parent; null (making nothing) for a type
//! with no factory or a factory that made no value editor (that control is
//! deleted).
GWENI_EXPORT Base *createPropertyEditor(Base *parent, const String &type,
    const PropertyEditorHints &hints=PropertyEditorHints());

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_propertyeditors_h_

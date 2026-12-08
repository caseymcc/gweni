/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_property_baseproperty_h_
#define _gweni_controls_property_baseproperty_h_

#include <gweni/controls/base.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/gweni.h>
#include <gweni/skin.h>
#include <gweni/utility.h>


namespace gweni
{
namespace controls
{
namespace property
{

class GWENI_EXPORT Base: public controls::Base
{
public:

    //! Type name PropertyBase, not the bare "Base" another control has (typeNameClashes()).
    //! Draws nothing itself: a row's value control; its children draw.
    GWENI_DRAWS_NOTHING

    GWENI_CONTROL_INLINE_NAMED(Base, controls::Base, PropertyBase)
    {
        setHeight(17);
    }

public:
    virtual String getPropertyValue() { return String(); }

    virtual void setPropertyValue(const String &v,
    bool fireChangeEvents=false) {}

    virtual bool isEditing() { return false; }

    //! A property is a value editor whose value is its text: valueText() is
    //! getPropertyValue(), setValueText() a setPropertyValue() firing the
    //! change events, so a PropertyRow reaches a legacy property as it reaches
    //! any typed editor (docs/architecture.md -> "The property grid").
    ValueEditor *asValueEditor() override { return &m_edits; }

    virtual void doChanged()
    {
        event::Info info(this);

        info.string=getPropertyValue();
        onChange.call(this, info);
    }

    void onPropertyValueChanged(event::Info)
    {
        doChanged();
    }

    event::Caller onChange;

    //! A part's edit (its ValueEditor's onEdit: the TextBox's, the
    //! CheckBox's, the ComboBox's, the colour picker's) reported as the
    //! property's own (ValueEditor::forward()), so a row of a legacy
    //! property reports the user's edits as a typed editor's does.
    void onPartEdit(event::Info info)
    {
        m_edits.forward(info, info.control);
    }

protected:

    ValueEditor m_edits{this, [this]() { return getPropertyValue(); }, [this](const String &text) {
        setPropertyValue(text, true);
        return true;
    }};
};


}//namespace property
}//namespace controls
}//namespace gweni

#endif//_gweni_controls_property_baseproperty_h_

/*
  * Gweni
  * Copyright (c) 2012 Facepunch Studios

  * See license in gweni.h
 */


#ifndef _gweni_controls_property_combobox_h_
#define _gweni_controls_property_combobox_h_

#include <gweni/controls/property/baseProperty.h>
#include <gweni/controls/comboBox.h>

namespace gweni
{
namespace controls
{
namespace property
{
class GWENI_EXPORT ComboBox: public property::Base
{
public:

    //! Type name PropertyComboBox, not the bare "ComboBox" another control has (typeNameClashes()).
    //! Draws nothing itself: its ComboBox draws.
    GWENI_DRAWS_NOTHING

    GWENI_CONTROL_INLINE_NAMED(ComboBox, property::Base, PropertyComboBox)
    {
        m_comboBox=newChild<gweni::controls::ComboBox>();
        m_comboBox->setDock(DockPosition::Center);
        m_comboBox->onSelection.add(this, &ParentClass::onPropertyValueChanged);
        m_comboBox->asValueEditor()->onEdit.add(this, &ParentClass::onPartEdit);
        m_comboBox->setTabable(true);
        m_comboBox->setKeyboardInputEnabled(true);
        setHeight(18);
    }

public:
    String getPropertyValue() override
    {
        gweni::controls::Label *control=m_comboBox->getSelectedItem();

        if(!control)
            return "";

        return control->getName();
    }

    void setPropertyValue(const String &val, bool fireChangeEvents) override
    {
        m_comboBox->selectItemByName(val, fireChangeEvents);
    }

    bool isEditing() override
    {
        return m_comboBox->isFocussed();
    }

    bool isHovered() const override
    {
        return ParentClass::isHovered() || m_comboBox->isHovered();
    }

    gweni::controls::ComboBox *getComboBox()
    {
        return m_comboBox;
    }

protected:

    gweni::controls::ComboBox *m_comboBox;
};


}
}
}
#endif//_gweni_controls_property_combobox_h_

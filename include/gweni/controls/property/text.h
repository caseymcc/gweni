/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_property_text_h_
#define _gweni_controls_property_text_h_

#include <gweni/controls/property/baseProperty.h>
#include <gweni/controls/textBox.h>

namespace gweni
{
namespace controls
{
namespace property
{

class GWENI_EXPORT Text: public Base
{
public:

    //! Type name PropertyText, not the bare "Text" another control has (typeNameClashes()).
    //! Draws nothing itself: its TextBox draws.
    GWENI_DRAWS_NOTHING

    GWENI_CONTROL_INLINE_NAMED(Text, Base, PropertyText)
    {
        m_textBox=newChild<TextBox>();
        m_textBox->setDock(DockPosition::Center);
        // the row is as high as the text line, not a TextBox's 20 (it is Fixed)
        m_textBox->setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
        // the row fits its value's text (a TextBox's width is its request)
        m_textBox->setSizedByText(true);
        m_textBox->setShouldDrawBackground(false);
        m_textBox->onTextChangedCaller.add(this, &ParentClass::onPropertyValueChanged);
        m_textBox->asValueEditor()->onEdit.add(this, &ParentClass::onPartEdit);
    }

public:
    String getPropertyValue() override
    {
        return m_textBox->getText();
    }

    void setPropertyValue(const String &v, bool fireChangeEvents) override
    {
        m_textBox->setText(v, fireChangeEvents);
    }

    bool isEditing() override
    {
        return m_textBox->isFocussed();
    }

    bool isHovered() const override
    {
        return ParentClass::isHovered() || m_textBox->isHovered();
    }

    TextBox *m_textBox;
};


}//namespace property
}//namespace controls
}//namespace gweni

#endif//_gweni_controls_property_text_h_

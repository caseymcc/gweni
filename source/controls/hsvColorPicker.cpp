/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/hsvColorPicker.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/colorControls.h>
#include <gweni/controls/colorPicker.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/label.h>
#include <gweni/utility.h>

namespace gweni
{
namespace controls
{


GWENI_CONTROL_CONSTRUCTOR(HSVColorPicker)
{
    setMouseInputEnabled(true);
    setSize(256, 64);
    //    enableCacheToTexture();   // TODO - fix texture caching.

    m_lerpBox=newChild<controls::ColorLerpBox>();
    m_lerpBox->onSelectionChanged.add(this, &HSVColorPicker::colorBoxChanged);
    m_lerpBox->setDock(DockPosition::Left);
    m_lerpBox->asValueEditor()->onEdit.add(this, &HSVColorPicker::onPartEdit);

    m_colorSlider=newChild<controls::ColorSlider>();
    m_colorSlider->setPos(m_lerpBox->getWidth()+15, 5);
    m_colorSlider->onSelectionChanged.add(this, &HSVColorPicker::colorSliderChanged);
    m_colorSlider->setDock(DockPosition::Left);
    m_colorSlider->asValueEditor()->onEdit.add(this, &HSVColorPicker::onPartEdit);

    m_after=newChild<internal::ColorDisplay>();
    m_after->setSize(48, 24);
    m_after->setPos(m_colorSlider->getX()+m_colorSlider->getWidth()+15, 5);

    m_before=newChild<internal::ColorDisplay>();
    m_before->setSize(48, 24);
    m_before->setPos(m_after->getX(), 28);

    int x=m_before->getX();
    int y=m_before->getY()+30;
    {
        Label *label=newChild<Label>();
        label->setText("R:");
        label->sizeToContents();
        label->setPos(x, y);

        TextBoxNumeric *numeric=newChild<TextBoxNumeric>();
        numeric->setName("RedBox");
        numeric->setPos(x+15, y-1);
        numeric->setSize(26, 16);
        numeric->setSelectAllOnFocus(true);
        numeric->onTextChangedCaller.add(this, &HSVColorPicker::onNumericTyped);
        numeric->asValueEditor()->onEdit.add(this, &HSVColorPicker::onPartEdit);
    }
    y+=20;
    {
        Label *label=newChild<Label>();
        label->setText("G:");
        label->sizeToContents();
        label->setPos(x, y);

        TextBoxNumeric *numeric=newChild<TextBoxNumeric>();
        numeric->setName("GreenBox");
        numeric->setPos(x+15, y-1);
        numeric->setSize(26, 16);
        numeric->setSelectAllOnFocus(true);
        numeric->onTextChangedCaller.add(this, &HSVColorPicker::onNumericTyped);
        numeric->asValueEditor()->onEdit.add(this, &HSVColorPicker::onPartEdit);
    }
    y+=20;
    {
        Label *label=newChild<Label>();
        label->setText("B:");
        label->sizeToContents();
        label->setPos(x, y);

        TextBoxNumeric *numeric=newChild<TextBoxNumeric>();
        numeric->setName("BlueBox");
        numeric->setPos(x+15, y-1);
        numeric->setSize(26, 16);
        numeric->setSelectAllOnFocus(true);
        numeric->onTextChangedCaller.add(this, &HSVColorPicker::onNumericTyped);
        numeric->asValueEditor()->onEdit.add(this, &HSVColorPicker::onPartEdit);
    }

    // the swatches and the boxes start at the box's selection, not at
    // ColorDisplay's default red
    setColor(m_lerpBox->getSelectedColor(), false, true);

    m_edits.setFormatter([this]() { return ColorButton::toHex(m_color, true); });
    m_edits.setParser([this](const String &text) {
        Color color;

        if(!ColorButton::fromHex(text, color, true))
            return false;

        const Color before=m_color;

        setColor(color);
        // setColor() fires nothing; a paste is the user's change
        if(m_edits.isPasting() && !(m_color == before))
            onColorChanged.call(this);
        return true;
    });
    m_edits.addClipboardAccelerators();
    m_edits.addClipboardAccelerators(m_lerpBox, m_lerpBox);
    m_edits.addClipboardAccelerators(m_colorSlider, m_colorSlider);
    // read-only and inherited reach its parts: the box, the hue strip and the
    // fields
    m_edits.setStateHandler([this](ValueEditor::State state) {
        if(state != ValueEditor::State::Mixed)
            ValueEditor::setPartsState(this, state, m_edits.hasState(state));
    });
}

void HSVColorPicker::onPartEdit(event::Info info)
{
    m_edits.forward(info, info.controlCaller);
}

void HSVColorPicker::onNumericTyped(event::Info info)
{
    TextBoxNumeric *box=gweni_cast<TextBoxNumeric>(info.controlCaller);

    if(!box)
        return;

    if(box->getText() == "")
        return;

    int textValue=clamp(atoi(box->getText().c_str()), 0, 255);

    Color newColor=m_color;

    if(box->getName().find("Red") != String::npos)
        newColor.r=textValue;
    else if(box->getName().find("Green") != String::npos)
        newColor.g=textValue;
    else if(box->getName().find("Blue") != String::npos)
        newColor.b=textValue;
    else if(box->getName().find("Alpha") != String::npos)
        newColor.a=textValue;

    // no change, but the field may hold text clamped to the value it had
    if(newColor == m_color)
    {
        updateControls(m_color);
        return;
    }

    // typing is the user's change, setColor a programmatic one
    setColor(newColor);
    onColorChanged.call(this);
}

void HSVColorPicker::updateControls(Color color)
{
    // What in the FUCK
    TextBoxNumeric *redBox=gweni_cast<TextBoxNumeric>(findChildByName("RedBox", false));

    // if you need to deal with pesky __int8 or char displaying as character instead of value, see:
    // https://stackoverflow.com/questions/19562103/uint8-t-cant-be-printed-with-cout/#21389821

    if(redBox)
        redBox->setText(toString(+color.r), false);

    TextBoxNumeric *greenBox=gweni_cast<TextBoxNumeric>(findChildByName("GreenBox", false));

    if(greenBox)
        greenBox->setText(toString(+color.g), false);

    TextBoxNumeric *blueBox=gweni_cast<TextBoxNumeric>(findChildByName("BlueBox", false));

    if(blueBox)
        blueBox->setText(toString(+color.b), false);

    m_after->setColor(color);
}

void HSVColorPicker::setColor(Color color, bool onlyHue, bool reset)
{
    // the box and the slider are set without their events, which would
    // read the colour back through them
    m_colorSlider->setColor(color, false);

    if(onlyHue)
    {
        m_lerpBox->setColor(color, true, false);
        m_color=m_lerpBox->getSelectedColor();
        m_color.a=color.a;
    }
    else
    {
        m_lerpBox->setColor(color, false, false);
        m_color=color;
    }

    if(reset)
        m_before->setColor(m_color);

    updateControls(m_color);
}

void HSVColorPicker::selectionChanged()
{
    Color color=m_lerpBox->getSelectedColor();

    color.a=m_color.a;
    if(color == m_color)
        return;

    m_color=color;
    updateControls(m_color);
    onColorChanged.call(this);
}

void HSVColorPicker::colorBoxChanged(event::Info)
{
    selectionChanged();
}

void HSVColorPicker::colorSliderChanged(event::Info)
{
    m_lerpBox->setHue(m_colorSlider->getHue(), false);
    selectionChanged();
}

}//namespace controls
}//namespace gweni

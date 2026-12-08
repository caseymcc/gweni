/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/colorPicker.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/horizontalSlider.h>
#include <gweni/controls/groupBox.h>
#include <gweni/controls/textBox.h>
#include <gweni/utility.h>

namespace gweni
{
namespace controls
{

static const int gc_pickChannelHeight=40;     // As small as boxes will go without clipping.

namespace internal
{

void ColorDisplay::setColor(gweni::Color color)
{
    if(color == m_color)
        return;

    m_color=color;
    redraw();
}

void ColorDisplay::setRed(int red)
{
    gweni::Color color=m_color;

    color.r=red;
    setColor(color);
}

void ColorDisplay::setGreen(int green)
{
    gweni::Color color=m_color;

    color.g=green;
    setColor(color);
}

void ColorDisplay::setBlue(int blue)
{
    gweni::Color color=m_color;

    color.b=blue;
    setColor(color);
}

void ColorDisplay::setAlpha(int alpha)
{
    gweni::Color color=m_color;

    color.a=alpha;
    setColor(color);
}

void ColorDisplay::setDrawCheckers(bool should)
{
    if(should == m_drawCheckers)
        return;

    m_drawCheckers=should;
    redraw();
}

}//namespace internal

namespace
{

// The channel a name such as "Red" or "RedBox" refers to, set to value.
void setChannel(gweni::Color &color, const gweni::String &name, int value)
{
    if(name.find("Red") != gweni::String::npos)
        color.r=value;
    else if(name.find("Green") != gweni::String::npos)
        color.g=value;
    else if(name.find("Blue") != gweni::String::npos)
        color.b=value;
    else if(name.find("Alpha") != gweni::String::npos)
        color.a=value;
}

}


GWENI_CONTROL_CONSTRUCTOR(ColorPicker)
{
    setMouseInputEnabled(true);
    setKeyboardInputEnabled(true);
    setSize(256, 150);
    createControls();
    setColor(gweni::Color(50, 60, 70, 255));
    m_edits.setFormatter([this]() { return ColorButton::toHex(m_color, true); });
    m_edits.setParser([this](const String &text) {
        gweni::Color color;

        if(!ColorButton::fromHex(text, color, true))
            return false;
        // setColor() fires onColorChanged even for the colour it has
        if(!(color == m_color))
            setColor(color);
        return true;
    });
    m_edits.addClipboardAccelerators();
    // read-only and inherited reach its sliders and fields
    m_edits.setStateHandler([this](ValueEditor::State state) {
        if(state != ValueEditor::State::Mixed)
            ValueEditor::setPartsState(this, state, m_edits.hasState(state));
    });
}

void ColorPicker::onPartEdit(event::Info info)
{
    m_edits.forward(info, info.controlCaller);
}

void ColorPicker::createColorControl(gweni::String name, int y)
{
    const int colorSize=10;

//    GroupBox *colorGroup=new GroupBox(this);
    GroupBox *colorGroup=newChild<GroupBox>();

    colorGroup->setPos(10, y);
    colorGroup->setText(name);
    colorGroup->setSize(160, gc_pickChannelHeight);
    colorGroup->setSizeFlags({SizeFlag::Fixed, SizeFlag::Elastic});
    colorGroup->setName(name+"groupbox");

//    internal::ColorDisplay *disp=new internal::ColorDisplay(colorGroup);
    internal::ColorDisplay *disp=colorGroup->newChild<internal::ColorDisplay>();

    disp->setName(name);
    disp->setBounds(0, 0, colorSize, colorSize);

//    TextBoxNumeric *numeric=new TextBoxNumeric(colorGroup);
    TextBoxNumeric *numeric=colorGroup->newChild<TextBoxNumeric>();

    numeric->setName(name+"Box");
    numeric->setPos(105, 0);
    numeric->setSize(26, 16);
    numeric->setSelectAllOnFocus(true);
    numeric->onTextChangedCaller.add(this, &ColorPicker::onNumericTyped);
    numeric->asValueEditor()->onEdit.add(this, &ColorPicker::onPartEdit);

//    HorizontalSlider *slider=new HorizontalSlider(colorGroup);
    HorizontalSlider *slider=colorGroup->newChild<HorizontalSlider>();

    slider->setPos(colorSize+5, 0);
    slider->setRange(0, 255);
    slider->setSize(80, std::max(colorSize, 15));
    slider->setName(name+"Slider");
    slider->onValueChanged.add(this, &ColorPicker::onSlidersMoved);
    slider->asValueEditor()->onEdit.add(this, &ColorPicker::onPartEdit);
}

void ColorPicker::onNumericTyped(event::Info info)
{
    TextBoxNumeric *box=gweni_cast<TextBoxNumeric>(info.controlCaller);

    if(!box)
        return;

    if(box->getText() == "")
        return;

    const int textValue=clamp(atoi(box->getText().c_str()), 0, 255);
    gweni::Color color=m_color;

    setChannel(color, box->getName(), textValue);
    setColor(color);
}

void ColorPicker::setColor(gweni::Color color)
{
    m_color=color;
    updateControls();
}

void ColorPicker::setRed(int red)
{
    gweni::Color color=m_color;

    color.r=red;
    if(!(color == m_color))
        setColor(color);
}

void ColorPicker::setGreen(int green)
{
    gweni::Color color=m_color;

    color.g=green;
    if(!(color == m_color))
        setColor(color);
}

void ColorPicker::setBlue(int blue)
{
    gweni::Color color=m_color;

    color.b=blue;
    if(!(color == m_color))
        setColor(color);
}

void ColorPicker::setAlpha(int alpha)
{
    gweni::Color color=m_color;

    color.a=alpha;
    if(!(color == m_color))
        setColor(color);
}

void ColorPicker::createControls()
{
    const int startY=0;

    createColorControl("Red", startY);
    createColorControl("Green", startY+gc_pickChannelHeight);
    createColorControl("Blue", startY+gc_pickChannelHeight*2);
    createColorControl("Alpha", startY+gc_pickChannelHeight*3);

//    GroupBox *finalGroup=new GroupBox(this);
    GroupBox *finalGroup=newChild<GroupBox>();

    finalGroup->setText("Result");
    finalGroup->setName("ResultGroupBox");
    finalGroup->setPlacement(Placement::Owner);
    m_result=finalGroup;

//    internal::ColorDisplay *disp=new internal::ColorDisplay(finalGroup);
    internal::ColorDisplay *disp=finalGroup->newChild<internal::ColorDisplay>();

    disp->setName("Result");
    disp->setBounds(0, 10, 32, 32);
    disp->setDrawCheckers(true);
    // updateControls();
}

void ColorPicker::updateColorControls(gweni::String name, gweni::Color col, int sliderVal)
{
    internal::ColorDisplay *disp=gweni_cast<internal::ColorDisplay>(findChildByName(name, true));
    disp->setColor(col);

    HorizontalSlider *slider=gweni_cast<HorizontalSlider>(findChildByName(name+"Slider", true));
    slider->setFloatValue(sliderVal);

    TextBoxNumeric *box=gweni_cast<TextBoxNumeric>(findChildByName(name+"Box", true));
    box->setText(gweni::toString(sliderVal));
}

void ColorPicker::updateControls()
{
    // This is a little weird, but whatever for now
    updateColorControls("Red", Color(getColor().r, 0, 0, 255), getColor().r);
    updateColorControls("Green", Color(0, getColor().g, 0, 255), getColor().g);
    updateColorControls("Blue", Color(0, 0, getColor().b, 255), getColor().b);
    updateColorControls("Alpha", Color(255, 255, 255, getColor().a), getColor().a);

    internal::ColorDisplay *disp=gweni_cast<internal::ColorDisplay>(findChildByName("Result", true));
    disp->setColor(Color(getColor().r, getColor().g, getColor().b, getColor().a));
    onColorChanged.call(this);
}

void ColorPicker::onSlidersMoved(event::Info info)
{
    /*
      *HorizontalSlider *redSlider      = gweni_cast<HorizontalSlider>(   findChildByName(
      *"RedSlider",   true ) );
      *HorizontalSlider *greenSlider    = gweni_cast<HorizontalSlider>(   findChildByName(
      *"GreenSlider", true ) );
      *HorizontalSlider *blueSlider = gweni_cast<HorizontalSlider>(   findChildByName(
      *"BlueSlider",  true ) );
      *HorizontalSlider *alphaSlider    = gweni_cast<HorizontalSlider>(   findChildByName(
      *"AlphaSlider", true ) );
     */
    HorizontalSlider *slider=gweni_cast<HorizontalSlider>(info.controlCaller);
    gweni::Color color=m_color;

    if(slider)
        setChannel(color, slider->getName(), slider->getFloatValue());

    setColor(color);
    // setColor( gweni::Color( redSlider->getValue(), greenSlider->getValue(),
    // blueSlider->getValue(), alphaSlider->getValue() ) );
}

// As high as the channel boxes reach, plus 5: a preferred height, which the
// parent gives this control, rather than a resize from inside its layout. The
// Result box, which this control places itself, is counted at resultX along X
// and at its own height along Y, wherever the height puts it.
void ColorPicker::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(dim == Dim::Y)
        m_preferredSize.height+=5;

    if(!m_result || m_result->hidden())
        return;

    const Size &result=m_result->getPreferredSize();
    const Margin &margin=m_result->getMargin();

    if(dim == Dim::X)
        m_preferredSize.width=std::max(m_preferredSize.width, preferredFromContent(
            resultX+result.width+margin.left+margin.right+m_padding.left+m_padding.right, Dim::X));
    else
        m_preferredSize.height=std::max(m_preferredSize.height, preferredFromContent(
            result.height+margin.top+margin.bottom+m_padding.top+m_padding.bottom, Dim::Y));
}

// The Result box is as big as it measures, at resultX, and centred vertically
// once this control has its height; each axis before the pass arranges it.
void ColorPicker::arrange(skin::Base *skin, Dim dim)
{
    if(m_result && !m_result->hidden())
    {
        const Size &result=m_result->getPreferredSize();

        if(dim == Dim::X)
            placeChild(m_result, resultX, m_result->getY(), result.width, m_result->getHeight());
        else
            placeChild(m_result, m_result->getX(), getHeight()/2-result.height/2, m_result->getWidth(), result.height);
    }

    ParentClass::arrange(skin, dim);
}

int ColorPicker::getColorByName(gweni::String colorName)
{
    if(colorName == "Red")
        return getColor().r;
    else if(colorName == "Green")
        return getColor().g;
    else if(colorName == "Blue")
        return getColor().b;
    else if(colorName == "Alpha")
        return getColor().a;
    else
        return 0;
}

gweni::String ColorPicker::getColorFromName(gweni::String name)
{
    if(name.find("Red") != gweni::String::npos)
        return "Red";

    if(name.find("Green") != gweni::String::npos)
        return "Green";

    if(name.find("Blue") != gweni::String::npos)
        return "Blue";

    if(name.find("Alpha") != gweni::String::npos)
        return "Alpha";
    else
        return "";
}

void ColorPicker::setColorByName(gweni::String colorName, int colorValue)
{
    if(colorName == "Red")
        setRed(colorValue);
    else if(colorName == "Green")
        setGreen(colorValue);
    else if(colorName == "Blue")
        setBlue(colorValue);
    else if(colorName == "Alpha")
        setAlpha(colorValue);
}

void ColorPicker::setAlphaVisible(bool visible)
{
    GroupBox *groupBox=gweni_cast<GroupBox>(findChildByName("Alphagroupbox", true));

    groupBox->setHidden(!visible);
    invalidate();
}

}//namespace controls
}//namespace gweni

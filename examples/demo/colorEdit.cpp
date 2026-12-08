#include "demo/colorEdit.h"
#include "gweni/controls/colorButton.h"
#include "gweni/controls/colorEdit.h"
#include "gweni/controls/colorPicker.h"
#include "gweni/controls/label.h"
#include "gweni/platforms/inputEvent.h"
#include <cmath>

namespace gweni
{

namespace
{

controls::Label *addCaption(controls::Base *parent, const char *text, int y)
{
    controls::Label *caption=parent->newChild<controls::Label>();

    caption->setText(text);
    caption->setPos(10, y);
    return caption;
}

}//namespace

// Colour fields: an opaque and a translucent ColorButton (the second over a
// checkerboard), a ColorEdit in hex without alpha and one in R, G, B, A with
// a translucent colour and a row of swatches in its picker, and an HDR one
// with an intensity field in stops. Both have the eyedropper, sampled by
// the demo's handler (colorEdit.h). A click on a ColorEdit's swatch opens its picker in a
// popup below it.
GWENI_CONTROL_CONSTRUCTOR(ColorEditDemo)
{
    setDock(DockPosition::Center);

    addCaption(this, "ColorButton: opaque, translucent", 10);
    {
        controls::ColorButton *opaque=newChild<controls::ColorButton>();

        opaque->setColor(Color(122, 162, 247, 255));
        opaque->setPos(10, 30);

        controls::ColorButton *translucent=newChild<controls::ColorButton>();

        translucent->setColor(Color(247, 118, 142, 128));
        translucent->setSize(40, 20);
        translucent->setPos(40, 30);
    }

    addCaption(this, "ColorEdit, hex without alpha", 64);
    {
        controls::ColorEdit *hex=newChild<controls::ColorEdit>();

        hex->setMode(controls::ColorEditMode::Hex);
        hex->setAlphaEnabled(false);
        hex->setColor(Color(158, 206, 106, 255));
        hex->setPos(10, 84);
    }

    addCaption(this, "ColorEdit, R G B A", 118);
    {
        controls::ColorEdit *rgba=newChild<controls::ColorEdit>();

        rgba->setColor(Color(224, 175, 104, 200));
        // the theme's palette, then three translucent ones
        rgba->setSwatches({Color(247, 118, 142, 255), Color(255, 158, 100, 255), Color(224, 175, 104, 255),
            Color(158, 206, 106, 255), Color(115, 218, 202, 255), Color(125, 207, 255, 255),
            Color(122, 162, 247, 255), Color(187, 154, 247, 255), Color(192, 202, 245, 255),
            Color(86, 95, 137, 255), Color(36, 40, 59, 255), Color(26, 27, 38, 255),
            Color(247, 118, 142, 128), Color(122, 162, 247, 128), Color(158, 206, 106, 96)});
        rgba->setPos(10, 138);
        m_rgba=rgba;
    }

    addCaption(this, "ColorEdit, HDR: R G B and an intensity in stops", 172);
    {
        controls::ColorEdit *hdr=newChild<controls::ColorEdit>();

        hdr->setAlphaEnabled(false);
        hdr->setHdr(true);
        hdr->setColor(Color(255, 158, 100, 255));
        hdr->setIntensity(2.5f);
        hdr->setPos(10, 192);
        m_hdr=hdr;
    }

    // the eyedropper: the next click on a swatch samples its colour
    m_status=addCaption(this, "Pick: click a swatch to sample its colour", 226);
    m_status->setHidden(true);
    for(controls::ColorEdit *edit : {m_rgba, m_hdr})
    {
        edit->setSampleHandler([this](controls::ColorEdit *e, controls::ColorEdit::SampleReply reply) {
            sample(e, std::move(reply));
        });
    }
}

ColorEditDemo::~ColorEditDemo()
{
    if(m_capturing)
        m_capturing->setInputCapture(nullptr);
}

void ColorEditDemo::sample(controls::ColorEdit * /*edit*/, controls::ColorEdit::SampleReply reply)
{
    controls::Canvas *canvas=getCanvas();

    if(!canvas)
        return;
    // a second Pick while waiting replaces the first's reply
    m_reply=std::move(reply);
    if(!m_capturing)
    {
        m_capturing=canvas;
        canvas->setInputCapture(this);
    }
    m_status->setHidden(false);
}

void ColorEditDemo::endSampling(bool take)
{
    if(!m_capturing)
        return;

    controls::Canvas *canvas=m_capturing;
    controls::ColorEdit::SampleReply reply=std::move(m_reply);

    m_capturing=nullptr;
    m_reply=nullptr;
    canvas->setInputCapture(nullptr);
    m_status->setHidden(true);
    if(!take || !reply)
        return;

    // the colour of the swatch under the click, if there is one
    for(controls::Base *control=canvas->getControlAt(m_mouse.x, m_mouse.y); control; control=control->getParent())
    {
        if(auto *button=gweni_cast<controls::ColorButton>(control))
        {
            reply(button->getColor());
            return;
        }
        if(auto *display=gweni_cast<controls::internal::ColorDisplay>(control))
        {
            reply(display->getColor());
            return;
        }
    }
}

void ColorEditDemo::captureMouseMoved(int x, int y, int /*deltaX*/, int /*deltaY*/)
{
    m_mouse=Point(x, y);
}

void ColorEditDemo::captureMouseButton(int button, bool down)
{
    // on the release, so the click's press and release are both the capture's
    if(button == 0 && !down)
        endSampling(true);
}

void ColorEditDemo::captureKey(int key, bool down)
{
    if(down && key == keys::Escape)
        endSampling(false);
}

void ColorEditDemo::captureTouch(int /*id*/, TouchPhase phase, float x, float y)
{
    // a tap samples as a click does: a phone has no Escape, so a lifted
    // finger always ends the capture, and a cancelled one takes nothing
    m_mouse=Point(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
    if(phase == TouchPhase::Up)
        endSampling(true);
    else if(phase == TouchPhase::Cancel)
        endSampling(false);
}

void ColorEditDemo::captureCanvasDeleted(controls::Canvas * /*canvas*/)
{
    m_capturing=nullptr;
    m_reply=nullptr;
}

}//namespace gweni

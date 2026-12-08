#ifndef _gweni_colorEdit_example_h_
#define _gweni_colorEdit_example_h_

#include <gweni/controls/base.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/colorEdit.h>

namespace gweni
{

namespace controls
{
class Label;
}

//! ColorEdit's features: swatches and recent colours in the picker popup, an
//! HDR field and the eyedropper. The demo's sample handler takes the next
//! click or tap on the canvas (Canvas::setInputCapture()) and replies with the
//! colour of the ColorButton or colour display under it, Escape, a cancelled
//! finger or a click elsewhere sampling nothing: an app reading its target with
//! SlotRenderer::readPixels() would reply with the pixel instead.
class ColorEditDemo: public controls::Base, public controls::InputCapture
{
public:
    GWENI_CONTROL(ColorEditDemo, controls::Base);
    ~ColorEditDemo() override;

public:

    controls::ColorEdit *getRgbaEdit() const { return m_rgba; }
    controls::ColorEdit *getHdrEdit() const { return m_hdr; }
    //! Whether the demo's handler is waiting for the click to sample.
    bool isSampling() const { return m_capturing != nullptr; }

    void captureMouseMoved(int x, int y, int deltaX, int deltaY) override;
    void captureMouseButton(int button, bool down) override;
    void captureKey(int key, bool down) override;
    void captureTouch(int id, TouchPhase phase, float x, float y) override;
    void captureCanvasDeleted(controls::Canvas *canvas) override;

protected:
    void sample(controls::ColorEdit *edit, controls::ColorEdit::SampleReply reply);
    //! Ends the capture, replying with the colour under \p at when \p take.
    void endSampling(bool take);

    controls::ColorEdit *m_rgba=nullptr;
    controls::ColorEdit *m_hdr=nullptr;
    controls::Label *m_status=nullptr;
    controls::Canvas *m_capturing=nullptr;
    controls::ColorEdit::SampleReply m_reply;
    Point m_mouse;
};

}//namespace gweni

#endif//_gweni_colorEdit_example_h_

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  MyGauge, a control of the consumer's own (docs/customControls.md walks
 *  through it): a level meter, a framed surface with a fill at z+1 as wide as
 *  its value's share and the value as text, a click stepping the value. It
 *  and its renderer use the installed headers alone and are registered by
 *  registerMyGauge(), which main.cpp and app.cpp call before a skin is made.
 */
#ifndef package_myGauge_h_
#define package_myGauge_h_

#include <gweni/controls/base.h>
#include <gweni/controls/label.h>
#include <gweni/skins/textured/controlRenderer.h>

namespace acme
{

class MyGauge: public gweni::controls::Base
{
public:
    // the type name, "MyGauge", is the one its renderer is registered under:
    // prefixed, so no control gweni adds later takes it
    GWENI_CONTROL(MyGauge, gweni::controls::Base);

    // GWENI_CONTROL ends in the protected constructor
public:
    //! The steps of the value, 0..Steps.
    static constexpr int Steps=10;

    void setValue(int value);
    int getValue() const { return m_value; }

    //! Where the fill is drawn, in the gauge's own coordinates (its renderer
    //! offsets it by getRenderBounds(), which is in its parent's).
    gweni::Rect fillRect() const;
    //! The value's label.
    gweni::controls::Label *valueLabel() const { return m_label; }

    void onMouseClickLeft(int x, int y, bool down) override;
    void updateColors() override;

private:
    int m_value=0;
    gweni::controls::Label *m_label=nullptr;
};

//! The gauge's renderer: the frame in its first slot, the fill in its second
//! at z+1. A ControlRenderer, which does not register itself:
//! registerMyGauge() registers it.
class MyGaugeRenderer: public gweni::skin::textured::ControlRenderer<MyGaugeRenderer>
{
public:
    inline static const std::string_view name="MyGauge";

    static void staticInit(gweni::skin::textured::TexturedSkin *) {}

    size_t requiredPrimitives() override { return 2; }
    // the fill is drawn at the gauge's z+1, so its first child comes after it
    size_t depthLayers() override { return 2; }

    void update(gweni::renderer::Base *renderer, gweni::controls::Base *control) override;
};

//! The gauge's theme entries, by the names a theme file sets them by.
const gweni::skin::textured::tokyonight::Surface &gaugeFrame();
const gweni::skin::textured::tokyonight::Surface &gaugeFill();
const gweni::Color &gaugeText();

//! Adds the gauge's surfaces (MyGaugeFrame, MyGaugeFill) and text colour
//! (MyGaugeText) and registers its renderer. Call it once, before a skin's
//! init() and before any gauge is made.
void registerMyGauge();

}//namespace acme

#endif//package_myGauge_h_

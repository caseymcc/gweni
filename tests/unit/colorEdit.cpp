/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  ColorButton and ColorEdit on a real Canvas with the real (un-init()'d)
 *  textured skin on a recording StubRenderer, clicked through
 *  input::onMouseClicked, keyed through input::onKeyEvent and typed through
 *  Canvas::inputCharacter.
 *
 *  ColorButton::toHex/fromHex round trip "#RRGGBB" and "#RRGGBBAA" (the '#'
 *  optional, either case) and refuse anything else: a non-hex digit, a
 *  3-digit shorthand, eight digits without alpha, a space, an empty string.
 *  A ColorButton gets its own renderer, one slot: a plain rounded rect (style
 *  4) while opaque, a checker (style 7) while translucent, its border
 *  ColorSwatch's at rest and ColorButtonHover's while hovered, a hover
 *  drawing that one slot. setColor with its colour marks nothing; a new one
 *  marks StateChange_Background only and sets the tooltip to its hex value.
 *
 *  ColorEdit: the R, G, B, A fields (or the hex field) show the colour;
 *  typing applies a field once it holds a whole value, with one
 *  onColorChanged per change of the colour and none for a no-op ("0175" for
 *  175, the same colour set again); text that is no value ("1.5", "#12",
 *  "") changes nothing and is reverted when the field loses the focus, and
 *  an out-of-range number is clamped then ("300" to 255, "-5" to 0). After a
 *  field edit, the only pending changes in the ColorEdit are the swatch's
 *  Background and that field's text. Alpha off hides the A field and makes
 *  the colour opaque, the hex field six digits. A click on the swatch opens
 *  an HSVColorPicker in a Popup anchored below it, holding the colour
 *  exactly, alpha included (#463); a
 *  field edit moves the picker, a picker change updates the swatch and the
 *  fields keeping the alpha, with no loop back; Escape, a click outside and
 *  a second click on the swatch close it. Deleting the ColorEdit gives its
 *  ids back, the popup's included. A canvas deleted with a ColorEdit whose
 *  popup was opened is safe in both orders its children can be in: the popup
 *  after the ColorEdit's holder, and before it once the holder was brought to
 *  the front (the canvas deleted the popup first, and ~ColorEdit touched it:
 *  a heap-use-after-free in the ASAN tree), the popup open or closed. The
 *  popup is the ColorEdit's (Base::createPopup, #490): so it is in a
 *  WindowControl brought to the front after the popup was opened, or never
 *  opened at all; and a ColorEdit taken off the canvas and deleted after it
 *  touches nothing of the popup the canvas deleted.
 *
 *  HSVColorPicker::setColor before any layout leaves the picker on exactly
 *  that colour (#413: RGBtoHSV gave al_color_rgb_to_hsv 0-255 channels where it
 *  takes 0-1, so the value was 255 times too large and the cursor on the
 *  box's top edge). property::ColorSelector's swatch is a ColorButton showing
 *  the "r g b" or "r,g,b" value.
 *
 *  The popup's swatch row (setSwatches()) and recent row: below the picker,
 *  each hidden while empty; a click on one of their buttons is one discrete
 *  edit (Begin, Update, Commit, the button its part) to its colour (opaque
 *  with alpha off), the popup staying open, marking nothing outside the
 *  button, the ColorEdit and the picker; the same colour again is no edit; a
 *  settled frame with the popup open draws nothing; the same swatch list
 *  again marks nothing. A row grown from 20 colours to 21 (the popup open,
 *  and closed then opened again) places every button in its cell, the new
 *  one too: a row of 16 children or more lays out only its changed children,
 *  a walk that skips arrangeHorizontal and arrangeVertical, so the buttons
 *  are placed in layout(). The recent colours are the commits that changed a
 *  colour (not a field focused and left, not setColor()), newest first, each
 *  once, at most RecentCount, shared by every ColorEdit, and the recent row
 *  shows them from the next open. The ColorEdit gives its ids back.
 *
 *  HDR (setHdr()): an intensity DragNumber after the colour's fields (kept
 *  there across a mode change), the intensity 0 without it and clamped to
 *  +-MaxStops with it, onColorChanged once per change of either; the value as
 *  text "#RRGGBBAA <stops>", set back as one change, a hex alone keeping the
 *  intensity; the swatch's HDR mark a ColorHdrMark child in its top-right
 *  corner, in front of it, drawn as a trapezoid that is a right triangle in
 *  ColorSwatchHdr's colour, hidden once HDR is off. A drag of the intensity
 *  field is one edit of the ColorEdit (Begin, an Update per change, Commit),
 *  the field its part, the colour kept.
 *
 *  The eyedropper (setSampleHandler()): a button after the fields (kept the
 *  last as the mode and HDR make them again), shown only with a handler; a
 *  click asks the handler and changes nothing; the reply, at once or later,
 *  is one discrete edit (the button its part) and a recent colour; a second
 *  reply, a reply superseded by a later click, one for a deleted ColorEdit
 *  and one pending when the handler is taken away do nothing.
 *
 *  The editor states (#998) reach the new parts: mixed, the intensity field
 *  is mixed too, and a swatch's pick (its colour the one beneath too) unmixes
 *  the ColorEdit as one discrete edit; read-only or disabled, the eyedropper
 *  is disabled, its click asks nothing and a reply meanwhile does nothing, the
 *  intensity field is read-only or disabled, one made again too.
 */
#include "headlessFixture.h"

#include <gweni/controls/button.h>
#include <gweni/controls/colorButton.h>
#include <gweni/controls/colorControls.h>
#include <gweni/controls/colorEdit.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/hsvColorPicker.h>
#include <gweni/controls/label.h>
#include <gweni/controls/popup.h>
#include <gweni/controls/property/colorSelector.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/windowControl.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedControls.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <cstdlib>
#include <vector>

using namespace gweni;
using controls::ColorButton;
using controls::ColorEdit;
using controls::ColorEditMode;
namespace tokyonight=skin::textured::tokyonight;

namespace
{

//! Records each slot's draws: its style (4 rounded, 7 checker) and border.
class SwatchRecorder: public test::StubRenderer
{
public:
    struct Draw
    {
        size_t id;
        int style;
        Color fill;
        Color border;
    };

    void drawRoundedRect(size_t primitiveId, Rect, float, float, Color top, Color, Color border, int) override
    {
        draws.push_back({primitiveId, 4, top, border});
    }

    void drawCheckerRect(size_t primitiveId, Rect, int, Color fill, Color, Color, float, float,
        Color border) override
    {
        draws.push_back({primitiveId, 7, fill, border});
    }

    void drawTrapezoid(size_t primitiveId, float x0, float x1, float top0, float top1, float bottom0,
        float bottom1, Color color, int zIndex) override
    {
        draws.push_back({primitiveId, 9, color, color});
        trapezoids.push_back({x0, x1, top0, top1, bottom0, bottom1, (float)zIndex});
    }

    const Draw *last(size_t id) const
    {
        for(auto it=draws.rbegin(); it != draws.rend(); ++it)
        {
            if(it->id == id)
                return &*it;
        }
        return nullptr;
    }

    std::vector<Draw> draws;
    //! Each drawTrapezoid's x0, x1, top0, top1, bottom0, bottom1 and z.
    std::vector<std::vector<float>> trapezoids;
};

struct Scene
{
    SwatchRecorder renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    float clock=10.0f;

    Scene()
    {
        // a second apart per press, so two presses are never a double click
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        // the hovered control, the focus and the button state are process-global
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
    }

    void frame()
    {
        renderer.draws.clear();
        renderer.trapezoids.clear();
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void moveOnto(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        canvas->inputMouseMoved(at.x+control->getWidth()/2, at.y+control->getHeight()/2, 0, 0);
        frame();
    }

    void leftClick(int x, int y)
    {
        clock+=1.0f;
        canvas->inputMouseMoved(x, y, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    void clickOn(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        leftClick(at.x+control->getWidth()/2, at.y+control->getHeight()/2);
    }

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
        frame();
    }

    //! Focuses \p field (all its text selected) and types \p text.
    void type(controls::TextBox *field, const char *text)
    {
        field->focus();
        field->onSelectAll(field);
        for(const char *c=text; *c; ++c)
            canvas->inputCharacter(static_cast<UnicodeChar>(*c));
    }

    ColorEdit *edit(const Color &color, ColorEditMode mode=ColorEditMode::Rgba)
    {
        ColorEdit *edit=canvas->newChild<ColorEdit>();

        edit->setMode(mode);
        edit->setColor(color, false);
        edit->setPos(20, 20);
        frame();
        return edit;
    }
};

bool sameColor(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

//! Every control under \p control (itself included) with a pending change.
void marked(controls::Base *control, std::vector<controls::Base *> &out)
{
    if(control->getStateChange() != controls::StateChange_Nothing)
        out.push_back(control);
    for(controls::Base *child : control->getActualChildren())
        marked(child, out);
}

bool inside(controls::Base *control, controls::Base *ancestor)
{
    for(; control; control=control->getParent())
    {
        if(control == ancestor)
            return true;
    }
    return false;
}

//! Counts onColorChanged.
struct Counter: public event::Handler
{
    int count=0;
    void changed(event::Info) { ++count; }
};

}//namespace

TEST_CASE("ColorButton::toHex and fromHex round trip #RRGGBB and #RRGGBBAA and refuse anything else")
{
    const Color color(0x7a, 0xa2, 0xf7, 0x40);

    CHECK(ColorButton::toHex(color, false) == "#7AA2F7");
    CHECK(ColorButton::toHex(color, true) == "#7AA2F740");
    CHECK(ColorButton::toHex(Color(0, 1, 15, 255), true) == "#00010FFF");

    Color parsed;
    REQUIRE(ColorButton::fromHex("#7AA2F7", parsed, false));
    CHECK(sameColor(parsed, Color(0x7a, 0xa2, 0xf7, 255)));
    REQUIRE(ColorButton::fromHex("7aa2f740", parsed, true));
    CHECK(sameColor(parsed, color));
    REQUIRE(ColorButton::fromHex(ColorButton::toHex(color, true), parsed, true));
    CHECK(sameColor(parsed, color));
    // six digits with alpha allowed: opaque
    REQUIRE(ColorButton::fromHex("#000000", parsed, true));
    CHECK(sameColor(parsed, Color(0, 0, 0, 255)));

    for(const char *bad : {"", "#", "#7AA2F", "#7AA2G7", "#FFF", "7AA2 F7", " #7AA2F7", "#7AA2F7 ", "##7AA2F7"})
    {
        CAPTURE(bad);
        Color kept(1, 2, 3, 4);
        CHECK_FALSE(ColorButton::fromHex(bad, kept, true));
        CHECK(sameColor(kept, Color(1, 2, 3, 4)));
    }
    Color kept(1, 2, 3, 4);
    CHECK_FALSE(ColorButton::fromHex("#7AA2F740", kept, false));
    CHECK(sameColor(kept, Color(1, 2, 3, 4)));
}

TEST_CASE("a ColorButton draws one slot, a checker while translucent, its border following hover")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        Scene scene;
        ColorButton *button=scene.canvas->newChild<ColorButton>();
        button->setPos(10, 10);
        button->setColor(Color(122, 162, 247, 255));
        CHECK(button->getToolTipText() == "#7AA2F7");
        scene.frame();

        REQUIRE(dynamic_cast<const skin::textured::ColorButton *>(button->getSkinControl()) != nullptr);
        const std::vector<size_t> &ids=button->getSkinControl()->getPrimitives();
        REQUIRE(ids.size() == 1);
        const SwatchRecorder::Draw *draw=scene.renderer.last(ids[0]);
        REQUIRE(draw != nullptr);
        CHECK(draw->style == 4);
        CHECK(sameColor(draw->fill, Color(122, 162, 247, 255)));
        CHECK(sameColor(draw->border, tokyonight::ColorSwatch.border));

        // the same colour again marks nothing and draws nothing
        button->setColor(Color(122, 162, 247, 255));
        CHECK(button->getStateChange() == controls::StateChange_Nothing);
        scene.frame();
        CHECK(scene.renderer.draws.empty());

        // translucent: a checker, Background alone, the tooltip with its alpha
        button->setColor(Color(247, 118, 142, 128));
        CHECK(button->getStateChange() == controls::StateChange_Background);
        CHECK(button->getToolTipText() == "#F7768E80");
        scene.frame();
        REQUIRE(scene.renderer.draws.size() == 1);
        CHECK(scene.renderer.draws[0].id == ids[0]);
        CHECK(scene.renderer.draws[0].style == 7);

        // hovered: its one slot again, with the hover border
        scene.moveOnto(button);
        REQUIRE(HoveredControl == button);
        REQUIRE(scene.renderer.draws.size() == 1);
        CHECK(scene.renderer.draws[0].id == ids[0]);
        CHECK(sameColor(scene.renderer.draws[0].border, tokyonight::ColorButtonHover.border));
        scene.frame();
        CHECK(scene.renderer.draws.empty());
    }
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("ColorEdit's RGBA fields apply a whole value as it is typed, once per change")
{
    Scene scene;
    ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
    Counter counter;
    edit->onColorChanged.add(&counter, &Counter::changed);

    REQUIRE(edit->getField(3) != nullptr);
    CHECK(edit->getField(0)->getText() == "224");
    CHECK(edit->getField(1)->getText() == "175");
    CHECK(edit->getField(2)->getText() == "104");
    CHECK(edit->getField(3)->getText() == "200");
    CHECK(gweni_cast<controls::TextBoxNumeric>(edit->getField(0)) != nullptr);
    CHECK(sameColor(edit->getSwatch()->getColor(), Color(224, 175, 104, 200)));

    // all of it selected, typing replaces it: 9, then 90
    scene.type(edit->getField(0), "90");
    CHECK(counter.count == 2);
    CHECK(sameColor(edit->getColor(), Color(90, 175, 104, 200)));
    CHECK(sameColor(edit->getSwatch()->getColor(), edit->getColor()));
    CHECK(edit->getSwatch()->getToolTipText() == "#5AAF68C8");

    // no-ops: the same number written another way, the same colour set again
    edit->getField(1)->setText("0175");
    edit->setColor(Color(90, 175, 104, 200));
    CHECK(counter.count == 2);

    // setColor shows the colour everywhere, firing once
    edit->setColor(Color(1, 2, 3, 4));
    CHECK(counter.count == 3);
    CHECK(edit->getField(0)->getText() == "1");
    CHECK(edit->getField(3)->getText() == "4");
    edit->setColor(Color(5, 6, 7, 8), false);
    CHECK(counter.count == 3);
    CHECK(edit->getField(2)->getText() == "7");
}

TEST_CASE("ColorEdit refuses what is no value, reverting it, and clamps a number when the field loses the focus")
{
    Scene scene;
    ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
    controls::TextBox *red=edit->getField(0);
    controls::TextBox *green=edit->getField(1);
    Counter counter;
    edit->onColorChanged.add(&counter, &Counter::changed);

    for(const char *bad : {"1.5", "", "-", "300", "-5"})
    {
        CAPTURE(bad);
        red->focus();
        red->setText(bad);
        CHECK(counter.count == 0);
        CHECK(edit->getColor().r == 224);
        green->focus();
        if(String(bad) == "300")
        {
            CHECK(edit->getColor().r == 255);
            CHECK(red->getText() == "255");
            CHECK(counter.count == 1);
            edit->setColor(Color(224, 175, 104, 200), false);
            counter.count=0;
        }
        else if(String(bad) == "-5")
        {
            CHECK(edit->getColor().r == 0);
            CHECK(red->getText() == "0");
            CHECK(counter.count == 1);
            edit->setColor(Color(224, 175, 104, 200), false);
            counter.count=0;
        }
        else
        {
            CHECK(red->getText() == "224");
            CHECK(counter.count == 0);
        }
    }

    // Return moves the focus on, which applies and canonicalises the field
    red->focus();
    red->setText("007");
    CHECK(edit->getColor().r == 7);
    scene.key(keys::Return);
    CHECK_FALSE(red->isFocussed());
    CHECK(red->getText() == "7");
}

TEST_CASE("ColorEdit's hex field takes six digits, eight with alpha, the '#' and either case")
{
    Scene scene;
    ColorEdit *edit=scene.edit(Color(158, 206, 106, 255), ColorEditMode::Hex);
    controls::TextBox *hex=edit->getField(0);
    Counter counter;
    edit->onColorChanged.add(&counter, &Counter::changed);

    REQUIRE(hex != nullptr);
    CHECK(edit->getField(1) == nullptr);
    CHECK(gweni_cast<controls::TextBoxNumeric>(hex) == nullptr);
    CHECK(hex->getText() == "#9ECE6AFF");

    hex->focus();
    hex->setText("#12");
    CHECK(counter.count == 0);
    hex->setText("1a2b3c");
    CHECK(counter.count == 1);
    CHECK(sameColor(edit->getColor(), Color(0x1a, 0x2b, 0x3c, 255)));
    // left as typed until the focus goes, then written as the colour
    CHECK(hex->getText() == "1a2b3c");
    hex->setText("#1A2B3C44");
    CHECK(counter.count == 2);
    CHECK(edit->getColor().a == 0x44);
    hex->setText("#1A2B3C4");
    hex->unfocus();
    CHECK(hex->getText() == "#1A2B3C44");
    CHECK(counter.count == 2);

    // alpha off: opaque, six digits, eight refused
    edit->setAlphaEnabled(false);
    CHECK(counter.count == 3);
    CHECK(edit->getColor().a == 255);
    CHECK(hex->getText() == "#1A2B3C");
    hex->focus();
    hex->setText("#11223344");
    CHECK(counter.count == 3);
    hex->setText("#112233");
    CHECK(counter.count == 4);
    CHECK(sameColor(edit->getColor(), Color(0x11, 0x22, 0x33, 255)));
}

TEST_CASE("alpha off hides ColorEdit's A field and makes the colour opaque")
{
    Scene scene;
    ColorEdit *edit=scene.edit(Color(10, 20, 30, 40));
    Counter counter;
    edit->onColorChanged.add(&counter, &Counter::changed);

    CHECK(edit->getField(3)->visible());
    edit->setAlphaEnabled(false);
    CHECK(counter.count == 1);
    CHECK(edit->getColor().a == 255);
    CHECK_FALSE(edit->getField(3)->visible());
    edit->setColor(Color(10, 20, 30, 40));
    CHECK(edit->getColor().a == 255);
    CHECK(counter.count == 1);
    edit->setAlphaEnabled(true);
    CHECK(edit->getField(3)->visible());
    CHECK(edit->getField(3)->getText() == "255");
}

TEST_CASE("a ColorEdit field edit marks only the swatch's Background and that field's text")
{
    Scene scene;
    ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
    controls::TextBox *red=edit->getField(0);
    scene.frame();

    // an edit from outside the keyboard: no focus, no caret
    red->setText("10");
    std::vector<controls::Base *> pending;
    marked(edit, pending);

    CHECK(edit->getSwatch()->getStateChange() == controls::StateChange_Background);
    bool redText=false;
    for(controls::Base *control : pending)
    {
        CAPTURE(control->getTypeName());
        if(control == edit->getSwatch())
            continue;
        REQUIRE(inside(control, red));
        CHECK(control != red);
        CHECK(control->getStateChange() == controls::StateChange_Text);
        redText=true;
    }
    CHECK(redText);
    scene.frame();

    // typed: nothing outside the swatch and the field it is typed into
    scene.type(edit->getField(2), "5");
    pending.clear();
    marked(edit, pending);
    for(controls::Base *control : pending)
    {
        CAPTURE(control->getTypeName());
        CHECK((control == edit->getSwatch() || inside(control, edit->getField(2))));
    }
    CHECK(edit->getSwatch()->getStateChange() == controls::StateChange_Background);
}

TEST_CASE("a click on ColorEdit's swatch opens an HSV picker in a Popup below it, kept in step with the fields")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        Scene scene;
        ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
        Counter counter;
        edit->onColorChanged.add(&counter, &Counter::changed);

        CHECK(edit->getPopup() == nullptr);
        scene.clickOn(edit->getSwatch());
        REQUIRE(edit->getPopup() != nullptr);
        REQUIRE(edit->getPicker() != nullptr);
        CHECK(edit->isPickerOpen());
        CHECK(scene.canvas->shownPopup() == edit->getPopup());
        CHECK(edit->getPopup()->getAnchor() == edit->getSwatch());
        const Point swatch=edit->getSwatch()->localPosToCanvas();
        const Point popup=edit->getPopup()->localPosToCanvas();
        CHECK(popup.y >= swatch.y+edit->getSwatch()->getHeight());
        CHECK(popup.x == swatch.x);
        // opening it shows the colour and changes nothing
        CHECK(sameColor(edit->getPicker()->getColor(), edit->getColor()));
        CHECK(counter.count == 0);
        CHECK(sameColor(edit->getColor(), Color(224, 175, 104, 200)));

        // a field edit moves the picker
        edit->getField(1)->setText("20");
        CHECK(counter.count == 1);
        CHECK(sameColor(edit->getPicker()->getColor(), Color(224, 20, 104, 200)));
        CHECK(sameColor(edit->getColor(), Color(224, 20, 104, 200)));

        // a click in the picker's saturation/value box reaches the swatch and
        // the fields, keeping the alpha, once
        controls::ColorLerpBox *box=nullptr;
        for(controls::Base *child : edit->getPicker()->getChildren())
        {
            if(!box)
                box=gweni_cast<controls::ColorLerpBox>(child);
        }
        REQUIRE(box != nullptr);
        const Point boxAt=box->localPosToCanvas();
        scene.leftClick(boxAt.x+box->getWidth()/2, boxAt.y+box->getHeight()/4);
        CHECK(edit->isPickerOpen());
        CHECK(counter.count == 2);
        const Color picked=edit->getColor();
        CHECK(sameColor(picked, edit->getPicker()->getColor()));
        CHECK(picked.a == 200);
        CHECK(sameColor(edit->getSwatch()->getColor(), picked));
        CHECK(edit->getField(1)->getText() == toString(+picked.g));

        // Escape, a click outside and a second click on the swatch close it
        scene.key(keys::Escape);
        CHECK_FALSE(edit->isPickerOpen());
        scene.clickOn(edit->getSwatch());
        CHECK(edit->isPickerOpen());
        CHECK(sameColor(edit->getPicker()->getColor(), picked));
        scene.leftClick(600, 460);
        CHECK_FALSE(edit->isPickerOpen());
        scene.clickOn(edit->getSwatch());
        CHECK(edit->isPickerOpen());
        scene.clickOn(edit->getSwatch());
        CHECK_FALSE(edit->isPickerOpen());
        CHECK(counter.count == 2);

        // closed, a field edit leaves the picker as it was
        const Color before=edit->getPicker()->getColor();
        edit->getField(0)->setText("99");
        CHECK(sameColor(edit->getPicker()->getColor(), before));

        delete edit;
        scene.frame();
        CHECK(scene.canvas->shownPopup() == nullptr);
    }
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("a canvas deleted with a ColorEdit whose picker was opened deletes the popup once, in either order")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();

    for(const bool front : {false, true})
    {
        for(const bool leaveOpen : {false, true})
        {
            CAPTURE(front);
            CAPTURE(leaveOpen);
            SwatchRecorder renderer;
            skin::textured::TexturedSkin skin{&renderer};
            controls::Canvas *canvas=new controls::Canvas(&skin);
            canvas->setSize(640, 480);

            // a holder, as a Window holding the field would be
            controls::Base *holder=canvas->newChild<controls::Base>();
            holder->setBounds(0, 0, 300, 200);
            ColorEdit *edit=holder->newChild<ColorEdit>();
            edit->setPos(10, 10);
            canvas->updateCanvas();
            canvas->renderCanvas();

            edit->togglePicker();
            REQUIRE(edit->getPopup() != nullptr);
            if(!leaveOpen)
                edit->togglePicker();
            CHECK(edit->isPickerOpen() == leaveOpen);
            // the popup is now after the holder; bringing the holder to the
            // front puts it after the popup, which the canvas then deletes first
            if(front)
                holder->bringToFront();
            canvas->updateCanvas();
            canvas->renderCanvas();

            HoveredControl=nullptr;
            KeyboardFocus=nullptr;
            MouseFocus=nullptr;
            delete canvas;
        }
    }
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("a canvas deleted with a ColorEdit in a WindowControl brought to the front, or detached first (#490)")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();

    // 0: never opened, 1: opened and closed, 2: open
    for(const int opened : {0, 1, 2})
    {
        for(const bool detach : {false, true})
        {
            CAPTURE(opened);
            CAPTURE(detach);
            SwatchRecorder renderer;
            skin::textured::TexturedSkin skin{&renderer};
            controls::Canvas *canvas=new controls::Canvas(&skin);
            canvas->setSize(640, 480);

            auto *window=canvas->newChild<controls::WindowControl>();
            window->setBounds(20, 20, 320, 240);
            ColorEdit *edit=window->newChild<ColorEdit>();
            edit->setPos(10, 10);
            canvas->updateCanvas();
            canvas->renderCanvas();

            if(opened > 0)
            {
                edit->togglePicker();
                REQUIRE(edit->getPopup() != nullptr);
                CHECK(edit->getPopup()->getOwner() == edit);
            }
            if(opened == 1)
                edit->togglePicker();
            window->bringToFront();
            canvas->updateCanvas();
            canvas->renderCanvas();
            // taken off the canvas, its popup stays there: the canvas deletes
            // it, and the ColorEdit is deleted after the canvas
            if(detach)
                edit->setParent(nullptr);

            HoveredControl=nullptr;
            KeyboardFocus=nullptr;
            MouseFocus=nullptr;
            delete canvas;
            if(detach)
                delete edit;
        }
    }
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("HSVColorPicker::setColor before any layout leaves the picker on that colour (#413)")
{
    Scene scene;
    controls::HSVColorPicker *picker=scene.canvas->newChild<controls::HSVColorPicker>();

    for(const Color &color : {Color(158, 206, 106, 255), Color(224, 175, 104, 255), Color(10, 20, 30, 255)})
    {
        picker->setColor(color);
        CHECK(sameColor(picker->getColor(), color));
    }
}

TEST_CASE("property::ColorSelector's swatch is a ColorButton showing its value")
{
    Scene scene;
    controls::property::ColorSelector *selector=scene.canvas->newChild<controls::property::ColorSelector>();

    REQUIRE(gweni_cast<ColorButton>(selector->m_button) != nullptr);
    CHECK(String(selector->m_button->getTypeName()) == "ColorButton");
    selector->setPropertyValue("255 0 0", false);
    CHECK(sameColor(selector->m_button->getColor(), Color(255, 0, 0, 255)));
    selector->setPropertyValue("10,20,30", false);
    CHECK(sameColor(selector->m_button->getColor(), Color(10, 20, 30, 255)));
    // not a colour: kept
    selector->setPropertyValue("red", false);
    CHECK(sameColor(selector->m_button->getColor(), Color(10, 20, 30, 255)));
    scene.frame();
    CHECK(dynamic_cast<const skin::textured::ColorButton *>(selector->m_button->getSkinControl()) != nullptr);
}

namespace
{
//! Each phase of a ColorEdit's onEdit, and the part it names.
struct EditRecorder: public event::Handler
{
    std::vector<controls::EditPhase> phases;
    std::vector<controls::Base *> parts;

    void edited(event::Info info)
    {
        phases.push_back((controls::EditPhase)info.integer);
        parts.push_back(info.control);
    }
};
}//namespace

TEST_CASE("ColorEdit's popup shows its swatches and the recent colours, a click on one a discrete edit")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        using controls::EditPhase;
        using controls::internal::ColorSwatchRow;
        Scene scene;
        ColorEdit::clearRecentColors();
        ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
        const std::vector<Color> swatches={Color(247, 118, 142, 255), Color(158, 206, 106, 255),
            Color(122, 162, 247, 128)};
        Counter counter;
        EditRecorder recorder;

        edit->setSwatches(swatches);
        edit->onColorChanged.add(&counter, &Counter::changed);
        edit->asValueEditor()->onEdit.add(&recorder, &EditRecorder::edited);

        scene.clickOn(edit->getSwatch());
        scene.frame();
        REQUIRE(edit->isPickerOpen());
        ColorSwatchRow *row=edit->getSwatchRow();
        REQUIRE(row != nullptr);
        REQUIRE(edit->getRecentRow() != nullptr);
        CHECK(row->visible());
        CHECK((row->getColors() == swatches));
        // no recent colour yet: the row is hidden
        CHECK_FALSE(edit->getRecentRow()->visible());
        // below the picker, inside the popup, the buttons in a row
        const Point rowAt=row->localPosToCanvas();
        const Point pickerAt=edit->getPicker()->localPosToCanvas();
        CHECK(rowAt.y >= pickerAt.y+edit->getPicker()->getHeight());
        CHECK(rowAt.y+row->getHeight() <= edit->getPopup()->localPosToCanvas().y+edit->getPopup()->getHeight());
        CHECK(row->getButton(1)->getX() == ColorSwatchRow::Cell+ColorSwatchRow::Gap);
        CHECK(row->getButton(3) == nullptr);

        // settled with it open: nothing drawn
        scene.frame();
        CHECK(scene.renderer.draws.empty());

        // a click on the second swatch: one discrete edit, its button the part,
        // the popup left open; marked only the clicked button, the ColorEdit's
        // swatch and fields and the picker
        controls::ColorButton *green=row->getButton(1);
        const Point at=green->localPosToCanvas();
        scene.clock+=1.0f;
        scene.canvas->inputMouseMoved(at.x+4, at.y+4, 0, 0);
        input::onMouseClicked(scene.canvas, 0, true);
        input::onMouseClicked(scene.canvas, 0, false);
        CHECK(sameColor(edit->getColor(), Color(158, 206, 106, 255)));
        CHECK(counter.count == 1);
        REQUIRE(recorder.phases.size() == 3);
        CHECK(recorder.phases[0] == EditPhase::Begin);
        CHECK(recorder.phases[1] == EditPhase::Update);
        CHECK(recorder.phases[2] == EditPhase::Commit);
        CHECK(recorder.parts == std::vector<controls::Base *>(3, green));
        std::vector<controls::Base *> pending;
        marked(scene.canvas, pending);
        for(controls::Base *control : pending)
        {
            CAPTURE(control->getTypeName());
            CHECK((control == green || control == scene.canvas || inside(control, edit) || inside(control, edit->getPicker())));
        }
        scene.frame();
        CHECK(edit->isPickerOpen());
        CHECK(sameColor(edit->getPicker()->getColor(), edit->getColor()));
        // the commit is a recent colour, shown from the next open on
        REQUIRE(ColorEdit::recentColors().size() == 1);
        CHECK(sameColor(ColorEdit::recentColors()[0], Color(158, 206, 106, 255)));
        CHECK_FALSE(edit->getRecentRow()->visible());

        // the same swatch again: no change, no edit
        recorder=EditRecorder();
        scene.clickOn(green);
        CHECK(recorder.phases.empty());
        CHECK(counter.count == 1);

        // the translucent one keeps its alpha
        scene.clickOn(row->getButton(2));
        CHECK(sameColor(edit->getColor(), Color(122, 162, 247, 128)));
        CHECK(ColorEdit::recentColors().size() == 2);

        // reopened, the recent row shows them, newest first, and a click on
        // one is a discrete edit too
        scene.clickOn(edit->getSwatch());
        scene.clickOn(edit->getSwatch());
        scene.frame();
        REQUIRE(edit->isPickerOpen());
        ColorSwatchRow *recent=edit->getRecentRow();
        CHECK(recent->visible());
        REQUIRE(recent->getColors().size() == 2);
        CHECK(sameColor(recent->getColors()[0], Color(122, 162, 247, 128)));
        CHECK(recent->localPosToCanvas().y >= rowAt.y+row->getHeight());
        recorder=EditRecorder();
        scene.clickOn(recent->getButton(1));
        CHECK(sameColor(edit->getColor(), Color(158, 206, 106, 255)));
        CHECK(recorder.parts == std::vector<controls::Base *>(3, recent->getButton(1)));
        scene.frame();
        scene.frame();
        CHECK(scene.renderer.draws.empty());

        // the same list again marks nothing; an empty one hides the row
        scene.frame();
        edit->setSwatches(swatches);
        pending.clear();
        marked(scene.canvas, pending);
        CHECK(pending.empty());
        edit->setSwatches({});
        scene.frame();
        CHECK_FALSE(row->visible());

        delete edit;
        scene.frame();
    }
    ColorEdit::clearRecentColors();
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("ColorEdit's swatch row grown from 20 colours to 21 places every button, the new one too")
{
    // a row of 16 children or more lays out only its changed children
    // (Base::m_changedChildren), whose walk skips arrangeHorizontal and
    // arrangeVertical: the buttons are placed in layout()
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        using controls::internal::ColorSwatchRow;
        Scene scene;
        ColorEdit::clearRecentColors();
        ColorEdit *edit=scene.edit(Color(224, 175, 104, 255));
        std::vector<Color> swatches;

        for(int i=0; i < 20; ++i)
            swatches.push_back(Color((unsigned char)(i*12), 100, 200, 255));
        edit->setSwatches(swatches);
        scene.clickOn(edit->getSwatch());
        scene.frame();
        REQUIRE(edit->isPickerOpen());

        for(int open=0; open < 2; ++open)
        {
            CAPTURE(open);
            swatches.push_back(Color(10, (unsigned char)(20+open), 30, 255));
            if(!open)
                edit->setSwatches(swatches);
            else
            {
                // set while the popup is closed, then opened again
                edit->togglePicker();
                scene.frame();
                REQUIRE_FALSE(edit->isPickerOpen());
                edit->setSwatches(swatches);
                edit->togglePicker();
            }
            scene.frame();
            scene.frame();
            REQUIRE(edit->isPickerOpen());

            ColorSwatchRow *row=edit->getSwatchRow();
            const int pitch=ColorSwatchRow::Cell+ColorSwatchRow::Gap;

            REQUIRE(row->getColors().size() == swatches.size());
            for(size_t i=0; i < swatches.size(); ++i)
            {
                CAPTURE(i);
                const controls::Base *button=row->getButton(i);
                REQUIRE(button != nullptr);
                CHECK(button->getX() == (int)(i%ColorSwatchRow::Columns)*pitch);
                CHECK(button->getY() == (int)(i/ColorSwatchRow::Columns)*pitch);
                CHECK(button->getWidth() == ColorSwatchRow::Cell);
                CHECK(button->getHeight() == ColorSwatchRow::Cell);
            }
        }
    }
    ColorEdit::clearRecentColors();
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("ColorEdit's recent colours: newest first, each once, at most RecentCount, only a commit that changed the colour")
{
    Scene scene;
    ColorEdit::clearRecentColors();
    for(int i=0; i < 10; ++i)
        ColorEdit::addRecentColor(Color((unsigned char)i, 0, 0, 255));
    REQUIRE(ColorEdit::recentColors().size() == ColorEdit::RecentCount);
    CHECK(ColorEdit::recentColors()[0].r == 9);
    CHECK(ColorEdit::recentColors()[7].r == 2);
    ColorEdit::addRecentColor(Color(5, 0, 0, 255));
    CHECK(ColorEdit::recentColors().size() == ColorEdit::RecentCount);
    CHECK(ColorEdit::recentColors()[0].r == 5);
    CHECK(ColorEdit::recentColors()[1].r == 9);
    ColorEdit::clearRecentColors();

    // an edit that commits with the colour unchanged ("-" typed, no value,
    // reverted as the field loses the focus) adds nothing; a typed colour
    // does, and is shared with every other ColorEdit
    ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
    ColorEdit *other=scene.edit(Color(1, 2, 3, 255));
    EditRecorder recorder;
    edit->asValueEditor()->onEdit.add(&recorder, &EditRecorder::edited);
    scene.type(edit->getField(0), "-");
    other->getSwatch()->focus();
    REQUIRE(recorder.phases.size() == 2);
    CHECK(recorder.phases[1] == controls::EditPhase::Commit);
    CHECK(edit->getColor().r == 224);
    CHECK(ColorEdit::recentColors().empty());
    scene.type(edit->getField(0), "90");
    other->getSwatch()->focus();
    REQUIRE(ColorEdit::recentColors().size() == 1);
    CHECK(sameColor(ColorEdit::recentColors()[0], Color(90, 175, 104, 200)));
    // an app's set is no user edit
    edit->setColor(Color(7, 7, 7, 7));
    CHECK(ColorEdit::recentColors().size() == 1);

    // a swatch picked with alpha off is opaque
    other->setAlphaEnabled(false);
    other->setSwatches({Color(122, 162, 247, 128)});
    scene.clickOn(other->getSwatch());
    scene.frame();
    REQUIRE(other->isPickerOpen());
    scene.clickOn(other->getSwatchRow()->getButton(0));
    CHECK(sameColor(other->getColor(), Color(122, 162, 247, 255)));
    CHECK(sameColor(ColorEdit::recentColors()[0], Color(122, 162, 247, 255)));
    ColorEdit::clearRecentColors();
}

TEST_CASE("ColorEdit's HDR: an intensity field in stops, the value the colour and its intensity, the swatch marked")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        Scene scene;
        ColorEdit::clearRecentColors();
        ColorEdit *edit=scene.edit(Color(255, 158, 100, 255));
        Counter counter;
        edit->onColorChanged.add(&counter, &Counter::changed);

        CHECK(edit->getIntensityField() == nullptr);
        CHECK(edit->getSwatch()->getHdrMark() == nullptr);
        // without HDR the intensity stays 0
        edit->setIntensity(3.0f);
        CHECK(edit->getIntensity() == 0.0f);
        CHECK(counter.count == 0);

        edit->setHdr(true);
        scene.frame();
        controls::DragNumber *field=edit->getIntensityField();
        REQUIRE(field != nullptr);
        CHECK(counter.count == 0);
        // after the colour's fields
        CHECK(field->getX() > edit->getField(3)->getX());
        CHECK(edit->getSwatch()->isHdr());

        // the mark: a triangle in the swatch's top-right corner, in front of it
        controls::internal::ColorHdrMark *mark=edit->getSwatch()->getHdrMark();
        REQUIRE(mark != nullptr);
        CHECK(mark->getX()+mark->getWidth() == edit->getSwatch()->getWidth()-1);
        CHECK(mark->getY() == 1);
        CHECK(mark->getWidth() == controls::internal::ColorHdrMark::Size);
        CHECK(mark->getZIndex() > edit->getSwatch()->getZIndex());
        edit->getSwatch()->setColor(Color(1, 2, 3, 255));
        edit->getSwatch()->setColor(edit->getColor());
        mark->redraw();
        scene.frame();
        REQUIRE(scene.renderer.trapezoids.size() == 1);
        const std::vector<float> &t=scene.renderer.trapezoids[0];
        // the left side no height at the top, the right side the whole height
        CHECK(t[2] == t[4]);
        CHECK(t[3] < t[5]);
        CHECK(t[1] > t[0]);
        CHECK(sameColor(scene.renderer.draws.back().fill, tokyonight::ColorSwatchHdr.top));

        // the API: clamped, once per change
        edit->setIntensity(2.5f);
        CHECK(edit->getIntensity() == 2.5f);
        CHECK(field->getNumber() == doctest::Approx(2.5));
        CHECK(counter.count == 1);
        edit->setIntensity(2.5f);
        CHECK(counter.count == 1);
        edit->setIntensity(20.0f, false);
        CHECK(edit->getIntensity() == ColorEdit::MaxStops);
        CHECK(counter.count == 1);
        edit->setIntensity(2.5f, false);

        // the value as text, and set back from it as one change
        CHECK(edit->asValueEditor()->valueText() == "#FF9E64FF 2.5");
        CHECK(edit->asValueEditor()->setValueText("#102030FF -1"));
        CHECK(sameColor(edit->getColor(), Color(16, 32, 48, 255)));
        CHECK(edit->getIntensity() == -1.0f);
        CHECK(counter.count == 2);
        // a hex alone keeps the intensity; a bad number is no value
        CHECK(edit->asValueEditor()->setValueText("#405060FF"));
        CHECK(edit->getIntensity() == -1.0f);
        CHECK_FALSE(edit->asValueEditor()->setValueText("#405060FF x"));
        CHECK(counter.count == 3);

        // a new mode keeps the field after the colour's
        edit->setMode(ColorEditMode::Hex);
        scene.frame();
        REQUIRE(edit->getIntensityField() != nullptr);
        CHECK(edit->getIntensityField()->getX() > edit->getField(0)->getX());
        CHECK(edit->getIntensityField()->getNumber() == doctest::Approx(-1.0));

        // off: the intensity is 0, firing once, the field gone, the mark hidden
        edit->setHdr(false);
        CHECK(edit->getIntensity() == 0.0f);
        CHECK(counter.count == 4);
        CHECK(edit->getIntensityField() == nullptr);
        CHECK_FALSE(edit->getSwatch()->isHdr());
        CHECK_FALSE(edit->asValueEditor()->setValueText("#405060FF 1"));
        scene.frame();
        CHECK_FALSE(mark->visible());

        delete edit;
        scene.frame();
    }
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("ColorEdit's intensity drag is one edit of the ColorEdit, the field its part, the colour kept")
{
    Scene scene;
    ColorEdit::clearRecentColors();
    ColorEdit *edit=scene.edit(Color(255, 158, 100, 255));
    edit->setHdr(true);
    scene.frame();
    Counter counter;
    EditRecorder recorder;
    edit->onColorChanged.add(&counter, &Counter::changed);
    edit->asValueEditor()->onEdit.add(&recorder, &EditRecorder::edited);

    controls::DragNumber *field=edit->getIntensityField();
    const Point at=field->localPosToCanvas();
    const int x=at.x+field->getWidth()/2, y=at.y+field->getHeight()/2;

    scene.clock+=1.0f;
    scene.canvas->inputMouseMoved(x, y, 0, 0);
    input::onMouseClicked(scene.canvas, 0, true);
    scene.frame();
    for(int i=1; i <= 4; ++i)
    {
        scene.canvas->inputMouseMoved(x+i*5, y, 5, 0);
        scene.frame();
    }
    input::onMouseClicked(scene.canvas, 0, false);
    scene.frame();

    // 20 units at 0.05 stops a unit
    CHECK(edit->getIntensity() == doctest::Approx(1.0f));
    CHECK(sameColor(edit->getColor(), Color(255, 158, 100, 255)));
    CHECK(counter.count == 4);
    REQUIRE(recorder.phases.size() == 6);
    CHECK(recorder.phases.front() == controls::EditPhase::Begin);
    for(size_t i=1; i < 5; ++i)
        CHECK(recorder.phases[i] == controls::EditPhase::Update);
    CHECK(recorder.phases.back() == controls::EditPhase::Commit);
    CHECK(recorder.parts == std::vector<controls::Base *>(6, field));
    CHECK(edit->asValueEditor()->valueText() == "#FF9E64FF 1");
    ColorEdit::clearRecentColors();
}

TEST_CASE("ColorEdit's swatches, eyedropper and intensity field follow its mixed, read-only and disabled states")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        using controls::EditPhase;
        Scene scene;
        ColorEdit::clearRecentColors();
        ColorEdit *edit=scene.edit(Color(224, 175, 104, 255));
        controls::ValueEditor *edits=edit->asValueEditor();
        Counter counter;
        EditRecorder recorder;
        std::vector<ColorEdit::SampleReply> replies;

        edit->setHdr(true);
        edit->setSwatches({Color(247, 118, 142, 255), Color(158, 206, 106, 255)});
        edit->setSampleHandler([&](ColorEdit *, ColorEdit::SampleReply reply) { replies.push_back(std::move(reply)); });
        edit->onColorChanged.add(&counter, &Counter::changed);
        edits->onEdit.add(&recorder, &EditRecorder::edited);
        scene.frame();
        controls::DragNumber *intensity=edit->getIntensityField();
        controls::Button *pick=edit->getEyedropper();
        REQUIRE(intensity != nullptr);
        REQUIRE(pick != nullptr);

        // mixed: the intensity field too; a swatch's pick unmixes it, one
        // discrete edit
        edits->setMixed(true);
        CHECK(intensity->asValueEditor()->isMixed());
        scene.clickOn(edit->getSwatch());
        scene.frame();
        REQUIRE(edit->isPickerOpen());
        controls::ColorButton *red=edit->getSwatchRow()->getButton(0);
        scene.clickOn(red);
        CHECK(sameColor(edit->getColor(), Color(247, 118, 142, 255)));
        CHECK_FALSE(edits->isMixed());
        CHECK_FALSE(intensity->asValueEditor()->isMixed());
        REQUIRE(recorder.phases.size() == 3);
        CHECK(recorder.phases[0] == EditPhase::Begin);
        CHECK(recorder.phases[2] == EditPhase::Commit);
        CHECK(recorder.parts == std::vector<controls::Base *>(3, red));
        // mixed over the very colour picked: still the edit that unmixes it
        edits->setMixed(true);
        scene.clickOn(red);
        CHECK_FALSE(edits->isMixed());
        CHECK(recorder.phases.size() == 6);
        CHECK(counter.count == 1);
        input::onKeyEvent(scene.canvas, keys::Escape, true);
        input::onKeyEvent(scene.canvas, keys::Escape, false);
        scene.frame();

        // read-only: the eyedropper disabled, a pending reply dropped, the
        // intensity field read-only
        scene.clickOn(pick);
        REQUIRE(replies.size() == 1);
        edits->setReadOnly(true);
        CHECK(pick->isDisabled());
        CHECK(intensity->asValueEditor()->isReadOnly());
        replies[0](Color(1, 2, 3, 255));
        edit->requestSample();
        CHECK(replies.size() == 1);
        CHECK(sameColor(edit->getColor(), Color(247, 118, 142, 255)));
        edits->setReadOnly(false);
        CHECK_FALSE(pick->isDisabled());
        CHECK_FALSE(intensity->asValueEditor()->isReadOnly());

        // disabled: the same, the intensity field and its label disabled; a
        // field made again (a mode change) is disabled too
        scene.clickOn(pick);
        REQUIRE(replies.size() == 2);
        edit->setDisabled(true);
        CHECK(pick->isDisabled());
        CHECK(intensity->isDisabled());
        edit->setMode(ColorEditMode::Hex);
        CHECK(edit->getIntensityField()->isDisabled());
        replies[1](Color(4, 5, 6, 255));
        edit->requestSample();
        CHECK(replies.size() == 2);
        CHECK(sameColor(edit->getColor(), Color(247, 118, 142, 255)));
        CHECK(counter.count == 1);
        CHECK(recorder.phases.size() == 6);
        edit->setDisabled(false);
        CHECK_FALSE(pick->isDisabled());
        CHECK_FALSE(edit->getIntensityField()->isDisabled());

        delete edit;
        scene.frame();
    }
    ColorEdit::clearRecentColors();
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

TEST_CASE("ColorEdit's eyedropper asks the app's handler, and its reply, now or later, is one discrete edit")
{
    const test::IdBankCounts baseline=test::IdBankCounts::now();
    {
        Scene scene;
        ColorEdit::clearRecentColors();
        ColorEdit *edit=scene.edit(Color(224, 175, 104, 200));
        Counter counter;
        EditRecorder recorder;
        edit->onColorChanged.add(&counter, &Counter::changed);
        edit->asValueEditor()->onEdit.add(&recorder, &EditRecorder::edited);

        // no handler, no button
        CHECK(edit->getEyedropper() == nullptr);

        std::vector<ColorEdit::SampleReply> replies;
        std::vector<ColorEdit *> asked;
        edit->setSampleHandler([&](ColorEdit *e, ColorEdit::SampleReply reply) {
            asked.push_back(e);
            replies.push_back(std::move(reply));
        });
        scene.frame();
        controls::Button *pick=edit->getEyedropper();
        REQUIRE(pick != nullptr);
        CHECK(pick->visible());
        // after the fields, the last of them
        CHECK(pick->getX() > edit->getField(3)->getX());
        edit->setHdr(true);
        edit->setMode(ColorEditMode::Hex);
        scene.frame();
        CHECK(pick->getX() > edit->getIntensityField()->getX());
        CHECK(edit->getIntensityField()->getX() > edit->getField(0)->getX());
        edit->setHdr(false);
        edit->setMode(ColorEditMode::Rgba);
        edit->setIntensity(0.0f);
        scene.frame();
        CHECK(pick->getX() > edit->getField(3)->getX());

        // a click asks the handler, and changes nothing until the reply
        scene.clickOn(pick);
        REQUIRE(replies.size() == 1);
        CHECK(asked[0] == edit);
        CHECK(counter.count == 0);
        CHECK(recorder.phases.empty());

        // the reply: one discrete edit, the button its part, a recent colour
        replies[0](Color(10, 20, 30, 40));
        CHECK(sameColor(edit->getColor(), Color(10, 20, 30, 40)));
        CHECK(counter.count == 1);
        REQUIRE(recorder.phases.size() == 3);
        CHECK(recorder.phases[0] == controls::EditPhase::Begin);
        CHECK(recorder.phases[2] == controls::EditPhase::Commit);
        CHECK(recorder.parts == std::vector<controls::Base *>(3, pick));
        CHECK(ColorEdit::recentColors().size() == 1);
        // a second reply to the same request does nothing
        replies[0](Color(50, 60, 70, 80));
        CHECK(sameColor(edit->getColor(), Color(10, 20, 30, 40)));
        CHECK(counter.count == 1);

        // a later click supersedes the earlier request's reply
        scene.clickOn(pick);
        scene.clickOn(pick);
        REQUIRE(replies.size() == 3);
        replies[1](Color(1, 1, 1, 255));
        CHECK(counter.count == 1);
        replies[2](Color(2, 2, 2, 255));
        CHECK(sameColor(edit->getColor(), Color(2, 2, 2, 255)));
        CHECK(counter.count == 2);

        // a handler replying at once
        edit->setSampleHandler([](ColorEdit *, ColorEdit::SampleReply reply) { reply(Color(3, 3, 3, 255)); });
        scene.clickOn(pick);
        CHECK(sameColor(edit->getColor(), Color(3, 3, 3, 255)));
        CHECK(counter.count == 3);

        // a reply after the ColorEdit was deleted does nothing
        recorder=EditRecorder();
        replies.clear();
        edit->setSampleHandler([&](ColorEdit *, ColorEdit::SampleReply reply) { replies.push_back(std::move(reply)); });
        scene.clickOn(pick);
        REQUIRE(replies.size() == 1);
        delete edit;
        scene.frame();
        replies[0](Color(9, 9, 9, 255));
        CHECK(counter.count == 3);
        CHECK(recorder.phases.empty());

        // a null handler hides the button and drops a pending reply
        ColorEdit *other=scene.edit(Color(1, 2, 3, 255));
        other->setSampleHandler([&](ColorEdit *, ColorEdit::SampleReply reply) { replies.push_back(std::move(reply)); });
        scene.frame();
        scene.clickOn(other->getEyedropper());
        REQUIRE(replies.size() == 2);
        other->setSampleHandler(nullptr);
        scene.frame();
        CHECK_FALSE(other->getEyedropper()->visible());
        replies[1](Color(9, 9, 9, 255));
        CHECK(sameColor(other->getColor(), Color(1, 2, 3, 255)));
        delete other;
        scene.frame();
    }
    ColorEdit::clearRecentColors();
    const test::IdBankCounts after=test::IdBankCounts::now();
    CHECK(after.livePrimitives() == baseline.livePrimitives());
    CHECK(after.liveTexts() == baseline.liveTexts());
}

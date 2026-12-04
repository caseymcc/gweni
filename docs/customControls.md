# A control of your own

An app, or a library of its own, can add a control type gweni does not have, together with the
textured-skin renderer that draws it. It builds against an installed gweni (`find_package(gweni)`,
the vcpkg port or `add_subdirectory`, [building.md](building.md) → "gweni as an installed
package") and changes nothing in gweni's tree. The control lays out, takes input, is themed by name
and costs what a built-in control costs: a frame where nothing changed draws nothing of it.

This page walks through **MyGauge**, the control the package test builds from the installed
package (`tests/package/myGauge.{h,cpp}`, run by `package_consumer` and `package_consumer_app`;
the snippets here are its code, abridged): a level meter, a framed surface with a fill as wide as its value's
share, the value as text, a click stepping the value.

```cmake
find_package(gweni CONFIG REQUIRED)
add_executable(myapp main.cpp myGauge.cpp)
target_link_libraries(myapp PRIVATE gweni::gweni)   # or gweni::app
gweni_add_resources(myapp)
```

## The control

A control is a `controls::Base` subclass with `GWENI_CONTROL(Class, Parent)` in its body. The macro
gives it its **type name**, the name the skin looks its renderer up by (`getTypeName()`), and ends in
`protected:` (the constructor), so the public part needs a `public:` after it:

```cpp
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
    static constexpr int Steps=10;

    void setValue(int value);
    int getValue() const { return m_value; }
    gweni::Rect fillRect() const;
    gweni::controls::Label *valueLabel() const { return m_label; }

    void onMouseClickLeft(int x, int y, bool down) override;
    void updateColors() override;

private:
    int m_value=0;
    gweni::controls::Label *m_label=nullptr;
};

}
```

It is made like any control, `canvas->newChild<acme::MyGauge>()` (or on any parent), and its
constructor (`GWENI_CONTROL_CONSTRUCTOR`) makes its own children. Here the value text is a `Label`
docked at the right, so gweni's layout places it and the fill's track is what is left:

```cpp
GWENI_CONTROL_CONSTRUCTOR(MyGauge)
{
    m_label=newChild<controls::Label>();
    m_label->setDock(DockPosition::Right);
    m_label->setWidth(LabelWidth-Inset);
    m_label->setMouseInputEnabled(false);
    m_label->setText("0%");
    updateColors();
}
```

**A visual change is marked, or it is not drawn.** gweni draws only the controls marked changed
(`docs/architecture.md` → "The retained-primitive model"): a setter that changes what the renderer
draws calls `addStateChange(...)` (`StateChange_Background` for its look, `StateChange_Geometry` for
its size and place, `StateChange_Text`), and an interaction look (hover, press, focus, disabled) is
`redraw()`, which runs `updateColors()` again and marks `StateChange_Background`. Marking only what
changed, and only when it changed, is what keeps the frame's cost to the change:

```cpp
void MyGauge::setValue(int value)
{
    value=std::clamp(value, 0, Steps);
    if(value == m_value)
        return;
    m_value=value;
    // the fill's width changed: the renderer draws it again
    addStateChange(controls::StateChange_Background);
    m_label->setText(std::to_string(m_value*100/Steps)+"%");
}
```

Input is the virtual hooks `Base` has (`onMouseClickLeft`, `onKeyPress`, `onMouseWheeled`, ...).
Colours the control reads from the theme are read in `updateColors()`, which gweni runs again after
an interaction change and after a theme edit (the ThemeEditor's `applyToCanvas()`), so the control
follows a theme loaded at run time:

```cpp
void MyGauge::updateColors()
{
    if(m_label && g_text)
        m_label->setTextColor(*g_text);
}
```

## The renderer

The renderer is a `skin::Control` the textured skin makes for each control of its type, through
`skin::textured::ControlRenderer<R>` (`gweni/skins/textured/controlRenderer.h`, the one header an
app's renderer includes, with `tokyoNight.h` for `paintSurface`). `R::name` is the type name it
draws; `requiredPrimitives()` the primitive slots it takes (each a persistent id in
`m_primitives`, its rect kept until it is drawn again); `depthLayers()` the z values it draws at
from the control's own z on:

```cpp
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
```

`update()` runs when its control was marked, and draws from the marks: nothing for
`StateChange_Nothing`. A slot drawn with the bytes it had is not written again (the renderer diffs
each slot), so the frame here, redrawn on every mark, costs nothing when only the fill changed:

```cpp
void MyGaugeRenderer::update(renderer::Base *renderer, controls::Base *control)
{
    const unsigned int changes=control->getStateChange();

    if(changes == controls::StateChange_Nothing)
        return;

    // only this renderer's own control: a class named MyGauge is no other
    MyGauge *gauge=gweni_cast<MyGauge>(control);

    if(!gauge)
        return;

    tokyonight::paintSurface(renderer, &m_primitives[0], gauge, gaugeFrame());

    // the renderer draws in the parent's coordinates, as getRenderBounds() is
    const Rect &bounds=gauge->getRenderBounds();
    Rect fill=gauge->fillRect();

    fill.x+=bounds.x;
    fill.y+=bounds.y;

    if(fill.w > 0)
    {
        tokyonight::paintSurface(renderer, &m_primitives[1], gauge, gaugeFill(), fill, 0, 0.0f, 1);
        if(changes&(controls::StateChange_Background|controls::StateChange_Created|controls::StateChange_Visibility))
            renderer->showPrimitive(gauge->visible()?4:0, m_primitives[1]);
    }
    else
        renderer->hidePrimitive(m_primitives[1]);
}
```

What to watch:

- **Coordinates.** `getRenderBounds()` is the control's rect in its parent's coordinates, which is
  what the renderer draws in: a rect of the control's own (the fill) is offset by its `x`/`y`.
- **Depth.** What a renderer draws in front of its own fill goes at `getZIndex()+1` (the last
  argument of `paintSurface`) and is counted in `depthLayers()`, or the control's first child takes
  that z too; what it draws in front of its own children goes at `getOverlayZIndex()`, counted in
  `overlayLayers()` (a TextBox's caret).
- **Casts.** Cast with `gweni_cast` (or `dynamic_cast`), not `static_cast`: a renderer is found by
  type name, and walking up the parent types (below) can hand it a subclass, or a class of another
  library under the same name.
- **A renderer that keeps what it drew.** One that redraws everything when marked (this one) needs
  nothing more. One that redraws only what its own look says changed (a chart's segments, a list of
  slots) must also redraw everything when the control's opacity changed, which it tells with a
  `skin::textured::DrawnOpacity` member (`if(m_drawn.moved(renderer))`), and on `StateChange_Text`,
  which is what a theme edit marks (with `StateChange_Background`): there it has to take the new
  surface colours even though nothing of its own changed.
- **Primitives.** Every style the shared shader has is a `renderer::Base` call: `drawRoundedRect`
  (what `paintSurface` draws), `drawFilledRect`, `drawLine`, `drawIcon`, `drawArc`,
  `drawBilinearRect`, `drawCheckerRect`, `drawGrid`, `drawTrapezoid`, an image, and text with colour
  spans (`docs/architecture.md` → "SDF rounded-rect path").

## Registering, theming and naming

Before any skin is made (at the start of `main`, before an `app::Shell`, `app::Window` or
`app::Headless` opens), add the control's theme entries and register its renderer:

```cpp
void registerMyGauge()
{
    // flat and opaque (top == bottom), so a pixel inside each is its colour
    g_frame=&textured::addSurface("MyGaugeFrame",
        {Color(30, 60, 90), Color(30, 60, 90), Color(160, 170, 180), 0.0f, 1.0f});
    g_fill=&textured::addSurface("MyGaugeFill",
        {Color(220, 120, 40), Color(220, 120, 40), Color(220, 120, 40), 0.0f, 0.0f});
    g_text=&textured::addTextColor("MyGaugeText", Color(240, 240, 240));
    textured::registerRenderer<MyGaugeRenderer>();
}
```

- **`registerRenderer<R>()`** adds `R` under `R::name`. It runs after every static initializer, so
  it never depends on link order, and it is also what links the app's renderer and gweni's own in
  (a static library's object is linked only when something uses it). A name another renderer has is
  a duplicate: reported once (`gweni: two renderers named <Name>`), recorded in
  `skin::textured::duplicateRenderers()`, and the first renderer keeps it. gweni's own renderers are
  `skin::textured::ControlRegister<R>`, which registers itself from a static initializer; the same
  class body on `ControlRenderer` is the explicit form.
- **`addSurface(name, defaults)`** and **`addTextColor(name, default)`**
  (`gweni/skins/textured/themeEntries.h`) give back an entry that never moves: the renderer reads
  the surface, the control the colour. They are theme entries as gweni's own are: the skin config's
  `"theme"` and a standalone theme file (`loadThemeFile`) set them by name, `themeJson()` (the
  ThemeEditor's Save) writes them, `captureTheme()`/`applyTheme()` (its Revert) restore them, the
  ThemeEditor lists and edits them, and a strict theme turns them magenta when it does not set them.
  A skin's `init()` sets an app text colour back to its default before its theme, as it does
  gweni's. A taken name (gweni's or the app's) is recorded in `themeEntryNameClashes()` and gives the
  existing entry back; an add after a skin's `init()` is recorded in `lateThemeEntries()` and keeps
  its default until a theme is loaded.

A theme file the app ships sets them as it sets any surface or text colour:

```json
{"theme": {
  "surfaces": {"MyGaugeFrame": {"top": [90, 30, 60], "bottom": [90, 30, 60]},
               "MyGaugeFill": {"top": [40, 200, 120], "bottom": [40, 200, 120]}},
  "textColors": {"MyGaugeText": [255, 230, 0]}
}}
```

**Name the type with a prefix.** A type name is the class name alone, with no namespace, and the
skin finds a renderer by it, so `acme::Chip` would get gweni's `Chip` renderer, which casts it to
gweni's `Chip`. Call it `MyGauge` or `AcmeGauge`, never a bare `Gauge` that gweni may add later.
`GWENI_CONTROL_NAMED(Class, Parent, TypeName)` (and `GWENI_CONTROL_INLINE_NAMED`) gives a class a
type name other than its own, so `acme::Gauge` can be `AcmeGauge`: gweni's `property::Text` is
`PropertyText` that way. Two classes under one type name are reported once both have been skinned
(`gweni: two control types named <TypeName>`, `controls::typeNameClashes()`); a clash with a gweni
class no control of which was ever made is not seen, so the prefix is the rule.

A control type without a renderer of its own takes the one its parent types' walk finds
(`TextBoxNumeric` draws as a `TextBox`); one that draws nothing by design says so with
`GWENI_DRAWS_NOTHING` in its body, or it is reported as a type with no skin renderer.

## Replacing a built-in renderer

Try the theme first: a surface's colours, radius and border width, and the text colours, are all
in it (`docs/architecture.md` → "The theme file and strict mode"), with no code. To draw a gweni
control differently, replace its renderer before building any control:

```cpp
class ReplacementButton: public skin::textured::ControlRenderer<ReplacementButton>
{
public:
    inline static const std::string_view name="Button";

    static void staticInit(skin::textured::TexturedSkin *) {}

    void update(renderer::Base *renderer, controls::Base *control) override
    {
        if(control->getStateChange() != controls::StateChange_Nothing)
            skin::textured::tokyonight::paintSurface(renderer, m_primitives.data(), control, myButtonLook);
    }
};

skin::textured::replaceRenderer<ReplacementButton>();
```

`replaceRenderer<R>()` makes `R` the renderer under `R::name` whatever registered it, gweni
included; the last replace wins. A replace of a name with no renderer is reported and recorded
(`unknownRendererReplacements()`: probably a typo), and one after that name's renderer was handed to
a control is too (`lateRendererReplacements()`): the controls made before keep the old renderer.

A replacement draws every control whose renderer walk reaches its name: for `Button`, every Button
subclass without a renderer of its own (a `TextBoxNumeric`'s walk reaching `TextBox` is the same
case). So it may cast only to the built-in class it replaces (`controls::Button`), and it reports
its own `depthLayers()` and `overlayLayers()`: the built-in one's are not inherited.

## Checking it

What gweni checks of its own controls an app can check of its own:

- **`app::Headless`** (`gweni/app/headless.h`) draws offscreen on a stepped clock: script clicks,
  keys and typing at the control and read `stats()` (the slots a frame wrote, the controls it laid
  out, the layout passes) and `pixels()`. A settled frame should write nothing; a value change only
  what it changed. `package_consumer` reads `writtenPrimitiveIds()` and `writtenTextIds()` of the
  renderer itself for the same.
- **`GWENI_LAYOUT_VERIFY=1`** checks every frame's layout against a full one, and
  **`GWENI_IDLE_VERIFY=1`** draws the frames an idle loop would skip and fails on any that writes or
  changes a pixel (a change that forgot to mark or `redraw()`).
- **The reports**, each printed once on stderr and listed for a harness to fail on:
  `controls::typesWithoutSkinRenderer()`, `controls::typeNameClashes()`,
  `skin::textured::duplicateRenderers()`, `unknownRendererReplacements()`,
  `lateRendererReplacements()`, `themeEntryNameClashes()` and `lateThemeEntries()`. ControlTest
  exits non-zero on the first five for gweni's own tree (which adds no theme entries), and
  `package_consumer` fails on any of the seven.

## What it cannot do

- **A new primitive style or shader.** The styles are baked into the one shader body both
  backends compile. Pixels of the app's own go through an `ImagePanel` (`setImagePixels`), and a GL
  pass of the app's own goes under the UI (`docs/architecture.md` → "gweni over an app's scene",
  HudExample).
- **A skin other than the textured one.** An app with a skin of its own overrides
  `getControlRenderer` there.
- **Loading controls at run time** from a shared library.
- **A renderer per skin.** The registry is one per process, as the theme's surfaces are.

## Moving it into gweni later

The same class bodies move over:

1. Drop the prefix (`MyGauge` → `Gauge`) if gweni has no type of that name.
2. Put the renderer on `ControlRegister<R>` in `texturedControls.{h,cpp}` (registered by
   `registerTexturedRenderers()`'s object) instead of the explicit `registerRenderer`.
3. Move the theme entries into `tokyoNight.h` (a surface, with its `surfaceRegistry()` entry) and
   the skin's `Colors` (with its `textColorRegistry()` name).
4. Add a demo, a sample in `tools/capture_samples.sh` if it belongs in the gallery, and a
   ControlTest scenario holding its frames to what they should write.

/*
 *  Gweni
 *  See license in gweni.h
 */

#ifndef _gweni_skins_textured_tokyonight_h_
#define _gweni_skins_textured_tokyonight_h_

// Tokyo Night (Night variant) theme for the textured skin, rendered with the
// OpenGLCore SDF rounded-rect path (renderer::Base::drawRoundedRect). Control
// backgrounds are described as a Surface (top/bottom gradient fill + border +
// radius); paintSurface() drives the standard draw+show-on-state-change flow so
// each control renderer's update() collapses to picking a Surface for its state.
//
// Palette source: https://github.com/tokyo-night/tokyo-night-vscode-theme

#include "gweni/platforms/platformTypes.h"
#include "gweni/platforms/baseRender.h"
#include "gweni/controls/base.h"

#include <string>
#include <unordered_map>

namespace gweni
{
namespace skin
{
namespace textured
{
namespace tokyonight
{

// ---- base palette ---------------------------------------------------------
inline const Color Bg          (0x1a, 0x1b, 0x26); // editor background
inline const Color BgDark      (0x16, 0x16, 0x1e); // darker (insets, tracks)
inline const Color BgStorm     (0x24, 0x28, 0x3b); // popup/elevated background
inline const Color BgHighlight (0x29, 0x2e, 0x42); // subtle borders
inline const Color Surf        (0x2c, 0x30, 0x47); // control fill (lower)
inline const Color SurfHi      (0x3b, 0x42, 0x61); // control fill (upper)
inline const Color SurfHover   (0x44, 0x4b, 0x6e); // hovered control fill
inline const Color Line        (0x41, 0x48, 0x68); // terminal black / strong border
inline const Color Fg          (0xc0, 0xca, 0xf5); // primary text
inline const Color FgDark      (0xa9, 0xb1, 0xd6); // secondary text
inline const Color Muted       (0x56, 0x5f, 0x89); // comments / disabled text
inline const Color Blue        (0x7a, 0xa2, 0xf7); // primary accent
inline const Color Cyan        (0x7d, 0xcf, 0xff);
inline const Color DarkBlue    (0x3d, 0x59, 0xa1); // deep accent
inline const Color Red         (0xf7, 0x76, 0x8e);
inline const Color Green       (0x9e, 0xce, 0x6a);
inline const Color Yellow      (0xe0, 0xaf, 0x68);
inline const Color Orange      (0xff, 0x9e, 0x64);
inline const Color Magenta     (0xbb, 0x9a, 0xf7);

// ---- surface description --------------------------------------------------
struct Surface
{
    Color top;          //!< gradient top fill
    Color bottom;       //!< gradient bottom fill
    Color border;       //!< border color (ignored when borderWidth<=0)
    float radius;       //!< corner radius (px)
    float borderWidth;  //!< border thickness (px)
};

// Common geometry.
inline constexpr float Radius     = 6.0f;
inline constexpr float RadiusSm   = 4.0f;
inline constexpr float RadiusLg   = 8.0f;
inline constexpr float BorderW    = 1.0f;

// ---- named surfaces -------------------------------------------------------
// Windows / containers
inline Surface Window       { Color(0x1f,0x22,0x33), BgDark,                BgHighlight, RadiusLg, BorderW };
inline Surface WindowInact  { Color(0x1b,0x1d,0x2b), BgDark,                BgHighlight, RadiusLg, BorderW };
inline Surface Panel        { Color(0x20,0x23,0x36), Bg,                    BgHighlight, Radius,   BorderW };
inline Surface PanelDark    { BgDark,                BgDark,                BgHighlight, Radius,   BorderW };
inline Surface GroupBox     { Color(0x1d,0x20,0x31), Bg,                    Line,        Radius,   BorderW };
inline Surface Tooltip      { BgStorm,               Color(0x1f,0x22,0x33), Muted,       RadiusSm, BorderW };
inline Surface StatusBar    { Color(0x1f,0x22,0x33), BgDark,                BgHighlight, 0.0f,     BorderW };
// The canvas fill behind everything. Flat, so only top is read.
inline Surface Canvas       { Bg,                    Bg,                    Bg,          0.0f,     0.0f };

// Buttons
inline Surface ButtonNormal   { SurfHi,                Surf,                  Line,  Radius, BorderW };
inline Surface ButtonHover    { SurfHover,             SurfHi,                Blue,  Radius, BorderW };
inline Surface ButtonDown     { Surf,                  BgStorm,               Blue,  Radius, BorderW };
inline Surface ButtonDisabled { BgStorm,               Color(0x1f,0x22,0x33), BgHighlight, Radius, BorderW };
// A button holding the keyboard focus (a dialog's: Enter and Space press it),
// at rest: its normal fill with the accent border
inline Surface ButtonFocus    { SurfHi,                Surf,                  Blue,  Radius, BorderW };
// The column between a SplitButton's main and arrow parts: flat and square, so
// only top is read; the parts' border colour, so the outline runs through.
inline Surface SplitButtonDivider{ Line,                 Line,                  Line,  0.0f,   0.0f };
// Flat path links: no fill at rest, a quiet fill on hover and press.
inline Surface BreadcrumbItem     { Color(0,0,0,0), Color(0,0,0,0), Color(0,0,0,0), RadiusSm, 0.0f };
inline Surface BreadcrumbItemHover{ SurfHi,          SurfHi,          SurfHi,          RadiusSm, 0.0f };
inline Surface BreadcrumbItemDown { SurfHover,       SurfHover,       SurfHover,       RadiusSm, 0.0f };
// The keyboard focus: this fill at rest (a border needs one: it takes the
// fill's alpha) and this ring round the hover's or press's fill.
inline Surface BreadcrumbItemFocus{ SurfHi,          SurfHi,          Blue,            RadiusSm, BorderW };
// A toggle Button that is on: an accent-tinted fill, so it reads unlike a
// momentary press (ButtonDown); disabled, it stays on, dimmed
inline Surface ButtonOn         { Color(0x33,0x46,0x7a), Color(0x28,0x34,0x57), Blue,  Radius, BorderW };
inline Surface ButtonOnHover    { Color(0x3d,0x55,0x94), Color(0x31,0x42,0x6e), Blue,  Radius, BorderW };
inline Surface ButtonOnDisabled { Color(0x2a,0x35,0x5a), Color(0x22,0x2b,0x47), Color(0x3a,0x4d,0x85), Radius, BorderW };

// Text entry
inline Surface TextBox        { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface TextBoxFocus   { BgDark,                BgDark,                Blue,  RadiusSm, BorderW };
inline Surface TextBoxDisabled{ Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };
// A TextBox in its error state (TextBox::setError): the theme's red border,
// two units thick while focused (as a focused field's blue is the accent), and
// halfway to the disabled fill on a disabled field (a border's alpha does not
// blend with the fill under it, so the mix is made here)
inline Surface TextBoxError         { BgDark,                BgDark,                Red,   RadiusSm, BorderW };
inline Surface TextBoxErrorFocus    { BgDark,                BgDark,                Red,   RadiusSm, 2.0f };
inline Surface TextBoxErrorDisabled { Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), Color((Red.r+0x1f)/2, (Red.g+0x22)/2, (Red.b+0x33)/2), RadiusSm, BorderW };
// a FilePathEditor (TextBox::isDropHighlighted) while a path it takes is dragged over it
inline Surface TextBoxDropTarget    { Color(0x26,0x31,0x52), Color(0x26,0x31,0x52), Cyan,  RadiusSm, 2.0f };
// The selection behind a TextBox's selected glyphs (Tokyo Night's visual-mode
// background), drawn square and borderless by default.
inline Surface TextSelection  { Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), 0.0f, 0.0f };

// A CodeEditor: its field (an inset, like a TextBox's, its border blue with
// the focus), its line-number gutter (flat and square, a shade lighter than
// the field), the line with the caret (flat and square, a shade over the
// field) and the selection behind the selected glyphs (flat and square, as a
// TextBox's).
inline Surface CodeEditor      { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface CodeEditorFocus { BgDark,                BgDark,                Blue,  RadiusSm, BorderW };
inline Surface CodeGutter      { Bg,                    Bg,                    Bg,    0.0f, 0.0f };
inline Surface CodeCurrentLine { Color(0x1f,0x21,0x30), Color(0x1f,0x21,0x30), Color(0x1f,0x21,0x30), 0.0f, 0.0f };
inline Surface CodeSelection   { Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), 0.0f, 0.0f };
// A CodeView's diff rows, behind the line (flat and square, as the current
// line): a '+' line green, a '-' line red, an "@@" hunk header blue, each a
// dark tint of its token colour so the text stays legible.
inline Surface DiffAdded       { Color(0x20,0x30,0x3b), Color(0x20,0x30,0x3b), Color(0x20,0x30,0x3b), 0.0f, 0.0f };
inline Surface DiffRemoved     { Color(0x37,0x22,0x2c), Color(0x37,0x22,0x2c), Color(0x37,0x22,0x2c), 0.0f, 0.0f };
inline Surface DiffHunk        { Color(0x1e,0x2a,0x44), Color(0x1e,0x2a,0x44), Color(0x1e,0x2a,0x44), 0.0f, 0.0f };

// A LogView's field: a CodeEditor's (an inset, its border blue with the focus).
inline Surface LogView         { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface LogViewFocus    { BgDark,                BgDark,                Blue,  RadiusSm, BorderW };
// A selected row, behind its glyphs (a TextBox's selection's colour, flat and
// square).
inline Surface LogViewSelection{ Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), 0.0f, 0.0f };

// A HexView's row pieces, under the bytes' glyphs in both columns (flat and
// square, opaque): the cursor's box (a selection's fill, a blue border), the
// hovered byte, the selection (a TextBox's), and four dark highlight tints
// for marking structures (blue, green, orange, magenta).
inline Surface HexViewCursor   { Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Blue,  0.0f, BorderW };
inline Surface HexViewHover    { Color(0x29,0x2e,0x42), Color(0x29,0x2e,0x42), Color(0x29,0x2e,0x42), 0.0f, 0.0f };
inline Surface HexViewSelection{ Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), 0.0f, 0.0f };
inline Surface HexViewHighlight0{ Color(0x1e,0x2a,0x44), Color(0x1e,0x2a,0x44), Color(0x1e,0x2a,0x44), 0.0f, 0.0f };
inline Surface HexViewHighlight1{ Color(0x20,0x30,0x2b), Color(0x20,0x30,0x2b), Color(0x20,0x30,0x2b), 0.0f, 0.0f };
inline Surface HexViewHighlight2{ Color(0x36,0x2a,0x22), Color(0x36,0x2a,0x22), Color(0x36,0x2a,0x22), 0.0f, 0.0f };
inline Surface HexViewHighlight3{ Color(0x2e,0x24,0x3e), Color(0x2e,0x24,0x3e), Color(0x2e,0x24,0x3e), 0.0f, 0.0f };

// Menus
inline Surface Menu           { Color(0x1f,0x22,0x33), Bg,                    Line,  Radius,   BorderW };
inline Surface MenuStrip      { Color(0x1f,0x22,0x33), Bg,                    BgHighlight, 0.0f, BorderW };
inline Surface MenuHover      { SurfHi,                SurfHi,                Blue,  RadiusSm, BorderW };

// A ToolBar's background (flat and square, like a MenuStrip's) and its flat
// tool buttons: at rest the bar's own fill with a border of the same colour,
// so a button shows only while hovered, pressed or on (a toggle).
inline Surface ToolBar        { Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), BgHighlight, 0.0f, BorderW };
inline Surface ToolButton     { Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), Radius, BorderW };
inline Surface ToolButtonHover{ SurfHover,             SurfHi,                Line,  Radius, BorderW };
inline Surface ToolButtonDown { Surf,                  BgStorm,               Blue,  Radius, BorderW };
inline Surface ToolButtonOn   { Color(0x33,0x46,0x7a), Color(0x28,0x34,0x57), Blue,  Radius, BorderW };

// Tabs, drawn as a notebook's: the page frame (TabControl, painted by the
// TabControlInner panel; the TabControl itself draws nothing, so the strip shows
// its parent's background) is one flat fill, and the selected tab is that fill
// with the frame's border, square and borderless on the page's side, so the two
// are one outline. An unselected tab (TabInactive, hovered TabHover) is a darker
// box drawn shorter, behind the frame's border line.
inline Surface TabControl     { Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), BgHighlight, Radius, BorderW };
inline Surface TabActive      { Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), BgHighlight, Radius, BorderW };
inline Surface TabInactive    { Color(0x1b,0x1d,0x2a), Color(0x1b,0x1d,0x2a), BgHighlight, Radius, BorderW };
inline Surface TabHover       { BgStorm,               BgStorm,               Line,        Radius, BorderW };

// Category list (the left collapsible panel)
inline Surface CategoryList   { BgDark,                BgDark,                BgHighlight, Radius, BorderW };
inline Surface CategoryInner  { Bg,                    Bg,                    BgStorm,     RadiusSm, BorderW };
inline Surface CategoryHeader { DarkBlue,              Color(0x2c,0x3d,0x6b), Blue,  RadiusSm, BorderW };
inline Surface ListItem       { Bg,                    Bg,                    Bg,    RadiusSm, 0.0f };
inline Surface ListItemSel    { SurfHi,                Surf,                  Blue,  RadiusSm, BorderW };
inline Surface ListItemHover  { Color(0x24,0x28,0x3b), Color(0x24,0x28,0x3b), BgStorm, RadiusSm, 0.0f };

// Navigation: the selection's leading bar is the row's left border, with
// the other borders masked out. It shares the background's retained slot.
inline Surface NavigationRail       { BgStorm, BgStorm, BgStorm, 0.0f, 0.0f };
inline Surface NavItemHover         { SurfHi, SurfHi, Blue, RadiusSm, 0.0f };
inline Surface NavItemDown          { SurfHover, SurfHover, Blue, RadiusSm, 0.0f };
inline Surface NavItemFocus         { Surf, Surf, Cyan, RadiusSm, BorderW };
inline Surface NavItemFocusHover    { SurfHi, SurfHi, Cyan, RadiusSm, BorderW };
inline Surface NavItemSelected      { DarkBlue, DarkBlue, Blue, RadiusSm, 3.0f };
inline Surface NavItemSelectedHover { SurfHi, SurfHi, Blue, RadiusSm, 3.0f };
inline Surface NavItemSelectedFocus { DarkBlue, DarkBlue, Cyan, RadiusSm, 3.0f };
inline Surface NavItemSelectedFocusHover { SurfHi, SurfHi, Cyan, RadiusSm, 3.0f };
inline Surface NavItemSelectedDisabled { Surf, Surf, Muted, RadiusSm, 3.0f };

// Scrollbars
inline Surface ScrollTrack    { BgDark,                BgDark,                BgDark, RadiusSm, 0.0f };
inline Surface ScrollThumb    { Line,                  Color(0x37,0x3d,0x5a), Line,  RadiusSm, 0.0f };
inline Surface ScrollThumbHover{ Muted,                Line,                  Muted, RadiusSm, 0.0f };
inline Surface ScrollThumbDown { Blue,                 DarkBlue,              Blue,  RadiusSm, 0.0f };

// Progress
inline Surface ProgressBack   { BgDark,                BgDark,                BgHighlight, Radius, BorderW };
inline Surface ProgressFront  { Blue,                  DarkBlue,              Blue,  Radius, 0.0f };

// Slider: a thin inset track, a tick per notch, and the thumb (its own control)
inline Surface SliderTrack        { BgDark,                BgDark,                Line,  2.0f,     BorderW };
inline Surface SliderNotch        { Muted,                 Muted,                 Muted, 0.0f,     0.0f };
inline Surface SliderThumb        { SurfHi,                Surf,                  Blue,  RadiusSm, BorderW };
inline Surface SliderThumbHover   { SurfHover,             SurfHi,                Cyan,  RadiusSm, BorderW };
inline Surface SliderThumbDown    { Blue,                  DarkBlue,              Cyan,  RadiusSm, BorderW };
inline Surface SliderThumbDisabled{ BgStorm,               Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };
// RangeSlider: the Slider's track, ticks and thumbs, the range between the
// thumbs filled over the track, and a focused thumb drawn with
// RangeSliderThumbFocus's border colour and width (only those are read).
inline Surface RangeSliderFill        { Color(0x3d,0x59,0xa1), Color(0x34,0x4d,0x8c), Blue, 2.0f, 0.0f };
inline Surface RangeSliderFillDisabled{ Color(0x26,0x2f,0x4d), Color(0x22,0x2a,0x45), Color(0x31,0x3d,0x63), 2.0f, 0.0f };
inline Surface RangeSliderThumbFocus  { SurfHi,                Surf,                  Cyan,  RadiusSm, 2.0f };

// Splitter bars: a flat bar a few units thick, so a small radius and no border
inline Surface SplitterBar        { Line,                  Line,                  Line,    2.0f,     0.0f };
inline Surface SplitterBarHover   { Blue,                  Blue,                  Blue,    2.0f,     0.0f };
inline Surface SplitterBarDown    { Cyan,                  Cyan,                  Cyan,    2.0f,     0.0f };
inline Surface SplitterBarDisabled{ BgStorm,               BgStorm,               BgStorm, 2.0f,     0.0f };
// A SplitContainer's bar: square (it meets its panes' edges), its rest look a
// quiet line between them, lit as the mouse is on it or drags it, and framed
// in Cyan while it has the keyboard focus (the arrows move it then)
inline Surface SplitContainerBar        { BgHighlight,           BgHighlight,           BgHighlight, 0.0f, 0.0f };
inline Surface SplitContainerBarHover   { Blue,                  Blue,                  Blue,        0.0f, 0.0f };
inline Surface SplitContainerBarDown    { Cyan,                  Cyan,                  Cyan,        0.0f, 0.0f };
inline Surface SplitContainerBarFocus   { BgHighlight,           BgHighlight,           Cyan,        0.0f, BorderW };
inline Surface SplitContainerBarDisabled{ BgStorm,               BgStorm,               BgStorm,     0.0f, 0.0f };

// Check / radio
inline Surface CheckOff       { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface CheckOn        { Blue,                  DarkBlue,              Blue,  RadiusSm, BorderW };
inline Surface CheckHover     { Surf,                  BgStorm,               Blue,  RadiusSm, BorderW };
// sunk into the background, with a faint frame; the tick or dot is Muted
inline Surface CheckDisabled  { Bg,                    Bg,                    BgHighlight, RadiusSm, BorderW };
// a mixed box's dash (ValueEditor::setMixed), the tick's colour; Muted while
// disabled, as the tick
inline Surface CheckMixed     { Blue,                  Blue,                  Blue,  1.0f,     0.0f };
// an inherited box's tick or dash (ValueEditor::setInherited), dimmer than
// the Blue it has otherwise; only its top is read
inline Surface CheckInherited { Color(0x82,0x8b,0xb8), Color(0x82,0x8b,0xb8), Color(0x82,0x8b,0xb8), 1.0f, 0.0f };

// A Switch: its pill track, by state (off, on, each hovered, each disabled),
// and its round thumb (off, on, disabled). The radius is its most: the
// renderer clamps it to half the track's height and the thumb's diameter. A
// focused switch's track takes SwitchFocus's border colour and width (only
// those are read), as a focused TextBox shows TextBoxFocus's border.
inline constexpr float SwitchRadius=32.0f;
inline Surface SwitchTrackOff        { BgDark,                BgDark,                Line,  SwitchRadius, BorderW };
inline Surface SwitchTrackOffHover   { Surf,                  BgStorm,               Muted, SwitchRadius, BorderW };
inline Surface SwitchTrackOn         { Color(0x3d,0x59,0xa1), Color(0x34,0x4d,0x8c), Blue,  SwitchRadius, BorderW };
inline Surface SwitchTrackOnHover    { Color(0x4a,0x6a,0xbd), Color(0x3f,0x5c,0xa6), Blue,  SwitchRadius, BorderW };
inline Surface SwitchTrackDisabled   { Bg,                    Bg,                    BgHighlight, SwitchRadius, BorderW };
inline Surface SwitchTrackOnDisabled { Color(0x26,0x2f,0x4d), Color(0x22,0x2a,0x45), Color(0x31,0x3d,0x63), SwitchRadius, BorderW };
// an inherited switch's track while on and at rest (ValueEditor::setInherited):
// the on look greyed
inline Surface SwitchInherited       { Color(0x3b,0x42,0x61), Color(0x33,0x3a,0x55), Color(0x82,0x8b,0xb8), SwitchRadius, BorderW };
inline Surface SwitchFocus           { BgDark,                BgDark,                Cyan,  SwitchRadius, BorderW };
inline Surface SwitchThumbOff        { FgDark,                Color(0x8f,0x97,0xbd), Color(0x8f,0x97,0xbd), SwitchRadius, 0.0f };
inline Surface SwitchThumbOn         { Fg,                    Color(0xe4,0xe9,0xff), Color(0xe4,0xe9,0xff), SwitchRadius, 0.0f };
inline Surface SwitchThumbDisabled   { Muted,                 Color(0x4a,0x51,0x75), Color(0x4a,0x51,0x75), SwitchRadius, 0.0f };

// A Spinner: its arc in SpinnerArc's top colour, its track ring (setShowTrack)
// in SpinnerTrack's, and the still ring a stopped one that stays shows in
// SpinnerStopped's (dimmed). Only the top colour is read: an arc is a stroke.
inline Surface SpinnerArc     { Blue,                  Blue,                  Blue,        0.0f, 0.0f };
inline Surface SpinnerTrack   { BgHighlight,           BgHighlight,           BgHighlight, 0.0f, 0.0f };
inline Surface SpinnerStopped { Muted,                 Muted,                 Muted,       0.0f, 0.0f };

// Colour picker: the SV box's frame (its fill is the bilinear hue blend, so
// only border/radius are read) and the opaque cursor/selection markers
inline Surface ColorField     { Bg,                    Bg,                    Line,  RadiusSm, BorderW };
inline Surface ColorMarker    { Color(0xff,0xff,0xff), Color(0xff,0xff,0xff), BgDark, 2.0f,    BorderW };
// The swatch (internal::ColorDisplay): its fill is the swatch's colour, so only
// border/radius are read. A translucent colour is shown over a checker of
// ColorChecker's top (light) and bottom (dark) cells; only those two are read.
inline Surface ColorSwatch    { Bg,                    Bg,                    Line,  2.0f,     BorderW };
inline Surface ColorChecker   { Color(0xc8,0xc8,0xc8), Color(0x7a,0x7a,0x7a), Line,  0.0f,     0.0f };
// a mixed swatch's fill (ColorButton::setMixed): a neutral, only top is read
inline Surface ColorSwatchMixed { BgHighlight,         BgHighlight,           Line,  2.0f,     BorderW };
// A ColorButton is a swatch that is a button: at rest it is ColorSwatch, and
// only the border (and radius and border width) of these is read, the fill
// being its colour as for ColorSwatch.
inline Surface ColorButtonHover   { Bg,                Bg,                    Blue,        2.0f, BorderW };
inline Surface ColorButtonDown    { Bg,                Bg,                    Cyan,        2.0f, BorderW };
inline Surface ColorButtonDisabled{ Bg,                Bg,                    BgHighlight, 2.0f, BorderW };
// A ColorButton's HDR mark (ColorButton::setHdr()): a triangle in its
// top-right corner, in its top colour.
inline Surface ColorSwatchHdr  { Fg,                    Fg,                    Fg,    0.0f,    0.0f };

// Separator rules (and menu dividers): flat, so only top is read, as the rule's
// colour; the menu's border colour
inline Surface Separator      { Line,                  Line,                  Line,  0.0f,     0.0f };

// Selectable rows: nothing while idle (the slot is hidden), the list's hover
// and selection looks otherwise, so a Selectable reads as a ListBox row
inline Surface SelectableHover        { Color(0x24,0x28,0x3b), Color(0x24,0x28,0x3b), BgStorm, RadiusSm, 0.0f };
inline Surface SelectableDown         { Surf,                  BgStorm,               BgStorm, RadiusSm, 0.0f };
inline Surface SelectableSelected     { SurfHi,                Surf,                  Blue,    RadiusSm, BorderW };
inline Surface SelectableSelectedHover{ SurfHover,             SurfHi,                Blue,    RadiusSm, BorderW };
inline Surface SelectableSelectedDisabled{ BgStorm,            Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };

// A SegmentedButtons row's segments: a button's fill, the selected ones the
// accent-tinted fill of a toggle Button that is on. The border is Line in
// every state, since a joint between two segments is drawn by the left one
// alone and must read the same whatever state the right one is in.
inline Surface Segment          { SurfHi,                Surf,                  Line,  Radius, BorderW };
inline Surface SegmentHover     { SurfHover,             SurfHi,                Line,  Radius, BorderW };
inline Surface SegmentDown      { Surf,                  BgStorm,               Line,  Radius, BorderW };
inline Surface SegmentOn        { Color(0x33,0x46,0x7a), Color(0x28,0x34,0x57), Line,  Radius, BorderW };
inline Surface SegmentOnHover   { Color(0x3d,0x55,0x94), Color(0x31,0x42,0x6e), Line,  Radius, BorderW };
inline Surface SegmentDisabled  { BgStorm,               Color(0x1f,0x22,0x33), Line,  Radius, BorderW };
inline Surface SegmentOnDisabled{ Color(0x2a,0x35,0x5a), Color(0x22,0x2b,0x47), Line,  Radius, BorderW };
// a selected segment at rest in an inherited row (ValueEditor::setInherited)
inline Surface SegmentInherited { Color(0x35,0x3b,0x55), Color(0x2c,0x31,0x47), Line,  Radius, BorderW };
// The segment holding the keyboard focus: only its border is read, drawn
// round the whole segment, over the joints it shares (its state's surface
// gives the fill).
inline Surface SegmentFocus     { SurfHi,                Surf,                  Blue,  Radius, BorderW };

// A Stepper's step indicator, a circle (the radius is its most), by its look
// and hovered where the stepper is non-linear; StepperIndicatorFocus's border
// (only it is read) rings a focused one. The connector between two steps is
// a 1-unit rule in its surface's top colour, StepperConnectorDone's into a
// done step.
inline constexpr float StepperRadius=32.0f;
inline Surface StepperIndicator            { SurfHi,                Surf,                  Line,        StepperRadius, BorderW };
inline Surface StepperIndicatorHover       { SurfHover,             SurfHi,                Muted,       StepperRadius, BorderW };
inline Surface StepperIndicatorCurrent     { DarkBlue,              Color(0x34,0x4d,0x8c), Blue,        StepperRadius, BorderW };
inline Surface StepperIndicatorCurrentHover{ Color(0x4a,0x6a,0xbd), Color(0x3f,0x5c,0xa6), Blue,        StepperRadius, BorderW };
inline Surface StepperIndicatorDone        { Color(0x33,0x46,0x7a), Color(0x28,0x34,0x57), Blue,        StepperRadius, BorderW };
inline Surface StepperIndicatorDoneHover   { Color(0x3d,0x55,0x94), Color(0x31,0x42,0x6e), Blue,        StepperRadius, BorderW };
inline Surface StepperIndicatorError       { Color(0x5a,0x2a,0x3a), Color(0x4a,0x22,0x30), Red,         StepperRadius, BorderW };
inline Surface StepperIndicatorErrorHover  { Color(0x6e,0x33,0x46), Color(0x5a,0x2a,0x3a), Red,         StepperRadius, BorderW };
inline Surface StepperIndicatorDisabled    { BgStorm,               Color(0x1f,0x22,0x33), BgHighlight, StepperRadius, BorderW };
inline Surface StepperIndicatorFocus       { BgDark,                BgDark,                Cyan,        StepperRadius, BorderW };
inline Surface StepperConnector            { Line,                  Line,                  Line,        0.0f,          0.0f };
inline Surface StepperConnectorDone        { Blue,                  Blue,                  Blue,        0.0f,          0.0f };
// A CollapsiblePanel's header band, by state; CollapsiblePanelHeaderFocus's
// border (only it is read) rings the focused header over its state's fill.
inline Surface CollapsiblePanelHeader        { SurfHi,                Surf,                  BgHighlight, RadiusSm, BorderW };
inline Surface CollapsiblePanelHeaderHover   { SurfHover,             SurfHi,                Line,        RadiusSm, BorderW };
inline Surface CollapsiblePanelHeaderDown    { Surf,                  BgStorm,               Line,        RadiusSm, BorderW };
inline Surface CollapsiblePanelHeaderDisabled{ BgStorm,               Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };
inline Surface CollapsiblePanelHeaderFocus   { SurfHi,                Surf,                  Blue,        RadiusSm, BorderW };
// A Calendar: its frame as a panel's; the title's hover and press (nothing at
// rest) and each day cell's looks, one slot a cell. An idle cell draws nothing
// (its slot hidden). Today is CalendarCellToday's border over whichever fill
// the cell has (its own fill when it has none), the keyboard cursor
// CalendarCellFocus's border likewise (it wins over today's); a range's cells
// are CalendarCellInRange, square where they join, its ends the selection.
// A disabled date draws nothing but its muted text, unless it is selected or
// in the range (CalendarCellDisabled).
inline Surface Calendar                  { Color(0x1f,0x22,0x33), Bg,                    BgHighlight, RadiusLg, BorderW };
inline Surface CalendarTitleHover        { SurfHi,                SurfHi,                SurfHi,      RadiusSm, 0.0f };
inline Surface CalendarTitleDown         { Surf,                  Surf,                  Surf,        RadiusSm, 0.0f };
inline Surface CalendarCellHover         { SurfHi,                SurfHi,                SurfHi,      RadiusSm, 0.0f };
inline Surface CalendarCellDown          { Surf,                  BgStorm,               Surf,        RadiusSm, 0.0f };
inline Surface CalendarCellSelected      { DarkBlue,              DarkBlue,              Blue,        RadiusSm, BorderW };
inline Surface CalendarCellSelectedHover { Color(0x4a,0x67,0xb5), Color(0x4a,0x67,0xb5), Blue,        RadiusSm, BorderW };
inline Surface CalendarCellInRange       { Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), RadiusSm, 0.0f };
inline Surface CalendarCellInRangeHover  { Color(0x33,0x46,0x7a), Color(0x33,0x46,0x7a), Color(0x33,0x46,0x7a), RadiusSm, 0.0f };
inline Surface CalendarCellToday         { BgStorm,               BgStorm,               Blue,        RadiusSm, BorderW };
inline Surface CalendarCellFocus         { BgStorm,               BgStorm,               Cyan,        RadiusSm, BorderW };
inline Surface CalendarCellDisabled      { BgStorm,               Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };

// A PropertyRow's label column: flat and square, so only top is read. A dark
// fill at rest, lifted while the row is hovered, blue-tinted while its value
// is edited; the label's text (Properties.Label_*) reads over each.
inline Surface PropertyColumn       { Color(0x1d,0x20,0x31), Color(0x1d,0x20,0x31), BgHighlight, 0.0f, 0.0f };
inline Surface PropertyColumnHover  { BgStorm,               BgStorm,               BgHighlight, 0.0f, 0.0f };
inline Surface PropertyColumnEditing{ Color(0x26,0x31,0x55), Color(0x26,0x31,0x55), BgHighlight, 0.0f, 0.0f };
// A PropertyRow's override marker: a bar down the row's left edge while its
// value is overridden (PropertyRow::setOverridden), flat (top is read).
inline Surface PropertyOverride     { Blue,                  Blue,                  Blue,        0.0f, 0.0f };

// A DataTable: its header strip (a gradient like a tab strip's, its rule along
// the bottom is the Separator's), a header cell's hover and press (flat, over
// the strip; at rest the cell's slot is hidden) and the fill of a striped
// table's odd rows (flat, a shade over the table's PanelDark backdrop). Rows
// otherwise hover and select as Selectables.
inline Surface DataTableHeader     { Color(0x24,0x28,0x3b), Color(0x1f,0x22,0x33), BgHighlight, 0.0f, 0.0f };
inline Surface DataTableHeaderHover{ BgHighlight,           BgHighlight,           BgHighlight, 0.0f, 0.0f };
inline Surface DataTableHeaderDown { Surf,                  Surf,                  Surf,        0.0f, 0.0f };
inline Surface DataTableStripe     { Color(0x1f,0x21,0x30), Color(0x1f,0x21,0x30), BgDark,      0.0f, 0.0f };
// A TreeTable row's expander: a button's hover and press under its chevron,
// nothing at rest (the slot is hidden, so the row's fill shows).
inline Surface TreeTableExpanderHover{ SurfHover,             SurfHi,                Blue,  Radius, BorderW };
inline Surface TreeTableExpanderDown { Surf,                  BgStorm,               Blue,  Radius, BorderW };
// A DateEdit's calendar button, inside the field: nothing at rest (the
// field's fill shows), a button's hover and its press.
inline Surface DateEditButtonHover   { SurfHover,             SurfHi,                Blue,  Radius, BorderW };
inline Surface DateEditButtonDown    { Surf,                  BgStorm,               Blue,  Radius, BorderW };

// A PlotHistogram: its frame (an inset, like a TextBox's) and its bars, flat
// and square, so only top is read; the hovered bar is lifted.
inline Surface PlotFrame      { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface PlotBar        { Blue,                  Blue,                  Blue,  0.0f,     0.0f };
inline Surface PlotBarHover   { Cyan,                  Cyan,                  Cyan,  0.0f,     0.0f };
// A PlotLines: its frame is PlotFrame, its line is drawn in PlotLine's top.
inline Surface PlotLine       { Blue,                  Blue,                  Blue,  0.0f,     0.0f };

// A Chart: its frame (as a plot's), its grid lines and the line along the
// plot's bottom (their top colour), a shaded x span (translucent, over the
// grid and under the series), a marker line and the hover's crosshair (their
// top colour). A series is drawn in ChartSeries<i>: a line in its top colour,
// a bar filled and bordered as the surface says.
inline Surface ChartFrame     { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface ChartGrid      { BgHighlight,           BgHighlight,           BgHighlight, 0.0f, 0.0f };
inline Surface ChartAxis      { Line,                  Line,                  Line,  0.0f,     0.0f };
inline Surface ChartSpan      { Color(0x7a,0xa2,0xf7,0x24), Color(0x7a,0xa2,0xf7,0x24), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartMarker    { Yellow,                Yellow,                Yellow, 0.0f,    0.0f };
inline Surface ChartCrosshair { Muted,                 Muted,                 Muted, 0.0f,     0.0f };
inline Surface ChartSeries0   { Blue,                  Blue,                  Blue,    0.0f, 0.0f };
inline Surface ChartSeries1   { Green,                 Green,                 Green,   0.0f, 0.0f };
inline Surface ChartSeries2   { Magenta,               Magenta,               Magenta, 0.0f, 0.0f };
inline Surface ChartSeries3   { Orange,                Orange,                Orange,  0.0f, 0.0f };
inline Surface ChartSeries4   { Cyan,                  Cyan,                  Cyan,    0.0f, 0.0f };
inline Surface ChartSeries5   { Red,                   Red,                   Red,     0.0f, 0.0f };
inline Surface ChartSeries6   { Yellow,                Yellow,                Yellow,  0.0f, 0.0f };
inline Surface ChartSeries7   { Color(0x73,0xda,0xca), Color(0x73,0xda,0xca), Color(0x73,0xda,0xca), 0.0f, 0.0f };
inline constexpr int ChartSeriesSurfaces=8;
// The surface of a series of colour index \p index (taken modulo 8).
inline Surface &chartSeries(int index)
{
    static Surface *const surfaces[ChartSeriesSurfaces]={&ChartSeries0, &ChartSeries1, &ChartSeries2,
        &ChartSeries3, &ChartSeries4, &ChartSeries5, &ChartSeries6, &ChartSeries7};

    return *surfaces[((index%ChartSeriesSurfaces)+ChartSeriesSurfaces)%ChartSeriesSurfaces];
}

// An area series' fill is ChartArea<i>'s top colour (its line ChartSeries<i>'s):
// the series' colour, translucent, so the grid and an area behind show through.
constexpr unsigned char ChartAreaAlpha=0x60;
inline Surface ChartArea0   { Color(Blue.r, Blue.g, Blue.b, ChartAreaAlpha), Color(Blue.r, Blue.g, Blue.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea1   { Color(Green.r, Green.g, Green.b, ChartAreaAlpha), Color(Green.r, Green.g, Green.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea2   { Color(Magenta.r, Magenta.g, Magenta.b, ChartAreaAlpha), Color(Magenta.r, Magenta.g, Magenta.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea3   { Color(Orange.r, Orange.g, Orange.b, ChartAreaAlpha), Color(Orange.r, Orange.g, Orange.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea4   { Color(Cyan.r, Cyan.g, Cyan.b, ChartAreaAlpha), Color(Cyan.r, Cyan.g, Cyan.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea5   { Color(Red.r, Red.g, Red.b, ChartAreaAlpha), Color(Red.r, Red.g, Red.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea6   { Color(Yellow.r, Yellow.g, Yellow.b, ChartAreaAlpha), Color(Yellow.r, Yellow.g, Yellow.b, ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface ChartArea7   { Color(0x73,0xda,0xca,ChartAreaAlpha), Color(0x73,0xda,0xca,ChartAreaAlpha), Color(0,0,0,0), 0.0f, 0.0f };
// The fill surface of a series of colour index \p index (taken modulo 8).
inline Surface &chartArea(int index)
{
    static Surface *const surfaces[ChartSeriesSurfaces]={&ChartArea0, &ChartArea1, &ChartArea2,
        &ChartArea3, &ChartArea4, &ChartArea5, &ChartArea6, &ChartArea7};

    return *surfaces[((index%ChartSeriesSurfaces)+ChartSeriesSurfaces)%ChartSeriesSurfaces];
}

// A Timeline: its frame (as a chart's), every other lane's stripe across the
// caption column and the bars, the grid lines at the time ticks and the axis
// lines along the bars' top and left edges (their top colour), a bar
// (TimelineBar, or an app's surface or colour with TimelineBar's border) and
// the hover look drawn over the hovered bar: the bar's own fill with
// TimelineBarHover's fill blended over it by its alpha (on the CPU, so the
// look is as opaque as the bar) and TimelineBarHover's border. They are
// square: a pixel-aligned edge covers its pixels fully, so no slot's order
// against another's changes a pixel of an opaque bar.
inline Surface TimelineFrame    { BgDark,                BgDark,                Line,  RadiusSm, BorderW };
inline Surface TimelineLane     { Color(0x1c,0x1d,0x29), Color(0x1c,0x1d,0x29), Color(0,0,0,0), 0.0f, 0.0f };
inline Surface TimelineGrid     { BgHighlight,           BgHighlight,           BgHighlight, 0.0f, 0.0f };
inline Surface TimelineAxis     { Line,                  Line,                  Line,  0.0f,     0.0f };
inline Surface TimelineBar      { Blue,                  Blue,                  BgDark, 0.0f,    BorderW };
inline Surface TimelineBarHover { Color(0xff,0xff,0xff,0x40), Color(0xff,0xff,0xff,0x40), Fg, 0.0f, BorderW };

// A Sequencer, on the Timeline's frame, lanes, grid and axis: a clip
// (SequencerClip, or the app's surface) with SequencerClipSelected's and then
// SequencerClipHover's fill blended over it by their alpha (on the CPU, so a
// look is as opaque as the clip) and their border; a key a disc in
// SequencerKey or SequencerKeySelected (the hover blended over it alike); the
// playhead's line and its head in the ruler, and the snap guide, in their top
// colour; the marquee, translucent, over the clips and keys.
inline Surface SequencerClip         { DarkBlue,              DarkBlue,              Blue,   3.0f, BorderW };
inline Surface SequencerClipHover    { Color(0xff,0xff,0xff,0x30), Color(0xff,0xff,0xff,0x30), Fg, 3.0f, BorderW };
inline Surface SequencerClipSelected { Color(0xff,0xff,0xff,0x18), Color(0xff,0xff,0xff,0x18), Orange, 3.0f, 2.0f };
inline Surface SequencerKey          { Yellow,                Yellow,                BgDark, 5.0f, BorderW };
inline Surface SequencerKeySelected  { Orange,                Orange,                Fg,     5.0f, BorderW };
inline Surface SequencerPlayhead     { Red,                   Red,                   Red,    0.0f, 0.0f };
inline Surface SequencerSnapGuide    { Cyan,                  Cyan,                  Cyan,   0.0f, 0.0f };
inline Surface SequencerMarquee      { Color(0x7a,0xa2,0xf7,0x30), Color(0x7a,0xa2,0xf7,0x30), Blue, 0.0f, BorderW };

// A RichText's inline code: a flat block a shade over the panel behind it,
// slightly rounded, under the code's text.
inline Surface RichTextCode   { BgHighlight,           BgHighlight,           BgHighlight, 3.0f, 0.0f };
// A RichText's selection, one rect per line behind its glyphs (over a code
// background), as TextSelection.
inline Surface RichTextSelection{ Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), Color(0x28,0x34,0x57), 0.0f, 0.0f };
// A Markdown block's inline code (a MarkdownText's Code spans, in place of
// RichTextCode), as a RichText's.
inline Surface MarkdownCode    { BgHighlight,           BgHighlight,           BgHighlight, 3.0f,     0.0f };
// A MarkdownDocument's horizontal rule: flat, so only top is read, the
// line's colour (as a Separator's).
inline Surface MarkdownRule    { Line,                  Line,                  Line,  0.0f,     0.0f };
// A Markdown block quote's bar down its left edge.
inline Surface MarkdownQuoteBar{ Line,                  Line,                  Line,  1.5f,     0.0f };
// A Markdown code block's background.
inline Surface MarkdownCodeBlock{ BgDark,               BgDark,                BgHighlight, RadiusSm, BorderW };
// A Markdown table's header row (as dark as a code block, so a selection shows
// over it), and the lines round and between its cells (flat, so only top is
// read, as a rule's colour).
inline Surface MarkdownTableHeader{ BgDark,             BgDark,                BgDark,      0.0f, 0.0f };
inline Surface MarkdownTableBorder{ Line,               Line,                  Line,  0.0f,     0.0f };
// What stands in for a Markdown image not shown: a box a shade over the
// panel, bordered, under its alt text.
inline Surface MarkdownImagePlaceholder{ Surf,          Surf,                  Line,  RadiusSm, BorderW };
// What stands in for a ThumbnailGrid cell's image until its bytes arrive.
inline Surface ThumbnailPlaceholder{ Surf,              Surf,                  Line,  RadiusSm, BorderW };

// gweni::tools::StatsOverlay's panel, in the canvas's corner: translucent, so
// the app's fills show dimly through it.
inline Surface StatsOverlay   { Color(0x16,0x16,0x1e,0xe0), Color(0x16,0x16,0x1e,0xe0), BgHighlight, Radius, BorderW };

// A reorder drag (controls::Reorderable): the bar in the gap the dragged item
// would land in, and the veil over the dragged item's own place, a placeholder
// (the item's text is behind it in depth, so it does not show through).
inline Surface DropIndicator  { Blue,                    Blue,                    Blue,  1.0f, 0.0f };
// A drop into an item (a tree's node): the item framed, its text showing
// through the translucent fill.
inline Surface DropIndicatorInto { Color(0x7a,0xa2,0xf7,0x40), Color(0x7a,0xa2,0xf7,0x40), Blue, RadiusSm, BorderW };
inline Surface DragSource     { Color(0x16,0x16,0x1e,0xc0), Color(0x16,0x16,0x1e,0xc0), DarkBlue, RadiusSm, BorderW };

// A DockSpace drag (controls::DockSpace): a drop target of a leaf's compass or
// the space's edges, the one under the mouse lit, and the translucent preview
// of where the dragged panel lands.
inline Surface DockTarget     { Surf,                    Surf,                    Blue,  RadiusSm, BorderW };
inline Surface DockTargetHot  { Blue,                    Blue,                    Cyan,  RadiusSm, BorderW };
inline Surface DockPreview    { Color(0x7a,0xa2,0xf7,0x40), Color(0x7a,0xa2,0xf7,0x40), Blue, RadiusSm, BorderW };

// A DragNumber: a field filled like a button, not inset like a TextBox (it is
// dragged, not typed into, until its edit box comes up), lit while hovered,
// its border blue with the focus and cyan while it is being dragged.
inline Surface DragNumber        { Surf,                  Surf,                  Line,        RadiusSm, BorderW };
inline Surface DragNumberHover   { SurfHi,                SurfHi,                Line,        RadiusSm, BorderW };
inline Surface DragNumberFocus   { Surf,                  Surf,                  Blue,        RadiusSm, BorderW };
inline Surface DragNumberDown    { SurfHi,                SurfHi,                Cyan,        RadiusSm, BorderW };
inline Surface DragNumberDisabled{ Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };

// A Knob: its body a disc filled like a DragNumber field (radius and border
// width the disc's own, half its side and the border width given here), lit
// while hovered, ringed blue with the focus and cyan while it is dragged; the
// track arc, the value arc over it, the indicator on the body and the ticks
// outside the arc are lines in their surface's top colour.
inline Surface KnobBody          { Surf,                  Surf,                  Line,        RadiusSm, BorderW };
inline Surface KnobBodyHover     { SurfHi,                SurfHi,                Line,        RadiusSm, BorderW };
inline Surface KnobBodyFocus     { Surf,                  Surf,                  Blue,        RadiusSm, BorderW };
inline Surface KnobBodyPressed   { SurfHi,                SurfHi,                Cyan,        RadiusSm, BorderW };
inline Surface KnobBodyDisabled  { Color(0x1f,0x22,0x33), Color(0x1f,0x22,0x33), BgHighlight, RadiusSm, BorderW };
inline Surface KnobTrack         { BgHighlight,           BgHighlight,           BgHighlight, 0.0f,     0.0f };
inline Surface KnobValue         { Blue,                  Blue,                  Blue,        0.0f,     0.0f };
inline Surface KnobIndicator     { Fg,                    Fg,                    Fg,          0.0f,     0.0f };
inline Surface KnobTick          { Muted,                 Muted,                 Muted,       0.0f,     0.0f };
// A disabled knob's value arc and indicator.
inline Surface KnobValueDisabled { Muted,                 Muted,                 Muted,       0.0f,     0.0f };

// A GradientEditor: the bar's frame, whose border goes round the checkerboard
// (ColorChecker's cells) the ramp's spans are drawn over, a border width in
// (only its border, radius and width are read); a stop's handle, its marker,
// the triangle pointing up at the bar, in top, over a swatch of the stop's
// colour (over ColorChecker's cells) bordered in border, at rest, hovered,
// selected, with the keyboard focus and disabled.
inline Surface GradientBarFrame     { BgDark,                BgDark,                Line,        0.0f,     BorderW };
inline Surface GradientStop         { FgDark,                FgDark,                Line,        2.0f,     BorderW };
inline Surface GradientStopHover    { Fg,                    Fg,                    Muted,       2.0f,     BorderW };
inline Surface GradientStopSelected { Blue,                  Blue,                  Blue,        2.0f,     BorderW };
inline Surface GradientStopFocus    { Cyan,                  Cyan,                  Cyan,        2.0f,     BorderW };
inline Surface GradientStopDisabled { Muted,                 Muted,                 BgHighlight, 2.0f,     BorderW };

// A CurveEditor's plot: its background (a chart's frame), the grid's minor and
// major lines (their top colour), each curve's stroke (CurveCurve<i>'s top,
// red, green, blue and orange for x, y, z and w), a key's disc at rest, hovered
// and selected, a tangent handle's stem (top) and disc, and the marquee's
// translucent fill (top, bottom) and outline (border), as a graph's.
inline Surface CurveEditorBackground { BgDark,              BgDark,                Line,        RadiusSm, BorderW };
inline Surface CurveEditorGrid       { Color(0x1f,0x22,0x31), Color(0x1f,0x22,0x31), Color(0x1f,0x22,0x31), 0.0f, 0.0f };
inline Surface CurveEditorGridMajor  { Color(0x2f,0x33,0x48), Color(0x2f,0x33,0x48), Color(0x2f,0x33,0x48), 0.0f, 0.0f };
inline Surface CurveCurve0           { Red,                   Red,                   Red,         0.0f,     0.0f };
inline Surface CurveCurve1           { Green,                 Green,                 Green,       0.0f,     0.0f };
inline Surface CurveCurve2           { Blue,                  Blue,                  Blue,        0.0f,     0.0f };
inline Surface CurveCurve3           { Orange,                Orange,                Orange,      0.0f,     0.0f };
inline Surface CurveKey              { FgDark,                FgDark,                BgDark,      0.0f,     BorderW };
inline Surface CurveKeyHover         { Fg,                    Fg,                    BgDark,      0.0f,     BorderW };
inline Surface CurveKeySelected      { Yellow,                Yellow,                BgDark,      0.0f,     BorderW };
inline Surface CurveTangent          { FgDark,                FgDark,                BgDark,      0.0f,     BorderW };
inline Surface CurveSnapGuide        { Cyan,                  Cyan,                  Cyan,        0.0f,     0.0f };
inline Surface CurveMarquee          { Color(0x7a,0xa2,0xf7,0x30), Color(0x7a,0xa2,0xf7,0x30), Blue, 0.0f, BorderW };

// A VectorField component's axis tag, a block of the axis's colour before its
// field (its letter in the skin's AxisTagText): X red, Y green, Z blue and W
// grey; a disabled row's tags are filled as a disabled field.
inline Surface VectorTagX        { Red,                   Red,                   Red,         RadiusSm, 0.0f };
inline Surface VectorTagY        { Green,                 Green,                 Green,       RadiusSm, 0.0f };
inline Surface VectorTagZ        { Blue,                  Blue,                  Blue,        RadiusSm, 0.0f };
inline Surface VectorTagW        { FgDark,                FgDark,                FgDark,      RadiusSm, 0.0f };

// A Badge's bubble (its count in the skin's BadgeText): red, ringed in the
// canvas's colour so it stands off the controls it overhangs. The radius is
// its most; a bubble is as round as its height allows (a pill, a dot).
inline Surface Badge             { Red,                   Red,                   Bg,          RadiusLg, BorderW };

// A Chip, by tone and by palette entry: its colour at about a fifth over the
// background as the fill, nearly half as the border, the full colour its text
// (the skin's ChipNeutralText .. ChipPalette7Text). The radius is its most: a
// chip is as round as its height allows. A clickable chip's hover and press
// looks move the fill toward the border (texturedControls.cpp), so a theme
// sets one surface per entry.
inline constexpr float ChipRadius=32.0f;
inline Surface ChipNeutral       { Color(0x34,0x36,0x46), Color(0x34,0x36,0x46), Color(0x5a,0x5e,0x75), ChipRadius, BorderW };
inline Surface ChipAccent        { Color(0x2b,0x33,0x4c), Color(0x2b,0x33,0x4c), Color(0x45,0x58,0x84), ChipRadius, BorderW };
inline Surface ChipSuccess       { Color(0x32,0x3b,0x32), Color(0x32,0x3b,0x32), Color(0x55,0x6c,0x45), ChipRadius, BorderW };
inline Surface ChipWarning       { Color(0x3e,0x36,0x32), Color(0x3e,0x36,0x32), Color(0x73,0x5e,0x44), ChipRadius, BorderW };
inline Surface ChipDanger        { Color(0x42,0x2b,0x39), Color(0x42,0x2b,0x39), Color(0x7d,0x44,0x55), ChipRadius, BorderW };
inline Surface ChipPalette0      { Color(0x2b,0x33,0x4c), Color(0x2b,0x33,0x4c), Color(0x45,0x58,0x84), ChipRadius, BorderW };
inline Surface ChipPalette1      { Color(0x2c,0x3b,0x4d), Color(0x2c,0x3b,0x4d), Color(0x47,0x6c,0x88), ChipRadius, BorderW };
inline Surface ChipPalette2      { Color(0x32,0x3b,0x32), Color(0x32,0x3b,0x32), Color(0x55,0x6c,0x45), ChipRadius, BorderW };
inline Surface ChipPalette3      { Color(0x3e,0x36,0x32), Color(0x3e,0x36,0x32), Color(0x73,0x5e,0x44), ChipRadius, BorderW };
inline Surface ChipPalette4      { Color(0x43,0x33,0x31), Color(0x43,0x33,0x31), Color(0x81,0x56,0x42), ChipRadius, BorderW };
inline Surface ChipPalette5      { Color(0x42,0x2b,0x39), Color(0x42,0x2b,0x39), Color(0x7d,0x44,0x55), ChipRadius, BorderW };
inline Surface ChipPalette6      { Color(0x37,0x32,0x4c), Color(0x37,0x32,0x4c), Color(0x62,0x54,0x84), ChipRadius, BorderW };
inline Surface ChipPalette7      { Color(0x2a,0x3d,0x44), Color(0x2a,0x3d,0x44), Color(0x42,0x71,0x70), ChipRadius, BorderW };

// A MultiStateButton's state surfaces (MultiState::surface names one, or any
// other registered surface; empty is the Button's look): a button's shape in
// a tint, the hover, press and focus looks derived from it
// (texturedControls.cpp: the fill moved toward the border, the border
// ButtonFocus's while focused), so a theme sets one surface per state.
inline Surface MultiStateAccent  { Color(0x33,0x46,0x7a), Color(0x28,0x34,0x57), Blue,                  Radius, BorderW };
inline Surface MultiStateWarning { Color(0x4a,0x3f,0x2c), Color(0x3a,0x31,0x23), Color(0x8a,0x6d,0x45), Radius, BorderW };
inline Surface MultiStateDanger  { Color(0x4a,0x2a,0x36), Color(0x3a,0x21,0x2b), Color(0x8e,0x4a,0x5c), Radius, BorderW };

// A NodeGraph and its nodes. The graph's backdrop is GraphGrid's top and
// bottom, its grid lines GraphGrid's border colour, every GridMajorEvery-th one
// GraphGridMajor's top. A node's frame is NodeBody (NodeSelected while it is
// selected), its title bar NodeTitle's fill (an app's title colour instead)
// joined to the frame's border. A pin's marker is PinIn's or PinOut's top
// colour (an app's instead), a ring of their borderWidth around their bottom
// fill until it is connected. A hovered link is drawn in LinkHover's top; the
// marquee is Marquee, translucent, over everything in the graph.
inline Surface GraphGrid      { Color(0x15,0x16,0x20),  Color(0x15,0x16,0x20), Color(0x1f,0x22,0x31), 0.0f, 0.0f };
inline Surface GraphGridMajor { Color(0x29,0x2d,0x40),  Color(0x29,0x2d,0x40), Color(0x29,0x2d,0x40), 0.0f, 0.0f };
inline Surface NodeBody       { Color(0x22,0x25,0x37),  Color(0x1d,0x20,0x30), Line,        Radius, BorderW };
inline Surface NodeSelected   { Color(0x24,0x29,0x3f),  Color(0x1f,0x23,0x36), Blue,        Radius, 2.0f };
inline Surface NodeTitle      { SurfHi,                 Surf,                  Line,        Radius, BorderW };
inline Surface PinIn          { Cyan,                   BgDark,                Cyan,        2.0f,   1.5f };
inline Surface PinOut         { Green,                  BgDark,                Green,       2.0f,   1.5f };
inline Surface LinkHover      { Cyan,                   Cyan,                  Cyan,        0.0f,   0.0f };
inline Surface Marquee        { Color(0x7a,0xa2,0xf7,0x30), Color(0x7a,0xa2,0xf7,0x30), Blue, 0.0f, BorderW };

// Window title-bar buttons: nothing at rest (a transparent fill hides its slot),
// red under the close button while hovered, a deeper red while pressed. The
// minimise and maximise buttons hover and press as ButtonHover/ButtonDown.
inline Surface WindowButton     { Color(0,0,0,0),        Color(0,0,0,0),        Color(0,0,0,0), RadiusSm, 0.0f };
inline Surface WindowCloseHover { Red,                   Red,                   Red,            RadiusSm, 0.0f };
inline Surface WindowCloseDown  { Color(0xdb,0x4b,0x4b), Color(0xdb,0x4b,0x4b), Color(0xdb,0x4b,0x4b), RadiusSm, 0.0f };

// A dialog (dialogs::Dialog): its panel, a window's with a stronger border;
// its title strip and footer strip, drawn inside the panel's border with
// their outer corners rounded; and its shadow, below and right of the panel,
// opaque, so it covers the app as the panel does (a translucent one would
// hide the app's text under it rather than darken it: every glyph is drawn
// after every slot).
inline Surface Dialog         { Color(0x1f,0x22,0x33), BgDark,                Line,        RadiusLg, BorderW };
inline Surface DialogTitle    { BgStorm,               Color(0x20,0x24,0x37), BgStorm,     RadiusLg-1.0f, 0.0f };
inline Surface DialogFooter   { Color(0x1a,0x1b,0x27), Color(0x18,0x19,0x24), Color(0x1a,0x1b,0x27), RadiusLg-1.0f, 0.0f };
inline Surface DialogShadow   { Color(0x0b,0x0c,0x12), Color(0x0b,0x0c,0x12), Color(0x0b,0x0c,0x12), RadiusLg, 0.0f };
// Canvas::setModalScrim's backdrop over the app, under the top modal: translucent,
// so the app shows through it dimmed, text included (the sorted pass)
inline Surface ModalScrim     { Color(0x0b,0x0c,0x12,0x99), Color(0x0b,0x0c,0x12,0x99), Color(0x0b,0x0c,0x12,0x99), 0.0f, 0.0f };

// A toast (controls::Toast): its panel, opaque as a dialog's (a translucent one
// would hide the app's text under it), and the accent strip down its left edge
// in its kind's colour.
inline Surface Toast          { BgStorm,               Color(0x1f,0x22,0x33), Line,  Radius, BorderW };
inline Surface ToastInfo      { Blue,                  Blue,                  Blue,  2.0f, 0.0f };
inline Surface ToastPositive  { Green,                 Green,                 Green, 2.0f, 0.0f };
inline Surface ToastWarning   { Yellow,                Yellow,                Yellow, 2.0f, 0.0f };
inline Surface ToastNegative  { Red,                   Red,                   Red,   2.0f, 0.0f };

// Generic transparent (draw nothing visible but keep a slot)
inline Surface None           { Color(0,0,0,0),        Color(0,0,0,0),        Color(0,0,0,0), 0.0f, 0.0f };

// Name -> surface, so an external theme file can override any surface by name
// without recompiling. The compiled values above are the defaults.
inline std::unordered_map<std::string, Surface*>& surfaceRegistry()
{
    static std::unordered_map<std::string, Surface*> m={
        {"Window",&Window},{"WindowInact",&WindowInact},{"Panel",&Panel},{"PanelDark",&PanelDark},
        {"GroupBox",&GroupBox},{"Tooltip",&Tooltip},{"StatusBar",&StatusBar},{"Canvas",&Canvas},
        {"ButtonNormal",&ButtonNormal},{"ButtonHover",&ButtonHover},{"ButtonDown",&ButtonDown},{"ButtonDisabled",&ButtonDisabled},{"ButtonFocus",&ButtonFocus},
        {"SplitButtonDivider",&SplitButtonDivider},
        {"BreadcrumbItem",&BreadcrumbItem},{"BreadcrumbItemHover",&BreadcrumbItemHover},{"BreadcrumbItemDown",&BreadcrumbItemDown},{"BreadcrumbItemFocus",&BreadcrumbItemFocus},
        {"ButtonOn",&ButtonOn},{"ButtonOnHover",&ButtonOnHover},{"ButtonOnDisabled",&ButtonOnDisabled},
        {"TextBox",&TextBox},{"TextBoxFocus",&TextBoxFocus},{"TextBoxDisabled",&TextBoxDisabled},{"TextSelection",&TextSelection},
        {"TextBoxError",&TextBoxError},{"TextBoxErrorFocus",&TextBoxErrorFocus},{"TextBoxErrorDisabled",&TextBoxErrorDisabled},{"TextBoxDropTarget",&TextBoxDropTarget},
        {"CodeEditor",&CodeEditor},{"CodeEditorFocus",&CodeEditorFocus},{"CodeGutter",&CodeGutter},
        {"CodeCurrentLine",&CodeCurrentLine},{"CodeSelection",&CodeSelection},
        {"DiffAdded",&DiffAdded},{"DiffRemoved",&DiffRemoved},{"DiffHunk",&DiffHunk},
        {"LogView",&LogView},{"LogViewFocus",&LogViewFocus},{"LogViewSelection",&LogViewSelection},
        {"HexViewCursor",&HexViewCursor},{"HexViewHover",&HexViewHover},{"HexViewSelection",&HexViewSelection},
        {"HexViewHighlight0",&HexViewHighlight0},{"HexViewHighlight1",&HexViewHighlight1},
        {"HexViewHighlight2",&HexViewHighlight2},{"HexViewHighlight3",&HexViewHighlight3},
        {"Menu",&Menu},{"MenuStrip",&MenuStrip},{"MenuHover",&MenuHover},
        {"ToolBar",&ToolBar},{"ToolButton",&ToolButton},{"ToolButtonHover",&ToolButtonHover},
        {"ToolButtonDown",&ToolButtonDown},{"ToolButtonOn",&ToolButtonOn},
        {"TabActive",&TabActive},{"TabInactive",&TabInactive},{"TabHover",&TabHover},{"TabControl",&TabControl},
        {"CategoryList",&CategoryList},{"CategoryInner",&CategoryInner},{"CategoryHeader",&CategoryHeader},
        {"ListItem",&ListItem},{"ListItemSel",&ListItemSel},{"ListItemHover",&ListItemHover},
        {"NavigationRail",&NavigationRail},{"NavItemHover",&NavItemHover},{"NavItemDown",&NavItemDown},
        {"NavItemFocus",&NavItemFocus},{"NavItemFocusHover",&NavItemFocusHover},
        {"NavItemSelected",&NavItemSelected},{"NavItemSelectedHover",&NavItemSelectedHover},
        {"NavItemSelectedFocus",&NavItemSelectedFocus},{"NavItemSelectedFocusHover",&NavItemSelectedFocusHover},
        {"NavItemSelectedDisabled",&NavItemSelectedDisabled},
        {"ScrollTrack",&ScrollTrack},{"ScrollThumb",&ScrollThumb},{"ScrollThumbHover",&ScrollThumbHover},{"ScrollThumbDown",&ScrollThumbDown},
        {"ProgressBack",&ProgressBack},{"ProgressFront",&ProgressFront},
        {"SliderTrack",&SliderTrack},{"SliderNotch",&SliderNotch},{"SliderThumb",&SliderThumb},
        {"SliderThumbHover",&SliderThumbHover},{"SliderThumbDown",&SliderThumbDown},{"SliderThumbDisabled",&SliderThumbDisabled},
        {"RangeSliderFill",&RangeSliderFill},{"RangeSliderFillDisabled",&RangeSliderFillDisabled},{"RangeSliderThumbFocus",&RangeSliderThumbFocus},
        {"SplitterBar",&SplitterBar},{"SplitterBarHover",&SplitterBarHover},{"SplitterBarDown",&SplitterBarDown},
        {"SplitterBarDisabled",&SplitterBarDisabled},
        {"SplitContainerBar",&SplitContainerBar},{"SplitContainerBarHover",&SplitContainerBarHover},
        {"SplitContainerBarDown",&SplitContainerBarDown},{"SplitContainerBarFocus",&SplitContainerBarFocus},
        {"SplitContainerBarDisabled",&SplitContainerBarDisabled},
        {"CheckOff",&CheckOff},{"CheckOn",&CheckOn},{"CheckHover",&CheckHover},{"CheckDisabled",&CheckDisabled},{"CheckMixed",&CheckMixed},
        {"CheckInherited",&CheckInherited},
        {"SwitchTrackOff",&SwitchTrackOff},{"SwitchTrackOffHover",&SwitchTrackOffHover},
        {"SwitchTrackOn",&SwitchTrackOn},{"SwitchTrackOnHover",&SwitchTrackOnHover},
        {"SwitchTrackDisabled",&SwitchTrackDisabled},{"SwitchTrackOnDisabled",&SwitchTrackOnDisabled},
        {"SwitchInherited",&SwitchInherited},
        {"SwitchFocus",&SwitchFocus},
        {"SwitchThumbOff",&SwitchThumbOff},{"SwitchThumbOn",&SwitchThumbOn},{"SwitchThumbDisabled",&SwitchThumbDisabled},
        {"SpinnerArc",&SpinnerArc},{"SpinnerTrack",&SpinnerTrack},{"SpinnerStopped",&SpinnerStopped},
        {"ColorField",&ColorField},{"ColorMarker",&ColorMarker},{"ColorSwatch",&ColorSwatch},{"ColorSwatchMixed",&ColorSwatchMixed},{"ColorChecker",&ColorChecker},
        {"ColorButtonHover",&ColorButtonHover},{"ColorButtonDown",&ColorButtonDown},{"ColorButtonDisabled",&ColorButtonDisabled},
        {"ColorSwatchHdr",&ColorSwatchHdr},
        {"Separator",&Separator},
        {"SelectableHover",&SelectableHover},{"SelectableDown",&SelectableDown},{"SelectableSelected",&SelectableSelected},
        {"SelectableSelectedHover",&SelectableSelectedHover},{"SelectableSelectedDisabled",&SelectableSelectedDisabled},
        {"Segment",&Segment},{"SegmentHover",&SegmentHover},{"SegmentDown",&SegmentDown},{"SegmentOn",&SegmentOn},
        {"SegmentOnHover",&SegmentOnHover},{"SegmentDisabled",&SegmentDisabled},{"SegmentOnDisabled",&SegmentOnDisabled},
        {"SegmentInherited",&SegmentInherited},
        {"StepperIndicator",&StepperIndicator},{"StepperIndicatorHover",&StepperIndicatorHover},
        {"StepperIndicatorCurrent",&StepperIndicatorCurrent},{"StepperIndicatorCurrentHover",&StepperIndicatorCurrentHover},
        {"StepperIndicatorDone",&StepperIndicatorDone},{"StepperIndicatorDoneHover",&StepperIndicatorDoneHover},
        {"StepperIndicatorError",&StepperIndicatorError},{"StepperIndicatorErrorHover",&StepperIndicatorErrorHover},
        {"StepperIndicatorDisabled",&StepperIndicatorDisabled},{"StepperIndicatorFocus",&StepperIndicatorFocus},
        {"StepperConnector",&StepperConnector},{"StepperConnectorDone",&StepperConnectorDone},
        {"SegmentFocus",&SegmentFocus},
        {"CollapsiblePanelHeader",&CollapsiblePanelHeader},{"CollapsiblePanelHeaderHover",&CollapsiblePanelHeaderHover},
        {"CollapsiblePanelHeaderDown",&CollapsiblePanelHeaderDown},
        {"CollapsiblePanelHeaderDisabled",&CollapsiblePanelHeaderDisabled},
        {"CollapsiblePanelHeaderFocus",&CollapsiblePanelHeaderFocus},
        {"Calendar",&Calendar},{"CalendarTitleHover",&CalendarTitleHover},{"CalendarTitleDown",&CalendarTitleDown},
        {"CalendarCellHover",&CalendarCellHover},{"CalendarCellDown",&CalendarCellDown},
        {"CalendarCellSelected",&CalendarCellSelected},{"CalendarCellSelectedHover",&CalendarCellSelectedHover},
        {"CalendarCellInRange",&CalendarCellInRange},{"CalendarCellInRangeHover",&CalendarCellInRangeHover},
        {"CalendarCellToday",&CalendarCellToday},{"CalendarCellFocus",&CalendarCellFocus},
        {"CalendarCellDisabled",&CalendarCellDisabled},
        {"PropertyColumn",&PropertyColumn},{"PropertyColumnHover",&PropertyColumnHover},
        {"PropertyColumnEditing",&PropertyColumnEditing},
        {"PropertyOverride",&PropertyOverride},
        {"DataTableHeader",&DataTableHeader},{"DataTableHeaderHover",&DataTableHeaderHover},
        {"DataTableHeaderDown",&DataTableHeaderDown},{"DataTableStripe",&DataTableStripe},
        {"TreeTableExpanderHover",&TreeTableExpanderHover},{"TreeTableExpanderDown",&TreeTableExpanderDown},
        {"DateEditButtonHover",&DateEditButtonHover},{"DateEditButtonDown",&DateEditButtonDown},
        {"PlotFrame",&PlotFrame},{"PlotBar",&PlotBar},{"PlotBarHover",&PlotBarHover},{"PlotLine",&PlotLine},
        {"ChartFrame",&ChartFrame},{"ChartGrid",&ChartGrid},{"ChartAxis",&ChartAxis},{"ChartSpan",&ChartSpan},
        {"ChartMarker",&ChartMarker},{"ChartCrosshair",&ChartCrosshair},
        {"ChartSeries0",&ChartSeries0},{"ChartSeries1",&ChartSeries1},{"ChartSeries2",&ChartSeries2},
        {"ChartSeries3",&ChartSeries3},{"ChartSeries4",&ChartSeries4},{"ChartSeries5",&ChartSeries5},
        {"ChartSeries6",&ChartSeries6},{"ChartSeries7",&ChartSeries7},
        {"ChartArea0",&ChartArea0},{"ChartArea1",&ChartArea1},{"ChartArea2",&ChartArea2},
        {"ChartArea3",&ChartArea3},{"ChartArea4",&ChartArea4},{"ChartArea5",&ChartArea5},
        {"ChartArea6",&ChartArea6},{"ChartArea7",&ChartArea7},
        {"TimelineFrame",&TimelineFrame},{"TimelineLane",&TimelineLane},{"TimelineGrid",&TimelineGrid},
        {"TimelineAxis",&TimelineAxis},{"TimelineBar",&TimelineBar},{"TimelineBarHover",&TimelineBarHover},
        {"SequencerClip",&SequencerClip},{"SequencerClipHover",&SequencerClipHover},
        {"SequencerClipSelected",&SequencerClipSelected},{"SequencerKey",&SequencerKey},
        {"SequencerKeySelected",&SequencerKeySelected},{"SequencerPlayhead",&SequencerPlayhead},
        {"SequencerSnapGuide",&SequencerSnapGuide},{"SequencerMarquee",&SequencerMarquee},
        {"StatsOverlay",&StatsOverlay},
        {"RichTextCode",&RichTextCode},{"RichTextSelection",&RichTextSelection},
        {"MarkdownCode",&MarkdownCode},{"MarkdownRule",&MarkdownRule},{"MarkdownQuoteBar",&MarkdownQuoteBar},
        {"MarkdownCodeBlock",&MarkdownCodeBlock},{"MarkdownTableHeader",&MarkdownTableHeader},
        {"MarkdownTableBorder",&MarkdownTableBorder},{"MarkdownImagePlaceholder",&MarkdownImagePlaceholder},{"ThumbnailPlaceholder",&ThumbnailPlaceholder},
        {"ModalScrim",&ModalScrim},{"DropIndicator",&DropIndicator},{"DropIndicatorInto",&DropIndicatorInto},{"DragSource",&DragSource},
        {"DockTarget",&DockTarget},{"DockTargetHot",&DockTargetHot},{"DockPreview",&DockPreview},
        {"DragNumber",&DragNumber},{"DragNumberHover",&DragNumberHover},{"DragNumberFocus",&DragNumberFocus},
        {"DragNumberDown",&DragNumberDown},{"DragNumberDisabled",&DragNumberDisabled},
        {"KnobBody",&KnobBody},{"KnobBodyHover",&KnobBodyHover},{"KnobBodyFocus",&KnobBodyFocus},
        {"KnobBodyPressed",&KnobBodyPressed},{"KnobBodyDisabled",&KnobBodyDisabled},
        {"KnobTrack",&KnobTrack},{"KnobValue",&KnobValue},{"KnobIndicator",&KnobIndicator},
        {"KnobTick",&KnobTick},{"KnobValueDisabled",&KnobValueDisabled},
        {"GradientBarFrame",&GradientBarFrame},{"GradientStop",&GradientStop},
        {"GradientStopHover",&GradientStopHover},{"GradientStopSelected",&GradientStopSelected},
        {"GradientStopFocus",&GradientStopFocus},{"GradientStopDisabled",&GradientStopDisabled},
        {"CurveEditorBackground",&CurveEditorBackground},{"CurveEditorGrid",&CurveEditorGrid},
        {"CurveEditorGridMajor",&CurveEditorGridMajor},{"CurveCurve0",&CurveCurve0},{"CurveCurve1",&CurveCurve1},
        {"CurveCurve2",&CurveCurve2},{"CurveCurve3",&CurveCurve3},{"CurveKey",&CurveKey},
        {"CurveKeyHover",&CurveKeyHover},{"CurveKeySelected",&CurveKeySelected},{"CurveTangent",&CurveTangent},
        {"CurveSnapGuide",&CurveSnapGuide},{"CurveMarquee",&CurveMarquee},
        {"VectorTagX",&VectorTagX},{"VectorTagY",&VectorTagY},{"VectorTagZ",&VectorTagZ},
        {"VectorTagW",&VectorTagW},
        {"Badge",&Badge},
        {"ChipNeutral",&ChipNeutral},{"ChipAccent",&ChipAccent},{"ChipSuccess",&ChipSuccess},
        {"ChipWarning",&ChipWarning},{"ChipDanger",&ChipDanger},
        {"ChipPalette0",&ChipPalette0},{"ChipPalette1",&ChipPalette1},{"ChipPalette2",&ChipPalette2},
        {"ChipPalette3",&ChipPalette3},{"ChipPalette4",&ChipPalette4},{"ChipPalette5",&ChipPalette5},
        {"ChipPalette6",&ChipPalette6},{"ChipPalette7",&ChipPalette7},
        {"MultiStateAccent",&MultiStateAccent},{"MultiStateWarning",&MultiStateWarning},
        {"MultiStateDanger",&MultiStateDanger},
        {"GraphGrid",&GraphGrid},{"GraphGridMajor",&GraphGridMajor},{"NodeBody",&NodeBody},
        {"NodeSelected",&NodeSelected},{"NodeTitle",&NodeTitle},{"PinIn",&PinIn},{"PinOut",&PinOut},
        {"LinkHover",&LinkHover},{"Marquee",&Marquee},
        {"WindowButton",&WindowButton},{"WindowCloseHover",&WindowCloseHover},{"WindowCloseDown",&WindowCloseDown},
        {"Dialog",&Dialog},{"DialogTitle",&DialogTitle},{"DialogFooter",&DialogFooter},{"DialogShadow",&DialogShadow},
        {"Toast",&Toast},{"ToastInfo",&ToastInfo},{"ToastPositive",&ToastPositive},{"ToastWarning",&ToastWarning},
        {"ToastNegative",&ToastNegative},
    };
    return m;
}

// Paints every registered surface in the missing colour (colors::Missing fill,
// colors::MissingDark border), keeping its radius and border width, so what a
// theme does not provide shows. The surfaces stay so until set again.
inline void setAllSurfacesMissing()
{
    for(auto &entry:surfaceRegistry())
    {
        Surface &s=*entry.second;

        s.top=colors::Missing;
        s.bottom=colors::Missing;
        s.border=colors::MissingDark;
    }
}

// ---- paint helper ---------------------------------------------------------
// Standard "draw if visible, toggle on visibility/created change" flow used by
// almost every control renderer. ids must point at >=1 primitive id.
// The overload taking a rect paints it in place of the control's render bounds,
// with an edge mask (renderer::RoundedEdge: the corners it names square, the
// sides it names without a border) and the reach of those sides over a
// neighbour's border (renderer::Base::drawRoundedRect) when given. `depthOffset`
// draws in a reserved layer relative to the control's own z.
inline void paintSurface(renderer::Base *render, size_t *ids, controls::Base *c, const Surface &s,
    const Rect &rect, uint8_t edges=0, float reach=0.0f, int depthOffset=0)
{
    if(!ids)
        return;

    const bool visible=c->visible();

    if(visible)
    {
        if(edges || (reach > 0.0f))
            render->drawRoundedRect(ids[0], rect, s.radius, s.borderWidth,
                s.top, s.bottom, s.border, c->getZIndex()+depthOffset, edges, reach);
        else
            render->drawRoundedRect(ids[0], rect, s.radius, s.borderWidth,
                s.top, s.bottom, s.border, c->getZIndex()+depthOffset);
    }

    const unsigned int sc=c->getStateChange();
    if((sc&controls::StateChange_Visibility) || (sc&controls::StateChange_Created))
        render->showPrimitive(visible?4:0, ids[0]);
}

inline void paintSurface(renderer::Base *render, size_t *ids, controls::Base *c, const Surface &s)
{
    paintSurface(render, ids, c, s, c->getRenderBounds());
}

}//namespace tokyonight
}//namespace textured
}//namespace skin
}//namespace gweni

#endif//_gweni_skins_textured_tokyonight_h_

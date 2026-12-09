/*
 *  Gweni
 *  See license in gweni.h
 */

#ifndef _gweni_skins_textured_cinematic_h_
#define _gweni_skins_textured_cinematic_h_

// "Cinematic charcoal": a token set for the textured skin beside Tokyo Night,
// for a UI drawn over a rendered scene (translucent panels, warm accent, flat
// fills, no blur). Its colours are tokens; theme() makes a whole ThemeValues
// from them by mapping every Tokyo Night surface and text colour onto them
// (docs/architecture.md -> "The cinematic theme"), so a surface added to
// tokyoNight.h gets its cinematic look without an entry here.

#include "gweni/skins/textured/texturedSkin.h"
#include "gweni/controls/base.h"

namespace gweni
{
namespace skin
{
namespace textured
{
namespace cinematic
{

// ---- colour tokens ----------------------------------------------------------
inline const Color PanelBg       (0x10, 0x17, 0x20); // panel background
inline const Color PanelBgDark   (0x0b, 0x10, 0x17); // insets, tracks, text fields
inline const Color ControlBg     (0x29, 0x34, 0x40); // control background
inline const Color ControlBgHi   (0x32, 0x3f, 0x4d); // raised control
inline const Color ControlHover  (0x3a, 0x48, 0x58); // hovered control
inline const Color Muted         (0x5e, 0x6b, 0x78); // disabled text, quiet lines
inline const Color TextSecondary (0x9a, 0xa8, 0xb5);
inline const Color TextPrimary   (0xe4, 0xe8, 0xed);
inline const Color Accent        (0xc7, 0xa4, 0x7e);

// ---- geometry, type and timing tokens ------------------------------------------
inline constexpr float Radius        = 6.0f;
inline constexpr int   ControlHeight = 28;  //!< a control's height (logical px)
inline constexpr int   HeaderHeight  = 32;  //!< a panel header's height
inline constexpr float FontSize      = 13.5f;
inline constexpr float ToolTipDelay  = 0.4f; //!< seconds, Canvas::setToolTipDelay

// ---- panel opacity by state (Base::setStateOpacity) ---------------------------
inline constexpr float PanelOpacity    = 0.82f;
inline constexpr float FocusedOpacity  = 0.94f;
inline constexpr float InactiveOpacity = 0.65f;
inline constexpr float InactiveText    = 0.8f;

//! The opacity states of a cinematic panel: 82 % idle, 94 % focused, 65 %
//! inactive; text opaque except inactive (80 %).
GWENI_EXPORT controls::Base::OpacityStates panelOpacity();

//! A Tokyo Night colour on the cinematic tokens: a neutral (chroma under 0.25)
//! by its lightness on the ramp PanelBgDark .. TextPrimary; a blue or violet
//! accent on Accent (darker or lighter by its lightness); any other hue (the
//! red, green, yellow and orange of states) and the alpha as they are.
GWENI_EXPORT Color remap(const Color &tokyo);

//! \p tokyo (a TexturedSkin::captureTheme() of the compiled Tokyo Night) on the
//! cinematic tokens: every surface flat (its top and bottom mapped and
//! averaged) with each colour remapped, radii of 6 and over at Radius; the
//! window, panel, tooltip, menu, button and selected-segment surfaces set from
//! the tokens; every text colour remapped but the selected segment's (the panel
//! colour on the accent); the metrics ControlHeight and HeaderHeight set.
GWENI_EXPORT TexturedSkin::ThemeValues theme(const TexturedSkin::ThemeValues &tokyo);

}//namespace cinematic
}//namespace textured
}//namespace skin
}//namespace gweni

#endif//_gweni_skins_textured_cinematic_h_

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

//! An app's own theme entries for the textured skin (docs/customControls.md ->
//! "Theming it"): surfaces and text colours a control of the app's draws with,
//! named, so a theme file sets them, TexturedSkin::themeJson() (the
//! ThemeEditor's Save) writes them, captureTheme()/applyTheme() (its Revert)
//! restore them, the ThemeEditor lists them and strict mode turns them magenta
//! when unset, as it does gweni's own.

#ifndef _gweni_skins_textured_themeEntries_h_
#define _gweni_skins_textured_themeEntries_h_

#include <gweni/export.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <string>
#include <utility>
#include <vector>

namespace gweni
{
namespace skin
{
namespace textured
{

//! Registers a surface named \p name with the values \p defaults, entered in
//! tokyonight::surfaceRegistry(), and returns it: its storage never moves, so
//! a renderer keeps the reference and draws with what the theme set. Process
//! global, as gweni's own surfaces are. Add it before the skin's init() (at the
//! start of main, before an app::Shell opens), so the theme file it loads sets
//! it. A name already registered, gweni's or an app's, is reported once on
//! stderr and recorded in themeEntryNameClashes(), and the existing surface is
//! returned; an add after a skin's init() is reported once and recorded in
//! lateThemeEntries(), the surface keeping \p defaults until a theme is loaded.
GWENI_EXPORT tokyonight::Surface &addSurface(const std::string &name, const tokyonight::Surface &defaults);

//! Registers a text colour named \p name with the value \p defaultColor,
//! appended to every skin's TexturedSkin::textColorRegistry(), and returns it
//! (stable, as addSurface()'s). A gweni text colour's name (a skin's, not one
//! entry) is reported as taken and gives an entry of its own that no theme
//! sets. Read it in the control's updateColors(), which
//! the ThemeEditor's applyToCanvas() runs again after an edit. Like gweni's own
//! text colours, a skin's init() sets it back to \p defaultColor before its
//! theme. A taken name and a late add are reported as for addSurface().
GWENI_EXPORT const gweni::Color &addTextColor(const std::string &name, const gweni::Color &defaultColor);

//! The names addSurface() or addTextColor() was given that were taken.
GWENI_EXPORT std::vector<std::string> themeEntryNameClashes();
//! The names added after a skin's init().
GWENI_EXPORT std::vector<std::string> lateThemeEntries();

namespace internal
{

//! An app text colour: its value and its default.
struct AppTextColor
{
    std::string name;
    gweni::Color value;
    gweni::Color defaultValue;
};

//! Every app text colour, in the order they were added (textColorRegistry()'s).
GWENI_EXPORT std::vector<AppTextColor *> appTextColors();
//! Tells the entries a skin was init()ed: later adds are late.
GWENI_EXPORT void markSkinInitialized();
//! Sets every app text colour to its default, as TexturedSkin::setThemeColors()
//! does gweni's own.
GWENI_EXPORT void resetAppTextColors();
//! Whether \p name is one of gweni's own text colour names.
GWENI_EXPORT bool isBuiltInTextColorName(const std::string &name);

}//namespace internal

}//namespace textured
}//namespace skin
}//namespace gweni

#endif//_gweni_skins_textured_themeEntries_h_

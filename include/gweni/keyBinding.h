/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */

#ifndef _gweni_keyBinding_h_
#define _gweni_keyBinding_h_

#include <gweni/export.h>
#include <gweni/platforms/inputEvent.h>

#include <optional>
#include <string>

namespace gweni
{

//! A shortcut a user binds: modifiers (rawkeys::Mod* bits) held with one raw
//! key (rawkeys::, never a modifier key) or one mouse button, or nothing
//! (None). A plain value: it reads no input and knows no control. One chord,
//! not a sequence (Ctrl+K Ctrl+S).
//!
//! Its text is the modifiers in the order Ctrl, Shift, Alt, Super, then the
//! key or button, joined by '+': "Ctrl+Shift+P", "F5", "Alt+Left-Bracket",
//! "Middle mouse", "Ctrl+Left mouse", "None". A key's part is its
//! rawkeys::name() with each '-'-separated word capitalised, so fromText()
//! reads it back by that name; toText() and fromText() round trip every
//! binding (tests/unit/keyBinding.cpp).
struct GWENI_EXPORT KeyBinding
{
    enum class Mouse: unsigned char
    {
        None,
        Left,
        Right,
        Middle
    };

    //! The modifier bits a binding keeps.
    static constexpr int ModMask=rawkeys::ModShift|rawkeys::ModControl|rawkeys::ModAlt|rawkeys::ModSuper;

    int key=rawkeys::Unknown;   //!< the raw key, or Unknown for a mouse binding or None
    Mouse mouse=Mouse::None;    //!< the button, or None for a key binding or None
    int mods=0;                 //!< rawkeys::Mod* bits, ModMask's alone

    KeyBinding()=default;

    //! A key with \p mods held. A modifier key, Unknown or a key out of range
    //! gives None.
    static KeyBinding ofKey(int key, int mods=0);
    //! A mouse button with \p mods held; Mouse::None gives None.
    static KeyBinding ofMouse(Mouse button, int mods=0);

    bool isNone() const { return (key == rawkeys::Unknown) && (mouse == Mouse::None); }
    bool isKey() const { return key != rawkeys::Unknown; }
    bool isMouse() const { return mouse != Mouse::None; }

    //! The left and right Shift, Control, Alt and Super keys.
    static bool isModifierKey(int key);
    //! A modifier key's rawkeys::Mod* bit, 0 for any other key.
    static int modifierBit(int key);

    //! The binding as text, "None" for None.
    std::string toText() const;
    //! Reads toText()'s form, case aside, also taking "Control" for Ctrl and
    //! "Cmd", "Command", "Meta" and "Win" for Super, a key by its
    //! rawkeys::name() ("left-bracket", "kp-enter"), "Enter" and "Esc"; "None"
    //! is None. \return nullopt for anything else: empty text, an unknown part,
    //! a modifier key as the key, a part before the last that is no modifier.
    static std::optional<KeyBinding> fromText(const std::string &text);

    bool operator==(const KeyBinding &other) const
    {
        return (key == other.key) && (mouse == other.mouse) && (mods == other.mods);
    }
    bool operator!=(const KeyBinding &other) const { return !(*this == other); }
};

}//namespace gweni

#endif//_gweni_keyBinding_h_

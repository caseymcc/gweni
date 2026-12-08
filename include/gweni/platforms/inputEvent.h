/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  See license in Gweni.h
 */


#ifndef _gweni_inputevent_h_
#define _gweni_inputevent_h_

#include <gweni/export.h>
#include <gweni/platforms/platformTypes.h>

namespace gweni
{
namespace keys
{

enum: char
{
    Invalid=0,
    Return=1,
    Backspace=2,
    Delete=3,
    Left=4,
    Right=5,
    Shift=6,
    Tab=7,
    Space=8,
    Home=9,
    End=10,
    Control=11,
    Up=12,
    Down=13,
    Escape=14,
    Alt=15,
    Command=16,   // Mac command/clover
    PageUp=17,
    PageDown=18,
    F4=19,
    F2=20,
    KeysCount //!< number of keys
};

}//namespace keys

//! A key as the keyboard names it, for the raw key path (docs/architecture.md
//! -> "The raw key path"): every key of a keyboard, its left and right
//! modifiers apart, with no translation, as GLFW names them. It is a set of
//! its own, not more keys:: codes: keys:: is the translated set the controls'
//! key hooks (Base::onKeyPress), the held-key state and its repeats and
//! InputCapture::captureKey run on, and a letter or F1 there would reach every
//! control, not only one that asks for raw keys. A letter or digit is the key
//! at that place on a US layout, as GLFW's key codes are; the text a key types
//! comes as characters (IInputEvent::inputCharacter), in the layout's.
namespace rawkeys
{

enum: unsigned short
{
    Unknown=0,
    Space,
    Apostrophe,     //!< '
    Comma,          //!< ,
    Minus,          //!< -
    Period,         //!< .
    Slash,          //!< /
    Digit0, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9,
    Semicolon,      //!< ;
    Equal,          //!< =
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    LeftBracket,    //!< [
    Backslash,      //!< backslash
    RightBracket,   //!< ]
    GraveAccent,    //!< `
    World1,         //!< non-US #1
    World2,         //!< non-US #2
    Escape,
    Enter,
    Tab,
    Backspace,
    Insert,
    Delete,
    Right,
    Left,
    Down,
    Up,
    PageUp,
    PageDown,
    Home,
    End,
    CapsLock,
    ScrollLock,
    NumLock,
    PrintScreen,
    Pause,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Kp0, Kp1, Kp2, Kp3, Kp4, Kp5, Kp6, Kp7, Kp8, Kp9,
    KpDecimal,
    KpDivide,
    KpMultiply,
    KpSubtract,
    KpAdd,
    KpEnter,
    KpEqual,
    LeftShift,
    LeftControl,
    LeftAlt,
    LeftSuper,
    RightShift,
    RightControl,
    RightAlt,
    RightSuper,
    Menu,
    Count //!< number of raw keys, Unknown included
};

//! The modifier bits a raw key event carries.
enum: unsigned char
{
    ModShift=1,
    ModControl=2,
    ModAlt=4,
    ModSuper=8
};

//! A raw key's name, the one ControlTest's --key and app::Headless::key()
//! take for it ("f1", "a", "0", "kp-enter", "left-bracket", "return",
//! "control" for the left Control key, "right-control"); "unknown" for
//! Unknown and anything out of range.
GWENI_EXPORT const char *name(int key);

}//namespace rawkeys

//! What a raw key event says of its key: pressed, repeated while held (by
//! gweni's own repeat, on the canvas clock) or let go.
enum class RawKeyAction
{
    Press,
    Repeat,
    Release
};

//! A key as a control that asks for raw keys gets it (Base::onRawKey): the
//! key (rawkeys::), the modifiers held (rawkeys::Mod* bits: those the event
//! reported for a press or release, those held for a repeat) and what
//! happened to it.
struct RawKeyEvent
{
    int key;
    int mods;
    RawKeyAction action;
};

//! A touch point's phase, for IInputEvent::inputTouch: put on the screen, moved,
//! lifted, or taken away by the system (the browser, a palm rejection) with no
//! lift.
enum class TouchPhase
{
    Down,
    Move,
    Up,
    Cancel
};

class IInputEvent
{
public:
    virtual ~IInputEvent() {}

    virtual bool inputMouseMoved(int x, int y, int deltaX, int deltaY)=0;
    virtual bool inputMouseButton(int button, bool down)=0;
    virtual bool inputModifierKey(int key, bool down)=0;
    virtual bool inputCharacter(gweni::UnicodeChar chr)=0;
    // 60 units per wheel notch, positive = away from the user (scroll up).
    // ScrollControl divides by 60, so one notch is one nudge.
    virtual bool inputMouseWheel(int val)=0;
    //! Horizontal wheel, in the same 60-unit notches. Optional for existing
    //! input receivers; positive scrolls towards the left.
    virtual bool inputMouseWheelH(int val) { return false; }
    //! The cursor left the window. Optional: the default ignores it.
    virtual bool inputMouseLeave() { return false; }
    //! A touch point \p id at \p x, \p y (logical units, fractions kept) in
    //! \p phase; \p id is 0 or more (a negative one is ignored). Optional:
    //! the default ignores it.
    virtual bool inputTouch(int /*id*/, TouchPhase /*phase*/, float /*x*/, float /*y*/) { return false; }
    //! An input method's composition: \p text (UTF-8) as it is being
    //! composed, its caret \p caret bytes into it; the text it ends with;
    //! or none (the composition dropped). Optional: the defaults ignore them.
    virtual bool inputCompositionUpdate(const String & /*text*/, int /*caret*/) { return false; }
    virtual bool inputCompositionCommit(const String & /*text*/) { return false; }
    virtual bool inputCompositionCancel() { return false; }
    //! A key as the keyboard names it (rawkeys::), pressed or let go with
    //! \p mods (rawkeys::Mod* bits) held, offered before any other call for
    //! that key: true if a control that asks for raw keys took it, and the
    //! key goes no further. A release is sent only for a press that was
    //! taken. Optional: the default takes nothing, so every key goes the
    //! usual way.
    virtual bool inputRawKey(int /*key*/, int /*mods*/, bool /*down*/) { return false; }
    //! The modifiers held now (rawkeys::Mod* bits), as the keyboard has
    //! them, told before each key and button event: what the raw key path's
    //! repeats and input::heldRawModifiers() read. Optional: the default
    //! ignores it, and heldRawModifiers() then reads gweni::keys' state.
    virtual void inputHeldModifiers(int /*mods*/) {}
    virtual bool inputQuit()=0;
};

}

#endif //_gweni_inputevent_h_

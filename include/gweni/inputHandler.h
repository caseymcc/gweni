/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_inputhandler_h_
#define _gweni_inputhandler_h_

#include <gweni/platforms/inputEvent.h>
#include <queue>

namespace gweni
{
namespace controls
{

class Base;

}//namespace controls

namespace input
{

namespace message
{

enum
{
    Copy,
    Paste,
    Cut,
    Undo,
    Redo,
    SelectAll
};

}//namespace message

// For use in panels
bool GWENI_EXPORT isKeyDown(int key);
bool GWENI_EXPORT isLeftMouseDown();
bool GWENI_EXPORT isRightMouseDown();
//! Whether the middle button is down after a press that reached a control.
bool GWENI_EXPORT isMiddleMouseDown();
//! The last press's place in its run of clicks: 1 for a single press, 2 for
//! the second of a double-click, 3 for a triple-click and so on. A press goes
//! on with the run when it is of the same button, at the same point and
//! within the double-click time of the press before it; any other starts a
//! new run. Read it in the press's hook (onMouseClickLeft, ...,
//! onMouseDoubleClickLeft); it counts every button, the middle one included.
int GWENI_EXPORT mouseClickCount();
Point GWENI_EXPORT getMousePosition();

inline bool isShiftDown()
{
    return isKeyDown(keys::Shift);
}

inline bool isControlDown()
{
    return isKeyDown(keys::Control);
}

inline bool isAltDown()
{
    return isKeyDown(keys::Alt);
}

//! The rawkeys::Mod* bits of the modifiers held now (Shift, Control, Alt,
//! Super), as a raw key's repeat reports them: the ones the translator last
//! told (setHeldRawModifiers), whatever has the focus and with Ctrl and Alt
//! held together, or gweni::keys' Shift, Control, Alt and Command when no
//! translator tells them.
int GWENI_EXPORT heldRawModifiers();
//! The modifiers held now, as the translator reads them from the keyboard
//! (IInputEvent::inputHeldModifiers).
void GWENI_EXPORT setHeldRawModifiers(int mods);
//! Whether raw key \p key (rawkeys::) is held after a press a control took
//! (Base::onRawKey), until its release.
bool GWENI_EXPORT isRawKeyDown(int key);
//! The raw key path's press and release (docs/architecture.md -> "The raw
//! key path"; Canvas::inputRawKey decides the \p target): a press is offered
//! to \p target's Base::onRawKey and, if taken, held, repeated on the canvas
//! clock while \p target has the keyboard focus and released to it (looked
//! up by id) whatever has the focus then; \p target is not read for a
//! release. \return whether the press was taken, or the release was of a
//! held key.
bool GWENI_EXPORT onRawKeyEvent(controls::Base *target, int key, int mods, bool down);

bool GWENI_EXPORT handleAccelerator(controls::Base *canvas, gweni::UnicodeChar chr);

// Send input to canvas for study
void GWENI_EXPORT onMouseMoved(controls::Base *canvas, int x, int y,
    int deltaX, int deltaY);
bool GWENI_EXPORT onMouseClicked(controls::Base *canvas, int button, bool down);
//! The cursor left the canvas's window: the hovered control on it gets its
//! onMouseLeave() and nothing is hovered until the cursor moves again. A drag
//! (a control holding the mouse focus) keeps its control.
void GWENI_EXPORT onMouseLeft(controls::Base *canvas);
bool GWENI_EXPORT onKeyEvent(controls::Base *canvas, int key, bool down);
void GWENI_EXPORT onCanvasThink(controls::Base *control);
//! When the next key repeat onCanvasThink() would deliver to \p canvas is due:
//! the first time past the earliest held key's next repeat while the keyboard
//! focus is on the canvas and no input capture holds it, else +infinity (no
//! key repeats there). For Canvas::nextWorkTime().
double GWENI_EXPORT nextKeyRepeatTime(controls::Base *canvas);
//! Unfocuses (Base::unfocus(), so onLostKeyboardFocus() runs) a keyboard
//! focus that is no longer visible() or no longer takes keyboard input.
//! Returns whether it did. The canvas calls it before its update-phase layout,
//! so what the hook changes is laid out in the frame's pass, and after it, for
//! a holder that layout hid.
bool GWENI_EXPORT dropLostKeyboardFocus();

//! A running count of hit-test visits: one per controls::Base::getControlAt
//! call, on every control a hit test enters, whether it finds the point or
//! rejects it. Never reset; diff it around what you measure (gweni_bench's
//! hit_tests=). Input arrives between frames, so it is in no per-frame stats.
size_t GWENI_EXPORT hitTestVisits();

//! Forgets the process-wide pointer and key state a fresh canvas must not
//! inherit from an earlier one: the last click's time, point and button per
//! mouse button (so a press at the same point on a restarted clock is a single
//! click, not the second of a double-click), the mouse position (0,0), the
//! canvas the mouse was on, the held mouse buttons and keys and their repeat
//! times and press targets. Call it between canvases, with none receiving
//! input (gweni_app's Window and Headless call it as they open), never while
//! one is mid-press. The hover, mouse and keyboard focus are not touched: they
//! name controls, and ~Base clears them.
void GWENI_EXPORT resetPointerState();

}//namespace input
}//namespace gweni

#endif//_gweni_inputhandler_h_

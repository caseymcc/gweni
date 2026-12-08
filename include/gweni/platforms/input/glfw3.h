/*
 *  Gweni
 
 *  See license in Gweni.h
 */


#ifndef GWENI_INPUT_OPENGL_GLFW3_H
#define GWENI_INPUT_OPENGL_GLFW3_H

#include <gweni/platforms/inputEvent.h>
#include <gweni/platforms/platform.h>
#include <GLFW/glfw3.h>

#include <bitset>
#include <cmath>

namespace gweni
{
namespace input
{

//! One cursor coordinate GLFW reports in window coordinates, in the canvas's
//! logical units: \a window * (\a framebufferSize / \a windowSize) / \a scale,
//! with the sizes along the same axis. The ratio makes it right on both kinds
//! of window system: on macOS and scaled Wayland window coordinates are points
//! (the framebuffer is larger), on X11 and Windows they are pixels (the two
//! sizes are equal). Not truncated, so a caller rounds once, at the end. A
//! zero-sized (minimised) window or a non-positive scale leaves it unmapped.
inline double windowToLogical(double window, int windowSize, int framebufferSize, float scale)
{
    if(windowSize <= 0 || framebufferSize <= 0 || !(scale > 0.0f))
        return window;

    return window*(static_cast<double>(framebufferSize)/windowSize)/scale;
}

//! GLFW's callbacks to a canvas (IInputEvent). Each process* returns what the
//! canvas did: false is an event the UI did not take, for an app drawing gweni
//! over its own scene to hand to that scene (Canvas's input calls say which;
//! docs/architecture.md -> "gweni over an app's scene"). A key's OS repeats are
//! taken exactly when its press was; the window losing focus and the cursor
//! leaving are the scene's too. A key's release gets its press's answer, as
//! a mouse button's release does (Canvas, "Input").
class GLFW3
{
public:

    struct KeyEvent {
        int key, scancode, action, mods;
    };

    struct MouseEvent {
        double x, y;
    };

    GLFW3()
    :   m_eventCaller(nullptr)
    ,   m_mouse(-1, -1)
    ,   m_haveMouse(false)
    ,   m_windowSize(0, 0)
    ,   m_framebufferSize(0, 0)
    ,   m_scale(1.0f)
    ,   m_controlChord(false)
    ,   m_rawChordKey(-1)
    ,   m_modifierKeys(0)
    {}

    void initialize(IInputEvent *c)
    {
        m_eventCaller = c;
    }

    //! Make the platform clipboard (platform::getClipboardText(),
    //! setClipboardText(), requestClipboardText()) the system's, through
    //! GLFW's on \a window: on X11 the CLIPBOARD selection, which the window
    //! owns after a copy, serves to other clients from glfwPollEvents() and
    //! loses when it closes. Call it once with the
    //! window an app shows, and with null before the window is destroyed,
    //! which gives the in-process clipboard back. A capture or a test never
    //! calls it, so what it pastes never depends on the host. In a browser
    //! page it is the browser's clipboard (platform::useBrowserClipboard),
    //! not emscripten-glfw's, whose paste is the one before the keystroke.
    static void useSystemClipboard(GLFWwindow *window)
    {
#if defined(__EMSCRIPTEN__)
        platform::useBrowserClipboard(window != nullptr);
#else
        if(!window)
        {
            platform::setClipboardBackend(nullptr, nullptr, nullptr);
            return;
        }

        platform::setClipboardBackend(
            [window]()
            {
                // an empty clipboard, or one holding no text, is nothing to
                // paste, not an error for the app's GLFW error callback
                GLFWerrorfun previous=glfwSetErrorCallback(nullptr);
                const char *text=glfwGetClipboardString(window);

                glfwSetErrorCallback(previous);
                return text ? String(text) : String();
            },
            [window](const String &text)
            {
                glfwSetClipboardString(window, text.c_str());
                return true;
            });
#endif
    }

    unsigned char translateKeyCode(int keyCode)
    {
        switch (keyCode)
        {
        case GLFW_KEY_BACKSPACE:
            return keys::Backspace;

        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            return keys::Return;

        case GLFW_KEY_ESCAPE:
            return keys::Escape;

        case GLFW_KEY_TAB:
            return keys::Tab;

        case GLFW_KEY_SPACE:
            return keys::Space;

        case GLFW_KEY_UP:
            return keys::Up;

        case GLFW_KEY_DOWN:
            return keys::Down;

        case GLFW_KEY_LEFT:
            return keys::Left;

        case GLFW_KEY_RIGHT:
            return keys::Right;

        case GLFW_KEY_HOME:
            return keys::Home;

        case GLFW_KEY_END:
            return keys::End;

        case GLFW_KEY_DELETE:
            return keys::Delete;

        case GLFW_KEY_PAGE_UP:
            return keys::PageUp;

        case GLFW_KEY_PAGE_DOWN:
            return keys::PageDown;

        case GLFW_KEY_F4:
            return keys::F4;

        case GLFW_KEY_F2:
            return keys::F2;

        case GLFW_KEY_LEFT_CONTROL:
            return keys::Control;

        case GLFW_KEY_LEFT_ALT:
            return keys::Alt;

        case GLFW_KEY_LEFT_SHIFT:
            return keys::Shift;

        case GLFW_KEY_RIGHT_CONTROL:
            return keys::Control;

        case GLFW_KEY_RIGHT_ALT:
            return keys::Alt;

        case GLFW_KEY_RIGHT_SHIFT:
            return keys::Shift;

        case GLFW_KEY_LEFT_SUPER:
        case GLFW_KEY_RIGHT_SUPER:
            return keys::Command;

        default: ;
        }

        return keys::Invalid;
    }

    //! A GLFW key code as the raw key it is (gweni/platforms/inputEvent.h,
    //! rawkeys::), every key GLFW names but F13..F25; rawkeys::Unknown for
    //! the rest (GLFW_KEY_UNKNOWN among them).
    static unsigned short rawKeyCode(int keyCode)
    {
        if(keyCode >= GLFW_KEY_0 && keyCode <= GLFW_KEY_9)
            return static_cast<unsigned short>(rawkeys::Digit0+(keyCode-GLFW_KEY_0));
        if(keyCode >= GLFW_KEY_A && keyCode <= GLFW_KEY_Z)
            return static_cast<unsigned short>(rawkeys::A+(keyCode-GLFW_KEY_A));
        if(keyCode >= GLFW_KEY_F1 && keyCode <= GLFW_KEY_F12)
            return static_cast<unsigned short>(rawkeys::F1+(keyCode-GLFW_KEY_F1));
        if(keyCode >= GLFW_KEY_KP_0 && keyCode <= GLFW_KEY_KP_9)
            return static_cast<unsigned short>(rawkeys::Kp0+(keyCode-GLFW_KEY_KP_0));

        switch(keyCode)
        {
        case GLFW_KEY_SPACE: return rawkeys::Space;
        case GLFW_KEY_APOSTROPHE: return rawkeys::Apostrophe;
        case GLFW_KEY_COMMA: return rawkeys::Comma;
        case GLFW_KEY_MINUS: return rawkeys::Minus;
        case GLFW_KEY_PERIOD: return rawkeys::Period;
        case GLFW_KEY_SLASH: return rawkeys::Slash;
        case GLFW_KEY_SEMICOLON: return rawkeys::Semicolon;
        case GLFW_KEY_EQUAL: return rawkeys::Equal;
        case GLFW_KEY_LEFT_BRACKET: return rawkeys::LeftBracket;
        case GLFW_KEY_BACKSLASH: return rawkeys::Backslash;
        case GLFW_KEY_RIGHT_BRACKET: return rawkeys::RightBracket;
        case GLFW_KEY_GRAVE_ACCENT: return rawkeys::GraveAccent;
        case GLFW_KEY_WORLD_1: return rawkeys::World1;
        case GLFW_KEY_WORLD_2: return rawkeys::World2;
        case GLFW_KEY_ESCAPE: return rawkeys::Escape;
        case GLFW_KEY_ENTER: return rawkeys::Enter;
        case GLFW_KEY_TAB: return rawkeys::Tab;
        case GLFW_KEY_BACKSPACE: return rawkeys::Backspace;
        case GLFW_KEY_INSERT: return rawkeys::Insert;
        case GLFW_KEY_DELETE: return rawkeys::Delete;
        case GLFW_KEY_RIGHT: return rawkeys::Right;
        case GLFW_KEY_LEFT: return rawkeys::Left;
        case GLFW_KEY_DOWN: return rawkeys::Down;
        case GLFW_KEY_UP: return rawkeys::Up;
        case GLFW_KEY_PAGE_UP: return rawkeys::PageUp;
        case GLFW_KEY_PAGE_DOWN: return rawkeys::PageDown;
        case GLFW_KEY_HOME: return rawkeys::Home;
        case GLFW_KEY_END: return rawkeys::End;
        case GLFW_KEY_CAPS_LOCK: return rawkeys::CapsLock;
        case GLFW_KEY_SCROLL_LOCK: return rawkeys::ScrollLock;
        case GLFW_KEY_NUM_LOCK: return rawkeys::NumLock;
        case GLFW_KEY_PRINT_SCREEN: return rawkeys::PrintScreen;
        case GLFW_KEY_PAUSE: return rawkeys::Pause;
        case GLFW_KEY_KP_DECIMAL: return rawkeys::KpDecimal;
        case GLFW_KEY_KP_DIVIDE: return rawkeys::KpDivide;
        case GLFW_KEY_KP_MULTIPLY: return rawkeys::KpMultiply;
        case GLFW_KEY_KP_SUBTRACT: return rawkeys::KpSubtract;
        case GLFW_KEY_KP_ADD: return rawkeys::KpAdd;
        case GLFW_KEY_KP_ENTER: return rawkeys::KpEnter;
        case GLFW_KEY_KP_EQUAL: return rawkeys::KpEqual;
        case GLFW_KEY_LEFT_SHIFT: return rawkeys::LeftShift;
        case GLFW_KEY_LEFT_CONTROL: return rawkeys::LeftControl;
        case GLFW_KEY_LEFT_ALT: return rawkeys::LeftAlt;
        case GLFW_KEY_LEFT_SUPER: return rawkeys::LeftSuper;
        case GLFW_KEY_RIGHT_SHIFT: return rawkeys::RightShift;
        case GLFW_KEY_RIGHT_CONTROL: return rawkeys::RightControl;
        case GLFW_KEY_RIGHT_ALT: return rawkeys::RightAlt;
        case GLFW_KEY_RIGHT_SUPER: return rawkeys::RightSuper;
        case GLFW_KEY_MENU: return rawkeys::Menu;
        default: ;
        }

        return rawkeys::Unknown;
    }

    // Shortcuts and text arrive on two separate paths, so nothing is handled
    // twice: GLFW's char callback drops everything below 32 and emits no char
    // for Ctrl/Alt+letter, so a Ctrl+letter comes only from here (as the
    // uppercase letter, which handleAccelerator turns into "CTRL+V"), and
    // typed text only from processCharEvent. A letter with Ctrl and Alt both
    // held is AltGr on Windows (see syncModifiers): its character comes from
    // the char callback, so it is no shortcut, and a real Ctrl+Alt+letter does
    // nothing (gweni has no Alt accelerators).
    bool processKeyEvent(const KeyEvent& event)
    {
        if (!m_eventCaller)
            return false;

        // gweni repeats held keys itself (onCanvasThink), so the OS's repeats
        // are dropped rather than treated as releases; one is taken when its
        // press was, so a scene under the UI does not see a held key's
        // repeats while a control has it.
        const bool known = (event.key >= 0) && (event.key <= GLFW_KEY_LAST);

        m_eventCaller->inputHeldModifiers(heldModifiers(event));

        if (event.action == GLFW_REPEAT)
            return known && m_keyTaken[(size_t)event.key];

        const bool bPressed = (event.action == GLFW_PRESS);
        const int keyCode = event.key;
        const unsigned char key = translateKeyCode(keyCode);
        const bool control = (event.mods & GLFW_MOD_CONTROL) != 0;
        const bool alt = (event.mods & GLFW_MOD_ALT) != 0;

        syncModifiers(event.mods, key);

        // The raw key path first (docs/architecture.md -> "The raw key
        // path"): a focused control that asks for raw keys is offered the
        // key as the keyboard names it, after the sync, so the modifiers it
        // reads are the event's. A press it takes goes no further (no
        // accelerator, no gweni::keys code) and its release comes to it the
        // same way; a modifier key goes on the usual way too, so the held
        // state stays right for everyone. A press taken with Ctrl or Alt
        // (not both: AltGr on Windows) drops what that key types while it is
        // held, so the chord is not typed as text as well.
        const unsigned short raw = known ? rawKeyCode(keyCode) : rawkeys::Unknown;
        const bool modifier = (raw >= rawkeys::LeftShift) && (raw <= rawkeys::RightSuper);
        bool rawTaken = false;

        if (raw != rawkeys::Unknown)
        {
            const int mods = event.mods & (rawkeys::ModShift | rawkeys::ModControl
                | rawkeys::ModAlt | rawkeys::ModSuper);

            if (bPressed)
                rawTaken = m_eventCaller->inputRawKey(raw, mods, true);
            else if (m_rawTaken[(size_t)keyCode])
            {
                m_eventCaller->inputRawKey(raw, mods, false);
                rawTaken = true;
            }
            m_rawTaken[(size_t)keyCode] = bPressed && rawTaken;
        }

        if (bPressed && !modifier)
            m_rawChordKey = (rawTaken && (control != alt)) ? keyCode : -1;
        else if (!bPressed && (keyCode == m_rawChordKey))
            m_rawChordKey = -1;

        if (rawTaken && !modifier)
        {
            m_controlChord = false;
            // its OS repeats are taken as its press was
            m_keyTaken[(size_t)keyCode] = bPressed;
            return true;
        }

        bool handled = rawTaken;

        m_controlChord = control && !alt && bPressed && keyCode >= GLFW_KEY_A && keyCode <= GLFW_KEY_Z;
        if (m_controlChord)
            handled = m_eventCaller->inputCharacter(static_cast<UnicodeChar>('A'+(keyCode-GLFW_KEY_A)));

        // The key's own press or release comes after the sync, so it wins: on
        // X11 the mods are the state before the event, without Ctrl on Ctrl's
        // own press and with it on its release.
        handled = m_eventCaller->inputModifierKey(key, bPressed) || handled;
        if (!known)
            return handled;

        // A release gets its press's answer, wherever the focus is now: a
        // key pressed for the scene is released to it even if a control took
        // the focus meanwhile, and one a control took is not the scene's.
        const bool pressTaken = m_keyTaken[(size_t)event.key];

        m_keyTaken[(size_t)event.key] = bPressed && handled;
        return bPressed ? handled : pressTaken;
    }

    // Typed text, from glfwSetCharCallback: one codepoint per call, forwarded
    // as it is. Canvas::inputCharacter drops the ones that are not text.
    bool processCharEvent(unsigned int codepoint)
    {
        if (!m_eventCaller)
            return false;

        // emscripten-glfw sends Ctrl+letter's letter as a char too, right
        // after its key event (native GLFW sends none): the key event ran the
        // accelerator already, and a second run would paste or undo twice
        if (m_controlChord)
        {
            m_controlChord = false;
            return false;
        }

        // what a raw-key control's Ctrl or Alt chord types, its OS repeats
        // included: the control took the key
        if (m_rawChordKey >= 0)
            return true;

        return m_eventCaller->inputCharacter(static_cast<UnicodeChar>(codepoint));
    }

    // From glfwSetWindowFocusCallback. GLFW sends releases for the keys held
    // when the window loses focus, but a release that never reaches us would
    // leave a modifier down (and a held Ctrl drops every typed character), so
    // every key is let go here too. Releasing a key that is up does nothing.
    bool processFocus(bool focused)
    {
        if (!m_eventCaller || focused)
            return false;

        for (int key = keys::Invalid+1; key < keys::KeysCount; ++key)
            m_eventCaller->inputModifierKey(key, false);
        m_keyTaken.reset();
        // and the raw keys a control took
        for (int key = 0; key <= GLFW_KEY_LAST; ++key)
        {
            if (m_rawTaken[(size_t)key])
                m_eventCaller->inputRawKey(rawKeyCode(key), 0, false);
        }
        m_rawTaken.reset();
        m_rawChordKey = -1;
        m_modifierKeys = 0;
        m_eventCaller->inputHeldModifiers(0);
        // the app's scene lets its keys go too
        return false;
    }

    //! What processMouseMove maps the cursor through: the window's size in
    //! window coordinates (glfwGetWindowSize), its framebuffer's in device
    //! pixels (glfwGetFramebufferSize) and the canvas's scale. Keep it current
    //! from the framebuffer-size and content-scale callbacks. Until it is
    //! called the cursor is taken as it comes, as logical units.
    void setWindowMetrics(const Point &windowSize, const Point &framebufferSize, float scale)
    {
        m_windowSize = windowSize;
        m_framebufferSize = framebufferSize;
        m_scale = scale;
    }

    //! The cursor in window coordinates, from glfwSetCursorPosCallback. The
    //! canvas gets it, and the delta, in logical units.
    bool processMouseMove(double x, double y)
    {
        if (!m_eventCaller)
            return false;

        m_mouse.set(
            static_cast<int>(std::floor(windowToLogical(x, m_windowSize.x, m_framebufferSize.x, m_scale))),
            static_cast<int>(std::floor(windowToLogical(y, m_windowSize.y, m_framebufferSize.y, m_scale))));

        // The first event has no previous position: report a zero delta.
        if (!m_haveMouse)
        {
            m_lastMouse = m_mouse;
            m_haveMouse = true;
        }

        // Current minus last, the same sign as SDL2's xrel/yrel.
        const Point delta(m_mouse - m_lastMouse);
        m_lastMouse = m_mouse;

        return m_eventCaller->inputMouseMoved(m_mouse.x, m_mouse.y,
                                                delta.x, delta.y);
    }

    //! From glfwSetCursorEnterCallback. Leaving tells the canvas, which stops
    //! hovering (and hides a tooltip); the next move after coming back reports
    //! a zero delta, as the first one does.
    bool processCursorEnter(bool entered)
    {
        if (!m_eventCaller || entered)
            return false;

        m_haveMouse = false;
        return m_eventCaller->inputMouseLeave();
    }

    bool processMouseButtons(int button, int action, int mods)
    {
        if (!m_eventCaller)
            return false;

        // the modifiers its hooks read (input::heldRawModifiers())
        m_eventCaller->inputHeldModifiers(mods & (GLFW_MOD_SHIFT | GLFW_MOD_CONTROL
            | GLFW_MOD_ALT | GLFW_MOD_SUPER));
        return m_eventCaller->inputMouseButton(button, action == GLFW_PRESS);
    }

    bool processScroll(float sx, float sy)
    {
        if(!m_eventCaller)
            return false;

        // One wheel notch is 60 units, as documented on
        // IInputEvent::inputMouseWheel. GLFW reports +-1 per notch, and
        // fractional offsets on touchpads, so round.
        const int horizontal=static_cast<int>(std::lround(sx*60.0f));
        const int vertical=static_cast<int>(std::lround(sy*60.0f));
        bool used=false;

        if(vertical)
            used=m_eventCaller->inputMouseWheel(vertical);
        if(horizontal)
            used=m_eventCaller->inputMouseWheelH(horizontal) || used;

        return used;
    }

    //! A touch point at window coordinates \a x, \a y (as GLFW's cursor
    //! position), mapped to logical units as the mouse is but with the
    //! fractions kept (Canvas::inputTouch).
    bool processTouch(int id, TouchPhase phase, double x, double y)
    {
        if(!m_eventCaller)
            return false;

        return m_eventCaller->inputTouch(id, phase,
            static_cast<float>(windowToLogical(x, m_windowSize.x, m_framebufferSize.x, m_scale)),
            static_cast<float>(windowToLogical(y, m_windowSize.y, m_framebufferSize.y, m_scale)));
    }

    //! A key pressed and released at once, for a key a text field reports
    //! with no key event (a phone keyboard's Backspace).
    bool processKeyTap(unsigned char key)
    {
        if(!m_eventCaller)
            return false;

        const bool used=m_eventCaller->inputModifierKey(key, true);
        m_eventCaller->inputModifierKey(key, false);
        return used;
    }

    //! Typed text no key event delivered (a phone keyboard's): one
    //! character, as processCharEvent's with no Ctrl+letter before it.
    bool processTypedCharacter(UnicodeChar character)
    {
        if(!m_eventCaller)
            return false;

        m_controlChord=false;
        return m_eventCaller->inputCharacter(character);
    }

    //! In a browser page, makes the page's touches and its hidden text
    //! field's input (platform::useBrowserInput) this translator's, for the
    //! canvas it was initialize()d with: call it with true once with the
    //! window an app shows (never a capture), and false before this
    //! translator goes. Elsewhere it does nothing.
    void useBrowserInput(bool on)
    {
        platform::BrowserInput input;

        if(on)
        {
            input.touch=[this](int id, TouchPhase phase, double x, double y) { processTouch(id, phase, x, y); };
            input.character=[this](UnicodeChar character) { processTypedCharacter(character); };
            input.key=[this](unsigned char key) { processKeyTap(key); };
            input.compositionUpdate=[this](const String &text, int caret)
            {
                if(m_eventCaller)
                    m_eventCaller->inputCompositionUpdate(text, caret);
            };
            input.compositionCommit=[this](const String &text)
            {
                if(m_eventCaller)
                    m_eventCaller->inputCompositionCommit(text);
            };
            input.compositionCancel=[this]()
            {
                if(m_eventCaller)
                    m_eventCaller->inputCompositionCancel();
            };
        }
        platform::useBrowserInput(std::move(input));
    }

protected:

    // The modifiers held after \p event, as the raw key path reports them
    // (IInputEvent::inputHeldModifiers): its mods, Ctrl and Alt together
    // included (unlike syncModifiers), with a modifier key's own bit set by
    // its press and kept by its release while the other side's key is held
    // (X11 reports the state before the event, Windows after it).
    int heldModifiers(const KeyEvent& event)
    {
        int mods = event.mods & (GLFW_MOD_SHIFT | GLFW_MOD_CONTROL | GLFW_MOD_ALT | GLFW_MOD_SUPER);

        if ((event.key < GLFW_KEY_LEFT_SHIFT) || (event.key > GLFW_KEY_RIGHT_SUPER))
            return mods;

        // Shift, Control, Alt, Super on the left, then on the right, in
        // the order of their GLFW_MOD_ bits
        const int side = event.key - GLFW_KEY_LEFT_SHIFT;
        const int both = (1 << side) | (1 << ((side + 4) % 8));
        const int bit = 1 << (side % 4);

        if (event.action == GLFW_PRESS)
            m_modifierKeys |= (1 << side);
        else if (event.action == GLFW_RELEASE)
            m_modifierKeys &= ~(1 << side);

        if (m_modifierKeys & both)
            mods |= bit;
        else
            mods &= ~bit;
        return mods;
    }

    // Makes the gweni modifiers match the bits GLFW says are held, pressing
    // and releasing them, before each key event. One already in that state is
    // left alone (onKeyEvent ignores a press of a key that is down and a
    // release of one that is up). So a modifier the input handler forgot (it
    // clears held keys when the keyboard focus moves) is pressed again, and a
    // Ctrl held across a click into a TextBox still makes Ctrl+B a shortcut
    // and not a typed "B"; and one whose release never arrived is let go by
    // the next key event at the latest, which GLFW delivers before that key's
    // char. \a ownKey, the event's own key, is left to that event.
    //
    // Ctrl and Alt held together count as no Ctrl, because that is AltGr on
    // Windows, and Windows itself makes characters from Ctrl+Alt as AltGr. It
    // sends AltGr as a synthetic Left Ctrl followed by Right Alt; GLFW (3.5.1,
    // win32_window.c) discards the synthetic Ctrl's press and release, so no
    // LEFT_CONTROL event ever comes, but it reads the mods from
    // GetKeyState(VK_CONTROL), which that Ctrl has set. Every key under AltGr
    // therefore carries GLFW_MOD_CONTROL|GLFW_MOD_ALT. Counted as Ctrl, it
    // would drop the AltGr character (Canvas::inputCharacter refuses
    // characters while Ctrl is down), and since the Ctrl release never comes
    // only this sync lets it go. Linux and macOS never set the Ctrl bit for
    // AltGr/Option. The mods on the Right Alt events themselves are not
    // certain, so a Ctrl one of them presses is released by the next key.
    void syncModifiers(int mods, unsigned char ownKey)
    {
        const bool alt = (mods & GLFW_MOD_ALT) != 0;
        const bool control = (mods & GLFW_MOD_CONTROL) != 0 && !alt;
        const bool shift = (mods & GLFW_MOD_SHIFT) != 0;

        if (ownKey != keys::Control)
            m_eventCaller->inputModifierKey(keys::Control, control);
        if (ownKey != keys::Shift)
            m_eventCaller->inputModifierKey(keys::Shift, shift);
        if (ownKey != keys::Alt)
            m_eventCaller->inputModifierKey(keys::Alt, alt);
    }

    IInputEvent *m_eventCaller;
    Point m_mouse, m_lastMouse;
    bool m_haveMouse;
    Point m_windowSize, m_framebufferSize;
    float m_scale;
    // the last key event was a Ctrl+letter press (processCharEvent)
    bool m_controlChord;
    // per GLFW key: its last press was taken (the canvas returned true), so
    // its OS repeats are reported taken too
    std::bitset<GLFW_KEY_LAST+1> m_keyTaken;
    // per GLFW key: its last press was taken on the raw key path, so its
    // release goes there
    std::bitset<GLFW_KEY_LAST+1> m_rawTaken;
    // the GLFW key of a raw press taken with Ctrl or Alt, while it is held:
    // the characters that come meanwhile are its, and dropped; -1 for none
    int m_rawChordKey;
    // the modifier keys held, a bit per GLFW key from GLFW_KEY_LEFT_SHIFT
    // (heldModifiers)
    int m_modifierKeys;

};

}//namespace input
}//namespace gweni

#endif //GWENI_INPUT_OPENGL_GLFW3_H

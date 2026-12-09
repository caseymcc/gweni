/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_keybindingeditor_h_
#define _gweni_controls_keybindingeditor_h_

#include <gweni/controls/textBox.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/keyBinding.h>

#include <functional>

namespace gweni
{
namespace controls
{

//! A field that captures a shortcut (docs/architecture.md -> "The key binding
//! editor"): a TextBox that takes no typing and draws no caret, showing its
//! KeyBinding by name ("Ctrl+Shift+P", "F5", "Middle mouse", "None"), with a
//! TextBox's validation line for a conflict.
//!
//! A left click, Return or Space starts a capture: the field shows
//! CaptureText and asks for raw keys (Base::wantsRawKeys), and the first
//! press of a key that is no modifier completes it with the modifiers held
//! (KeyBinding::ofKey). Escape cancels it (so Escape alone cannot be bound),
//! and so does the focus leaving; a capture is the field's own, so a key it
//! takes reaches no accelerator. The app's tool keys (F9..F12 in OpenGLCore
//! and ControlTest, app::Window's keyFirst) come before the canvas and are
//! never captured. With setCaptureMouse(true) the middle and right buttons
//! complete a capture too (a right press opens no context menu while it
//! captures, takesRightPress()), and the left one only with a modifier held
//! (a plain left press keeps it capturing). Outside a capture, Backspace and
//! Delete clear the binding to None.
//!
//! setBinding() fires nothing. A user's change (a capture of another
//! binding, a clear, a paste) fires onBindingChanged and one discrete onEdit
//! (asValueEditor(): Begin, Update, Commit); a capture of the binding it
//! holds changes nothing. valueText() is toText(), a paste reads fromText().
//! Read-only it takes the focus and Ctrl+C but starts no capture and clears
//! nothing; mixed it shows ValueEditor::MixedText, a capture or a clear
//! giving it a value; inherited it draws in TextBoxInheritedText.
//!
//! Each change of the binding, the app's or the user's, asks the conflict
//! check (setConflictCheck), whose message goes on the validation line
//! (setError, empty for none); the binding is kept whatever it says, the app
//! deciding what a conflict means. checkConflict() asks again (another
//! field's binding changed).
class GWENI_EXPORT KeyBindingEditor: public TextBox
{
    GWENI_CONTROL(KeyBindingEditor, TextBox);

public:
    //! What the field shows while it captures.
    static const char *const CaptureText;

    //! The binding, fires nothing; ends a capture under way (its cancel) and
    //! asks the conflict check.
    void setBinding(const KeyBinding &binding);
    const KeyBinding &getBinding() const { return m_binding; }

    //! Starts a capture (nothing while read-only, disabled or capturing).
    void startCapture();
    //! Ends a capture with the binding as it was.
    void cancelCapture();
    bool isCapturing() const { return m_capturing; }

    //! Whether the mouse buttons complete a capture too (false).
    void setCaptureMouse(bool capture) { m_captureMouse=capture; }
    bool getCaptureMouse() const { return m_captureMouse; }

    //! The message for a binding that conflicts, empty for one that does not.
    using ConflictCheck=std::function<String(const KeyBinding &)>;
    //! Sets the check and asks it at once.
    void setConflictCheck(ConflictCheck check);
    //! Asks the check again for the binding shown: its message on the
    //! validation line, or none. Without a check, nothing.
    void checkConflict();

    //! Fired when the user changed the binding, with this field.
    event::Caller onBindingChanged;

    ValueEditor *asValueEditor() override { return &m_bindingEdits; }

    bool wantsRawKeys() const override { return m_capturing; }
    bool onRawKey(const RawKeyEvent &event) override;
    //! While it captures, and for the right press that completed a capture
    //! until its release: the canvas asks once the press has been delivered.
    bool takesRightPress() const override { return (m_capturing && m_captureMouse) || m_rightPressTaken; }

    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseDoubleClickLeft(int x, int y) override { onMouseClickLeft(x, y, true); }
    void onMouseClickRight(int x, int y, bool down) override;
    void onMouseClickMiddle(int x, int y, bool down) override;
    void onMouseMoved(int /*x*/, int /*y*/, int /*deltaX*/, int /*deltaY*/) override {}

    bool onKeyReturn(bool down) override;
    bool onKeySpace(bool down) override;
    bool onKeyBackspace(bool down) override;
    bool onKeyDelete(bool down) override;
    //! The keys a TextBox moves its caret with move nothing here.
    bool onKeyLeft(bool /*down*/) override { return true; }
    bool onKeyRight(bool /*down*/) override { return true; }
    bool onKeyHome(bool /*down*/) override { return true; }
    bool onKeyend(bool /*down*/) override { return true; }
    bool onChar(gweni::UnicodeChar /*c*/) override { return true; }

    void onLostKeyboardFocus() override;
    //! Disabled, a capture under way is cancelled: a disabled field binds nothing.
    void setDisabled(bool active) override;

    //! Ctrl+C and Ctrl+V are the value's, and only while focused.
    bool AccelOnlyFocus() override { return true; }
    bool showsCaret() const override { return false; }
    //! Nothing to select: Ctrl+A selects nothing.
    void onSelectAll(event::Info) override {}

private:
    //! The user's capture or clear gave \p binding.
    void userSet(const KeyBinding &binding);
    //! Ends a capture, showing the binding (or the mixed dash).
    void endCapture();
    //! The field's text: the binding's, the dash while mixed, CaptureText
    //! while capturing.
    void showBinding();
    //! The parser: fromText(), set as the user's change while pasting.
    bool parseText(const String &text);
    //! Whether a press may start a capture or clear.
    bool takesEdits();

    KeyBinding m_binding;
    bool m_capturing=false;
    bool m_captureMouse=false;
    //! The right press that completed a capture, held to its release.
    bool m_rightPressTaken=false;
    ConflictCheck m_conflictCheck;

    ValueEditor m_bindingEdits{this, [this]() { return String(m_binding.toText()); },
        [this](const String &text) { return parseText(text); }};
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_keybindingeditor_h_

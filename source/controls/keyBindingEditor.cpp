/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/keyBindingEditor.h>
#include <gweni/inputHandler.h>

namespace gweni
{
namespace controls
{

const char *const KeyBindingEditor::CaptureText="Press a key\xe2\x80\xa6";

GWENI_CONTROL_CONSTRUCTOR(KeyBindingEditor)
{
    // the box only shows the binding: no typing, caret, composition or keyboard
    setEditable(false);
    m_bindingEdits.addClipboardAccelerators();
    // the field's states are the binding's; the box's own read-only state is
    // its setEditable(false), always on
    m_bindingEdits.setStateHandler([this](ValueEditor::State state) {
        if(state == ValueEditor::State::Mixed)
        {
            m_capturing=false;
            showBinding();
        }
        else if(state == ValueEditor::State::ReadOnly)
        {
            if(m_bindingEdits.isReadOnly())
                cancelCapture();
        }
        else
            m_edits.setInherited(m_bindingEdits.isInherited());
    });
    showBinding();
}

void KeyBindingEditor::setBinding(const KeyBinding &binding)
{
    m_capturing=false;
    m_binding=binding;
    showBinding();
    checkConflict();
}

bool KeyBindingEditor::takesEdits()
{
    return !isDisabled() && !m_bindingEdits.isReadOnly();
}

void KeyBindingEditor::startCapture()
{
    if(m_capturing || !takesEdits())
        return;

    m_capturing=true;
    m_rightPressTaken=false;
    showBinding();
}

void KeyBindingEditor::cancelCapture()
{
    if(!m_capturing)
        return;

    endCapture();
}

void KeyBindingEditor::endCapture()
{
    m_capturing=false;
    showBinding();
}

void KeyBindingEditor::showBinding()
{
    String text;

    if(m_capturing)
        text=CaptureText;
    else if(m_bindingEdits.isMixed())
        text=ValueEditor::MixedText;
    else
        text=m_binding.toText();

    if(text != getText())
        TextBox::setText(text, false);
}

void KeyBindingEditor::setConflictCheck(ConflictCheck check)
{
    m_conflictCheck=std::move(check);
    checkConflict();
}

void KeyBindingEditor::checkConflict()
{
    if(!m_conflictCheck)
        return;

    setError(m_conflictCheck(m_binding));
}

// A capture or a clear: a change (or a mixed field given its value) is one
// discrete edit, after onBindingChanged, unless the handler turned it back.
void KeyBindingEditor::userSet(const KeyBinding &binding)
{
    const bool mixed=m_bindingEdits.isMixed();
    const KeyBinding before=m_binding;
    const bool changed=(binding != m_binding);

    m_capturing=false;
    m_binding=binding;
    if(mixed)
        m_bindingEdits.setMixed(false);
    showBinding();
    if(!changed && !mixed)
        return;

    checkConflict();
    onBindingChanged.call(this);
    // a handler refusing the change (setBinding() of the old binding, or
    // setMixed(true) again) leaves no edit to report
    if((m_binding != before) || (mixed && !m_bindingEdits.isMixed()))
        m_bindingEdits.discrete();
}

bool KeyBindingEditor::parseText(const String &text)
{
    const std::optional<KeyBinding> binding=KeyBinding::fromText(text);

    if(!binding)
        return false;

    const bool changed=(*binding != m_binding);

    m_capturing=false;
    m_binding=*binding;
    showBinding();
    if(!changed)
        return true;

    checkConflict();
    // a paste is the user's change; setValueText() is the app's
    if(m_bindingEdits.isPasting())
        onBindingChanged.call(this);
    return true;
}

bool KeyBindingEditor::onRawKey(const RawKeyEvent &event)
{
    if(!m_capturing || (event.action != RawKeyAction::Press))
        return false;

    // a modifier goes the usual way (the held state), the capture waiting on
    if(KeyBinding::isModifierKey(event.key))
        return false;

    if(event.key == rawkeys::Escape)
    {
        cancelCapture();
        return true;
    }

    const KeyBinding binding=KeyBinding::ofKey(event.key, event.mods);

    // a key with no name (Unknown) completes nothing
    if(binding.isNone())
        return true;

    userSet(binding);
    return true;
}

void KeyBindingEditor::onMouseClickLeft(int /*x*/, int /*y*/, bool down)
{
    if(!down)
        return;

    const int mods=input::heldRawModifiers()&KeyBinding::ModMask;

    // capturing, a left press completes it only with a modifier held
    if(m_capturing)
    {
        if(m_captureMouse && (mods != 0))
            userSet(KeyBinding::ofMouse(KeyBinding::Mouse::Left, mods));
        return;
    }

    startCapture();
}

void KeyBindingEditor::onMouseClickRight(int x, int y, bool down)
{
    if(down && m_capturing && m_captureMouse)
    {
        m_rightPressTaken=true;
        userSet(KeyBinding::ofMouse(KeyBinding::Mouse::Right, input::heldRawModifiers()));
        return;
    }
    if(!down)
        m_rightPressTaken=false;
    ParentClass::onMouseClickRight(x, y, down);
}

void KeyBindingEditor::onMouseClickMiddle(int /*x*/, int /*y*/, bool down)
{
    if(down && m_capturing && m_captureMouse)
        userSet(KeyBinding::ofMouse(KeyBinding::Mouse::Middle, input::heldRawModifiers()));
}

// Return's and Space's press starts a capture; their releases, which come
// the usual way while it captures (only a taken press is held raw), are the
// field's. Return's press is not passed on: a dialog's default button does
// not take the key that starts a capture.
bool KeyBindingEditor::onKeyReturn(bool down)
{
    if(down && !m_capturing)
    {
        if(!takesEdits())
            return false;
        startCapture();
    }
    return true;
}

bool KeyBindingEditor::onKeySpace(bool down)
{
    if(down && !m_capturing)
        startCapture();
    return true;
}

bool KeyBindingEditor::onKeyBackspace(bool down)
{
    if(down && !m_capturing && takesEdits())
        userSet(KeyBinding());
    return true;
}

bool KeyBindingEditor::onKeyDelete(bool down)
{
    return onKeyBackspace(down);
}

void KeyBindingEditor::setDisabled(bool active)
{
    if(active)
        cancelCapture();
    ParentClass::setDisabled(active);
}

void KeyBindingEditor::onLostKeyboardFocus()
{
    cancelCapture();
    ParentClass::onLostKeyboardFocus();
}

}//namespace controls
}//namespace gweni

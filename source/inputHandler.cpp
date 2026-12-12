/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/inputHandler.h>
#include <gweni/controls/base.h>
#include <gweni/dragAndDrop.h>
#include <gweni/hook.h>
#include <gweni/platforms/platform.h>
#include <gweni/controls/canvas.h>
#include <gweni/gweni.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace gweni
{
namespace input
{

static const float      c_DoubleClickSpeed=0.5f;
static const float      c_KeyRepeatRate=0.03f;
static const float      c_KeyRepeatDelay=0.3f;
static const unsigned   c_MaxMouseButtons=5;

struct Action
{
    unsigned char type;
    int x, y;
    UnicodeChar chr;
};

struct KeyData
{
    KeyData()
    {
        for(int i=0; i < keys::KeysCount; i++)
        {
            KeyState[i]=false;
            NextRepeat[i]=0;
            PressTarget[i]=nullptr;
        }

        Target=nullptr;
        LeftMouseDown=false;
        RightMouseDown=false;
        MiddleMouseDown=false;
    }

    bool KeyState[keys::KeysCount];
    double NextRepeat[keys::KeysCount];
    //! The control each held key's press went to: its release goes there only
    //! (compared, never followed: it may be gone).
    controls::Base *PressTarget[keys::KeysCount];
    controls::Base *Target;
    bool LeftMouseDown;
    bool RightMouseDown;
    bool MiddleMouseDown;

};

static KeyData g_keyData;

// The raw keys a control took the press of (Base::onRawKey): held until their
// release, which goes to that control. The control is held by id, since it
// may be deleted while the key is down.
struct RawKeyData
{
    RawKeyData()
    {
        for(int i=0; i < rawkeys::Count; i++)
        {
            Down[i]=false;
            NextRepeat[i]=0;
            PressTarget[i]=0;
        }
    }

    bool Down[rawkeys::Count];
    double NextRepeat[rawkeys::Count];
    size_t PressTarget[rawkeys::Count];
};

static RawKeyData g_rawKeyData;
// the modifiers held as the translator last told them (setHeldRawModifiers);
// until it tells any, heldRawModifiers() reads gweni::keys' state
static int g_heldRawMods=0;
static bool g_heldRawModsTold=false;
static Point g_mousePosition;
// The canvas the mouse last moved on, until it leaves it (onMouseLeft): the
// one a stale hover may be hit-tested again on.
static controls::Base *g_mouseCanvas=nullptr;

static double g_fLastClickTime[c_MaxMouseButtons];
static Point g_pntLastClickPos;

// The run of clicks the last press was in (mouseClickCount()): a press of the
// same button at the same point within c_DoubleClickSpeed of the one before
// it goes on with the run. Kept apart from the double-click above, whose
// rule (measured from the run's first press) the controls rely on.
static int g_clickCount=0;
static int g_clickButton=-1;
static double g_clickTime=0;
static Point g_clickPos;

void resetPointerState()
{
    g_keyData=KeyData();
    g_rawKeyData=RawKeyData();
    g_heldRawMods=0;
    g_heldRawModsTold=false;
    g_mousePosition=Point(0, 0);
    g_mouseCanvas=nullptr;
    // no last click: the next press is a single click whatever the clock reads
    for(double &time : g_fLastClickTime)
        time=-std::numeric_limits<double>::infinity();
    g_pntLastClickPos=Point(0, 0);
    g_clickCount=0;
    g_clickButton=-1;
    g_clickTime=-std::numeric_limits<double>::infinity();
    g_clickPos=Point(0, 0);
}


// While a control on this canvas holds the mouse (MouseFocus), it is the
// hovered control: a move hit-tests nothing and sends no leave or enter, so a
// drag repaints only what the captured control changes itself. Hover is
// hit-tested again once the capture ends (onMouseClicked, onCanvasThink).
//
// The hover moves on before the old control hears its leave, as the keyboard
// focus does in Base::focus(): an ancestor told of the leave
// (onDescendantInteraction) then sees where the hover went, so a row whose
// look covers both the old and the new control changes nothing.
static void UpdateHoveredControl(controls::Base *inCanvas)
{
    // While a drag is live on this canvas the hover stays where it was: the
    // controls the cursor crosses take no hover look (the drag core finds its
    // target itself). It is hit-tested again when the drag ends.
    if(draganddrop::isDragging() && (draganddrop::dragCanvas() == inCanvas))
        return;

    if(MouseFocus && MouseFocus->getCanvas() == inCanvas)
    {
        if(HoveredControl != MouseFocus)
        {
            controls::Base *OldHover=HoveredControl;
            HoveredControl=MouseFocus;

            if(OldHover)
                OldHover->onMouseLeave();

            // no enter for the captured control, but its ancestors still learn
            // that the hover is now in it (unless the leave deleted it: ~Base
            // clears both pointers)
            if(MouseFocus && HoveredControl == MouseFocus)
                MouseFocus->notifyAncestorsOfInteraction();
        }

        return;
    }

    controls::Base *hovered=inCanvas->getControlAt(g_mousePosition.x, g_mousePosition.y);

    if(hovered != HoveredControl)
    {
        controls::Base *OldHover=HoveredControl;
        HoveredControl=hovered;

        if(OldHover)
            OldHover->onMouseLeave();

        // unless the leave deleted it (~Base clears HoveredControl)
        if(hovered && HoveredControl == hovered)
            hovered->onMouseEnter();
    }
}

static bool FindKeyboardFocus(controls::Base *control)
{
    if(!control)
        return false;

    if(control->getKeyboardInputEnabled())
    {
        // Make sure none of our children have keyboard focus first
        //  todo recursive
        for(auto &&child : control->getChildren())
        {
            if(child == KeyboardFocus)
                return false;
        }

        control->focus();
        return true;
    }

    // the focus stays where it is (a SearchComboBox's list)
    if(control->pressKeepsKeyboardFocus())
        return true;

    return FindKeyboardFocus(control->getParent());
}

Point getMousePosition()
{
    return g_mousePosition;
}

bool dropLostKeyboardFocus()
{
    if(!KeyboardFocus
        || (KeyboardFocus->visible() && KeyboardFocus->getKeyboardInputEnabled()))
        return false;

    // Like any other unfocus: its onLostKeyboardFocus() runs (a TextBox's
    // onLostFocusCaller, so a DragNumber's edit ends), and it is repainted, so
    // it does not keep the focused look.
    KeyboardFocus->unfocus();
    return true;
}

void onCanvasThink(controls::Base *control)
{
    // a list of the live drag this frame's layout hid is left for the next
    // update phase (draganddrop::beforeLayout drops it); the hover a drag left
    // where it was while it lasted is taken again below once it has ended
    if(controls::Canvas *dragged=control->getCanvas())
        draganddrop::onCanvasThink(dragged);

    if(MouseFocus && !MouseFocus->visible())
    {
        const bool captured=(MouseFocus->getCanvas() == control);
        MouseFocus->mousePressCancelled();
        MouseFocus=nullptr;

        // its holder hidden, the hover goes to what is under the mouse
        if(captured)
            UpdateHoveredControl(control);
    }

    controls::Canvas *canvas=control->getCanvas();

    // While an input capture has the canvas's input (a tools::DepthView), the
    // hover stays and no key repeats: a stale hover waits for the capture to
    // end, and a key held from before it goes up when it is released
    // (Canvas::inputModifierKey). A finger's touch gesture keeps the hover
    // too but takes no keyboard, so a held key repeats under it.
    const bool inputCaptured=(canvas && canvas->inputCapture());
    const bool keyboardCaptured=(canvas && canvas->keyboardCaptured());

    // Content moved under the resting mouse this frame, and the layout that
    // moved it is done: the hover goes to what is under the mouse now. A
    // capture keeps its holder hovered, as for a move.
    if(canvas && !inputCaptured)
    {
        if(canvas->takeHoverStale() && g_mouseCanvas == control)
            UpdateHoveredControl(control);
    }

    dropLostKeyboardFocus();

    if(keyboardCaptured)
        return;

    if(!KeyboardFocus)
        return;

    if(KeyboardFocus->getCanvas() != control)
        return;

    const double fTime=platform::getTimeInSeconds();

    // Simulate Key-Repeats
    for(int i=0; i < keys::KeysCount; i++)
    {
        if(g_keyData.KeyState[i] && g_keyData.Target != KeyboardFocus)
        {
            g_keyData.KeyState[i]=false;
            continue;
        }

        if(g_keyData.KeyState[i] && fTime > g_keyData.NextRepeat[i])
        {
            g_keyData.NextRepeat[i]=platform::getTimeInSeconds()+c_KeyRepeatRate;

            if(KeyboardFocus)
                KeyboardFocus->onKeyPress(i);
        }
    }

    // and the raw keys the focus took, with the modifiers held now: a raw key
    // whose control is no longer the focus is not repeated, and its release
    // still goes there
    for(int i=rawkeys::Unknown+1; i < rawkeys::Count; i++)
    {
        // a key's repeat may have moved or deleted the focus
        if(!KeyboardFocus || (KeyboardFocus->getCanvas() != control))
            break;

        // a modifier held is not repeated: it says nothing more held longer
        if(i >= rawkeys::LeftShift && i <= rawkeys::RightSuper)
            continue;

        if(!g_rawKeyData.Down[i] || (g_rawKeyData.PressTarget[i] != KeyboardFocus->getControlId()))
            continue;

        if(fTime > g_rawKeyData.NextRepeat[i])
        {
            g_rawKeyData.NextRepeat[i]=platform::getTimeInSeconds()+c_KeyRepeatRate;
            KeyboardFocus->onRawKey(RawKeyEvent{i, heldRawModifiers(), RawKeyAction::Repeat});
        }
    }
}

double nextKeyRepeatTime(controls::Base *control)
{
    double next=std::numeric_limits<double>::infinity();
    controls::Canvas *canvas=control?control->getCanvas():nullptr;

    if(!canvas || canvas->keyboardCaptured() || !KeyboardFocus || (KeyboardFocus->getCanvas() != canvas))
        return next;

    for(int i=0; i < keys::KeysCount; i++)
    {
        // onCanvasThink repeats once the clock is past NextRepeat
        if(g_keyData.KeyState[i] && (g_keyData.Target == KeyboardFocus))
            next=std::min(next, std::nextafter(g_keyData.NextRepeat[i], std::numeric_limits<double>::infinity()));
    }

    const size_t focusId=KeyboardFocus->getControlId();

    for(int i=rawkeys::Unknown+1; i < rawkeys::Count; i++)
    {
        // as onCanvasThink: a modifier is not repeated
        if(i >= rawkeys::LeftShift && i <= rawkeys::RightSuper)
            continue;

        if(g_rawKeyData.Down[i] && (g_rawKeyData.PressTarget[i] == focusId))
            next=std::min(next, std::nextafter(g_rawKeyData.NextRepeat[i], std::numeric_limits<double>::infinity()));
    }
    return next;
}

bool isKeyDown(int key)
{
    return g_keyData.KeyState[key];
}

bool isRawKeyDown(int key)
{
    if(key <= rawkeys::Unknown || key >= rawkeys::Count)
        return false;
    return g_rawKeyData.Down[key];
}

void setHeldRawModifiers(int mods)
{
    g_heldRawMods=mods & (rawkeys::ModShift | rawkeys::ModControl | rawkeys::ModAlt | rawkeys::ModSuper);
    g_heldRawModsTold=true;
}

int heldRawModifiers()
{
    // gweni::keys' state lets Control go under Alt (the translator's AltGr
    // rule) and lets a held key go once the focus moves, so it is read only
    // when no translator tells the keyboard's
    if(g_heldRawModsTold)
        return g_heldRawMods;

    int mods=0;

    if(isKeyDown(keys::Shift))
        mods|=rawkeys::ModShift;
    if(isKeyDown(keys::Control))
        mods|=rawkeys::ModControl;
    if(isKeyDown(keys::Alt))
        mods|=rawkeys::ModAlt;
    if(isKeyDown(keys::Command))
        mods|=rawkeys::ModSuper;
    return mods;
}

bool onRawKeyEvent(controls::Base *target, int key, int mods, bool down)
{
    if(key <= rawkeys::Unknown || key >= rawkeys::Count)
        return false;

    if(!down)
    {
        if(!g_rawKeyData.Down[key])
            return false;

        g_rawKeyData.Down[key]=false;
        // the release is the press's, wherever the focus went since; a
        // deleted control's goes nowhere, and is still taken
        if(controls::Base *pressed=controls::Base::getControlById(g_rawKeyData.PressTarget[key]))
            pressed->onRawKey(RawKeyEvent{key, mods, RawKeyAction::Release});
        return true;
    }

    // a second press with no release between (the window lost the release)
    // is a new press
    g_rawKeyData.Down[key]=false;

    if(!target)
        return false;

    // held by id: the press's handler may delete its control, after which
    // the repeats and the release find nothing (and the press was taken)
    const size_t id=target->getControlId();

    if(!target->onRawKey(RawKeyEvent{key, mods, RawKeyAction::Press}))
        return false;

    g_rawKeyData.Down[key]=true;
    g_rawKeyData.NextRepeat[key]=platform::getTimeInSeconds()+c_KeyRepeatDelay;
    g_rawKeyData.PressTarget[key]=id;
    return true;
}

bool isLeftMouseDown()
{
    return g_keyData.LeftMouseDown;
}

bool isRightMouseDown()
{
    return g_keyData.RightMouseDown;
}

bool isMiddleMouseDown()
{
    return g_keyData.MiddleMouseDown;
}

int mouseClickCount()
{
    return g_clickCount;
}

void onMouseMoved(controls::Base *canvas, int x, int y,
    int /*deltaX*/, int /*deltaY*/)
{
    g_mousePosition.x=x;
    g_mousePosition.y=y;
    g_mouseCanvas=canvas;
    UpdateHoveredControl(canvas);
}

void onMouseLeft(controls::Base *canvas)
{
    if(g_mouseCanvas == canvas)
        g_mouseCanvas=nullptr;

    if(MouseFocus && MouseFocus->getCanvas() == canvas)
        return;

    if(!HoveredControl || HoveredControl->getCanvas() != canvas)
        return;

    controls::Base *oldHover=HoveredControl;
    HoveredControl=nullptr;
    oldHover->onMouseLeave();
}

// The click's delivery to the hovered control, once the open menus are closed.
static bool deliverMouseClick(controls::Base *canvas, int iMouseButton, bool down);

bool onMouseClicked(controls::Base *canvas, int iMouseButton, bool down)
{
    // The release that ends a live drag drops it (or, over nothing that takes
    // it, cancels it) and goes nowhere else. It is taken before the hovered
    // control is looked at: the hover was left where it was during the drag,
    // on a control the drag may have hidden (a tab). The hover then goes to
    // what is under the mouse.
    if((iMouseButton == 0) && !down && draganddrop::isDragging()
        && (draganddrop::dragCanvas() == canvas))
    {
        g_keyData.LeftMouseDown=false;
        draganddrop::nnMouseButton(nullptr, g_mousePosition.x, g_mousePosition.y, false);
        UpdateHoveredControl(canvas);
        return true;
    }

    // The release of the button that held a drag Escape (or the source list
    // hidden, the item gone) cancelled goes nowhere either: the drag had taken
    // the press, so nothing under the mouse holds it.
    if((iMouseButton == 0) && draganddrop::takeCancelledRelease(canvas->getCanvas(), down))
    {
        g_keyData.LeftMouseDown=false;
        return true;
    }

    // If we click on a control that isn't a menu we want to close
    // all the open menus. Menus are children of the canvas.
    if(down && (!HoveredControl || !HoveredControl->isMenuComponent()))
        canvas->closeMenus();

    // A press off the shown Popup and its anchor closes it, and still goes
    // where it was going.
    if(down)
    {
        if(controls::Canvas *target=canvas->getCanvas())
            target->popupPressed(HoveredControl);
    }

    const bool captured=(MouseFocus && MouseFocus->getCanvas() == canvas);
    const bool handled=deliverMouseClick(canvas, iMouseButton, down);

    // The click ended the capture (a release, usually): the hover was pinned
    // to the holder, so it goes to what is under the mouse now.
    if(captured && !MouseFocus)
        UpdateHoveredControl(canvas);

    // A right press opens the context menu of the control under the mouse (or
    // of its nearest ancestor with one), once the press has closed the menus
    // that were open and reached the control.
    if(down && (iMouseButton == 1))
    {
        controls::Canvas *target=canvas->getCanvas();

        // unless a control on the way up to the menu's owner takes the right
        // press itself (Base::takesRightPress): the press reached it above
        for(controls::Base *control=HoveredControl; target && control; control=control->getParent())
        {
            if(control->takesRightPress())
            {
                target=nullptr;
                break;
            }
            if(control->getContextMenu() || control->providesContextMenu())
                break;
        }

        if(target)
        {
            if(controls::Base *owner=target->contextMenuOwnerFor(HoveredControl))
            {
                target->showContextMenu(owner, g_mousePosition);
                return true;
            }
        }
    }

    return handled;
}

static bool deliverMouseClick(controls::Base *canvas, int iMouseButton, bool down)
{
    if(!HoveredControl)
        return false;

    if(HoveredControl->getCanvas() != canvas)
        return false;

    if(!HoveredControl->visible())
        return false;

    // A press on the bare canvas is the app's (its scene's, under a HUD): the
    // keyboard focus is dropped, so the keys go there too. Under a modal it
    // stays inside the modal.
    if(HoveredControl == canvas)
    {
        controls::Canvas *target=canvas->getCanvas();

        if(down && KeyboardFocus && (KeyboardFocus->getCanvas() == target)
            && target && !target->topModal())
            KeyboardFocus->unfocus();
        return false;
    }

    if((iMouseButton < 0) || (iMouseButton >= static_cast<int>(c_MaxMouseButtons)))
        return false;

    // A press under a modal (a stale hover, before the end of the update
    // phase hit-tests it again) goes nowhere; a release still ends the press
    // of a control that had it before the modal came up.
    if(down)
    {
        if(controls::Canvas *target=canvas->getCanvas())
        {
            if(!target->modalAllows(HoveredControl))
                return false;
        }
    }

    if(iMouseButton == 0)
        g_keyData.LeftMouseDown=down;
    else if(iMouseButton == 1)
        g_keyData.RightMouseDown=down;
    else if(iMouseButton == 2)
        g_keyData.MiddleMouseDown=down;

    if(down)
    {
        const double now=platform::getTimeInSeconds();

        if((iMouseButton == g_clickButton) && (g_mousePosition.x == g_clickPos.x) && (g_mousePosition.y == g_clickPos.y)
            && ((now-g_clickTime) < c_DoubleClickSpeed))
            ++g_clickCount;
        else
            g_clickCount=1;
        g_clickButton=iMouseButton;
        g_clickTime=now;
        g_clickPos=g_mousePosition;
    }

    // Double click.
    // TODO - Shouldn't double click if mouse has moved significantly
    bool bIsDoubleClick=false;

    if(down
        && g_pntLastClickPos.x == g_mousePosition.x
        && g_pntLastClickPos.y == g_mousePosition.y
        && (platform::getTimeInSeconds()-g_fLastClickTime[iMouseButton]) < c_DoubleClickSpeed)
    {
        bIsDoubleClick=true;
    }

    if(down && !bIsDoubleClick)
    {
        g_fLastClickTime[iMouseButton]=platform::getTimeInSeconds();
        g_pntLastClickPos=g_mousePosition;
    }

    // A press on a toast leaves the keyboard focus where it was.
    controls::Canvas *onCanvas=canvas->getCanvas();

    if(down && !(onCanvas && onCanvas->inToastHost(HoveredControl)))
    {
        if(!FindKeyboardFocus(HoveredControl))
        {
            if(KeyboardFocus)
                KeyboardFocus->unfocus();
        }
    }

    HoveredControl->updateCursor();

    // This tells the child it has been touched, which
    // in turn tells its parents, who tell their parents.
    // This is basically so that Windows can pop themselves
    // to the top when one of their children has been clicked.
    if(down)
        HoveredControl->touch();

#if GWENI_HOOKSYSTEM

    if(down)
    {
        if(hook::callHook(&hook::Base::onControlClicked,
            HoveredControl,
            g_mousePosition.x,
            g_mousePosition.y))
            return true;
    }

#endif

    switch(iMouseButton)
    {
    case 0:
        if(draganddrop::nnMouseButton(HoveredControl,
            g_mousePosition.x, g_mousePosition.y,
            down))
        {
            return true;
        }

        if(bIsDoubleClick)
            HoveredControl->onMouseDoubleClickLeft(g_mousePosition.x, g_mousePosition.y);
        else
            HoveredControl->onMouseClickLeft(g_mousePosition.x, g_mousePosition.y, down);

        return true;

    case 1:
        if(bIsDoubleClick)
            HoveredControl->onMouseDoubleClickRight(g_mousePosition.x, g_mousePosition.y);
        else
            HoveredControl->onMouseClickRight(g_mousePosition.x, g_mousePosition.y, down);

        return true;

    case 2:
        HoveredControl->onMouseClickMiddle(g_mousePosition.x, g_mousePosition.y, down);
        return true;
    }

    // a middle or extra button reached the control too (the press focused
    // and touched it), so it is the UI's, not the scene's
    return true;
}

bool handleAccelerator(controls::Base *canvas, UnicodeChar chr)
{
    // Accelerators are ASCII ("CTRL+C"), so nothing else can match one.
    if(chr >= 0x80)
        return false;

    // Build the accelerator search string
    String accelString;

    if(isControlDown())
        accelString+="CTRL+";

    if(isShiftDown())
        accelString+="SHIFT+";

    if(chr >= 'a' && chr <= 'z')
        chr-='a'-'A';
    accelString+=static_cast<char>(chr);

    if(KeyboardFocus && KeyboardFocus->handleAccelerator(accelString))
        return true;

    controls::Canvas *target=canvas->getCanvas();

    if(MouseFocus && (!target || target->modalAllows(MouseFocus))
        && MouseFocus->handleAccelerator(accelString))
        return true;

    // under a modal, the app's accelerators are out of reach: the top modal's
    // are looked up instead of the whole tree's
    controls::Base *root=canvas;

    if(target && target->topModal())
        root=target->topModal();

    if(root->handleAccelerator(accelString))
        return true;

    return false;
}

namespace
{
// The keyboard focus is inside the canvas's shown Popup (not a context menu,
// which takes no focus).
bool focusInShownPopup(controls::Canvas *canvas, controls::Base *focus)
{
    controls::Base *popup=canvas ? canvas->shownPopup() : nullptr;

    if(!popup || canvas->shownContextMenu())
        return false;

    for(controls::Base *control=focus; control; control=control->getParent())
    {
        if(control == popup)
            return true;
    }
    return false;
}
}//namespace

bool onKeyEvent(controls::Base *canvas, int key, bool down)
{
    controls::Base *target=KeyboardFocus;

    if(target && target->getCanvas() != canvas)
        target=nullptr;

    if(target && !target->visible())
        target=nullptr;

    // Escape closes the shown popup (a Popup or a context menu), or the Menus
    // open over a Popup first. A focus inside the shown Popup is offered the
    // key first (a field's cancel: a DragNumber's edit, a SearchComboBox's
    // query), and the canvas closes only if it does not take it; any other
    // focus never sees it, and its release then finds the key up and goes
    // nowhere.
    bool escapeAfterFocus=false;

    if(down && (key == keys::Escape) && !g_keyData.KeyState[key])
    {
        controls::Canvas *onCanvas=canvas->getCanvas();

        // a live drag first, ahead of the popup and of a focus inside it:
        // Escape cancels it, and the hover goes to what is under the mouse
        if(onCanvas && (draganddrop::dragCanvas() == onCanvas) && draganddrop::cancel())
        {
            UpdateHoveredControl(canvas);
            return true;
        }

        if(focusInShownPopup(onCanvas, target))
            escapeAfterFocus=true;
        else if(onCanvas && onCanvas->escapePopup())
            return true;
    }

    // Under a modal, a key with no focus it allows goes to the top modal
    // itself (its Escape, its Tab, which cycles inside it).
    if(controls::Canvas *onCanvas=canvas->getCanvas())
    {
        if(controls::Base *top=onCanvas->topModal())
        {
            if(!target || !onCanvas->modalAllows(target))
                target=top->visible() ? top : nullptr;
        }
    }

    if(down)
    {
        if(!g_keyData.KeyState[key])
        {
            g_keyData.KeyState[key]=true;
            g_keyData.NextRepeat[key]=platform::getTimeInSeconds()+c_KeyRepeatDelay;
            g_keyData.Target=target;
            g_keyData.PressTarget[key]=target;

            if(target && target->onKeyPress(key))
                return true;

            // the focus in the Popup did not take the Escape: the canvas's
            if(escapeAfterFocus)
            {
                controls::Canvas *onCanvas=canvas->getCanvas();

                if(onCanvas && onCanvas->escapePopup())
                {
                    g_keyData.PressTarget[key]=nullptr;
                    return true;
                }
            }
            return false;
        }
    }
    else
    {
        if(g_keyData.KeyState[key])
        {
            g_keyData.KeyState[key]=false;

            // The press moved the focus (Enter choosing a dialog's button,
            // which gives the focus back to the app): the release is not the
            // new holder's, which would act on a key it never saw go down.
            if(target != g_keyData.PressTarget[key])
                target=nullptr;
            g_keyData.PressTarget[key]=nullptr;

            //! @bug This causes shift left arrow in textboxes
            //! to not work. What is disabling it here breaking?
            //! `g_keyData.Target = nullptr;`

            if(target)
                return target->onKeyRelease(key);
        }
    }

    return false;
}

}//namespace input
}//namespace gweni

/*
 *  Gweni demo
 *  See license in gweni.h
 */
#include "demo/rawInput.h"
#include "gweni/controls/groupBox.h"
#include "gweni/controls/textBox.h"
#include "gweni/gweni.h"
#include "gweni/inputHandler.h"

#include <string>

namespace gweni
{

namespace
{

const char *const buttonNames[]={"left", "right", "middle"};

}//namespace

GWENI_CONTROL_CONSTRUCTOR(RawInputPad)
{
    setKeyboardInputEnabled(true);
    setMouseInputEnabled(true);
    setTabable(true);
    setText("click here, then press keys and mouse buttons");
}

std::string RawInputPad::modifierPrefix(int mods)
{
    std::string prefix;

    if(mods & rawkeys::ModControl)
        prefix+="ctrl+";
    if(mods & rawkeys::ModShift)
        prefix+="shift+";
    if(mods & rawkeys::ModAlt)
        prefix+="alt+";
    if(mods & rawkeys::ModSuper)
        prefix+="command+";
    return prefix;
}

// Every key is the pad's: Tab too, so the focus stays here once it has it.
bool RawInputPad::onRawKey(const RawKeyEvent &event)
{
    const bool modifier=(event.key >= rawkeys::LeftShift) && (event.key <= rawkeys::RightSuper);
    // a modifier's own press holds its own bit or not, by platform: it is
    // named alone
    const std::string name=(modifier ? std::string() : modifierPrefix(event.mods))+rawkeys::name(event.key);

    switch(event.action)
    {
    case RawKeyAction::Press:
        if(!modifier)
            setText(name);
        log("press "+name);
        break;
    case RawKeyAction::Repeat:
        log("repeat "+name);
        break;
    case RawKeyAction::Release:
        log("release "+name);
        break;
    }
    return true;
}

bool RawInputPad::onChar(UnicodeChar c)
{
    std::string text;

    text=utf8Encode(c);
    log("char \""+text+"\"");
    return true;
}

void RawInputPad::onMouseClickLeft(int, int, bool down) { button(0, down); }
void RawInputPad::onMouseClickRight(int, int, bool down) { button(1, down); }
void RawInputPad::onMouseClickMiddle(int, int, bool down) { button(2, down); }
void RawInputPad::onMouseDoubleClickLeft(int, int) { button(0, true); }
void RawInputPad::onMouseDoubleClickRight(int, int) { button(1, true); }

// A press holds the mouse until every button is up, so a release off the pad
// comes here too.
void RawInputPad::button(int button, bool down)
{
    const std::string name=modifierPrefix(input::heldRawModifiers())+buttonNames[button];

    if(down)
    {
        const std::string pressed=name+" x"+std::to_string(input::mouseClickCount());

        setText(pressed);
        log("press "+pressed);
        MouseFocus=this;
        return;
    }

    log("release "+name);
    if(!input::isLeftMouseDown() && !input::isRightMouseDown() && !input::isMiddleMouseDown()
        && (MouseFocus == this))
        MouseFocus=nullptr;
}

bool RawInputPad::onMouseWheeled(int delta)
{
    log(modifierPrefix(input::heldRawModifiers())+"wheel "+std::to_string(delta));
    return true;
}

bool RawInputPad::onMouseWheeledH(int delta)
{
    log(modifierPrefix(input::heldRawModifiers())+"wheel-h "+std::to_string(delta));
    return true;
}

void RawInputPad::log(const std::string &line)
{
    for(controls::Base *parent=getParent(); parent; parent=parent->getParent())
    {
        if(auto *demo=gweni_cast<RawInputDemo>(parent))
        {
            demo->log(line);
            return;
        }
    }
}

// A heading, the pad in a GroupBox, the log and a TextBox that does not ask
// for raw keys, each docked Top.
GWENI_CONTROL_CONSTRUCTOR(RawInputDemo)
{
    setDock(DockPosition::Center);
    setPadding(Padding(8, 8, 8, 8));

    auto *box=newChild<controls::GroupBox>();
    box->setText("Raw keys and mouse (wantsRawKeys)");
    box->setDock(DockPosition::Top);

    m_pad=box->newChild<RawInputPad>();
    m_pad->setName("RawInputPad");
    m_pad->setDock(DockPosition::Center);
    // room to click on
    m_pad->setPadding(Padding(4, 12, 4, 12));

    auto *heading=newChild<controls::Label>();
    heading->setText("Events, newest last:");
    heading->setDock(DockPosition::Top);
    heading->setMargin(Margin(0, 8, 0, 2));

    for(controls::Label *&line : m_log)
    {
        line=newChild<controls::Label>();
        line->setDock(DockPosition::Top);
        line->setText(" ");
    }

    auto *compare=newChild<controls::Label>();
    compare->setText("A TextBox, which does not ask for raw keys:");
    compare->setDock(DockPosition::Top);
    compare->setMargin(Margin(0, 8, 0, 2));

    m_textBox=newChild<controls::TextBox>();
    m_textBox->setName("RawInputTextBox");
    m_textBox->setDock(DockPosition::Top);
    m_textBox->setWidth(240);
}

void RawInputDemo::log(const std::string &line)
{
    for(size_t i=0; i+1 < m_log.size(); ++i)
        m_log[i]->setText(m_log[i+1]->getText());
    m_log.back()->setText(line);
}

}//namespace gweni

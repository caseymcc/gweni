/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/multiStateButton.h>
#include <gweni/controls/imagePanel.h>
#include <gweni/gweni.h>
#include <gweni/inputHandler.h>
#include <gweni/skin.h>

#include <algorithm>

namespace gweni
{
namespace controls
{

// Its preferred size (Elastic), its widest state's, whatever a Button's
// default request says; the text at the left, centred down it.
GWENI_CONTROL_CONSTRUCTOR(MultiStateButton)
{
    setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    // no request of its own (a Button asks for 100x20): a layout cell takes
    // the larger of the request and the preferred size
    setSize(0, 0);
    setDefaultTextAlignment(Alignment::Left|Alignment::CenterV);
    // a state of another text keeps the widest state's width
    m_text->setSameSizeKeepsLayout(true);
    setKeyboardInputEnabled(true);
    setTabable(true);
    setCursor(cursor::Finger);
    updateTextPadding();
    m_edits.addClipboardAccelerators();
}

size_t MultiStateButton::addState(const MultiState &state)
{
    m_states.push_back(state);

    std::vector<String> texts;

    texts.reserve(m_states.size());
    for(auto &&each : m_states)
        texts.push_back(each.text);
    m_text->setSizeStrings(texts);

    if(!state.icon.empty() && !m_image)
    {
        m_image=newChild<ImagePanel>();
        m_image->setSize(IconSize, IconSize);
        m_image->setScaleMode(ImageScaleMode::Fit);
        m_image->setMargin(Margin(IconGap, 0, 0, 0));
        m_image->setAlignment(Alignment::Left|Alignment::CenterV);
        m_image->setMouseInputEnabled(false);
        updateTextPadding();
        m_image->setImage(m_states[m_state].icon);
    }

    if(m_states.size() == 1)
        showState(0);
    return m_states.size()-1;
}

void MultiStateButton::setState(size_t index)
{
    if((index >= m_states.size()) || (index == m_state))
        return;

    showState(index);
}

String MultiStateButton::getStateSurface() const
{
    return m_states.empty()?String():m_states[m_state].surface;
}

void MultiStateButton::showState(size_t index)
{
    const MultiState &state=m_states[index];

    m_state=index;
    setText(state.text);
    if(m_image)
        m_image->setImage(state.icon);
    setToolTipText(state.tooltip);
    // the state's surface
    redraw();
}

void MultiStateButton::updateTextPadding()
{
    const int left=m_image?IconGap+IconSize+IconGap:TextPaddingX;

    setTextPadding(Padding(left, 0, TextPaddingX, 0));
}

void MultiStateButton::cycle(bool forward)
{
    if(m_states.size() < 2)
        return;

    const size_t count=m_states.size();

    const size_t before=m_state;

    showState(forward?(m_state+1)%count:(m_state+count-1)%count);
    onStateChanged.call(this);
    // a handler that put the state back leaves no edit
    if(m_state != before)
        m_edits.discrete();
}

bool MultiStateButton::parseState(const String &text)
{
    for(size_t i=0; i < m_states.size(); ++i)
    {
        if(m_states[i].text != text)
            continue;

        if(i == m_state)
            return true;
        showState(i);
        // a paste is the user's change; setValueText() fires nothing
        if(m_edits.isPasting())
            onStateChanged.call(this);
        return true;
    }
    return false;
}

void MultiStateButton::onPress(event::Info info)
{
    if(isDisabled() || m_edits.isReadOnly())
        return;

    cycle(!input::isShiftDown());
    // Button's onPressCaller (not a toggle: nothing else)
    ParentClass::onPress(info);
}

// On the release: a held key repeats its press, which would cycle on and on.
// The release goes to the control the press went to.
bool MultiStateButton::onKeySpace(bool down)
{
    if(!down && !isDisabled())
        onPress(event::Info(this));

    return true;
}

void MultiStateButton::acceleratePressed()
{
    if(!isDisabled())
        ParentClass::acceleratePressed();
}

void MultiStateButton::setDisabled(bool disabled)
{
    ParentClass::setDisabled(disabled);
    setCursor(disabled?cursor::Normal:cursor::Finger);
    setKeyboardInputEnabled(!disabled);
    setTabable(!disabled);
    if(disabled && (KeyboardFocus == this))
        unfocus();
}

// One colour while enabled: Button's would change it (writing the glyphs) on
// a hover and a press.
void MultiStateButton::updateColors()
{
    if(isDisabled())
        return setTextColor(getSkin()->Colors.Button.Disabled);

    setTextColor(getSkin()->Colors.Button.Normal);
}

// At least MinHeight, and the icon's height with a unit above and below.
void MultiStateButton::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(dim == Dim::Y)
        m_preferredSize.height=std::max(m_preferredSize.height, std::max(MinHeight, m_image?IconSize+4:0));
}

}//namespace controls
}//namespace gweni

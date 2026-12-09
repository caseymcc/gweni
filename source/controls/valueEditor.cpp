/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/valueEditor.h>

#include <gweni/controls/base.h>
#include <gweni/platforms/platform.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace gweni
{
namespace controls
{

ValueEditor::ValueEditor(Base *owner, Formatter format, Parser parse):
    m_owner(owner),
    m_format(std::move(format)),
    m_parse(std::move(parse))
{}

const char *const ValueEditor::MixedText="\xE2\x80\x94";

String ValueEditor::valueText() const
{
    if(m_mixed || !m_format)
        return String();
    return m_format();
}

void ValueEditor::setState(State state, bool &flag, bool on)
{
    if(flag == on)
        return;

    flag=on;
    if(m_stateHandler)
        m_stateHandler(state);
}

void ValueEditor::setMixed(bool mixed)
{
    // a partly mixed composite's clear reaches the parts that are
    const bool partly=m_partlyMixed;

    m_partlyMixed=false;
    if(!mixed && !m_mixed && partly)
    {
        if(m_stateHandler)
            m_stateHandler(State::Mixed);
        return;
    }
    setState(State::Mixed, m_mixed, mixed);
}

void ValueEditor::setReadOnly(bool readOnly)
{
    setState(State::ReadOnly, m_readOnly, readOnly);
}

void ValueEditor::setPartsState(Base *composite, State state, bool on)
{
    for(Base *child : composite->getChildren())
    {
        ValueEditor *part=child->asValueEditor();

        if(!part)
            setPartsState(child, state, on);
        else if(state == State::ReadOnly)
            part->setReadOnly(on);
        else if(state == State::Inherited)
            part->setInherited(on);
    }
}

bool ValueEditor::hasState(State state) const
{
    switch(state)
    {
    case State::Mixed: return m_mixed;
    case State::ReadOnly: return m_readOnly;
    case State::Inherited: return m_inherited;
    }
    return false;
}

void ValueEditor::setInherited(bool inherited)
{
    setState(State::Inherited, m_inherited, inherited);
}

bool ValueEditor::setValueText(const String &text)
{
    return m_parse?m_parse(text):false;
}

namespace
{

template<typename T>
String shortestText(T value, int maxDigits)
{
    if(!std::isfinite(value))
        return String();
    if(value == T(0))
        return "0";

    char text[64];
    const double magnitude=std::fabs(double(value));

    // fixed notation where it reads well
    if(magnitude >= 1e-6 && magnitude < 1e15)
    {
        for(int decimals=0; decimals <= maxDigits; ++decimals)
        {
            std::snprintf(text, sizeof(text), "%.*f", decimals, double(value));
            if(T(std::strtod(text, nullptr)) == value)
                return text;
        }
    }
    for(int digits=1; digits <= maxDigits; ++digits)
    {
        std::snprintf(text, sizeof(text), "%.*g", digits, double(value));
        if(T(std::strtod(text, nullptr)) == value)
            return text;
    }
    return text;
}

}//namespace

String ValueEditor::numberText(double value)
{
    return shortestText(value, 17);
}

String ValueEditor::numberText(float value)
{
    return shortestText(value, 9);
}

bool ValueEditor::parseBool(const String &text, bool &value)
{
    const size_t first=text.find_first_not_of(' ');
    const size_t last=text.find_last_not_of(' ');

    if(first == String::npos)
        return false;

    String word=text.substr(first, last-first+1);

    for(char &c : word)
    {
        if(c >= 'A' && c <= 'Z')
            c=static_cast<char>(c-'A'+'a');
    }

    if(word == "1" || word == "true" || word == "on" || word == "yes")
        value=true;
    else if(word == "0" || word == "false" || word == "off" || word == "no")
        value=false;
    else
        return false;
    return true;
}

void ValueEditor::begin(Base *part)
{
    if(m_editing)
        return;

    m_editing=true;
    m_part=part?part:m_owner;
    fire(EditPhase::Begin);
}

void ValueEditor::update(Base *part)
{
    begin(part);
    fire(EditPhase::Update);
}

void ValueEditor::commit()
{
    if(!m_editing)
        return;

    // the edit has ended before the handlers run, so one that edits again
    // (or reads isEditing()) sees it over
    m_editing=false;
    fire(EditPhase::Commit);
}

void ValueEditor::cancel()
{
    if(!m_editing)
        return;

    m_editing=false;
    fire(EditPhase::Cancel);
}

void ValueEditor::discrete(Base *part)
{
    const bool was=m_discrete;

    m_discrete=true;
    update(part);
    commit();
    m_discrete=was;
}

void ValueEditor::forward(const event::Info &info, Base *part, bool unmixed)
{
    ValueEditor *source=info.controlCaller?info.controlCaller->asValueEditor():nullptr;
    // a part's discrete edit: the composite's value has changed already
    const bool discreteSource=source && source->inDiscrete();

    switch(static_cast<EditPhase>(info.integer))
    {
    case EditPhase::Begin:
        if(!m_editing)
        {
            m_startText=valueText();
            // a discrete part's change has come before its Begin: its Update
            // is reported whatever the start reads
            m_reportedText=discreteSource?String():m_startText;
            m_discrete=discreteSource;
            m_reportNext=unmixed;
        }
        begin(part);
        break;
    case EditPhase::Update:
        if(!m_editing)
            begin(part);
        changed(part);
        break;
    case EditPhase::Commit:
        commit();
        m_discrete=false;
        break;
    case EditPhase::Cancel:
        if(!m_editing)
            break;
        if(valueText() != m_startText)
            setValueText(m_startText);
        cancel();
        break;
    }
}

void ValueEditor::changed(Base *part)
{
    if(!m_editing)
        return;

    const String text=valueText();

    if(text == m_reportedText && !m_reportNext)
        return;
    m_reportedText=text;
    m_reportNext=false;
    update(part);
}

void ValueEditor::copyValue() const
{
    if(m_mixed)
        return;
    platform::setClipboardText(valueText());
}

// Disabled or read-only, the editor takes no paste: asked as the key comes
// and again as the text does, which may be later.
static bool takesPaste(Base *owner, Base *part)
{
    ValueEditor *edits=owner->asValueEditor();

    return !owner->isDisabled() && !(part && part->isDisabled()) && !(edits && edits->isReadOnly());
}

void ValueEditor::pasteValue(Base *part)
{
    if(!takesPaste(m_owner, part))
        return;

    const size_t id=m_owner->getControlId();
    const size_t partId=part?part->getControlId():0;

    platform::requestClipboardText([id, partId](const String &text) {
        Base *owner=Base::getControlById(id);
        ValueEditor *edits=owner?owner->asValueEditor():nullptr;

        Base *part=partId?Base::getControlById(partId):nullptr;

        if(!edits || !takesPaste(owner, part))
            return;

        const String before=edits->valueText();

        edits->m_pasting=true;
        const bool parsed=edits->setValueText(text);
        edits->m_pasting=false;

        if(!parsed)
            return;
        // the value set beneath the mixed state shows now
        edits->setMixed(false);
        if(edits->valueText() == before)
            return;

        if(edits->isEditing())
            edits->update(part);
        else
            edits->discrete(part);
    });
}

void ValueEditor::addClipboardAccelerators(Base *on, Base *part)
{
    if(!on)
        on=m_owner;

    event::Caller *copy=new event::Caller();
    event::Caller *paste=new event::Caller();

    copy->addCallback(on, [this](event::Handler &, event::Info) { copyValue(); });
    paste->addCallback(on, [this, part](event::Handler &, event::Info) { pasteValue(part); });
    // a Caller already there (a TextBox's own Ctrl+C and Ctrl+V) is replaced,
    // and ~Base deletes only what the map holds
    for(auto entry : {std::make_pair("Ctrl + C", copy), std::make_pair("Ctrl + V", paste)})
    {
        event::Caller *&slot=on->m_accelerators[Base::acceleratorKey(entry.first)];

        delete slot;
        slot=entry.second;
    }
}

void ValueEditor::fire(EditPhase phase)
{
    event::Info info(m_part?m_part:m_owner);

    info.integer=static_cast<size_t>(phase);
    onEdit.call(m_owner, info);
}

}//namespace controls
}//namespace gweni

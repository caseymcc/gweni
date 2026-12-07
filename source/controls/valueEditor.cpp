/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/valueEditor.h>

#include <gweni/controls/base.h>

namespace gweni
{
namespace controls
{

ValueEditor::ValueEditor(Base *owner, Formatter format, Parser parse):
    m_owner(owner),
    m_format(std::move(format)),
    m_parse(std::move(parse))
{}

String ValueEditor::valueText() const
{
    return m_format?m_format():String();
}

bool ValueEditor::setValueText(const String &text)
{
    return m_parse?m_parse(text):false;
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
    update(part);
    commit();
}

void ValueEditor::fire(EditPhase phase)
{
    event::Info info(m_part?m_part:m_owner);

    info.integer=static_cast<size_t>(phase);
    onEdit.call(m_owner, info);
}

}//namespace controls
}//namespace gweni

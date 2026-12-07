/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_checkbox_h_
#define _gweni_controls_checkbox_h_

#include <gweni/controls/base.h>
#include <gweni/controls/button.h>
#include <gweni/gweni.h>
#include <gweni/skin.h>
#include <gweni/controls/labelClickable.h>
#include <gweni/controls/valueEditor.h>

namespace gweni
{
namespace controls
{
class GWENI_EXPORT CheckBox: public Button
{
public:

    GWENI_CONTROL(CheckBox, Button);

public:
    //void render(skin::Base *skin) override;
    void onPress(event::Info) override;

    //! Checks or unchecks it; a change fires onChecked or onUnChecked and
    //! onCheckChanged unless \p doEvents is false (the value set as the app's
    //! own, a property row's setPropertyValue(v, false)).
    virtual void setChecked(bool checked, bool doEvents=true);
    void toggle() override
    {
        setChecked(!isChecked());
    }

    virtual bool isChecked()
    {
        return m_checked;
    }

    //! Whether the label of the row this box belongs to (CheckBoxWithLabel,
    //! LabeledRadioButton) is hovered. A click on that label toggles the box,
    //! so the skin lights the box for it as for the box itself. Repaints the
    //! box when it changes.
    virtual void setLabelHovered(bool hovered);

    virtual bool isLabelHovered() const
    {
        return m_labelHovered;
    }

    //! Handlers for the label's onHoverEnter/onHoverLeave.
    void onLabelHoverEnter(event::Info);
    void onLabelHoverLeave(event::Info);

    gweni::event::Caller onChecked;
    gweni::event::Caller onUnChecked;
    gweni::event::Caller onCheckChanged;

    //! A click that checks or unchecks it (on the box, on its row's label, a
    //! focused box's Space) is a discrete edit (docs/architecture.md -> "The
    //! edit lifecycle"), after onCheckChanged; its value as text is
    //! ValueEditor::boolText(isChecked()), set back through setChecked().
    //!
    //! Mixed (asValueEditor()->setMixed()) it draws a dash (the CheckMixed
    //! surface) in place of the tick, whatever isChecked() says beneath; a
    //! click checks it and clears mixed, one discrete edit.
    ValueEditor *asValueEditor() override { return &m_edits; }
    bool AccelOnlyFocus() override { return true; }

private:

    ValueEditor m_edits{this, [this]() { return ValueEditor::boolText(isChecked()); }, [this](const String &text) {
        bool checked;

        if(!ValueEditor::parseBool(text, checked))
            return false;
        setChecked(checked);
        return true;
    }};


    // For derived controls
    virtual bool allowUncheck()
    {
        return true;
    }

    void onCheckStatusChanged();

    bool m_checked;
    bool m_labelHovered=false;
};


class GWENI_EXPORT CheckBoxWithLabel: public Base
{
public:
    GWENI_CONTROL_INLINE(CheckBoxWithLabel, Base)
    {
        setSize(200, 19);
        // One compact clickable row (identifier + label); don't let the layout
        // stretch it (which would float the label to the vertical centre).
        setSizeFlags({SizeFlag::Shrink, SizeFlag::Shrink});

        m_checkbox=newChild<CheckBox>();
        m_checkbox->setDock(DockPosition::Left);
        m_checkbox->setMargin(Margin(0, 2, 2, 2));
        m_checkbox->setTabable(false);
        
        m_label=newChild<LabelClickable>();
        m_label->setDock(DockPosition::Center);
        m_label->onPressCaller.add(m_checkbox, &CheckBox::onPress);
        m_label->onHoverEnter.add(m_checkbox, &CheckBox::onLabelHoverEnter);
        m_label->onHoverLeave.add(m_checkbox, &CheckBox::onLabelHoverLeave);
        m_label->setTabable(false);
        setTabable(false);
        // the box's edits are the row's, the box their part
        m_checkbox->asValueEditor()->onEdit.add(this, &CheckBoxWithLabel::onBoxEdit);
        m_edits.setFormatter([this]() { return m_checkbox->asValueEditor()->valueText(); });
        m_edits.setParser([this](const String &text) { return m_checkbox->asValueEditor()->setValueText(text); });
        m_edits.addClipboardAccelerators();
        // the row's mixed state is its box's
        m_edits.setStateHandler([this](ValueEditor::State state) {
            if(state == ValueEditor::State::Mixed && !m_syncingMixed)
                m_checkbox->asValueEditor()->setMixed(m_edits.isMixed());
            // read-only, the box (and so its label's click) takes no toggle
            else if(state == ValueEditor::State::ReadOnly)
                m_checkbox->asValueEditor()->setReadOnly(m_edits.isReadOnly());
            else if(state == ValueEditor::State::Inherited)
                m_checkbox->asValueEditor()->setInherited(m_edits.isInherited());
        });
    }

public:
    //! A container of its CheckBox and its label.
    GWENI_DRAWS_NOTHING

    virtual CheckBox *checkBox()
    {
        return m_checkbox;
    }

    virtual LabelClickable *label()
    {
        return m_label;
    }

    //! Put the text on the left of the checkbox (default: right).
    virtual void setLabelOnLeft(bool left)
    {
        m_checkbox->setDock(left ? DockPosition::Right : DockPosition::Left);
        m_label->setTextAlignment(left ? (Alignment::Right|Alignment::CenterV)
                                       : (Alignment::Left|Alignment::CenterV));
    }

    //! Disables the box and the label with the row, so neither a click on
    //! them nor Space toggles it, and both draw their disabled look.
    void setDisabled(bool active) override
    {
        ParentClass::setDisabled(active);
        m_checkbox->setDisabled(active);
        m_label->setDisabled(active);
    }

    bool onKeySpace(bool down) override
    {
        if(isDisabled())
            return true;

        // as a click on the box: a user's edit
        if(!down)
            m_checkbox->onPress(event::Info(m_checkbox));

        return true;
    }

    //! The box's edits, passed on as the row's with the box as their part.
    ValueEditor *asValueEditor() override { return &m_edits; }
    bool AccelOnlyFocus() override { return true; }

private:

    //! The row's mixed flag from its box's (a click cleared it).
    void syncMixed()
    {
        m_syncingMixed=true;
        m_edits.setMixed(m_checkbox->asValueEditor()->isMixed());
        m_syncingMixed=false;
    }

    void onBoxEdit(event::Info info)
    {
        syncMixed();
        switch(static_cast<EditPhase>(info.integer))
        {
        case EditPhase::Begin:
            m_edits.begin(m_checkbox);
            break;
        case EditPhase::Update:
            m_edits.update(m_checkbox);
            break;
        case EditPhase::Commit:
            m_edits.commit();
            break;
        case EditPhase::Cancel:
            m_edits.cancel();
            break;
        }
    }

    ValueEditor m_edits{this};
    bool m_syncingMixed=false;

    CheckBox *m_checkbox;
    LabelClickable *m_label;
};


}
}
#endif//_gweni_controls_checkbox_h_

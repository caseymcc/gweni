/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_properties_h_
#define _gweni_controls_properties_h_

#include <gweni/controls/base.h>
#include <gweni/controls/label.h>
#include <gweni/controls/property/baseProperty.h>
#include <gweni/controls/property/text.h>
#include <gweni/controls/propertyEditors.h>
#include <gweni/controls/splitterBar.h>
#include <gweni/gweni.h>
#include <gweni/skin.h>


namespace gweni
{
namespace controls
{
class PropertyRow;

//! A container of PropertyRows and the label/value split they share.
//!
//! The split is one for every nesting level: a row finds the outermost
//! Properties above it (getSplitOwner()), its label column ends at that
//! control's split, wherever the row is indented inside it, and its value
//! column starts there, so the values of nested rows line up. A Properties
//! nested inside another (a group's, a tree node's) shares the outer one's
//! split and draws no bar of its own; the outer one's bar is dragged as
//! ever, and every row under it follows (docs/architecture.md -> "The
//! property grid").
class GWENI_EXPORT Properties: public Base
{
public:

    GWENI_CONTROL(Properties, Base);

public:
    GWENI_DRAWS_NOTHING

    void arrange(gweni::skin::Base *skin, Dim dim) override;

    PropertyRow *add(const String &text, const String &value="");
    PropertyRow *add(const String &text, property::Base *prop,
        const String &value="");
    //! A row with \p editor as its value: any control whose asValueEditor()
    //! is not null (a typed editor), reached only through that ValueEditor.
    PropertyRow *add(const String &text, Base *editor);
    //! A row whose editor createPropertyEditor() makes for \p type (the
    //! built-in types and registerPropertyEditor()'s); null, adding nothing,
    //! for a type with no factory.
    PropertyRow *addEditor(const String &text, const String &type,
        const PropertyEditorHints &hints=PropertyEditorHints());
    PropertyRow *find(const String &text);

    //! The Properties whose split this one's rows use: the outermost
    //! Properties above it, or itself.
    Properties *getSplitOwner();

    //! Where the label column ends, in the split owner's coordinates: the
    //! split, clamped to the owner's width once it has one wider than the
    //! bar.
    virtual int getSplitWidth();
    //! The split as set (dragged), not clamped: what a row asks for, which
    //! does not depend on the width an earlier pass gave this control.
    int getRequestedSplitWidth() const { return m_splitWidth; }
    //! Sets the split as a drag of the bar does (on the split owner, whose
    //! split every row under it uses): every row is laid out again.
    void setSplitWidth(int width);

    //! The least width a row asks for its value column, in logical units
    //! (default 100). A row asks for the wider of this and its property's
    //! preferred width with its margins, so this control's preferred width is
    //! one its values can be used at; an app's own setWidth() on a property
    //! does not count. Setting it lays the rows out again.
    void setValueWidth(int width);
    int getValueWidth() const { return m_valueWidth; }

    virtual void clear();

protected:

    virtual void onSplitterMoved(event::Info info);
    //! Every row under this control laid out again (the split or the value
    //! width changed): the rows of nested Properties too.
    void invalidateRows();

    static const int SplitterBarWidth=3;

    controls::SplitterBar *m_splitterBar;

    // The requested split, independent of the bar's clamped position: a layout
    // pass against a not-yet-sized parent must not be able to lose it.
    int m_splitWidth;
    int m_valueWidth;

};


class GWENI_EXPORT PropertyRow: public Base
{
public:

    GWENI_CONTROL(PropertyRow, Base);

public:
    virtual Label *getLabel()
    {
        return m_label;
    }

    //! A legacy string-valued property as the row's editor (setEditor()).
    virtual void            setProperty(property::Base *prop);
    //! The row's property, null when its editor is not a property::Base.
    virtual property::Base *getProperty()
    {
        return m_property;
    }

    //! The row's value control: any control whose asValueEditor() is not
    //! null (a DragNumber, a ColorEdit, an app's own, a property::Base). The
    //! row places it in its value column (Placement::Owner) and reaches it
    //! only through its ValueEditor. A control that is no value editor is
    //! refused (one stderr line, the row keeps its editor).
    void setEditor(Base *editor);
    Base *getEditor() const { return m_editor; }
    //! The editor's ValueEditor; null while the row has no editor.
    ValueEditor *getValueEditor() const;

    //! The Properties whose split this row uses (its nearest Properties'
    //! split owner); null for a row in none.
    Properties *getSplitOwner();

    void calculateSize(gweni::skin::Base *skin, Dim dim) override;
    void arrange(gweni::skin::Base *skin, Dim dim) override;

    void onMouseEnter() override;
    void onMouseLeave() override;
    //! The property (or a control in it) was hovered or focused: the row and
    //! its label take the row's new look, if it changed.
    void onDescendantInteraction(Base *control) override;

    //! The editor has the keyboard focus (a property: its own isEditing()).
    //! The row's Editing look, which wins over Hover.
    virtual bool isEditing();

    //! The mouse is over the row or any control in it: the label, the
    //! property and whatever the property holds (a ColorSelector's button).
    bool isHovered() const override;

    //! Called in the update phase when isEditing() or isHovered() changed:
    //! each repaints the row and its label.
    virtual void onEditingChanged();
    virtual void onHoverChanged();

    event::Caller onChange;

protected:

    void onPropertyValueChanged(event::Info info);
    //! Calls onEditingChanged() and onHoverChanged() for what changed since
    //! the last call, in the update phase, so a move that keeps the row's look
    //! (from its label to its property) repaints nothing.
    void pollInteraction();

    //! Where the label column ends in the row: the split less the row's
    //! offset inside its split owner, so a nested row's value lines up with
    //! the rows above it.
    int labelColumnWidth();

    Label *m_label;
    property::Base *m_property;
    Base *m_editor;

    bool m_lastEditing;
    bool m_lastHover;

};


}
}
#endif//_gweni_controls_properties_h_

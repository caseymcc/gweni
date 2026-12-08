/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/gweni.h>
#include <gweni/skin.h>
#include <gweni/controls/properties.h>
#include <gweni/utility.h>

#include <cstdio>

namespace gweni
{
namespace controls
{

GWENI_CONTROL_CONSTRUCTOR(Properties)
{
    m_splitWidth=80;
    m_valueWidth=100;
    m_splitterBar=newChild<SplitterBar>();
    m_splitterBar->setPos(m_splitWidth, 0);
    m_splitterBar->setCursor(gweni::cursor::SizeWE);
    m_splitterBar->onDragged.add(this, &Properties::onSplitterMoved);
    m_splitterBar->setShouldDrawBackground(false);
    m_splitterBar->setPlacement(Placement::Owner);
}

// The rows are docked Top, so this control's preferred height is theirs. The
// bar runs down the split, its height this control's: it is this control's to
// place (Placement::Owner), at the start of each axis's arrange, once the size
// it is taken from is final.
// A nested Properties shares its owner's split: its own bar is placed with no
// width, so it draws and takes nothing.
void Properties::arrange(gweni::skin::Base *skin, Dim dim)
{
    if(getSplitOwner() != this)
        placeChild(m_splitterBar, 0, 0, 0, 0);
    else if(dim == Dim::X)
        placeChild(m_splitterBar, getSplitWidth(), 0, SplitterBarWidth, m_splitterBar->getHeight());
    else
        placeChild(m_splitterBar, m_splitterBar->getX(), 0, SplitterBarWidth, getHeight());

    ParentClass::arrange(skin, dim);
}

void Properties::onSplitterMoved(event::Info)
{
    m_splitWidth=m_splitterBar->getX();
    invalidateRows();
}

// A row's label width depends on the split, which no row's own invalidation
// follows: every row under this control, nested ones included, is laid out
// again.
void Properties::invalidateRows()
{
    invalidate();
    invalidateChildren();

    std::vector<Base *> pending(getChildren().begin(), getChildren().end());

    while(!pending.empty())
    {
        Base *control=pending.back();

        pending.pop_back();
        if(gweni_cast<PropertyRow>(control) || gweni_cast<Properties>(control))
            control->invalidate();
        for(Base *child : control->getChildren())
            pending.push_back(child);
    }
}

Properties *Properties::getSplitOwner()
{
    Properties *owner=this;

    for(Base *control=getParent(); control; control=control->getParent())
    {
        if(Properties *properties=gweni_cast<Properties>(control))
            owner=properties;
    }
    return owner;
}

void Properties::setSplitWidth(int width)
{
    Properties *owner=getSplitOwner();

    if(owner != this)
        return owner->setSplitWidth(width);

    width=std::max(0, width);
    if(width == m_splitWidth)
        return;

    m_splitWidth=width;
    m_splitterBar->setPos(width, m_splitterBar->getY());
    invalidateRows();
}

void Properties::setValueWidth(int width)
{
    width=std::max(0, width);

    if(width == m_valueWidth)
        return;

    m_valueWidth=width;
    invalidateRows();
}

int Properties::getSplitWidth()
{
    Properties *owner=getSplitOwner();

    if(owner != this)
        return owner->getSplitWidth();

    if(getWidth() > SplitterBarWidth)
        return std::max(0, std::min(m_splitWidth, getWidth()-SplitterBarWidth));

    return m_splitWidth;
}

PropertyRow *Properties::add(const String &text, const String &value)
{
    property::Text *textProperty=newChild<property::Text>();

    return add(text, textProperty, value);
}

PropertyRow *Properties::add(const String &text, property::Base *prop, const String &value)
{
    PropertyRow *row=newChild<PropertyRow>();
    row->setDock(DockPosition::Top);
    row->getLabel()->setText(text);
    row->setProperty(prop);
    prop->setPropertyValue(value, true);
    m_splitterBar->bringToFront();
    getSplitOwner()->onRowAdded(row);
    return row;
}

PropertyRow *Properties::add(const String &text, Base *editor)
{
    PropertyRow *row=newChild<PropertyRow>();
    row->setDock(DockPosition::Top);
    row->getLabel()->setText(text);
    row->setEditor(editor);
    m_splitterBar->bringToFront();
    getSplitOwner()->onRowAdded(row);
    return row;
}

PropertyRow *Properties::addEditor(const String &text, const String &type, const PropertyEditorHints &hints)
{
    Base *editor=createPropertyEditor(this, type, hints);

    if(!editor)
        return nullptr;

    // the type first: onRowAdded() sees it
    PropertyRow *row=newChild<PropertyRow>();
    row->setDock(DockPosition::Top);
    row->getLabel()->setText(text);
    row->setType(type);
    row->setEditor(editor);
    m_splitterBar->bringToFront();
    getSplitOwner()->onRowAdded(row);
    return row;
}

PropertyRow *Properties::find(const String &text)
{
    for(auto &&control : getChildren())
    {
        PropertyRow *row=gweni_cast<PropertyRow>(control);

        if(!row)
            continue;

        if(row->getLabel()->getText() == text)
            return row;
    }

    return nullptr;
}

void Properties::clear()
{
    Base::List ChildListCopy=getChildren();

    for(auto &&child : ChildListCopy)
    {
        PropertyRow *row=gweni_cast<PropertyRow>(child);

        if(!row)
            continue;

        row->delayedDelete();
    }
}

class PropertyRowLabel: public Label
{
    GWENI_CONTROL_INLINE(PropertyRowLabel, Label)
    {
        m_propertyRow=nullptr;
    }

public:
    void updateColors() override
    {
        if(isDisabled())
            return setTextColor(getSkin()->Colors.Button.Disabled);

        if(m_propertyRow && m_propertyRow->isEditing())
            return setTextColor(getSkin()->Colors.Properties.Label_Selected);

        if(m_propertyRow && m_propertyRow->isHovered())
            return setTextColor(getSkin()->Colors.Properties.Label_Hover);

        setTextColor(getSkin()->Colors.Properties.Label_Normal);
    }

    void SetPropertyRow(PropertyRow *p)
    {
        m_propertyRow=p;
    }

protected:

    PropertyRow *m_propertyRow;
};


GWENI_CONTROL_CONSTRUCTOR(PropertyRow)
{
    m_property=nullptr;
    m_editor=nullptr;
    // pollInteraction() compares against these
    m_lastEditing=false;
    m_lastHover=false;
    // The row places its label and its property itself (Placement::Owner):
    // the label is as wide as the split, which the Properties gives it, not
    // its own request.
    PropertyRowLabel *label=newChild<PropertyRowLabel>();
    label->SetPropertyRow(this);
    label->setPlacement(Placement::Owner);
    label->setMargin(Margin(2, 0, 0, 0));
    m_label=label;
}

// The row's look follows its own hover and its property's hover and focus,
// polled when one of them changes: the render phase calls only the hooks of a
// control that changed itself, never a clean row's for a change below it.
void PropertyRow::pollInteraction()
{
    const bool editing=isEditing();
    const bool hovered=isHovered();

    if(editing != m_lastEditing)
    {
        m_lastEditing=editing;
        onEditingChanged();
    }

    if(hovered != m_lastHover)
    {
        m_lastHover=hovered;
        onHoverChanged();
    }
}

bool PropertyRow::isEditing()
{
    if(m_property)
        return m_property->isEditing();

    for(const Base *control=KeyboardFocus; control && m_editor; control=control->getParent())
    {
        if(control == m_editor)
            return true;
    }
    return false;
}

bool PropertyRow::isHovered() const
{
    for(const Base *control=HoveredControl; control; control=control->getParent())
    {
        if(control == this)
            return true;
    }

    return false;
}

// The row itself is hovered over its label (which takes no mouse input) and
// its padding. Base's enter and leave repaint unconditionally; the row
// repaints only if its look changed, so the mouse moving between the label
// and the property marks nothing.
void PropertyRow::onMouseEnter()
{
    onHoverEnter.call(this);
    notifyAncestorsOfInteraction();
    pollInteraction();
}

void PropertyRow::onMouseLeave()
{
    onHoverLeave.call(this);
    notifyAncestorsOfInteraction();
    pollInteraction();
}

void PropertyRow::onDescendantInteraction(Base *control)
{
    ParentClass::onDescendantInteraction(control);
    pollInteraction();
}

// The label column is the split and the property the rest of the row. The
// width asked for is the split as set, not as clamped to the Properties'
// current width, which an earlier pass gave it: the label's margins, the split
// and the value column, the wider of the Properties' value width and the
// property's preferred width with its margins. Neither depends on an earlier
// pass either: the property is Elastic in X, so its preferred width is its
// content's, never its bounds or a request. The height is the taller of the
// two. Both are still measured, for their own subtrees.
void PropertyRow::calculateSize(gweni::skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    const Margin &labelMargin=m_label->getMargin();

    if(dim == Dim::X)
    {
        Properties *owner=getSplitOwner();
        int width=m_padding.left+m_padding.right+labelMargin.left+labelMargin.right
            +(owner?owner->getRequestedSplitWidth():m_label->getPreferredSize().width);

        int valueWidth=owner?owner->getValueWidth():0;

        if(m_editor)
            valueWidth=std::max(valueWidth, m_editor->getPreferredSize().width
                +m_editor->getMargin().left+m_editor->getMargin().right);

        width+=valueWidth;

        m_preferredSize.width=preferredFromContent(width, Dim::X);
    }
    else
    {
        int height=m_label->getPreferredSize().height+labelMargin.top+labelMargin.bottom;

        if(m_editor)
            height=std::max(height, m_editor->getPreferredSize().height
                +m_editor->getMargin().top+m_editor->getMargin().bottom);

        m_preferredSize.height=preferredFromContent(height+m_padding.top+m_padding.bottom, Dim::Y);
    }
}

// The label from the left padding to the split, clamped to the Properties'
// width, which is final in the X arrange; the property from there to the
// right padding. Both fill the row's height inside its padding.
void PropertyRow::arrange(gweni::skin::Base *skin, Dim dim)
{
    const Margin &labelMargin=m_label->getMargin();

    if(dim == Dim::X)
    {
        const int labelX=m_padding.left+labelMargin.left;
        const int labelWidth=labelColumnWidth();

        placeChild(m_label, labelX, m_label->getY(), labelWidth, m_label->getHeight());

        if(m_editor)
        {
            const Margin &margin=m_editor->getMargin();
            const int x=labelX+labelWidth+labelMargin.right+margin.left;

            placeChild(m_editor, x, m_editor->getY(),
                std::max(0, getWidth()-m_padding.right-margin.right-x), m_editor->getHeight());
        }
    }
    else
    {
        const int innerHeight=getHeight()-m_padding.top-m_padding.bottom;

        placeChild(m_label, m_label->getX(), m_padding.top+labelMargin.top, m_label->getWidth(),
            std::max(0, innerHeight-labelMargin.top-labelMargin.bottom));

        if(m_editor)
        {
            const Margin &margin=m_editor->getMargin();

            placeChild(m_editor, m_editor->getX(), m_padding.top+margin.top, m_editor->getWidth(),
                std::max(0, innerHeight-margin.top-margin.bottom));
        }
    }

    ParentClass::arrange(skin, dim);
}

// The split owner's split is in its own coordinates; the label column ends
// there, so a row indented inside it (a nested group's) has a label column
// short by its offset. The offset is read in the X arrange, where every
// ancestor up to the owner has been placed in this pass.
int PropertyRow::labelColumnWidth()
{
    Properties *owner=getSplitOwner();

    if(!owner)
        return m_label->getPreferredSize().width;

    int offset=0;

    for(Base *control=this; control && (control != owner); control=control->getParent())
        offset+=control->getX();
    return std::max(0, owner->getSplitWidth()-offset);
}

Properties *PropertyRow::getSplitOwner()
{
    for(Base *control=getParent(); control; control=control->getParent())
    {
        if(Properties *properties=gweni_cast<Properties>(control))
            return properties->getSplitOwner();
    }
    return nullptr;
}

ValueEditor *PropertyRow::getValueEditor() const
{
    return m_editor?m_editor->asValueEditor():nullptr;
}

void PropertyRow::setEditor(Base *editor)
{
    if(!editor || (editor == m_editor))
        return;

    if(!editor->asValueEditor())
    {
        std::fprintf(stderr, "gweni: PropertyRow::setEditor: %s is no value editor\n",
            editor->getTypeName());
        return;
    }

    if(m_editor && m_editor->asValueEditor())
        m_editor->asValueEditor()->onEdit.removeHandler(this);

    m_editor=editor;
    m_editor->setPlacement(Placement::Owner);
    m_editor->setParent(this);
    m_editor->asValueEditor()->onEdit.add(this, &PropertyRow::onEditorEdit);
    // the new editor takes the row's disabled state
    m_appliedDisabled=false;
    if(isDisabled() || m_disabledByGroup)
    {
        m_appliedDisabled=true;
        m_editor->setDisabled(true);
    }
    invalidate();
}

void PropertyRow::onEditorEdit(event::Info info)
{
    event::Info edit(this);

    edit.integer=info.integer;
    edit.string=getValueText();
    onEdit.call(this, edit);
}

String PropertyRow::getValueText() const
{
    ValueEditor *edits=getValueEditor();

    return edits?edits->valueText():String();
}

bool PropertyRow::setValueText(const String &text)
{
    ValueEditor *edits=getValueEditor();

    return edits && edits->setValueText(text);
}

void PropertyRow::setDisabled(bool disabled)
{
    ParentClass::setDisabled(disabled);
    applyDisabled();
}

void PropertyRow::setDisabledByGroup(bool disabled)
{
    if(disabled == m_disabledByGroup)
        return;

    m_disabledByGroup=disabled;
    applyDisabled();
}

// Only a change of the effective state reaches the label and the editor, so
// an app's own setDisabled() on the editor stands while the row's does not
// change.
void PropertyRow::applyDisabled()
{
    const bool disabled=isDisabled() || m_disabledByGroup;

    if(disabled == m_appliedDisabled)
        return;

    m_appliedDisabled=disabled;
    m_label->setDisabled(disabled);
    if(m_editor)
        m_editor->setDisabled(disabled);
}

void PropertyRow::setProperty(property::Base *prop)
{
    m_property=prop;
    setEditor(prop);
    // Its preferred width is its content's, which the row counts in its value
    // column; the row places it (Placement::Owner) at the rest of its width.
    m_property->setSizeFlags({SizeFlag::Elastic, SizeFlag::Elastic});
    m_property->onChange.add(this, &ThisClass::onPropertyValueChanged);
}

void PropertyRow::onPropertyValueChanged(event::Info info)
{
    event::Info sinfo(info);
    sinfo.string=getProperty()->getPropertyValue();
    onChange.call(this, sinfo);
}

void PropertyRow::onEditingChanged()
{
    redraw();
    m_label->redraw();
}

void PropertyRow::onHoverChanged()
{
    redraw();
    m_label->redraw();
}

}//namespace controls
}//namespace gweni

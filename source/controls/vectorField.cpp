/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#include <gweni/controls/vectorField.h>
#include <gweni/controls/dragNumber.h>
#include <gweni/controls/menu.h>
#include <gweni/skin.h>

#include <algorithm>

namespace gweni
{
namespace controls
{
namespace internal
{

GWENI_CONTROL_CONSTRUCTOR(VectorFieldTag)
{
    setDefaultTextAlignment(Alignment::Center);
    setText(VectorField::axisName(0));
    updateColors();
}

void VectorFieldTag::setAxis(int axis)
{
    axis=std::min(std::max(axis, 0), VectorField::MaxComponents-1);
    if(axis == m_axis)
        return;

    m_axis=axis;
    setText(VectorField::axisName(axis));
    // the renderer picks the axis's surface
    addStateChange(StateChange_Background);
}

void VectorFieldTag::updateColors()
{
    setTextColor(isDisabled()?getSkin()->Colors.Button.Disabled:getSkin()->Colors.AxisTagText);
}

GWENI_CONTROL_CONSTRUCTOR(VectorFieldLinkToggle)
{
    setIsToggle(true);
    setTabable(false);
    setKeyboardInputEnabled(false);
    setToolTipText("Link components");
}

void VectorFieldLinkToggle::setLinkedQuietly(bool linked)
{
    m_toggleEventsSuppressed=true;
    setToggleState(linked);
    m_toggleEventsSuppressed=false;
}

}//namespace internal


GWENI_CONTROL_CONSTRUCTOR(VectorField)
{
    setSize(300, 20);
    setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    setComponentCount(3);

    m_edits.setFormatter([this]() {
        String text;

        for(int i=0; i < m_count; ++i)
        {
            if(i)
                text+=", ";
            // a mixed component's is empty
            text+=m_fields[i]->asValueEditor()->valueText();
        }
        return text;
    });
    // the whole row mixed is every component mixed; a component's own is
    // setComponentMixed()'s
    m_edits.setStateHandler([this](ValueEditor::State state) {
        // read-only and inherited reach every component
        if(state != ValueEditor::State::Mixed)
        {
            for(int i=0; i < m_count; ++i)
            {
                if(state == ValueEditor::State::ReadOnly)
                    m_fields[i]->asValueEditor()->setReadOnly(m_edits.isReadOnly());
                else
                    m_fields[i]->asValueEditor()->setInherited(m_edits.isInherited());
            }
            // read-only, the link stays as it is
            if(m_linkToggle)
                m_linkToggle->setDisabled(isDisabled() || m_edits.isReadOnly());
            return;
        }
        if(state != ValueEditor::State::Mixed || m_syncingMixed)
            return;
        for(int i=0; i < m_count; ++i)
            m_fields[i]->asValueEditor()->setMixed(m_edits.isMixed());
    });
    m_edits.setParser([this](const String &text) {
        std::array<double, 4> values={0.0, 0.0, 0.0, 0.0};
        size_t start=0;

        for(int i=0; i < m_count; ++i)
        {
            const size_t comma=text.find(',', start);
            const bool last=(i == m_count-1);

            // as many numbers as components, no more
            if(last != (comma == String::npos))
                return false;
            if(!DragNumber::parseNumber(text.substr(start, last?String::npos:comma-start), values[i]))
                return false;
            start=comma+1;
        }
        setValues(values);
        // a paste's values show in every component
        if(m_edits.isPasting())
        {
            for(int i=0; i < m_count; ++i)
                m_fields[i]->asValueEditor()->setMixed(false);
            syncMixed();
        }
        return true;
    });
}

void VectorField::componentSpan(int width, int count, int index, int &x, int &w)
{
    count=std::min(std::max(count, MinComponents), MaxComponents);

    const int available=std::max(0, width-Gap*(count-1));
    const int each=available/count;

    x=index*(each+Gap);
    w=(index == count-1)?available-each*(count-1):each;
}

std::array<double, 4> VectorField::linkedValues(const std::array<double, 4> &start, int count,
    int edited, double value)
{
    std::array<double, 4> values=start;

    count=std::min(std::max(count, 0), MaxComponents);
    if(edited < 0 || edited >= count)
        return values;

    const double from=start[edited];

    for(int i=0; i < count; ++i)
    {
        if(i == edited)
            values[i]=value;
        else if(from != 0.0)
            values[i]=start[i]*(value/from);
        // from 0 every other component takes the value, unless it is back
        // at 0 too
        else if(value != 0.0)
            values[i]=value;
    }
    return values;
}

const char *VectorField::axisName(int axis)
{
    static const char *const names[MaxComponents]={"X", "Y", "Z", "W"};

    return names[std::min(std::max(axis, 0), MaxComponents-1)];
}

// A component is its tag (when the row has tags) and its field, in that order,
// so the fields are numbered, and tabbed through, in component order.
void VectorField::addComponent()
{
    const int index=m_count;

    if(m_tags)
    {
        internal::VectorFieldTag *tag=newChild<internal::VectorFieldTag>();

        tag->setPlacement(Placement::Owner);
        tag->setAxis(index);
        tag->setDisabled(isDisabled());
        m_tagControls[index]=tag;
    }

    DragNumber *field=newChild<DragNumber>();

    field->setPlacement(Placement::Owner);
    field->setInteger(m_integer);
    field->setSpeed(m_speed);
    if(!m_format.empty())
        field->setFormat(m_format);
    if(m_hasRange)
        field->setRange(m_min, m_max);
    field->setDisabled(isDisabled());
    field->asValueEditor()->setMixed(m_edits.isMixed());
    field->asValueEditor()->setReadOnly(m_edits.isReadOnly());
    field->asValueEditor()->setInherited(m_edits.isInherited());
    field->onValueChanged.add(this, &VectorField::onFieldChanged);
    field->asValueEditor()->onEdit.add(this, &VectorField::onFieldEdit);
    m_fields[index]=field;
    ++m_count;
}

void VectorField::removeComponent()
{
    --m_count;
    // an edit of the component going keeps what it reached
    if(m_edits.editPart() == m_fields[m_count])
        m_edits.commit();
    delete m_fields[m_count];
    delete m_tagControls[m_count];
    m_fields[m_count]=nullptr;
    m_tagControls[m_count]=nullptr;
}

void VectorField::setComponentCount(int count)
{
    count=std::min(std::max(count, MinComponents), MaxComponents);
    if(count == m_count)
        return;

    while(m_count < count)
        addComponent();
    while(m_count > count)
        removeComponent();
    syncMixed();
    seeValues();
    invalidate();
}

void VectorField::setComponentMixed(int index, bool mixed)
{
    DragNumber *field=getField(index);

    if(!field)
        return;
    field->asValueEditor()->setMixed(mixed);
    syncMixed();
}

bool VectorField::isComponentMixed(int index) const
{
    const DragNumber *field=getField(index);

    return field && const_cast<DragNumber *>(field)->asValueEditor()->isMixed();
}

void VectorField::syncMixed()
{
    bool all=(m_count > 0);
    bool any=false;

    for(int i=0; i < m_count; ++i)
    {
        const bool mixed=m_fields[i]->asValueEditor()->isMixed();

        all=all && mixed;
        any=any || mixed;
    }

    m_syncingMixed=true;
    m_edits.setMixed(all);
    m_syncingMixed=false;
    // some components alone: the row's setMixed(false) still clears them
    m_edits.setPartlyMixed(any && !all);
}

void VectorField::setValue(int index, double value, bool doEvents)
{
    if(DragNumber *field=getField(index))
        field->setNumber(value, doEvents);
    // a set with no events is not seen by onFieldChanged()
    seeValues();
}

double VectorField::getValue(int index) const
{
    const DragNumber *field=getField(index);

    return field?field->getNumber():0.0;
}

void VectorField::setValues(const std::array<double, 4> &values, bool doEvents)
{
    for(int i=0; i < m_count; ++i)
        m_fields[i]->setNumber(values[i], doEvents);
    seeValues();
}

std::array<double, 4> VectorField::getValues() const
{
    std::array<double, 4> values={0.0, 0.0, 0.0, 0.0};

    for(int i=0; i < m_count; ++i)
        values[i]=m_fields[i]->getNumber();
    return values;
}

void VectorField::setRange(double min, double max)
{
    if(min > max)
        std::swap(min, max);

    m_hasRange=true;
    m_min=min;
    m_max=max;
    for(int i=0; i < m_count; ++i)
        m_fields[i]->setRange(min, max);
}

void VectorField::setRange(int index, double min, double max)
{
    if(DragNumber *field=getField(index))
        field->setRange(min, max);
}

void VectorField::clearRange()
{
    m_hasRange=false;
    for(int i=0; i < m_count; ++i)
        m_fields[i]->clearRange();
}

void VectorField::setSpeed(double unitsPerUnit)
{
    m_speed=unitsPerUnit > 0.0?unitsPerUnit:0.0;
    for(int i=0; i < m_count; ++i)
        m_fields[i]->setSpeed(m_speed);
}

bool VectorField::setFormat(const String &format)
{
    // the first field refuses it with its one line, or takes it like the rest
    if(!m_fields[0]->setFormat(format))
        return false;

    m_format=format;
    for(int i=1; i < m_count; ++i)
        m_fields[i]->setFormat(format);
    return true;
}

void VectorField::setInteger(bool integer)
{
    m_integer=integer;
    for(int i=0; i < m_count; ++i)
        m_fields[i]->setInteger(integer);
}

// The tags go before their fields: the fields are taken out and put back after
// them, so the child order (and the tab order) stays tag, field, tag, field.
void VectorField::setAxisTags(bool tags)
{
    if(tags == m_tags)
        return;

    m_tags=tags;
    for(int i=0; i < m_count; ++i)
    {
        if(!tags)
        {
            delete m_tagControls[i];
            m_tagControls[i]=nullptr;
            continue;
        }

        internal::VectorFieldTag *tag=newChild<internal::VectorFieldTag>();

        tag->setPlacement(Placement::Owner);
        tag->setAxis(i);
        tag->setDisabled(isDisabled());
        m_tagControls[i]=tag;
        // after the tag: moved to the end, the fields keep their order
        m_fields[i]->bringToFront();
    }
    invalidate();
}

DragNumber *VectorField::getField(int index) const
{
    if(index < 0 || index >= m_count)
        return nullptr;
    return m_fields[index];
}

internal::VectorFieldTag *VectorField::getTag(int index) const
{
    if(index < 0 || index >= m_count)
        return nullptr;
    return m_tagControls[index];
}

void VectorField::setDisabled(bool active)
{
    if(active == isDisabled())
        return;

    ParentClass::setDisabled(active);
    for(int i=0; i < m_count; ++i)
    {
        m_fields[i]->setDisabled(active);
        if(m_tagControls[i])
            m_tagControls[i]->setDisabled(active);
    }
    if(m_linkToggle)
        m_linkToggle->setDisabled(active || m_edits.isReadOnly());
}

void VectorField::setLinked(bool linked)
{
    if(linked == m_linked)
        return;

    m_linked=linked;
    if(m_linkToggle)
        m_linkToggle->setLinkedQuietly(linked);
}

void VectorField::setShowLinkToggle(bool show)
{
    if(show == (m_linkToggle != nullptr))
        return;

    if(!show)
    {
        delete m_linkToggle;
        m_linkToggle=nullptr;
        invalidate();
        return;
    }

    m_linkToggle=newChild<internal::VectorFieldLinkToggle>();
    m_linkToggle->setPlacement(Placement::Owner);
    m_linkToggle->setLinkedQuietly(m_linked);
    m_linkToggle->setDisabled(isDisabled() || m_edits.isReadOnly());
    m_linkToggle->onToggleCaller.add(this, &VectorField::onLinkToggled);
    // before the components: numbered first, as it is placed
    m_linkToggle->sendToBack();
    invalidate();
}

void VectorField::onLinkToggled(event::Info)
{
    m_linked=m_linkToggle->getToggleState();

    event::Info info(this);

    info.integer=m_linked?1:0;
    onLinkedChanged.call(this, info);
}

void VectorField::setDefault(const std::array<double, 4> &values)
{
    m_hasDefault=true;
    m_default=values;
}

void VectorField::clearDefault()
{
    if(!m_hasDefault)
        return;

    m_hasDefault=false;
    // a menu made for the resets goes with them
    if(ownsContextMenu())
        setContextMenu(nullptr);
}

bool VectorField::isAtDefault(int index) const
{
    const DragNumber *field=getField(index);

    if(!m_hasDefault || !field || isComponentMixed(index))
        return false;
    return field->getNumber() == field->constrainedNumber(m_default[index]);
}

bool VectorField::applyDefault(int index)
{
    DragNumber *field=getField(index);

    if(!field || isAtDefault(index))
        return false;

    field->asValueEditor()->setMixed(false);
    field->setNumber(m_default[index]);
    return true;
}

bool VectorField::resetComponent(int index)
{
    if(!m_hasDefault || m_edits.isReadOnly() || !applyDefault(index))
        return false;

    syncMixed();
    m_edits.discrete(m_fields[index]);
    seeValues();
    return true;
}

bool VectorField::resetAll()
{
    if(!m_hasDefault || m_edits.isReadOnly())
        return false;

    bool changed=false;

    for(int i=0; i < m_count; ++i)
        changed=applyDefault(i) || changed;
    if(!changed)
        return false;

    syncMixed();
    m_edits.discrete();
    seeValues();
    return true;
}

int VectorField::componentAt(const Point &local) const
{
    const Padding &padding=getPadding();
    const int left=padding.left+linkRoom();
    const int width=getWidth()-padding.right-left;
    int nearest=0;
    int nearestDistance=-1;

    for(int i=0; i < m_count; ++i)
    {
        int x, w;

        componentSpan(width, m_count, i, x, w);
        x+=left;

        const int distance=(local.x < x)?x-local.x:((local.x >= x+w)?local.x-(x+w)+1:0);

        if(nearestDistance < 0 || distance < nearestDistance)
        {
            nearest=i;
            nearestDistance=distance;
        }
    }
    return nearest;
}

void VectorField::contextMenuOpening(const Point &at)
{
    if(!m_hasDefault)
        return;

    Menu *menu=ownsContextMenu()?getContextMenu():createContextMenu();

    if(!menu)
        return;

    m_menuComponent=componentAt(canvasPosToLocal(at));
    menu->clearItems();

    const bool editable=!m_edits.isReadOnly();
    bool allAtDefault=true;

    for(int i=0; i < m_count; ++i)
        allAtDefault=allAtDefault && isAtDefault(i);

    MenuItem *reset=menu->addItem(String("Reset ")+axisName(m_menuComponent));

    reset->setDisabled(!editable || isAtDefault(m_menuComponent));
    reset->onMenuItemSelected.add(this, &VectorField::onMenuReset);

    MenuItem *all=menu->addItem("Reset all");

    all->setDisabled(!editable || allAtDefault);
    all->onMenuItemSelected.add(this, &VectorField::onMenuResetAll);
}

void VectorField::onMenuReset(event::Info)
{
    resetComponent(m_menuComponent);
}

void VectorField::onMenuResetAll(event::Info)
{
    resetAll();
}

void VectorField::seeValues()
{
    m_seen=getValues();
    // a change seen before is no edit's start any more
    m_changedIndex=-1;
}

void VectorField::onFieldChanged(event::Info info)
{
    for(int i=0; i < m_count; ++i)
    {
        if(m_fields[i] != info.controlCaller)
            continue;

        // what a discrete edit's Begin, coming after its change, began from
        m_changedIndex=i;
        m_changedFrom=m_seen[i];
        m_seen[i]=m_fields[i]->getNumber();

        event::Info changed(m_fields[i]);

        changed.integer=static_cast<size_t>(i);
        onChanged.call(this, changed);
        return;
    }
}

void VectorField::onFieldEdit(event::Info info)
{
    Base *field=info.controlCaller;
    int index=-1;

    for(int i=0; i < m_count; ++i)
    {
        if(m_fields[i] == field)
            index=i;
    }

    switch(static_cast<EditPhase>(info.integer))
    {
    case EditPhase::Begin:
        m_linkStart=getValues();
        // a discrete edit (a key step) has changed the value already
        if((index >= 0) && m_fields[index]->asValueEditor()->inDiscrete() && (m_changedIndex == index))
            m_linkStart[index]=m_changedFrom;
        // only a change of this edit's own: one that changed nothing (a step at
        // a limit unmixing, a paste of the value beneath) links from its values
        m_changedIndex=-1;
        m_edits.begin(field);
        break;
    case EditPhase::Update:
        // the edit may have given a mixed component its value
        syncMixed();
        if(m_linked && !m_linking && (index >= 0))
        {
            const std::array<double, 4> values=linkedValues(m_linkStart, m_count, index,
                m_fields[index]->getNumber());

            m_linking=true;
            for(int i=0; i < m_count; ++i)
            {
                if((i != index) && !isComponentMixed(i))
                    m_fields[i]->setNumber(values[i]);
            }
            m_linking=false;
        }
        m_edits.update(field);
        break;
    case EditPhase::Commit:
        syncMixed();
        m_edits.commit();
        seeValues();
        break;
    case EditPhase::Cancel:
        // the edited component is back: the ones it set go back too
        if(m_linked && (index >= 0))
        {
            m_linking=true;
            for(int i=0; i < m_count; ++i)
            {
                if((i != index) && !isComponentMixed(i))
                    m_fields[i]->setNumber(m_linkStart[i]);
            }
            m_linking=false;
        }
        // a cancelled drag puts the component's mixed state back
        syncMixed();
        m_edits.cancel();
        seeValues();
        break;
    }
}

void VectorField::calculateSize(skin::Base *skin, Dim dim)
{
    ParentClass::calculateSize(skin, dim);

    if(dim != Dim::X)
        return;

    const int perComponent=MinFieldWidth+(m_tags?TagWidth:0);
    const Padding &padding=getPadding();

    m_preferredSize.width=preferredFromContent(linkRoom()+m_count*perComponent+Gap*(m_count-1)
        +padding.left+padding.right, Dim::X);
}

void VectorField::layout(skin::Base *skin)
{
    ParentClass::layout(skin);

    const Padding &padding=getPadding();
    const int left=padding.left+linkRoom();
    const int width=getWidth()-padding.right-left;
    const int height=std::max(0, getHeight()-padding.top-padding.bottom);

    if(m_linkToggle)
        placeChild(m_linkToggle, padding.left, padding.top, LinkWidth, height);

    for(int i=0; i < m_count; ++i)
    {
        int x, w;

        componentSpan(width, m_count, i, x, w);
        x+=left;

        int tagWidth=0;

        if(m_tagControls[i])
        {
            tagWidth=std::min(TagWidth, w);
            placeChild(m_tagControls[i], x, padding.top, tagWidth, height);
        }
        placeChild(m_fields[i], x+tagWidth, padding.top, w-tagWidth, height);
    }
}

}//namespace controls
}//namespace gweni

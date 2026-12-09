/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_vectorfield_h_
#define _gweni_controls_vectorfield_h_

#include <gweni/controls/base.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/label.h>
#include <gweni/controls/button.h>

#include <array>

namespace gweni
{
namespace controls
{

class DragNumber;

namespace internal
{

//! A VectorField component's axis tag: its letter (X, Y, Z or W) centred on a
//! block of the axis's colour, the textured skin's VectorTagX..VectorTagW
//! surfaces, in the skin's AxisTagText colour. It takes no input: a press on
//! it goes to the row behind.
class GWENI_EXPORT VectorFieldTag: public Label
{
public:

    GWENI_CONTROL(VectorFieldTag, Label);

public:

    //! 0..3, X to W: the letter and, in the skin, the colour.
    void setAxis(int axis);
    int getAxis() const { return m_axis; }

    void updateColors() override;

private:

    int m_axis=0;
};

//! A VectorField's link toggle (VectorField::setShowLinkToggle()): a toggle
//! Button before the fields, on while the components are linked, drawn as two
//! chain links (joined while on, apart while off). Its click is the user's
//! VectorField::setLinked(); it takes no keyboard input and no Tab.
class GWENI_EXPORT VectorFieldLinkToggle: public Button
{
public:

    GWENI_CONTROL(VectorFieldLinkToggle, Button);

public:

    //! The state without the toggle callers (the row's setLinked()).
    void setLinkedQuietly(bool linked);
};

}//namespace internal

//! A row of 2 to 4 DragNumbers editing a vector (imgui's DragFloat2/3/4,
//! DragInt2/3/4), one per component, sharing a range, a speed, a format and
//! integer rounding (setRange(), setSpeed(), setFormat(), setInteger(), kept
//! for components added later; getField() reaches one component's
//! DragNumber, setRange(i, ...) one component's range).
//!
//! The components split the row's width in whole units with Gap units between
//! them: each is (width-Gap*(count-1))/count wide, the last one taking the
//! remainder, so the others keep their width when the row grows by less than
//! a unit per component (componentSpan()). With setAxisTags(true) each
//! component begins with a TagWidth-unit tag, an internal::VectorFieldTag
//! labelled X, Y, Z or W, its DragNumber taking the rest. The fields and tags
//! are owner-placed (layout()): the row is the height it was asked for, and
//! its content width MinFieldWidth (and a tag) per component and the gaps
//! (calculateSize()). By default it is Fixed at 300x20.
//!
//! onChanged fires once per real change of a component, from a drag, a typed
//! edit, a key step or setValue(): info.integer is the component's index and
//! info.control its DragNumber (event::Packet is the handler's own, set when
//! it was added, so the index travels in event::Info). A change marks only
//! that component's field. The fields are tabable in order and nothing else
//! in the row is, so Tab and Shift+Tab step from component to component.
//!
//! The user's edits are reported once, on the row (asValueEditor()'s onEdit,
//! docs/architecture.md -> "The edit lifecycle"): each component's own
//! lifecycle (a drag, a key step, typed entry) passed on with that
//! component's DragNumber in info.control. Its value as text is the
//! components' ValueEditor::numberText()s (empty for a mixed one) joined by
//! ", ", parsed back (as many numbers as components) through setValues().
//!
//! Linked (setLinked(true), or the user's click on the link toggle that
//! setShowLinkToggle(true) puts before the fields), a user's edit of one
//! component (a drag, a key step, typed entry) sets the others from the
//! values its Begin found, by linkedValues(): in proportion, a zero component
//! staying 0, and every other component taking the edited one's value when
//! it began at 0. The others are set through their fields (clamped and
//! rounded as ever, onChanged firing for each), inside the edited component's
//! lifecycle, so the row reports one edit; a cancelled edit puts them back.
//! The app's sets (setValue(), setValues()) link nothing, and mixed
//! components are left as they are.
//!
//! With a default (setDefault()), a right press on the row opens its context
//! menu: "Reset X" (the component under the press, by its axis name) and
//! "Reset all", each a discrete user edit (onEdit's Begin, Update and Commit
//! at once, the component's field, or the row for Reset all, in
//! info.control) giving the components their defaults, linking nothing; an
//! item is disabled while what it resets is at its default, and both while
//! the row is read-only.
class GWENI_EXPORT VectorField: public Base
{
public:

    GWENI_CONTROL(VectorField, Base);

public:

    //! A container of its fields and tags.
    GWENI_DRAWS_NOTHING

    static constexpr int MinComponents=2;
    static constexpr int MaxComponents=4;
    //! Units between two components.
    static constexpr int Gap=4;
    //! An axis tag's width.
    static constexpr int TagWidth=14;
    //! The narrowest a field is in the row's preferred width.
    static constexpr int MinFieldWidth=48;
    //! The link toggle's width.
    static constexpr int LinkWidth=16;

    //! Where component \p index lies in a row \p width units wide holding
    //! \p count components: x from the row's left edge, and its width (the
    //! tag's and the field's together). A width too small for the gaps gives
    //! the components no width.
    static void componentSpan(int width, int count, int index, int &x, int &w);

    //! The letter of axis \p axis: "X", "Y", "Z" or "W".
    static const char *axisName(int axis);

    //! 2 to 4 (clamped). Components added get the shared range, speed, format
    //! and rounding and the value 0; removed ones are deleted with their ids.
    void setComponentCount(int count);
    int getComponentCount() const { return m_count; }

    //! Component \p index's value, clamped and rounded by its field.
    //! onChanged fires with \p doEvents if the value changed. Nothing for an
    //! index out of range.
    void setValue(int index, double value, bool doEvents=true);
    //! 0 for an index out of range.
    double getValue(int index) const;
    //! The first getComponentCount() of \p values, each as setValue().
    void setValues(const std::array<double, 4> &values, bool doEvents=true);
    //! The components, 0 past getComponentCount().
    std::array<double, 4> getValues() const;

    //! Base's text value, unchanged.
    using Base::getValue;
    using Base::setValue;

    //! Every component's range (DragNumber::setRange), and the one later
    //! components get.
    void setRange(double min, double max);
    //! Component \p index's range alone.
    void setRange(int index, double min, double max);
    void clearRange();
    //! Every component's speed (DragNumber::setSpeed).
    void setSpeed(double unitsPerUnit);
    //! Every component's format (DragNumber::setFormat); false, and nothing
    //! changed, if the format is refused.
    bool setFormat(const String &format);
    //! Every component's rounding (DragNumber::setInteger).
    void setInteger(bool integer);
    bool isInteger() const { return m_integer; }

    //! The X/Y/Z/W tags before the fields.
    void setAxisTags(bool tags);
    bool hasAxisTags() const { return m_tags; }

    //! Component \p index alone mixed (ValueEditor::setMixed() on its field),
    //! the row mixed when every component is; asValueEditor()->setMixed() sets
    //! or clears every component's. A user's edit of a mixed component gives
    //! it its value alone (a paste into the row gives every component one).
    void setComponentMixed(int index, bool mixed);
    bool isComponentMixed(int index) const;

    //! The link arithmetic: \p start (the values an edit began from) with
    //! component \p edited of the first \p count set to \p value and the
    //! others following it: each scaled by value/start[edited], so a zero
    //! stays 0, or, when start[edited] is 0, each taking \p value (and
    //! keeping its start while \p value is 0 too, so an edit back to where it
    //! began gives the start back). Components past \p count are kept.
    static std::array<double, 4> linkedValues(const std::array<double, 4> &start, int count,
        int edited, double value);

    //! Whether a user's edit of one component sets the others (see above).
    //! Fires nothing.
    void setLinked(bool linked);
    bool isLinked() const { return m_linked; }
    //! The link toggle before the fields (LinkWidth units and a Gap).
    void setShowLinkToggle(bool show);
    bool showsLinkToggle() const { return m_linkToggle != nullptr; }
    //! The toggle, null without one.
    internal::VectorFieldLinkToggle *getLinkToggle() const { return m_linkToggle; }
    //! The user's click on the link toggle: info.integer 1 linked, 0 not.
    event::Caller onLinkedChanged;

    //! The components' defaults (the first getComponentCount() of \p values),
    //! what the context menu's resets give back. Fires nothing.
    void setDefault(const std::array<double, 4> &values);
    void clearDefault();
    bool hasDefault() const { return m_hasDefault; }
    std::array<double, 4> getDefault() const { return m_default; }
    //! Whether component \p index shows its default (not mixed, its value the
    //! default as its field rounds it); false without a default.
    bool isAtDefault(int index) const;
    //! The user's resets the context menu makes, each a discrete edit (see
    //! above); false, firing nothing, when nothing changed, without a
    //! default or while read-only.
    bool resetComponent(int index);
    bool resetAll();

    //! The component under \p local (the row's own coordinates): the one
    //! whose span holds its x, else the nearest.
    int componentAt(const Point &local) const;

    bool providesContextMenu() override { return m_hasDefault; }
    void contextMenuOpening(const Point &at) override;

    //! Component \p index's DragNumber, null out of range.
    DragNumber *getField(int index) const;
    //! Component \p index's tag, null out of range or without tags.
    internal::VectorFieldTag *getTag(int index) const;

    void setDisabled(bool active) override;

    //! Its width: MinFieldWidth (and a tag) per component and the gaps, given
    //! to the size flags (a Fixed row, the default, is the width asked for);
    //! its height: the one asked for.
    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;
    bool sizedByRequest(Dim dim) const override { return dim == Dim::Y; }

    //! A component changed: info.integer its index, info.control its field.
    event::Caller onChanged;

    ValueEditor *asValueEditor() override { return &m_edits; }

protected:

    void addComponent();
    void removeComponent();
    void onFieldChanged(event::Info info);
    //! A component's onEdit, passed on as the row's with the field as its part.
    void onFieldEdit(event::Info info);
    //! The row's mixed flag from its components'.
    void syncMixed();
    //! m_seen from the fields, forgetting the last change seen.
    void seeValues();
    void onLinkToggled(event::Info info);
    void onMenuReset(event::Info info);
    void onMenuResetAll(event::Info info);
    //! Component \p index given its default (no event); whether it changed.
    bool applyDefault(int index);
    //! The width the link toggle takes before the components.
    int linkRoom() const { return m_linkToggle?LinkWidth+Gap:0; }

    int m_count=0;
    DragNumber *m_fields[MaxComponents]={nullptr, nullptr, nullptr, nullptr};
    internal::VectorFieldTag *m_tagControls[MaxComponents]={nullptr, nullptr, nullptr, nullptr};
    bool m_tags=false;

    bool m_hasRange=false;
    double m_min=0.0;
    double m_max=0.0;
    double m_speed=0.0;
    String m_format;
    bool m_integer=false;
    bool m_syncingMixed=false;

    bool m_linked=false;
    internal::VectorFieldLinkToggle *m_linkToggle=nullptr;
    //! The values the edit in progress began from (linked).
    std::array<double, 4> m_linkStart={0.0, 0.0, 0.0, 0.0};
    //! The values as onFieldChanged() last saw them, and the one before the
    //! last change (a discrete edit's Begin comes after its change).
    std::array<double, 4> m_seen={0.0, 0.0, 0.0, 0.0};
    int m_changedIndex=-1;
    double m_changedFrom=0.0;
    //! Setting the other components from a linked edit.
    bool m_linking=false;

    bool m_hasDefault=false;
    std::array<double, 4> m_default={0.0, 0.0, 0.0, 0.0};
    //! The component the context menu opened over.
    int m_menuComponent=0;

    ValueEditor m_edits{this};
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_vectorfield_h_

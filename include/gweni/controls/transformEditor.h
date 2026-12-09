/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_transformeditor_h_
#define _gweni_controls_transformeditor_h_

#include <gweni/controls/base.h>
#include <gweni/controls/valueEditor.h>

#include <array>
#include <vector>

namespace gweni
{
namespace controls
{

class Label;
class SegmentedButtons;
class VectorField;

//! A transform's editor (Unity's Transform inspector): Position, Rotation and
//! Scale rows, each a Label and a VectorField with axis tags, and above them,
//! once the app names its coordinate spaces (setSpaces()), a SegmentedButtons
//! of them.
//!
//! Rotation is Euler angles (3 components, degrees) or a quaternion (4,
//! X Y Z W), as setRotationMode() says. The editor holds the values it is
//! given and converts nothing: it keeps the last Euler angles and the last
//! quaternion it was given apart (0, 0, 0 and 0, 0, 0, 1 at first), and a mode
//! switch shows the ones of that mode, so an app that converts sets the new
//! mode's value along with it. Scale is linked (VectorField::setLinked(), its
//! link toggle shown) by default.
//!
//! Every part is owner-placed (layout()): the spaces row at its preferred
//! size, then each row RowHeight high with RowGap between them, its label
//! LabelWidth wide and its VectorField the rest of the width. A mode switch
//! changes the rotation row's component count alone, so it lays out in one
//! pass inside the editor and keeps the editor's size.
//!
//! The setters fire nothing. A user's edit of a row is reported on the
//! editor's asValueEditor()->onEdit, that row's VectorField in info.control
//! (rowOf() names it), each row's own lifecycle passed on; onChanged fires
//! for each of the user's changes of a component, info.integer its Row and
//! info.control its VectorField; onSpaceChanged for the user's choice of a
//! space, info.integer its index. Its value as text is the three rows'
//! (VectorField's "x, y, z") joined by "; ", the rotation with the mode's
//! count of numbers, set back the same way.
class GWENI_EXPORT TransformEditor: public Base
{
public:

    GWENI_CONTROL(TransformEditor, Base);

public:

    //! A container of its rows.
    GWENI_DRAWS_NOTHING

    enum class Row { Position=0, Rotation=1, Scale=2 };
    enum class RotationMode { Euler, Quaternion };

    static constexpr int RowCount=3;
    //! A row's height, and the units between two.
    static constexpr int RowHeight=20;
    static constexpr int RowGap=4;
    //! The row labels' column, and the units after it.
    static constexpr int LabelWidth=60;
    static constexpr int LabelGap=4;

    //! The label of \p row: "Position", "Rotation" or "Scale".
    static const char *rowName(Row row);

    void setPosition(const std::array<double, 3> &position);
    std::array<double, 3> getPosition() const;
    void setScale(const std::array<double, 3> &scale);
    std::array<double, 3> getScale() const;
    //! The rotation as Euler angles in degrees, kept for the Euler mode.
    void setEuler(const std::array<double, 3> &degrees);
    std::array<double, 3> getEuler() const;
    //! The rotation as a quaternion (x, y, z, w), kept for the quaternion
    //! mode; normalised by nobody.
    void setQuaternion(const std::array<double, 4> &quaternion);
    std::array<double, 4> getQuaternion() const;

    //! Which rotation the Rotation row shows (Euler by default).
    void setRotationMode(RotationMode mode);
    RotationMode getRotationMode() const { return m_mode; }

    //! The coordinate spaces' names, a segment each (none hides the row); the
    //! selection kept on its index where it still is, else on the last one
    //! (the first segment when there was none).
    void setSpaces(const std::vector<String> &names);
    std::vector<String> getSpaces() const { return m_spaceNames; }
    //! The selected space, -1 with none; setSpace() fires nothing.
    void setSpace(int index);
    int getSpace() const;

    //! The row's VectorField and label.
    VectorField *getRow(Row row) const { return m_fields[static_cast<int>(row)]; }
    Label *getRowLabel(Row row) const { return m_labels[static_cast<int>(row)]; }
    //! The spaces' segments.
    SegmentedButtons *getSpaceButtons() const { return m_spaces; }
    //! Which row \p control is (a row's VectorField or a control under it);
    //! false when it is none.
    bool rowOf(const Base *control, Row &row) const;

    void setDisabled(bool active) override;

    void calculateSize(skin::Base *skin, Dim dim) override;
    void layout(skin::Base *skin) override;

    //! A user's change of a component: info.integer the Row, info.control
    //! its VectorField.
    event::Caller onChanged;
    //! A user's choice of a coordinate space: info.integer its index.
    event::Caller onSpaceChanged;

    ValueEditor *asValueEditor() override { return &m_edits; }

protected:

    void onFieldChanged(event::Info info);
    void onFieldEdit(event::Info info);
    void onSpaceEdit(event::Info info);
    //! The editor's mixed flag from its rows'.
    void syncMixed();
    //! The kept rotation of the mode shown, in the Rotation row.
    void showRotation();
    //! The Rotation row's values into the kept rotation of the mode shown.
    void keepRotation();
    int rowIndex(const Base *control) const;

    VectorField *m_fields[RowCount]={nullptr, nullptr, nullptr};
    Label *m_labels[RowCount]={nullptr, nullptr, nullptr};
    SegmentedButtons *m_spaces=nullptr;
    std::vector<String> m_spaceNames;

    RotationMode m_mode=RotationMode::Euler;
    std::array<double, 3> m_euler={0.0, 0.0, 0.0};
    std::array<double, 4> m_quaternion={0.0, 0.0, 0.0, 1.0};
    bool m_syncingMixed=false;

    ValueEditor m_edits{this};
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_transformeditor_h_

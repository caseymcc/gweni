/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  TransformEditor on a real Canvas with the real (un-init()'d) textured skin
 *  on a StubRenderer, dragged and clicked through the canvas's input calls.
 *
 *  Its rows are Position, Rotation and Scale, each a label LabelWidth wide and
 *  a VectorField with axis tags after it, RowHeight high with RowGap between
 *  them, under the spaces' segments once the app names its spaces. The
 *  rotation mode switch gives the Rotation row 4 components, showing the
 *  quaternion it was given (0, 0, 0, 1 at first), and back 3 showing the
 *  Euler angles kept, moving no other row and keeping the editor's preferred
 *  size. The setters fire nothing; a user's drag of a component is one
 *  lifecycle on the editor with that row's VectorField as its part (rowOf()
 *  names the row) and an onChanged with the row, and the scale is linked by
 *  default (its link toggle shown). setSpaces() makes a segment per name,
 *  keeping the selection by index; setSpace() fires nothing and a click on a
 *  segment fires onSpaceChanged with its index; no names take the segments
 *  away. Its value as text is the rows' joined by "; ", set back only with
 *  each row's count of numbers. The PropertyGrid's registry makes a
 *  TransformEditor for "transform", its row as tall as the editor.
 */
#include "headlessFixture.h"

#include <gweni/controls/dragNumber.h>
#include <gweni/controls/label.h>
#include <gweni/controls/propertyEditors.h>
#include <gweni/controls/propertyGrid.h>
#include <gweni/controls/properties.h>
#include <gweni/controls/segmentedButtons.h>
#include <gweni/controls/transformEditor.h>
#include <gweni/controls/vectorField.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>

#include <doctest/doctest.h>

#include <utility>
#include <vector>

using namespace gweni;
using controls::EditPhase;
using controls::TransformEditor;
using controls::VectorField;
using Row=TransformEditor::Row;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    float clock=nextClock();

    static float nextClock()
    {
        static float start=900000.0f;

        start+=1000.0f;
        return start;
    }

    Scene()
    {
        input::resetPointerState();
        platform::setTimeSource([this]() { return clock; });
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        platform::setTimeSource(nullptr);
        input::resetPointerState();
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    TransformEditor *editor()
    {
        TransformEditor *transform=canvas->newChild<TransformEditor>();

        transform->setPos(20, 20);
        frame();
        return transform;
    }

    Point centreOf(controls::Base *control) const
    {
        return control->localPosToCanvas(Point(control->getWidth()/2, control->getHeight()/2));
    }

    Point press(controls::Base *control)
    {
        const Point at=centreOf(control);

        clock+=1.0f;
        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        return at;
    }

    void drag(controls::Base *control, int units)
    {
        const Point at=press(control);

        canvas->inputMouseMoved(at.x+units, at.y, 0, 0);
        frame();
        input::onMouseClicked(canvas, 0, false);
        frame();
    }

    void click(controls::Base *control)
    {
        press(control);
        input::onMouseClicked(canvas, 0, false);
        frame();
    }
};

struct Log: event::Handler
{
    std::vector<std::pair<EditPhase, controls::Base *>> edits;
    std::vector<size_t> changes;
    std::vector<size_t> spaces;

    void edited(event::Info info)
    {
        edits.push_back({static_cast<EditPhase>(info.integer), info.control});
    }
    void changed(event::Info info)
    {
        changes.push_back(info.integer);
    }
    void spaceChanged(event::Info info)
    {
        spaces.push_back(info.integer);
    }

    void listen(TransformEditor *transform)
    {
        transform->asValueEditor()->onEdit.add(this, &Log::edited);
        transform->onChanged.add(this, &Log::changed);
        transform->onSpaceChanged.add(this, &Log::spaceChanged);
    }
};

}//namespace

TEST_CASE("TransformEditor: three labelled rows with axis tags, under the spaces once named")
{
    Scene scene;
    TransformEditor *transform=scene.editor();

    for(int i=0; i < TransformEditor::RowCount; ++i)
    {
        CAPTURE(i);
        const Row row=static_cast<Row>(i);
        VectorField *field=transform->getRow(row);
        controls::Label *label=transform->getRowLabel(row);
        const int y=i*(TransformEditor::RowHeight+TransformEditor::RowGap);

        CHECK(label->getText() == TransformEditor::rowName(row));
        CHECK((label->getBounds() == Rect(0, y, TransformEditor::LabelWidth, TransformEditor::RowHeight)));
        CHECK(field->getX() == TransformEditor::LabelWidth+TransformEditor::LabelGap);
        CHECK(field->getY() == y);
        CHECK(field->getX()+field->getWidth() == transform->getWidth());
        CHECK(field->getHeight() == TransformEditor::RowHeight);
        CHECK(field->getComponentCount() == 3);
        CHECK(field->hasAxisTags());
    }
    CHECK(transform->getHeight() == 3*TransformEditor::RowHeight+2*TransformEditor::RowGap);
    CHECK(transform->getSpaceButtons() == nullptr);
    CHECK(transform->getSpace() == -1);

    // the scale linked, its toggle shown; the others not
    CHECK(transform->getRow(Row::Scale)->isLinked());
    CHECK(transform->getRow(Row::Scale)->showsLinkToggle());
    CHECK_FALSE(transform->getRow(Row::Position)->isLinked());
    CHECK((transform->getScale() == std::array<double, 3>{1.0, 1.0, 1.0}));

    transform->setSpaces({"World", "Local"});
    scene.frame();

    controls::SegmentedButtons *spaces=transform->getSpaceButtons();

    REQUIRE(spaces != nullptr);
    CHECK(spaces->segmentCount() == 2);
    CHECK(spaces->getY() == 0);
    CHECK(transform->getRow(Row::Position)->getY() == spaces->getHeight()+TransformEditor::RowGap);
    CHECK(transform->getHeight() == spaces->getHeight()+TransformEditor::RowGap
        +3*TransformEditor::RowHeight+2*TransformEditor::RowGap);
}

TEST_CASE("TransformEditor: the rotation mode switch shows the mode's kept rotation and moves no other row")
{
    Scene scene;
    TransformEditor *transform=scene.editor();
    VectorField *rotation=transform->getRow(Row::Rotation);

    transform->setEuler({10.0, 20.0, 30.0});
    scene.frame();

    const Size preferred=transform->getPreferredSize();
    const Rect position=transform->getRow(Row::Position)->getBounds();
    const Rect scale=transform->getRow(Row::Scale)->getBounds();
    const Rect bounds=rotation->getBounds();

    transform->setRotationMode(TransformEditor::RotationMode::Quaternion);
    scene.frame();
    CHECK(rotation->getComponentCount() == 4);
    CHECK((rotation->getValues() == std::array<double, 4>{0.0, 0.0, 0.0, 1.0}));
    CHECK(rotation->getTag(3) != nullptr);
    CHECK(transform->getPreferredSize().width == preferred.width);
    CHECK(transform->getPreferredSize().height == preferred.height);
    CHECK((rotation->getBounds() == bounds));
    CHECK((transform->getRow(Row::Position)->getBounds() == position));
    CHECK((transform->getRow(Row::Scale)->getBounds() == scale));

    transform->setQuaternion({0.0, 0.5, 0.0, 0.5});
    CHECK((rotation->getValues() == std::array<double, 4>{0.0, 0.5, 0.0, 0.5}));
    // the Euler angles are kept apart
    CHECK((transform->getEuler() == std::array<double, 3>{10.0, 20.0, 30.0}));

    transform->setRotationMode(TransformEditor::RotationMode::Euler);
    scene.frame();
    CHECK(rotation->getComponentCount() == 3);
    CHECK((rotation->getValues() == std::array<double, 4>{10.0, 20.0, 30.0, 0.0}));
    CHECK((transform->getQuaternion() == std::array<double, 4>{0.0, 0.5, 0.0, 0.5}));
    CHECK(transform->getPreferredSize().width == preferred.width);
    CHECK(transform->getPreferredSize().height == preferred.height);
}

TEST_CASE("TransformEditor: the setters fire nothing, a drag is one edit on its row, and the scale links")
{
    Scene scene;
    TransformEditor *transform=scene.editor();
    Log log;

    log.listen(transform);
    transform->setPosition({1.0, 2.0, 3.0});
    transform->setEuler({4.0, 5.0, 6.0});
    transform->setScale({1.0, 2.0, 4.0});
    transform->setRotationMode(TransformEditor::RotationMode::Quaternion);
    transform->setQuaternion({0.0, 0.0, 0.0, 1.0});
    transform->setRotationMode(TransformEditor::RotationMode::Euler);
    transform->setSpaces({"World", "Local"});
    transform->setSpace(1);
    scene.frame();
    CHECK(log.edits.empty());
    CHECK(log.changes.empty());
    CHECK(log.spaces.empty());
    CHECK(transform->getSpace() == 1);

    // a drag of Position's Y: ten units, +1
    VectorField *position=transform->getRow(Row::Position);

    scene.drag(position->getField(1), 10);
    CHECK((transform->getPosition() == std::array<double, 3>{1.0, 3.0, 3.0}));
    REQUIRE(log.edits.size() >= 3);
    CHECK((log.edits.front() == std::make_pair(EditPhase::Begin, static_cast<controls::Base *>(position))));
    CHECK(log.edits.back().first == EditPhase::Commit);
    for(const auto &edit : log.edits)
    {
        Row row=Row::Scale;

        REQUIRE(transform->rowOf(edit.second, row));
        CHECK(row == Row::Position);
    }
    CHECK(log.changes == std::vector<size_t>{size_t(Row::Position)});

    // the rotation's change is kept as the Euler angles
    scene.drag(transform->getRow(Row::Rotation)->getField(0), 10);
    CHECK(transform->getEuler()[0] == doctest::Approx(5.0));

    // the scale: X 1 to 2 doubles the others
    scene.drag(transform->getRow(Row::Scale)->getField(0), 10);
    CHECK(transform->getScale()[0] == doctest::Approx(2.0));
    CHECK(transform->getScale()[1] == doctest::Approx(4.0));
    CHECK(transform->getScale()[2] == doctest::Approx(8.0));
    CHECK(log.changes.back() == size_t(Row::Scale));
}

TEST_CASE("TransformEditor: the spaces keep their selection by index and a click fires onSpaceChanged")
{
    Scene scene;
    TransformEditor *transform=scene.editor();
    Log log;

    log.listen(transform);
    transform->setSpaces({"World", "Local", "Parent"});
    CHECK(transform->getSpace() == 0);
    transform->setSpace(2);
    transform->setSpaces({"World", "Local", "Parent", "Screen"});
    CHECK(transform->getSpace() == 2);
    CHECK(transform->getSpaceButtons()->getSegment(3)->getText() == "Screen");
    transform->setSpaces({"Global", "Self"});
    CHECK(transform->getSpace() == 1);
    CHECK(transform->getSpaceButtons()->getSegment(0)->getText() == "Global");
    scene.frame();
    CHECK(log.spaces.empty());

    scene.click(transform->getSpaceButtons()->getSegment(0));
    CHECK(transform->getSpace() == 0);
    CHECK(log.spaces == std::vector<size_t>{0});
    CHECK(log.edits.empty());

    transform->setSpaces({});
    scene.frame();
    CHECK(transform->getSpaceButtons() == nullptr);
    CHECK(transform->getSpace() == -1);
    CHECK(transform->getRow(Row::Position)->getY() == 0);
}

TEST_CASE("TransformEditor: its value as text is the rows', set back with each row's count")
{
    Scene scene;
    TransformEditor *transform=scene.editor();
    controls::ValueEditor *edits=transform->asValueEditor();
    Log log;

    log.listen(transform);
    CHECK(edits->valueText() == "0, 0, 0; 0, 0, 0; 1, 1, 1");
    CHECK(edits->setValueText("1, 2, 3; 10, 20, 30; 2, 2, 2"));
    CHECK((transform->getPosition() == std::array<double, 3>{1.0, 2.0, 3.0}));
    CHECK((transform->getEuler() == std::array<double, 3>{10.0, 20.0, 30.0}));
    CHECK((transform->getScale() == std::array<double, 3>{2.0, 2.0, 2.0}));
    CHECK(log.changes.empty());

    // the wrong count anywhere: nothing set
    CHECK_FALSE(edits->setValueText("1, 2; 0, 0, 0; 1, 1, 1"));
    CHECK_FALSE(edits->setValueText("5, 5, 5; 0, 0, 0, 1; 1, 1, 1"));
    CHECK_FALSE(edits->setValueText("5, 5, 5; 0, 0, 0"));
    CHECK((transform->getPosition() == std::array<double, 3>{1.0, 2.0, 3.0}));

    transform->setRotationMode(TransformEditor::RotationMode::Quaternion);
    CHECK(edits->setValueText("5, 5, 5; 0, 0, 0.5, 0.5; 1, 1, 1"));
    CHECK((transform->getQuaternion() == std::array<double, 4>{0.0, 0.0, 0.5, 0.5}));
    CHECK(edits->valueText() == "5, 5, 5; 0, 0, 0.5, 0.5; 1, 1, 1");
}

TEST_CASE("TransformEditor: the registry makes one for \"transform\", its row as tall as the editor")
{
    Scene scene;

    CHECK(controls::hasPropertyEditor("transform"));

    controls::PropertyGrid *grid=scene.canvas->newChild<controls::PropertyGrid>();

    grid->setDock(DockPosition::Center);

    controls::PropertyRow *row=grid->addRow(nullptr, "Transform", "transform");

    REQUIRE(row != nullptr);
    scene.frame();

    TransformEditor *transform=gweni_cast<TransformEditor>(row->getEditor());

    REQUIRE(transform != nullptr);
    CHECK(row->getValueEditor() == transform->asValueEditor());
    CHECK(transform->getHeight() == transform->getPreferredSize().height);
    CHECK(row->getHeight() >= transform->getHeight());
}

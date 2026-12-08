/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  DataTable's in-place cell editing (setColumnEditor, setCellValueText,
 *  onCellEdit) on a real Canvas with the headless StubSkin, driven through
 *  the input handler. A column's factory is called once, on its first edit,
 *  and its editor (a TextBox here) reused; a factory whose control is no value
 *  editor opens nothing. With column editors the cell focus is on the focus
 *  item, Left and Right move it across the displayed columns, and F2, Return
 *  on the focused table or a double-click on a cell open the column's editor
 *  over that cell: given the app's text (setValueText), focused, placed at
 *  the cell's bounds in one update-phase pass with no render-phase layout,
 *  firing Begin with the item and the column; F2 on a column with no editor
 *  opens nothing. Typing fires an Update a change with the editor's text;
 *  Return commits and Escape cancels, each once, hiding the editor and giving
 *  the keyboard back to the table, the text as the editor holds it; settled
 *  frames with an editor open lay nothing out. Tab and Shift+Tab commit and
 *  open the next or previous editable cell, in display order and then on to
 *  the next item, which becomes the focus item. In source mode the editor's
 *  row scrolled out of view empties its clip in that frame and commits it in
 *  the next update, the keyboard back on the table; the keyboard taken
 *  elsewhere commits it and stays where it went. In row mode F2 and Return on
 *  a focused row edit its cell. The editor follows its cell after a column
 *  move.
 */
#include "headlessFixture.h"

#include <gweni/controls/dataTable.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;

namespace
{

constexpr int RowHeight=20;

struct Edit
{
    controls::EditPhase phase;
    int column;
    int item;
    String text;
};

struct Recorder: public event::Handler
{
    void record(event::Info info)
    {
        edits.push_back({static_cast<controls::EditPhase>(info.integer), info.point.x, info.point.y, info.string});
    }

    std::vector<Edit> edits;
};

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::DataTable *table=nullptr;
    controls::TextBox *other=nullptr;
    Recorder recorder;
    int factoryCalls=0;
    float clock=0.0f;
    std::vector<std::vector<String>> data;

    static float nextClock()
    {
        static float start=0.0f;

        start+=1000.0f;
        return start;
    }

    explicit Scene(bool sourceMode=true)
    {
        clock=nextClock();
        platform::setTimeSource([this]() { return clock; });
        input::resetPointerState();
        canvas=new controls::Canvas(&skin);
        canvas->setSize(600, 500);
        other=canvas->newChild<controls::TextBox>();
        other->setBounds(450, 10, 100, 20);

        table=canvas->newChild<controls::DataTable>();
        table->setBounds(10, 10, 400, 300);
        table->setColumnCount(3);
        for(int c=0; c < 3; ++c)
            table->setColumnWidth(c, 100);

        data.resize(sourceMode ? 1000 : 10);
        for(size_t i=0; i < data.size(); ++i)
            data[i]={"name "+std::to_string(i), "kind "+std::to_string(i), std::to_string(i*10)};

        if(sourceMode)
        {
            table->setRowHeight(RowHeight);
            table->setRowBinder([this](controls::DataTableRow *row, size_t item)
                {
                    for(int c=0; c < 3; ++c)
                        row->setCellText(c, data[item][static_cast<size_t>(c)]);
                });
            table->setItemCount(data.size());
        }
        else
        {
            for(size_t i=0; i < data.size(); ++i)
            {
                controls::DataTableRow *row=table->addRow();

                for(int c=0; c < 3; ++c)
                    row->setCellText(c, data[i][static_cast<size_t>(c)]);
            }
        }

        // the Name and Number columns are editable, Kind is not
        auto factory=[this](controls::Base *parent) -> controls::Base *
            {
                ++factoryCalls;
                return parent->newChild<controls::TextBox>();
            };
        table->setColumnEditor(0, factory);
        table->setColumnEditor(2, factory);
        table->setCellValueText([this](size_t item, int column) { return "<"+data[item][static_cast<size_t>(column)]+">"; });
        table->onCellEdit.add(&recorder, &Recorder::record);
        frame();
        frame();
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
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void key(int code)
    {
        input::onKeyEvent(canvas, code, true);
        input::onKeyEvent(canvas, code, false);
    }

    void shiftKey(int code)
    {
        input::onKeyEvent(canvas, keys::Shift, true);
        key(code);
        input::onKeyEvent(canvas, keys::Shift, false);
    }

    void type(const String &text)
    {
        for(char c : text)
            canvas->inputCharacter(static_cast<UnicodeChar>(c));
    }

    static Rect canvasBounds(controls::Base *control)
    {
        const Point at=control->localPosToCanvas();

        return Rect(at.x, at.y, control->getWidth(), control->getHeight());
    }

    static Point centre(controls::Base *control)
    {
        const Rect r=canvasBounds(control);

        return Point(r.x+r.w/2, r.y+r.h/2);
    }

    void click(Point at)
    {
        clock+=1.0f;
        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
    }

    void doubleClick(Point at)
    {
        clock+=1.0f;
        canvas->inputMouseMoved(at.x, at.y, 0, 0);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
    }

    controls::TextBox *editor() const
    {
        return gweni_cast<controls::TextBox>(table->getCellEditor());
    }

    //! Focuses the table on an item, as a click on its row does.
    void focusItem(size_t item)
    {
        table->setSelectedItem(item, false);
        table->focus();
        frame();
    }
};

//! The editor's canvas bounds are its cell's, and it is shown and focused.
void checkOver(Scene &scene, size_t item, int column)
{
    controls::TextBox *editor=scene.editor();

    REQUIRE(editor != nullptr);
    CHECK(editor->visible());
    CHECK(KeyboardFocus == editor);
    CHECK(scene.table->isEditingCell());
    CHECK(scene.table->getEditItem() == item);
    CHECK(scene.table->getEditColumn() == column);

    controls::DataTableRow *row=scene.table->isSourceMode() ? scene.table->rowForItem(item)
        : scene.table->getRow(static_cast<int>(item));

    REQUIRE(row != nullptr);
    CHECK((Scene::canvasBounds(editor) == Scene::canvasBounds(row->getCell(column))));
}

}//namespace

TEST_CASE("DataTable cell edit: F2 opens the focused cell's editor, typing updates, Return commits")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.focusItem(3);
    CHECK(table->getFocusedColumn() == 0);
    CHECK(table->rowForItem(3)->getFocusedCell() == 0);
    CHECK(table->rowForItem(2)->getFocusedCell() == -1);
    CHECK(scene.factoryCalls == 0);

    scene.key(keys::F2);
    REQUIRE(scene.recorder.edits.size() == 1);
    CHECK(scene.recorder.edits[0].phase == controls::EditPhase::Begin);
    CHECK(scene.recorder.edits[0].column == 0);
    CHECK(scene.recorder.edits[0].item == 3);
    CHECK(scene.recorder.edits[0].text == "<name 3>");
    CHECK(scene.factoryCalls == 1);
    CHECK(scene.editor()->getText() == "<name 3>");

    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    CHECK_FALSE(scene.canvas->getLayoutStats().renderLayout);
    checkOver(scene, 3, 0);

    // a settled frame with the editor open lays nothing out
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 0);

    scene.type("x");
    REQUIRE(scene.recorder.edits.size() == 2);
    CHECK(scene.recorder.edits[1].phase == controls::EditPhase::Update);
    CHECK(scene.recorder.edits[1].text == "<name 3>x");
    scene.frame();

    scene.key(keys::Return);
    REQUIRE(scene.recorder.edits.size() == 3);
    CHECK(scene.recorder.edits[2].phase == controls::EditPhase::Commit);
    CHECK(scene.recorder.edits[2].column == 0);
    CHECK(scene.recorder.edits[2].item == 3);
    CHECK(scene.recorder.edits[2].text == "<name 3>x");
    CHECK_FALSE(table->isEditingCell());
    CHECK(table->getColumnEditor(0)->hidden());
    CHECK(KeyboardFocus == table);
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    scene.frame();
    CHECK(scene.recorder.edits.size() == 3);

    // a second edit reuses the column's editor
    scene.key(keys::F2);
    CHECK(scene.factoryCalls == 1);
    CHECK(scene.editor()->getText() == "<name 3>");
}

TEST_CASE("DataTable cell edit: Escape cancels, and Left and Right move the cell focus")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.focusItem(5);
    scene.key(keys::Right);
    CHECK(table->getFocusedColumn() == 1);
    CHECK(table->rowForItem(5)->getFocusedCell() == 1);

    // Kind has no editor: F2 opens nothing
    scene.key(keys::F2);
    CHECK_FALSE(table->isEditingCell());
    CHECK(scene.recorder.edits.empty());

    scene.key(keys::Right);
    scene.key(keys::Right);
    CHECK(table->getFocusedColumn() == 2);

    // Return on the focused table opens it too
    scene.key(keys::Return);
    scene.frame();
    checkOver(scene, 5, 2);
    CHECK(scene.editor()->getText() == "<50>");

    scene.type("7");
    scene.key(keys::Escape);
    REQUIRE(scene.recorder.edits.size() == 3);
    CHECK(scene.recorder.edits[0].phase == controls::EditPhase::Begin);
    CHECK(scene.recorder.edits[1].phase == controls::EditPhase::Update);
    CHECK(scene.recorder.edits[2].phase == controls::EditPhase::Cancel);
    CHECK(scene.recorder.edits[2].column == 2);
    CHECK(scene.recorder.edits[2].item == 5);
    CHECK_FALSE(table->isEditingCell());
    CHECK(KeyboardFocus == table);

    scene.key(keys::Left);
    CHECK(table->getFocusedColumn() == 1);
    scene.key(keys::Left);
    scene.key(keys::Left);
    CHECK(table->getFocusedColumn() == 0);
}

TEST_CASE("DataTable cell edit: Tab and Shift+Tab commit and move through the editable cells")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.focusItem(3);
    scene.key(keys::F2);
    scene.frame();

    scene.key(keys::Tab);
    // the move is posted: the next update commits and opens the next cell
    scene.frame();
    scene.frame();
    checkOver(scene, 3, 2);

    scene.key(keys::Tab);
    scene.frame();
    scene.frame();
    checkOver(scene, 4, 0);
    CHECK(table->getSelectedItem() == 4);
    CHECK(table->rowForItem(4)->getFocusedCell() == 0);
    CHECK(table->rowForItem(3)->getFocusedCell() == -1);

    scene.shiftKey(keys::Tab);
    scene.frame();
    scene.frame();
    checkOver(scene, 3, 2);

    std::vector<std::pair<int, int>> commits, begins;

    for(const Edit &edit : scene.recorder.edits)
    {
        if(edit.phase == controls::EditPhase::Commit)
            commits.emplace_back(edit.item, edit.column);
        if(edit.phase == controls::EditPhase::Begin)
            begins.emplace_back(edit.item, edit.column);
    }
    CHECK(begins == std::vector<std::pair<int, int>>{{3, 0}, {3, 2}, {4, 0}, {3, 2}});
    CHECK(commits == std::vector<std::pair<int, int>>{{3, 0}, {3, 2}, {4, 0}});
}

TEST_CASE("DataTable cell edit: a double-click on a cell opens its editor, and it follows a column move")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.frame();
    scene.doubleClick(Scene::centre(table->rowForItem(2)->getCell(2)));
    scene.frame();
    checkOver(scene, 2, 2);
    CHECK(table->getSelectedItem() == 2);

    table->moveColumn(2, 0);
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 1);
    checkOver(scene, 2, 2);

    // a double-click on Kind opens nothing new
    scene.key(keys::Escape);
    scene.doubleClick(Scene::centre(table->rowForItem(4)->getCell(1)));
    scene.frame();
    CHECK_FALSE(table->isEditingCell());
}

TEST_CASE("DataTable cell edit: the editor commits when its row scrolls out, or the focus goes elsewhere")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    SUBCASE("scrolled out")
    {
        scene.focusItem(1);
        scene.key(keys::F2);
        scene.frame();
        checkOver(scene, 1, 0);

        table->getVirtualBody()->setVerticalScrollOffset(RowHeight*200);
        scene.frame();
        // its row gone: nothing of it shows, and the commit is the next update's
        const Rect *clip=table->getChildClipRect(scene.editor());

        REQUIRE((clip != nullptr));
        CHECK(clip->w == 0);
        CHECK(table->isEditingCell());

        scene.frame();
        REQUIRE_FALSE(scene.recorder.edits.empty());
        CHECK(scene.recorder.edits.back().phase == controls::EditPhase::Commit);
        CHECK(scene.recorder.edits.back().item == 1);
        CHECK_FALSE(table->isEditingCell());
        CHECK(KeyboardFocus == table);
    }

    SUBCASE("the focus elsewhere")
    {
        scene.focusItem(1);
        scene.key(keys::F2);
        scene.frame();
        scene.click(Scene::centre(scene.other));
        scene.frame();
        scene.frame();
        REQUIRE_FALSE(scene.recorder.edits.empty());
        CHECK(scene.recorder.edits.back().phase == controls::EditPhase::Commit);
        CHECK_FALSE(table->isEditingCell());
        CHECK(KeyboardFocus == scene.other);
    }
}

TEST_CASE("DataTable cell edit: a factory that makes no value editor opens nothing")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    table->setColumnEditor(1, [](controls::Base *parent) -> controls::Base * { return parent->newChild<controls::Label>(); });
    CHECK_FALSE(table->editCell(2, 1));
    CHECK_FALSE(table->isEditingCell());
    CHECK_FALSE(table->editCell(5000, 0));
    CHECK(table->editCell(2, 0));
}

TEST_CASE("DataTable cell edit: in row mode F2 and Return on a focused row edit its cell")
{
    Scene scene(false);
    controls::DataTable *table=scene.table;

    table->getRow(4)->focus();
    table->setSelectedRow(table->getRow(4));
    scene.frame();
    CHECK(table->getRow(4)->getFocusedCell() == 0);

    scene.key(keys::Right);
    scene.key(keys::Right);
    CHECK(table->getFocusedColumn() == 2);
    scene.key(keys::F2);
    scene.frame();
    checkOver(scene, 4, 2);
    scene.key(keys::Return);
    CHECK(KeyboardFocus == table->getRow(4));
    REQUIRE(scene.recorder.edits.size() == 2);
    CHECK(scene.recorder.edits[1].phase == controls::EditPhase::Commit);

    scene.key(keys::Left);
    scene.key(keys::Left);
    scene.key(keys::Return);
    scene.frame();
    checkOver(scene, 4, 0);
}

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
 *  move. A reorder of the table's own (a sort click, setRowOrder, a removal
 *  above it) commits an open edit first, at the item it was opened on; its
 *  row removed cancels it. In a TreeTable the edit follows its node through
 *  an expand, a collapse or expandAll (no app code runs mid-splice, so a
 *  rename applied with nodeChanged() from the commit keeps the shown rows a
 *  preorder); a collapse hiding it commits it first and its node's removal
 *  cancels it; the app's nodeChanged() re-sorting the edited node or an
 *  ancestor keeps it open on its node. A header sort click that ends an edit in source mode leaves
 *  the keyboard on the table, as one with no edit open does.
 *  A Tab whose commit handler re-sorts the tree (a rename
 *  applied with nodeChanged()) opens the cell it named before the commit,
 *  found again by its node.
 *  In row mode a selection change moves the ring between the row it leaves
 *  and the one it reaches alone, and without editors no row has one.
 *  A click on another row commits the edit with the keyboard on the table.
 *  editCell brings its cell into view, vertically in row mode and sideways
 *  in both, so a Tab chain goes on past the viewport; in source mode with no
 *  setCellValueText an unbound item opens once its row is bound, with its text.
 *  In a TreeTable Return on the open editor commits it, a double-click that
 *  edits toggles nothing, and a placeholder row is not edited nor a Tab stop.
 *  A column move or resize marks the ringed row with no column rules too, and
 *  in row mode the ring follows the keyboard focus from row to row.
 *  The editor shown or hidden under a resting mouse hit-tests the hover
 *  again, so a click with no move after it is the editor's, or the row's.
 *  A single-select TreeTable's ring follows its selection, by a key or by
 *  setSelectedNode.
 */
#include "headlessFixture.h"

#include <gweni/controls/dataTable.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/treeTable.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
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

// An edit names its item by index: a reorder of the table's own (a sort
// click, setRowOrder, a TreeTable's expand) commits it first, with the index
// it was opened on, before the app's handler or the new order sees it.
TEST_CASE("DataTable cell edit: a sort click commits the open edit to its item before the sort")
{
    Scene scene;
    controls::DataTable *table=scene.table;
    std::vector<String> order;
    struct SortRecorder: public event::Handler
    {
        void sorted(event::Info) { log->push_back("sort"); }
        std::vector<String> *log=nullptr;
    } sorter;

    sorter.log=&order;
    table->onSortChanged.add(&sorter, &SortRecorder::sorted);

    scene.focusItem(2);
    scene.key(keys::F2);
    scene.type("Z");
    scene.frame();
    REQUIRE(scene.recorder.edits.size() == 2);

    scene.click(Scene::centre(table->getHeader()->getCells().at(2)));
    REQUIRE(scene.recorder.edits.size() == 3);
    CHECK(scene.recorder.edits[2].phase == controls::EditPhase::Commit);
    CHECK(scene.recorder.edits[2].item == 2);
    CHECK(scene.recorder.edits[2].text == "<name 2>Z");
    CHECK_FALSE(table->isEditingCell());
    CHECK(order.size() == 1);
    scene.frame();
    scene.frame();
    CHECK(scene.recorder.edits.size() == 3);
}

TEST_CASE("DataTable cell edit: setRowOrder and a removal above commit the open edit, removing its row cancels it")
{
    Scene scene(false);
    controls::DataTable *table=scene.table;

    CHECK(table->editCell(4, 0));
    scene.type("Z");
    scene.frame();

    std::vector<controls::DataTableRow *> rows;

    for(int i=table->rowCount()-1; i >= 0; --i)
        rows.push_back(table->getRow(i));
    table->setRowOrder(rows);
    REQUIRE(scene.recorder.edits.size() == 3);
    CHECK(scene.recorder.edits[2].phase == controls::EditPhase::Commit);
    CHECK(scene.recorder.edits[2].item == 4);
    CHECK(scene.recorder.edits[2].text == "<name 4>Z");
    CHECK_FALSE(table->isEditingCell());

    // name 4 is at index 5 now
    CHECK(table->editCell(5, 0));
    table->removeRow(table->getRow(1));
    REQUIRE(scene.recorder.edits.size() == 5);
    CHECK(scene.recorder.edits[4].phase == controls::EditPhase::Commit);
    CHECK(scene.recorder.edits[4].item == 5);

    CHECK(table->editCell(3, 0));
    table->removeRow(table->getRow(3));
    REQUIRE(scene.recorder.edits.size() == 7);
    CHECK(scene.recorder.edits[6].phase == controls::EditPhase::Cancel);
    CHECK(scene.recorder.edits[6].item == 3);
}

TEST_CASE("DataTable cell edit: a TreeTable's open edit follows its node, and a collapse hiding it commits it first")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    input::resetPointerState();
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(600, 500);

    controls::TreeTable *tree=canvas->newChild<controls::TreeTable>();
    tree->setBounds(10, 10, 400, 300);
    tree->setColumnCount(2);
    tree->setNodeBinder([](controls::DataTableRow *row, controls::TreeTable::NodeId id, size_t)
        {
            row->setCellText(0, "node "+std::to_string(id));
        });
    for(controls::TreeTable::NodeId id=1; id <= 5; ++id)
        tree->addNode(controls::TreeTable::Root, id);
    for(controls::TreeTable::NodeId id=10; id < 14; ++id)
        tree->addNode(1, id);
    tree->setColumnEditor(0, [](controls::Base *parent) -> controls::Base *
        {
            return parent->newChild<controls::TextBox>();
        });

    std::vector<controls::TreeTable::NodeId> committed;
    struct NodeRecorder: public event::Handler
    {
        void record(event::Info info)
        {
            if(info.integer == static_cast<size_t>(controls::EditPhase::Commit))
                nodes->push_back(tree->nodeForItem(static_cast<size_t>(info.point.y)));
        }
        controls::TreeTable *tree=nullptr;
        std::vector<controls::TreeTable::NodeId> *nodes=nullptr;
    } nodeRecorder;

    nodeRecorder.tree=tree;
    nodeRecorder.nodes=&committed;
    tree->onCellEdit.add(&nodeRecorder, &NodeRecorder::record);
    canvas->updateCanvas();
    canvas->renderCanvas();

    std::vector<controls::TreeTable::NodeId> cancelled;
    struct CancelRecorder: public event::Handler
    {
        void record(event::Info info)
        {
            if(info.integer == static_cast<size_t>(controls::EditPhase::Cancel))
                nodes->push_back(tree->nodeForItem(static_cast<size_t>(info.point.y)));
        }
        controls::TreeTable *tree=nullptr;
        std::vector<controls::TreeTable::NodeId> *nodes=nullptr;
    } cancelRecorder;

    cancelRecorder.tree=tree;
    cancelRecorder.nodes=&cancelled;
    tree->onCellEdit.add(&cancelRecorder, &CancelRecorder::record);
    auto frame=[&]()
        {
            canvas->updateCanvas();
            canvas->renderCanvas();
        };
    // the editor over the row of the node, after a layout
    auto overNode=[&](controls::TreeTable::NodeId id)
        {
            controls::DataTableRow *row=tree->rowForItem(tree->itemForNode(id));
            controls::Base *editor=tree->getCellEditor();

            return row && editor && !editor->hidden()
                && editor->localPosToCanvas().y == row->getCell(0)->localPosToCanvas().y;
        };

    // node 3 is item 2; expanding node 1 shows its children above it: the
    // edit stays open, on node 3 (item 6 now)
    REQUIRE(tree->nodeForItem(2) == 3);
    CHECK(tree->editCell(2, 0));
    frame();
    tree->setExpanded(1, true);
    CHECK(tree->isEditingCell());
    CHECK(committed.empty());
    CHECK(tree->getEditItem() == 6);
    frame();
    CHECK(overNode(3));

    // collapsing it again moves it back to item 2, still open
    tree->setExpanded(1, false);
    CHECK(tree->isEditingCell());
    CHECK(tree->getEditItem() == 2);
    frame();
    CHECK(overNode(3));
    tree->commitCellEdit();
    REQUIRE(committed.size() == 1);
    CHECK(committed[0] == 3);

    // expandAll builds the shown rows again in one go: the same
    CHECK(tree->editCell(2, 0));
    REQUIRE(tree->isEditingCell());
    tree->expandAll();
    CHECK(tree->isEditingCell());
    CHECK(tree->nodeForItem(tree->getEditItem()) == 3);
    tree->commitCellEdit();
    REQUIRE(committed.size() == 2);
    CHECK(committed[1] == 3);

    // a collapse that hides the edited node commits it first, while it is
    // still shown (node 11, item 2)
    frame();
    REQUIRE(tree->nodeForItem(2) == 11);
    CHECK(tree->editCell(2, 0));
    REQUIRE(tree->isEditingCell());
    tree->setExpanded(1, false);
    CHECK_FALSE(tree->isEditingCell());
    REQUIRE(committed.size() == 3);
    CHECK(committed[2] == 11);

    // a removal of the edited node cancels it, before it goes
    frame();
    REQUIRE(tree->nodeForItem(3) == 4);
    CHECK(tree->editCell(3, 0));
    REQUIRE(tree->isEditingCell());
    tree->removeNode(4);
    CHECK_FALSE(tree->isEditingCell());
    REQUIRE(cancelled.size() == 1);
    CHECK(cancelled[0] == 4);
    CHECK(committed.size() == 3);

    input::onMouseClicked(canvas, 0, false);
    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
    delete canvas;
}

// Row mode keeps one ringed row: a selection change marks the row the ring
// leaves and the one it reaches, no other; without editors none is ringed.
TEST_CASE("DataTable cell edit: in row mode the ring moves between two rows alone")
{
    Scene scene(false);
    controls::DataTable *table=scene.table;
    auto ringed=[&]()
        {
            std::vector<int> rows;

            for(int i=0; i < table->rowCount(); ++i)
            {
                if(table->getRow(i)->getFocusedCell() >= 0)
                    rows.push_back(i);
            }
            return rows;
        };

    table->setSelectedRow(table->getRow(2));
    scene.frame();
    CHECK(ringed() == std::vector<int>{2});

    table->setSelectedRow(table->getRow(6));
    std::vector<int> marked;

    for(int i=0; i < table->rowCount(); ++i)
    {
        if(table->getRow(i)->getStateChange() != controls::StateChange_Nothing)
            marked.push_back(i);
    }
    CHECK(ringed() == std::vector<int>{6});
    // the selection marks its two rows too: the same two
    CHECK(marked == std::vector<int>{2, 6});
    scene.frame();

    // no editors: no ring, and a selection marks no ring
    table->setColumnEditor(0, nullptr);
    table->setColumnEditor(2, nullptr);
    scene.frame();
    CHECK(ringed().empty());
    table->setSelectedRow(table->getRow(3));
    CHECK(ringed().empty());
}

// A click on another row ends the edit with the keyboard on the table, as a
// click on a row does with no edit open, so the row keys go on working.
TEST_CASE("DataTable cell edit: a click on another row commits and leaves the keyboard on the table")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.focusItem(2);
    scene.key(keys::F2);
    scene.type("Z");
    scene.frame();
    REQUIRE(table->isEditingCell());

    scene.click(Scene::centre(table->rowForItem(5)->getCell(1)));
    scene.frame();
    REQUIRE(scene.recorder.edits.size() == 3);
    CHECK(scene.recorder.edits[2].phase == controls::EditPhase::Commit);
    CHECK(scene.recorder.edits[2].item == 2);
    CHECK_FALSE(table->isEditingCell());
    CHECK(KeyboardFocus == table);
    CHECK(table->getSelectedItem() == 5);

    scene.key(keys::Down);
    scene.key(keys::Down);
    CHECK(table->getSelectedItem() == 7);

    // a click off the table leaves the keyboard where that click put it
    scene.focusItem(2);
    scene.key(keys::F2);
    scene.frame();
    scene.click(Point(580, 480));
    scene.frame();
    CHECK_FALSE(table->isEditingCell());
    CHECK(KeyboardFocus != table);
}

TEST_CASE("DataTable cell edit: in row mode a click on another row commits with the keyboard on that row")
{
    Scene scene(false);
    controls::DataTable *table=scene.table;

    CHECK(table->editCell(4, 0));
    scene.frame();
    scene.click(Scene::centre(table->getRow(6)->getCell(1)));
    scene.frame();
    REQUIRE(scene.recorder.edits.size() == 2);
    CHECK(scene.recorder.edits[1].phase == controls::EditPhase::Commit);
    CHECK(scene.recorder.edits[1].item == 4);
    CHECK(KeyboardFocus == table->getRow(6));
}

namespace
{

//! The editor is open over the cell and that cell lies inside the body's
//! viewport, on screen.
void checkInView(Scene &scene, size_t item, int column)
{
    checkOver(scene, item, column);

    controls::ScrollControl *body=scene.table->getBody();
    const Rect cell=Scene::canvasBounds(scene.editor());
    const Point origin=body->localPosToCanvas();
    const Rect &viewport=body->getViewport();

    CHECK(cell.x >= origin.x+viewport.x);
    CHECK(cell.y >= origin.y+viewport.y);
    CHECK(cell.x+cell.w <= origin.x+viewport.x+viewport.w);
    CHECK(cell.y+cell.h <= origin.y+viewport.y+viewport.h);
}

}//namespace

// editCell brings its cell into view: a Tab chain goes on past the viewport's
// bottom (row mode scrolling down to the row) and past its right edge (both
// modes scrolling sideways to the column); in source mode with no
// setCellValueText, an item no row showed opens once its row is bound, with
// that row's text.
TEST_CASE("DataTable cell edit: the Tab chain scrolls each cell into view")
{
    SUBCASE("row mode, down past the viewport")
    {
        Scene scene(false);
        controls::DataTable *table=scene.table;

        table->setBounds(10, 10, 400, 100);
        scene.frame();
        REQUIRE(table->getRow(6)->getY() >= table->getBody()->getViewport().h);

        CHECK(table->editCell(5, 2));
        scene.frame();
        scene.key(keys::Tab);
        scene.frame();
        scene.frame();
        checkInView(scene, 6, 0);
        CHECK(table->getBody()->getVerticalScrollOffset() > 0);
    }
    SUBCASE("source mode, sideways past the viewport")
    {
        Scene scene;
        controls::DataTable *table=scene.table;

        table->setBounds(10, 10, 150, 300);
        table->setLastColumnStretch(false);
        scene.frame();
        scene.frame();

        CHECK(table->editCell(3, 2));
        scene.frame();
        scene.frame();
        checkInView(scene, 3, 2);
        CHECK(table->getBody()->getHorizontalScrollOffset() > 0);

        scene.key(keys::Tab);
        scene.frame();
        scene.frame();
        checkInView(scene, 4, 0);
        CHECK(table->getBody()->getHorizontalScrollOffset() == 0);
    }
    SUBCASE("source mode without setCellValueText, off the last pooled row")
    {
        Scene scene;
        controls::DataTable *table=scene.table;

        table->setCellValueText(nullptr);
        size_t last=0;

        for(controls::Base *control : table->getVirtualBody()->getRows())
        {
            const size_t item=table->getVirtualBody()->itemForRow(control);

            if(item != controls::DataTable::NoItem)
                last=std::max(last, item);
        }
        REQUIRE(last+1 < scene.data.size());

        CHECK(table->editCell(last, 2));
        scene.frame();
        scene.key(keys::Tab);
        scene.frame();
        scene.frame();
        scene.frame();
        checkInView(scene, last+1, 0);
        REQUIRE_FALSE(scene.recorder.edits.empty());
        CHECK(scene.recorder.edits.back().phase == controls::EditPhase::Begin);
        CHECK(scene.recorder.edits.back().item == static_cast<int>(last+1));
        CHECK(scene.recorder.edits.back().text == "name "+std::to_string(last+1));
        CHECK(scene.editor()->getText() == "name "+std::to_string(last+1));
    }
}

// TreeTable editing: Return on its open editor commits in that keystroke and
// goes no further, a double-click on an editable cell edits it without
// toggling the node, and a lazy folder's placeholder row is never edited
// (nor a Tab stop).
TEST_CASE("DataTable cell edit: in a TreeTable Return commits, a double-click edits without toggling, placeholders are not edited")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    input::resetPointerState();
    float clock=5000.0f;
    platform::setTimeSource([&clock]() { return clock; });
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(600, 500);

    controls::TreeTable *tree=canvas->newChild<controls::TreeTable>();
    tree->setBounds(10, 10, 400, 300);
    tree->setColumnCount(2);
    for(int c=0; c < 2; ++c)
        tree->setColumnWidth(c, 150);
    tree->setNodeBinder([](controls::DataTableRow *row, controls::TreeTable::NodeId id, size_t)
        {
            row->setCellText(0, "node "+std::to_string(id));
            row->setCellText(1, "info "+std::to_string(id));
        });
    tree->addNode(controls::TreeTable::Root, 1);
    tree->addNode(1, 10);
    tree->addNode(1, 11);
    tree->addNode(controls::TreeTable::Root, 2, true); // a lazy folder
    tree->addNode(controls::TreeTable::Root, 3);
    tree->setColumnEditor(1, [](controls::Base *parent) -> controls::Base *
        {
            return parent->newChild<controls::TextBox>();
        });
    Recorder recorder;
    tree->onCellEdit.add(&recorder, &Recorder::record);
    auto frame=[&]() { canvas->updateCanvas(); canvas->renderCanvas(); };
    frame();
    frame();

    // Return on the open editor commits in that keystroke, taken by the tree
    tree->setSelectedNode(1);
    tree->focus();
    REQUIRE(tree->editCell(0, 1));
    frame();
    input::onKeyEvent(canvas, keys::Return, true);
    REQUIRE(recorder.edits.size() == 2);
    CHECK(recorder.edits[1].phase == controls::EditPhase::Commit);
    CHECK(recorder.edits[1].item == 0);
    CHECK(KeyboardFocus == tree);
    input::onKeyEvent(canvas, keys::Return, false);
    frame();

    // a double-click on node 1's editable cell edits it and leaves it collapsed
    REQUIRE_FALSE(tree->isExpanded(1));
    controls::DataTableRow *row=tree->rowForItem(0);
    REQUIRE(row != nullptr);
    const Point at=Scene::centre(row->getCell(1));
    clock+=1.0f;
    canvas->inputMouseMoved(at.x, at.y, 0, 0);
    for(int i=0; i < 2; ++i)
    {
        input::onMouseClicked(canvas, 0, true);
        input::onMouseClicked(canvas, 0, false);
    }
    CHECK(tree->isEditingCell());
    CHECK(tree->getEditItem() == 0);
    CHECK_FALSE(tree->isExpanded(1));
    tree->cancelCellEdit();
    frame();

    // the lazy folder's placeholder row is no record: not edited, not a Tab stop
    tree->setExpanded(2, true);
    frame();
    const size_t folder=tree->itemForNode(2);
    REQUIRE(tree->nodeForItem(folder+1) == controls::TreeTable::NoNode);
    CHECK_FALSE(tree->editCell(folder+1, 1));
    CHECK_FALSE(tree->isEditingCell());
    REQUIRE(tree->editCell(folder, 1));
    frame();
    input::onKeyEvent(canvas, keys::Tab, true);
    input::onKeyEvent(canvas, keys::Tab, false);
    frame();
    frame();
    CHECK(tree->isEditingCell());
    CHECK(tree->getEditItem() == folder+2);
    CHECK(tree->nodeForItem(tree->getEditItem()) == 3);

    input::onMouseClicked(canvas, 0, false);
    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
    delete canvas;
    platform::setTimeSource(nullptr);
}

// The ring is the row's look: a column move or resize in a table with no
// column rules still marks the row that draws it, and in row mode it follows
// the keyboard focus from row to row, not only the selection.
TEST_CASE("DataTable cell edit: the ring follows moved cells without borders and the row-mode keyboard focus")
{
    SUBCASE("a column move without borders marks the ringed row")
    {
        Scene scene;
        controls::DataTable *table=scene.table;

        table->setBorders(controls::DataTableBorders::None);
        scene.focusItem(3);
        scene.frame();
        controls::DataTableRow *ringed=table->rowForItem(3);
        controls::DataTableRow *other=table->rowForItem(4);
        REQUIRE(ringed->getFocusedCell() == 0);

        table->moveColumn(0, 2);
        scene.canvas->updateCanvas();
        CHECK((ringed->getStateChange() & controls::StateChange_Background) != 0);
        // a row with no ring and no rules has nothing drawn at the cells' edges
        CHECK((other->getStateChange() & controls::StateChange_Background) == 0);
        scene.canvas->renderCanvas();

        table->setColumnWidth(1, 140);
        scene.canvas->updateCanvas();
        CHECK((ringed->getStateChange() & controls::StateChange_Background) != 0);
        scene.canvas->renderCanvas();
    }
    SUBCASE("row mode: the ring goes with the focused row")
    {
        Scene scene(false);
        controls::DataTable *table=scene.table;

        table->setSelectedRow(table->getRow(2));
        table->getRow(2)->focus();
        scene.frame();
        CHECK(table->getRow(2)->getFocusedCell() == 0);

        table->getRow(5)->focus();
        CHECK(table->getRow(5)->getFocusedCell() == 0);
        CHECK(table->getRow(2)->getFocusedCell() == -1);

        // the focus leaving the rows gives the ring back to the selection
        scene.other->focus();
        CHECK(table->getRow(2)->getFocusedCell() == 0);
        CHECK(table->getRow(5)->getFocusedCell() == -1);
    }
}

// A commit applied by the app with nodeChanged() (a rename that re-sorts)
// runs before any splice reads an index: the shown rows stay a preorder.
TEST_CASE("DataTable cell edit: a TreeTable rename committed by an expander click keeps the shown rows a preorder")
{
    using NodeId=controls::TreeTable::NodeId;
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    input::resetPointerState();
    float clock=9000.0f;
    platform::setTimeSource([&clock]() { return clock; });
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(600, 500);
    controls::TreeTable *tree=canvas->newChild<controls::TreeTable>();
    tree->setBounds(10, 10, 400, 300);
    tree->setColumnCount(1);
    std::map<NodeId, String> names{{2, "f"}, {30, "a"}, {31, "m"}, {310, "m1"}, {311, "m2"}, {32, "z"}};
    tree->setNodeBinder([&](controls::DataTableRow *row, NodeId id, size_t) { row->setCellText(0, names[id]); });
    tree->addNode(controls::TreeTable::Root, 2);
    tree->addNode(2, 30);
    tree->addNode(2, 31);
    tree->addNode(31, 310);
    tree->addNode(31, 311);
    tree->addNode(2, 32);
    tree->setSortComparator(0, [&](NodeId a, NodeId b) { return names[a] < names[b]; });
    tree->setSortColumn(0, controls::SortDirection::Ascending, false);
    tree->setColumnEditor(0, [](controls::Base *parent) -> controls::Base * { return parent->newChild<controls::TextBox>(); });
    struct Applier: public event::Handler
    {
        void apply(event::Info info)
        {
            if(info.integer != static_cast<size_t>(controls::EditPhase::Commit))
                return;
            const NodeId id=tree->nodeForItem(static_cast<size_t>(info.point.y));
            (*names)[id]=info.string;
            tree->nodeChanged(id);
        }
        controls::TreeTable *tree=nullptr;
        std::map<NodeId, String> *names=nullptr;
    } applier;
    applier.tree=tree;
    applier.names=&names;
    tree->onCellEdit.add(&applier, &Applier::apply);
    tree->setExpanded(2, true);
    auto frame=[&]() { canvas->updateCanvas(); canvas->renderCanvas(); };
    frame(); frame();
    auto ids=[&]() { std::string s; for(auto &n : tree->getVisibleNodes()) s+=std::to_string(n.id)+"/"+std::to_string(n.depth)+" "; return s; };

    // F2 on node 30 ("a"), retype it "y": its sorted place is after folder 31 ("m")
    tree->setSelectedNode(30);
    tree->focus();
    frame();
    input::onKeyEvent(canvas, keys::F2, true);
    input::onKeyEvent(canvas, keys::F2, false);
    frame();
    REQUIRE(tree->isEditingCell());
    input::onKeyEvent(canvas, keys::Backspace, true);
    input::onKeyEvent(canvas, keys::Backspace, false);
    canvas->inputCharacter('y');
    frame();
    // click folder 31's expander with the edit open
    controls::DataTableRow *row=tree->rowForItem(tree->itemForNode(31));
    REQUIRE(row != nullptr);
    controls::Base *exp=static_cast<controls::TreeTableRow *>(row)->getExpander();
    const Point at=exp->localPosToCanvas();
    clock+=1.0f;
    canvas->inputMouseMoved(at.x+exp->getWidth()/2, at.y+exp->getHeight()/2, 0, 0);
    input::onMouseClicked(canvas, 0, true);
    input::onMouseClicked(canvas, 0, false);
    frame(); frame();
    // 30 ("y") after folder 31 ("m") and its children
    CHECK(ids() == "2/0 31/1 310/2 311/2 30/1 32/1 ");

    input::onMouseClicked(canvas, 0, false);
    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
    delete canvas;
    platform::setTimeSource(nullptr);
}
// A header sort click that ends the edit (source mode) leaves the keyboard on
// the table, as one with no edit open does.
TEST_CASE("DataTable cell edit: a header sort click that ends the edit leaves the keyboard on the table")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    // no edit: a header click leaves the keyboard on the table
    scene.focusItem(2);
    scene.click(Scene::centre(table->getHeader()->getCells().at(1)));
    scene.frame();
    CHECK(KeyboardFocus == table);

    scene.focusItem(2);
    scene.key(keys::F2);
    scene.type("Z");
    scene.frame();
    REQUIRE(table->isEditingCell());
    scene.click(Scene::centre(table->getHeader()->getCells().at(2)));
    scene.frame();
    scene.frame();
    CHECK_FALSE(table->isEditingCell());
    CHECK(KeyboardFocus == table);
    scene.key(keys::Down);
    CHECK(table->getSelectedItem() == 3);
}

TEST_CASE("DataTable cell edit: a TreeTable edit stays open as nodeChanged re-sorts its node or an ancestor")
{
    using NodeId=controls::TreeTable::NodeId;
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    input::resetPointerState();
    float clock=9000.0f;
    platform::setTimeSource([&clock]() { return clock; });
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(600, 500);
    controls::TreeTable *tree=canvas->newChild<controls::TreeTable>();
    tree->setBounds(10, 10, 400, 300);
    tree->setColumnCount(1);
    std::map<NodeId, String> names{{1, "b"}, {2, "c"}, {20, "x"}, {21, "y"}};
    tree->setNodeBinder([&](controls::DataTableRow *row, NodeId id, size_t) { row->setCellText(0, names[id]); });
    tree->addNode(controls::TreeTable::Root, 1);
    tree->addNode(controls::TreeTable::Root, 2);
    tree->addNode(2, 20);
    tree->addNode(2, 21);
    tree->setSortComparator(0, [&](NodeId a, NodeId b) { return names[a] < names[b]; });
    tree->setSortColumn(0, controls::SortDirection::Ascending, false);
    tree->setColumnEditor(0, [](controls::Base *parent) -> controls::Base * { return parent->newChild<controls::TextBox>(); });
    std::vector<std::pair<size_t, String>> phases;
    struct Rec: public event::Handler
    {
        void rec(event::Info info) { out->push_back({info.integer, info.string}); }
        std::vector<std::pair<size_t, String>> *out=nullptr;
    } rec;
    rec.out=&phases;
    tree->onCellEdit.add(&rec, &Rec::rec);
    tree->setExpanded(2, true);
    auto frame=[&]() { canvas->updateCanvas(); canvas->renderCanvas(); };
    auto ids=[&]()
    {
        std::string s;
        for(auto &n : tree->getVisibleNodes())
            s+=std::to_string(n.id)+" ";
        return s;
    };
    frame();
    frame();
    REQUIRE(ids() == "1 2 20 21 ");

    tree->setSelectedNode(20);
    tree->focus();
    frame();
    input::onKeyEvent(canvas, keys::F2, true);
    input::onKeyEvent(canvas, keys::F2, false);
    frame();
    REQUIRE(tree->isEditingCell());
    canvas->inputCharacter('q');
    frame();

    std::string expected;
    SUBCASE("an ancestor re-sorted")
    {
        names[2]="a";
        tree->nodeChanged(2);
        expected="2 20 21 1 ";
    }
    SUBCASE("the edited node re-sorted")
    {
        names[20]="z";
        tree->nodeChanged(20);
        expected="1 2 21 20 ";
    }
    CHECK(ids() == expected);
    REQUIRE(tree->isEditingCell());
    CHECK(tree->nodeForItem(tree->getEditItem()) == 20);
    frame();
    frame();
    CHECK(tree->isEditingCell());
    CHECK(tree->nodeForItem(tree->getEditItem()) == 20);
    // Begin, then the typed Update: no Cancel
    REQUIRE(phases.size() == 2);
    CHECK(phases[1].second == "xq");

    input::onMouseClicked(canvas, 0, false);
    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
    delete canvas;
    platform::setTimeSource(nullptr);
}

TEST_CASE("DataTable cell edit: a TreeTable Tab whose commit re-sorts opens the cell it named")
{
    using NodeId=controls::TreeTable::NodeId;
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    input::resetPointerState();
    float clock=9500.0f;
    platform::setTimeSource([&clock]() { return clock; });
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(600, 500);
    controls::TreeTable *tree=canvas->newChild<controls::TreeTable>();
    tree->setBounds(10, 10, 400, 300);
    tree->setColumnCount(2);
    std::map<NodeId, String> names{{1, "a"}, {2, "b"}, {3, "c"}};
    tree->setNodeBinder([&](controls::DataTableRow *row, NodeId id, size_t) { row->setCellText(0, names[id]); row->setCellText(1, std::to_string(id)); });
    tree->addNode(controls::TreeTable::Root, 1);
    tree->addNode(controls::TreeTable::Root, 2);
    tree->addNode(controls::TreeTable::Root, 3);
    tree->setSortComparator(0, [&](NodeId a, NodeId b) { return names[a] < names[b]; });
    tree->setSortColumn(0, controls::SortDirection::Ascending, false);
    tree->setColumnEditor(0, [](controls::Base *parent) -> controls::Base * { return parent->newChild<controls::TextBox>(); });
    bool two=true;
    SUBCASE("Tab to the same node's next column") { two=true; }
    SUBCASE("Tab to the next node") { two=false; }
    if(two)
        tree->setColumnEditor(1, [](controls::Base *parent) -> controls::Base * { return parent->newChild<controls::TextBox>(); });
    struct Applier: public event::Handler
    {
        void apply(event::Info info)
        {
            if(info.integer != static_cast<size_t>(controls::EditPhase::Commit) || info.point.x != 0)
                return;
            const NodeId id=tree->nodeForItem(static_cast<size_t>(info.point.y));
            (*names)[id]=info.string;
            tree->nodeChanged(id);
        }
        controls::TreeTable *tree=nullptr;
        std::map<NodeId, String> *names=nullptr;
    } applier;
    applier.tree=tree;
    applier.names=&names;
    tree->onCellEdit.add(&applier, &Applier::apply);
    auto frame=[&]() { canvas->updateCanvas(); canvas->renderCanvas(); };
    frame(); frame();
    auto ids=[&]() { std::string s; for(auto &n : tree->getVisibleNodes()) s+=std::to_string(n.id)+" "; return s; };
    REQUIRE(ids() == "1 2 3 ");

    tree->setSelectedNode(1);
    tree->focus();
    frame();
    input::onKeyEvent(canvas, keys::F2, true);
    input::onKeyEvent(canvas, keys::F2, false);
    frame();
    REQUIRE(tree->isEditingCell());
    REQUIRE(tree->getEditColumn() == 0);
    input::onKeyEvent(canvas, keys::Backspace, true);
    input::onKeyEvent(canvas, keys::Backspace, false);
    canvas->inputCharacter('z');
    frame();
    input::onKeyEvent(canvas, keys::Tab, true);
    input::onKeyEvent(canvas, keys::Tab, false);
    frame(); frame();
    CHECK(ids() == "2 3 1 ");
    REQUIRE(tree->isEditingCell());
    if(two)
    {
        CHECK(tree->nodeForItem(tree->getEditItem()) == 1);
        CHECK(tree->getEditColumn() == 1);
    }
    else
    {
        CHECK(tree->nodeForItem(tree->getEditItem()) == 2);
        CHECK(tree->getEditColumn() == 0);
    }

    input::onMouseClicked(canvas, 0, false);
    HoveredControl=nullptr;
    KeyboardFocus=nullptr;
    MouseFocus=nullptr;
    delete canvas;
    platform::setTimeSource(nullptr);
}

TEST_CASE("DataTable cell edit: a click on the editor just opened under a resting mouse keeps the edit")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.frame();
    const Point at=Scene::centre(table->rowForItem(2)->getCell(2));
    scene.doubleClick(at);
    scene.frame();
    checkOver(scene, 2, 2);

    // the mouse rests: a click with no move, a second later (no double-click)
    scene.clock+=1.0f;
    input::onMouseClicked(scene.canvas, 0, true);
    input::onMouseClicked(scene.canvas, 0, false);
    scene.frame();
    scene.frame();
    CHECK(table->isEditingCell());
    CHECK(KeyboardFocus == scene.editor());
}

TEST_CASE("DataTable cell edit: after Return a click under the resting mouse reaches the row")
{
    Scene scene;
    controls::DataTable *table=scene.table;

    scene.frame();
    const Point at=Scene::centre(table->rowForItem(2)->getCell(2));
    scene.doubleClick(at);
    scene.frame();
    checkOver(scene, 2, 2);
    scene.key(keys::Return);
    scene.frame();
    CHECK_FALSE(table->isEditingCell());
    table->setSelectedItem(4, false);
    scene.frame();
    CHECK(table->getSelectedItem() == 4);
    scene.clock+=1.0f;
    input::onMouseClicked(scene.canvas, 0, true);
    input::onMouseClicked(scene.canvas, 0, false);
    scene.frame();
    CHECK(table->getSelectedItem() == 2);
    CHECK(KeyboardFocus == table);
}

TEST_CASE("DataTable cell edit: a single-select TreeTable's focus ring follows its selection")
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    input::resetPointerState();
    controls::Canvas *canvas=new controls::Canvas(&skin);
    canvas->setSize(600, 500);

    controls::TreeTable *tree=canvas->newChild<controls::TreeTable>();
    tree->setBounds(10, 10, 400, 300);
    tree->setColumnCount(2);
    tree->setNodeBinder([](controls::DataTableRow *row, controls::TreeTable::NodeId id, size_t)
        {
            row->setCellText(0, "node "+std::to_string(id));
            row->setCellText(1, "info "+std::to_string(id));
        });
    tree->addNode(controls::TreeTable::Root, 1);
    tree->addNode(controls::TreeTable::Root, 2);
    tree->addNode(controls::TreeTable::Root, 3);
    tree->setColumnEditor(1, [](controls::Base *parent) -> controls::Base *
        {
            return parent->newChild<controls::TextBox>();
        });
    auto frame=[&]() { canvas->updateCanvas(); canvas->renderCanvas(); };
    frame();
    frame();
    tree->setSelectedNode(1);
    tree->focus();
    frame();
    CHECK(tree->rowForItem(0)->getFocusedCell() == 1);
    input::onKeyEvent(canvas, keys::Down, true);
    input::onKeyEvent(canvas, keys::Down, false);
    frame();
    CHECK(tree->getSelectedNode() == 2);
    CHECK(tree->rowForItem(0)->getFocusedCell() == -1);
    CHECK(tree->rowForItem(1)->getFocusedCell() == 1);
    tree->setSelectedNode(3);
    frame();
    CHECK(tree->rowForItem(1)->getFocusedCell() == -1);
    CHECK(tree->rowForItem(2)->getFocusedCell() == 1);

    KeyboardFocus=nullptr;
    HoveredControl=nullptr;
    MouseFocus=nullptr;
    delete canvas;
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  clear() on each ScrollControl subclass keeps the parts its owner holds in
 *  the inner panel (#923), on a real Canvas drawn by the StubSkin on a
 *  StubRenderer: a VirtualList's, a LogView's, a source-mode DataTable
 *  body's and a CodeEditor's pooled rows, a MarkdownView's document, a
 *  MarkdownCodeScroll's code text and a reorderable ScrollControl's drop
 *  indicator, a SearchComboBox list's options list and a Chart legend's rows
 *  are still alive after clear() and the delayed deletes, and each control
 *  then takes new content, lays it out and draws it. A row-mode
 *  DataTable body's clear() deletes the rows, which leave the table's list
 *  as they go (rowCount() 0, nothing selected); a ListBox's, a Menu's, a
 *  CollapsibleList's and a Board's delete their content. ScrollControl::clear() deleting everything in the inner panel
 *  would free parts their owners still point to; the ASAN tree catches a use
 *  of one.
 */
#include "headlessFixture.h"

#include <gweni/controls/board.h>
#include <gweni/controls/boardColumn.h>
#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/chart.h>
#include <gweni/controls/codeEditor.h>
#include <gweni/controls/collapsibleCategory.h>
#include <gweni/controls/collapsibleList.h>
#include <gweni/controls/dataTable.h>
#include <gweni/controls/label.h>
#include <gweni/controls/listBox.h>
#include <gweni/controls/logView.h>
#include <gweni/controls/markdownDocument.h>
#include <gweni/controls/markdownView.h>
#include <gweni/controls/menu.h>
#include <gweni/controls/reorderable.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/searchComboBox.h>
#include <gweni/controls/virtualList.h>
#include <gweni/dragAndDrop.h>
#include <gweni/inputHandler.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;

    Scene()
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        draganddrop::cancel();
        input::onMouseClicked(canvas, 0, false);
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void settle()
    {
        for(int i=0; i < 3; ++i)
            frame();
    }
};

std::vector<size_t> idsOf(const std::vector<controls::Base *> &controls)
{
    std::vector<size_t> ids;

    for(controls::Base *control : controls)
        ids.push_back(control->getControlId());
    return ids;
}

//! How many of \p ids still name a live control.
size_t alive(const std::vector<size_t> &ids)
{
    size_t count=0;

    for(size_t id : ids)
    {
        if(controls::Base::getControlById(id))
            ++count;
    }
    return count;
}

//! The ids of \p control's children (getChildren(): an inner panel's).
std::vector<size_t> childIds(controls::Base *control)
{
    std::vector<size_t> ids;

    for(controls::Base *child : control->getChildren())
        ids.push_back(child->getControlId());
    return ids;
}

//! The first control under \p root (itself included) of type \p T.
template<typename T>
T *findUnder(controls::Base *root)
{
    if(T *found=gweni_cast<T>(root))
        return found;
    for(controls::Base *child : root->getActualChildren())
    {
        if(T *found=findUnder<T>(child))
            return found;
    }
    return nullptr;
}

//! The shown pooled rows of \p list.
size_t shownRows(controls::VirtualList *list)
{
    size_t shown=0;

    for(controls::Base *row : list->getRows())
    {
        if(!row->hidden())
            ++shown;
    }
    return shown;
}

}//namespace

TEST_CASE("clear keeps parts: a VirtualList keeps its pool and shows new items")
{
    Scene scene;
    controls::VirtualList *list=scene.canvas->newChild<controls::VirtualList>();
    size_t binds=0;

    list->setBounds(10, 10, 200, 200);
    list->setRowBinder([&binds](controls::Base *, size_t) { ++binds; });
    list->setItemCount(1000);
    scene.settle();

    const std::vector<size_t> pool=idsOf(list->getRows());

    REQUIRE(!pool.empty());

    list->clear();
    scene.settle();
    CHECK(list->getItemCount() == 0);
    CHECK(alive(pool) == pool.size());
    CHECK(shownRows(list) == 0);

    binds=0;
    list->setItemCount(50);
    scene.settle();
    CHECK(binds > 0);
    CHECK(shownRows(list) > 0);
    CHECK(idsOf(list->getRows()) == pool);
}

TEST_CASE("clear keeps parts: a LogView keeps its pool and takes new rows")
{
    Scene scene;
    controls::LogView *log=scene.canvas->newChild<controls::LogView>();

    log->setBounds(10, 10, 300, 200);
    for(int i=0; i < 200; ++i)
        log->append(controls::LogRow("line "+std::to_string(i)));
    scene.settle();

    const std::vector<size_t> pool=idsOf(log->getRows());

    REQUIRE(!pool.empty());

    log->clear();
    scene.settle();
    CHECK(log->getItemCount() == 0);
    CHECK(alive(pool) == pool.size());

    for(int i=0; i < 20; ++i)
        log->append(controls::LogRow("again "+std::to_string(i)));
    scene.settle();
    CHECK(log->getItemCount() == 20);
    CHECK(shownRows(log) > 0);
}

TEST_CASE("clear keeps parts: a row-mode DataTable body's clear() deletes the table's rows")
{
    Scene scene;
    controls::DataTable *table=scene.canvas->newChild<controls::DataTable>();

    table->setBounds(10, 10, 400, 200);
    table->setColumnCount(2);
    for(int i=0; i < 12; ++i)
    {
        controls::DataTableRow *row=table->addRow();

        row->setCellText(0, "a");
        row->setCellText(1, "b");
    }
    table->setSelectedRow(table->getRow(3));
    scene.settle();

    std::vector<size_t> rows;

    for(controls::DataTableRow *row : table->getRows())
        rows.push_back(row->getControlId());

    table->getBody()->clear();
    scene.settle();
    CHECK(table->rowCount() == 0);
    CHECK(alive(rows) == 0);
    CHECK(table->getSelectedRow() == nullptr);

    table->addRow()->setCellText(0, "new");
    scene.settle();
    CHECK(table->rowCount() == 1);
    CHECK(!table->getRow(0)->hidden());
}

TEST_CASE("clear keeps parts: a source-mode DataTable body keeps its pool")
{
    Scene scene;
    controls::DataTable *table=scene.canvas->newChild<controls::DataTable>();
    size_t binds=0;

    table->setBounds(10, 10, 400, 200);
    table->setColumnCount(2);
    table->setRowBinder([&binds](controls::DataTableRow *row, size_t item)
        {
            ++binds;
            row->setCellText(0, std::to_string(item));
        });
    table->setItemCount(500);
    scene.settle();

    controls::VirtualList *body=table->getVirtualBody();

    REQUIRE(body);
    const std::vector<size_t> pool=idsOf(body->getRows());

    REQUIRE(!pool.empty());

    body->clear();
    scene.settle();
    CHECK(table->getItemCount() == 0);
    CHECK(alive(pool) == pool.size());

    binds=0;
    table->setItemCount(30);
    scene.settle();
    CHECK(binds > 0);
    CHECK(shownRows(body) > 0);
}

TEST_CASE("clear keeps parts: a CodeEditor keeps its pool and its document follows")
{
    Scene scene;
    controls::CodeEditor *editor=scene.canvas->newChild<controls::CodeEditor>();
    String text;

    for(int i=0; i < 300; ++i)
        text+="line "+std::to_string(i)+"\n";
    editor->setBounds(10, 10, 300, 200);
    editor->setText(text);
    scene.settle();

    const std::vector<size_t> pool=idsOf(editor->getRows());

    REQUIRE(!pool.empty());

    editor->clear();
    scene.settle();
    CHECK(editor->getText() == "");
    CHECK(editor->getItemCount() == editor->getDocument().lineCount());
    CHECK(alive(pool) == pool.size());

    editor->setText("one\ntwo\nthree");
    scene.settle();
    CHECK(editor->getItemCount() == 3);
    CHECK(shownRows(editor) == 3);
}

TEST_CASE("clear keeps parts: a MarkdownView keeps its document")
{
    Scene scene;
    controls::MarkdownView *view=scene.canvas->newChild<controls::MarkdownView>();

    view->setBounds(10, 10, 400, 300);
    view->setMarkdown("# Title\n\nA paragraph.\n\n- one\n- two\n");
    scene.settle();

    controls::MarkdownDocument *document=view->getDocument();
    const size_t documentId=document->getControlId();

    REQUIRE(!document->getChildren().empty());

    view->clear();
    scene.settle();
    CHECK(controls::Base::getControlById(documentId) == document);
    CHECK(view->getDocument() == document);
    CHECK(view->getMarkdown() == "");

    view->setMarkdown("Back again.\n");
    scene.settle();
    CHECK(!document->getChildren().empty());
}

TEST_CASE("clear keeps parts: a MarkdownCodeScroll keeps its code block's text")
{
    Scene scene;
    controls::MarkdownDocument *document=scene.canvas->newChild<controls::MarkdownDocument>();

    document->setBounds(10, 10, 300, 300);
    document->setMarkdown("```\nint x=1;\n```\n");
    scene.settle();

    controls::internal::MarkdownCodeScroll *scroll=
        findUnder<controls::internal::MarkdownCodeScroll>(document);

    REQUIRE(scroll);
    const std::vector<size_t> text=childIds(scroll);

    REQUIRE(!text.empty());

    scroll->clear();
    scene.settle();
    CHECK(alive(text) == text.size());

    document->setMarkdown("```\nint y=2;\n```\n");
    scene.settle();
    CHECK(alive(text) == text.size());
}

TEST_CASE("clear keeps parts: a ListBox, a Menu, a CollapsibleList and a Board delete their content and take more")
{
    Scene scene;

    SUBCASE("ListBox")
    {
        controls::ListBox *box=scene.canvas->newChild<controls::ListBox>();

        box->setBounds(10, 10, 200, 200);
        for(int i=0; i < 10; ++i)
            box->addItem("item");
        scene.settle();

        const std::vector<size_t> rows=childIds(box->getTable());

        REQUIRE(rows.size() == 10);
        box->clear();
        scene.settle();
        CHECK(alive(rows) == 0);

        box->addItem("again");
        scene.settle();
        CHECK(box->getTable()->getChildren().size() == 1);
    }

    SUBCASE("Menu")
    {
        controls::Menu *menu=scene.canvas->newChild<controls::Menu>();

        menu->setPos(10, 10);
        for(int i=0; i < 5; ++i)
            menu->addItem("item");
        scene.settle();

        const std::vector<size_t> items=childIds(menu);

        REQUIRE(items.size() == 5);
        menu->clear();
        scene.settle();
        CHECK(alive(items) == 0);

        menu->addItem("again");
        scene.settle();
        CHECK(menu->getChildren().size() == 1);
    }

    SUBCASE("CollapsibleList")
    {
        controls::CollapsibleList *list=scene.canvas->newChild<controls::CollapsibleList>();

        list->setBounds(10, 10, 200, 300);
        list->add("First")->add("one");
        list->add("Second")->add("two");
        scene.settle();

        const std::vector<size_t> categories=childIds(list);

        REQUIRE(categories.size() == 2);
        list->clear();
        scene.settle();
        CHECK(alive(categories) == 0);

        list->add("Third")->add("three");
        scene.settle();
        CHECK(list->getChildren().size() == 1);
    }

    SUBCASE("Board")
    {
        controls::Board *board=scene.canvas->newChild<controls::Board>();

        board->setBounds(0, 0, 640, 400);
        for(int c=0; c < 3; ++c)
        {
            controls::BoardColumn *column=board->newChild<controls::BoardColumn>();

            column->setText("Column");
            for(int i=0; i < 4; ++i)
                column->newChild<controls::Label>()->setText("card");
        }
        scene.settle();

        const std::vector<size_t> columns=childIds(board);

        REQUIRE(columns.size() == 3);
        board->clear();
        scene.settle();
        CHECK(alive(columns) == 0);

        board->newChild<controls::BoardColumn>()->setText("New");
        scene.settle();
        CHECK(board->getChildren().size() == 1);
    }
}

TEST_CASE("clear keeps parts: a reorderable ScrollControl keeps its drop indicator")
{
    Scene scene;
    controls::ScrollControl *list=scene.canvas->newChild<controls::ScrollControl>();

    list->setBounds(10, 10, 200, 300);
    list->setScroll(false, true);
    controls::CardReorder *reorder=controls::CardReorder::attach(list);

    const auto addCards=[&](int count)
    {
        std::vector<controls::Button *> cards;

        for(int i=0; i < count; ++i)
        {
            controls::Button *card=list->newChild<controls::Button>();

            card->setDock(DockPosition::Top);
            card->setHeight(30);
            cards.push_back(card);
        }
        return cards;
    };
    const auto dragAndCancel=[&](controls::Base *card)
    {
        const Point at=card->localPosToCanvas(Point(card->getWidth()/2, 8));

        scene.canvas->inputMouseMoved(at.x, at.y, 0, 0);
        scene.frame();
        input::onMouseClicked(scene.canvas, 0, true);
        scene.frame();
        scene.canvas->inputMouseMoved(at.x+6, at.y+20, 0, 0);
        scene.frame();
        const bool dragged=draganddrop::isDragging();

        draganddrop::cancel();
        input::onMouseClicked(scene.canvas, 0, false);
        scene.settle();
        return dragged;
    };

    std::vector<controls::Button *> cards=addCards(5);

    scene.settle();
    REQUIRE(dragAndCancel(cards[1]));

    controls::Base *indicator=reorder->getIndicator();

    REQUIRE(indicator);
    const size_t indicatorId=indicator->getControlId();
    const std::vector<size_t> veil=reorder->getSourceVeil()?
        std::vector<size_t>{reorder->getSourceVeil()->getControlId()}:std::vector<size_t>{};
    std::vector<size_t> cardIds;

    for(controls::Button *card : cards)
        cardIds.push_back(card->getControlId());

    list->clear();
    scene.settle();
    CHECK(alive(cardIds) == 0);
    CHECK(controls::Base::getControlById(indicatorId) == indicator);
    CHECK(reorder->getIndicator() == indicator);
    CHECK(alive(veil) == veil.size());

    // a new card's drag uses the kept indicator
    cards=addCards(3);
    scene.settle();
    CHECK(dragAndCancel(cards[0]));
    CHECK(reorder->getIndicator() == indicator);
}

TEST_CASE("clear keeps parts: a SearchComboBox's list keeps its options list")
{
    Scene scene;
    controls::SearchComboBox *box=scene.canvas->newChild<controls::SearchComboBox>();

    box->setBounds(10, 10, 200, 24);
    for(int i=0; i < 30; ++i)
        box->addOption("option "+std::to_string(i));
    box->openList();
    scene.settle();

    controls::internal::SearchComboBoxOptions *options=box->getOptionsList();

    REQUIRE(options);
    REQUIRE(box->getList());
    const size_t optionsId=options->getControlId();
    const std::vector<size_t> pool=idsOf(options->getRows());

    REQUIRE(!pool.empty());

    box->getList()->clear();
    scene.settle();
    CHECK(controls::Base::getControlById(optionsId) == options);
    CHECK(box->getOptionsList() == options);
    CHECK(alive(pool) == pool.size());

    // the list still lays its options out and shows them, opened again
    box->closeList();
    scene.settle();
    box->setOptions({{"one", ""}, {"two", ""}, {"three", ""}});
    box->openList();
    scene.settle();
    CHECK(box->isListOpen());
    CHECK(options->getItemCount() == 3);
    CHECK(shownRows(options) == 3);
}

TEST_CASE("clear keeps parts: a Chart's legend keeps its rows")
{
    Scene scene;
    controls::Chart *chart=scene.canvas->newChild<controls::Chart>();

    chart->setBounds(10, 10, 500, 300);
    const size_t low=chart->addSeries("low", controls::ChartSeriesType::Line);
    const size_t high=chart->addSeries("high", controls::ChartSeriesType::Line);

    chart->setSeriesPoints(low, {{0, 1}, {1, 2}});
    chart->setSeriesPoints(high, {{0, 3}, {1, 4}});
    scene.settle();

    REQUIRE(chart->getLegend());
    REQUIRE(chart->getLegendRow(1));
    const std::vector<size_t> rows{chart->getLegendRow(0)->getControlId(),
                                   chart->getLegendRow(1)->getControlId()};

    chart->getLegend()->clear();
    scene.settle();
    CHECK(alive(rows) == rows.size());
    CHECK(chart->getLegendRow(0)->getText() == "low");

    // a new series gets a row of its own, the old ones renamed with theirs
    const size_t third=chart->addSeries("third", controls::ChartSeriesType::Line);

    chart->setSeriesPoints(third, {{0, 5}, {1, 6}});
    chart->setSeriesName(low, "renamed");
    scene.settle();
    REQUIRE(chart->getLegendRow(2));
    CHECK(chart->getLegendRow(2)->getText() == "third");
    CHECK(chart->getLegendRow(0)->getText() == "renamed");
    CHECK(alive(rows) == rows.size());
}

/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  gweni_bench's scenes. Each builds its tree in code, so a ControlTest or
 *  Demo page can change without moving the numbers, and drives the same input
 *  every run. A new scene is a Scene subclass and one row in scenes().
 */
#include "bench.h"

#include <gweni/controls/button.h>
#include <gweni/controls/canvas.h>
#include <gweni/controls/chart.h>
#include <gweni/controls/checkBox.h>
#include <gweni/controls/codeEditor.h>
#include <gweni/controls/curveEditor.h>
#include <gweni/controls/dockSpace.h>
#include <gweni/controls/drawer.h>
#include <gweni/controls/groupBox.h>
#include <gweni/controls/hexView.h>
#include <gweni/controls/label.h>
#include <gweni/controls/listBox.h>
#include <gweni/controls/logView.h>
#include <gweni/controls/nodeGraph.h>
#include <gweni/controls/overlayPanel.h>
#include <gweni/controls/progressBar.h>
#include <gweni/controls/propertyGrid.h>
#include <gweni/controls/propertySlider.h>
#include <gweni/controls/reorderable.h>
#include <gweni/controls/scrollControl.h>
#include <gweni/controls/dataTable.h>
#include <gweni/controls/textBox.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/controls/thumbnailGrid.h>
#include <gweni/controls/sequencer.h>
#include <gweni/controls/terminal.h>
#include <gweni/controls/timeline.h>
#include <gweni/controls/treeControl.h>
#include <gweni/controls/treeTable.h>
#include <gweni/controls/verticalScrollBar.h>
#include <gweni/controls/virtualList.h>
#include <gweni/controls/windowControl.h>
#include <gweni/platforms/inputEvent.h>
#include <gweni/skin.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <algorithm>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>

namespace gweni
{
namespace bench
{

namespace
{

std::string format(const char *pattern, int value)
{
    char text[64];
    std::snprintf(text, sizeof(text), pattern, value);
    return text;
}

void moveMouse(SceneContext &ctx, Point &mouse, const Point &to)
{
    const Point delta=(mouse.x < 0) ? Point(0, 0) : Point(to.x-mouse.x, to.y-mouse.y);

    mouse=to;
    ctx.canvas->inputMouseMoved(to.x, to.y, delta.x, delta.y);
}

// At a fixed position and size whatever its content asks for, as ControlTest's
// scenarios place a control.
void place(controls::Base *control, int x, int y, int w, int h)
{
    control->setAlignment(Alignment::Absolute);
    control->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    control->setBounds(x, y, w, h);
}

// \a count Labels named "<prefix>NNNNN" on \a parent, in a grid of 100x20-unit
// cells \a columns wide from (x, y); rows past the parent's bottom are
// off-screen but still laid out.
std::vector<controls::Label *> labelGrid(controls::Base *parent, int count, int x, int y,
    int columns, const char *prefix)
{
    const int cellW=100, cellH=20;
    std::vector<controls::Label *> labels;
    labels.reserve(size_t(count));
    columns=std::max(columns, 1);

    for(int i=0; i<count; ++i)
    {
        controls::Label *label=parent->newChild<controls::Label>();
        label->setBounds(x+(i%columns)*cellW, y+(i/columns)*cellH, cellW-4, cellH-2);
        label->setText(prefix+format("%05d", i));
        labels.push_back(label);
    }
    return labels;
}

void setTarget(SceneContext &ctx, const Point &size, float scale)
{
    if(!ctx.setTarget)
        return;     // the primer canvas
    if(!ctx.setTarget(size, scale))
    {
        std::fprintf(stderr, "gweni_bench: could not make a %dx%d target at scale %g\n",
            size.x, size.y, double(scale));
        std::exit(EXIT_FAILURE);
    }
}

//-----------------------------------------------------------------------------
// build / idle: an N-item tree of mixed controls. Of every 20 items, 16 go in a
// grid of nested ScrollControls (6 Labels, 4 Buttons, 3 TextBoxes, 3
// CheckBoxWithLabels), 2 are ListBox rows and 2 TreeControl nodes. The grid is
// pages of 100 cells (4 columns, 25 rows of 26 units, taller than the page, so
// each page scrolls), each page an inner ScrollControl stacked in one outer
// ScrollControl on the left; the ListBox and the TreeControl (every 8th node a
// top-level node, the others its children, all expanded) sit on the right.
// Above them a bold title Label is the tree's second font (the skin's face and
// size, bold: below the SDF threshold, so an atlas of its own): its one run stays
// in one index chunk while the main font's runs take one chunk per 16383 glyph
// slots (1, 2 and 7 at N=1000, 3000 and 10000), so idle holds the debug text
// draw-list verify, which rebuilds each font's list into one shared scratch, to
// fonts whose chunk counts differ by more at a larger N (#481).
// N counts the items; the summary's controls= counts every control in the
// tree, their parts included.
//-----------------------------------------------------------------------------
enum class Item { Label, Button, TextBox, CheckBox, ListRow, TreeNode };

// The title's font. A Label keeps a pointer to its font and the scene is deleted
// before its canvas, so it lives as long as the process. Label::setFont(const
// Font &) loads nothing: the renderer makes its atlas when the title is first
// laid out, in a frame (the primer canvas's, which leaves it loaded, as it does
// the skin's font), not in Scene::build(), where the backends' own allocations
// for a new atlas would differ (backend_counters compares construct_allocs).
Font &titleFont()
{
    static Font font;
    return font;
}

const Item g_itemMix[20]=
{
    Item::Label, Item::Button, Item::TextBox, Item::CheckBox, Item::Label,
    Item::ListRow, Item::Label, Item::Button, Item::TextBox, Item::TreeNode,
    Item::Label, Item::CheckBox, Item::Button, Item::Label, Item::ListRow,
    Item::TextBox, Item::Label, Item::Button, Item::CheckBox, Item::TreeNode
};

class MixedTreeScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int pageCells=100;
        const int columns=4;
        const int cellW=150, cellH=26;
        const int rightX=920;
        const int top=30;

        Font &font=titleFont();
        font=ctx.canvas->getSkin()->getDefaultFont();
        font.bold=true;

        controls::Label *title=ctx.canvas->newChild<controls::Label>();
        title->setFont(font);
        title->setText(format("Mixed controls: %d items", ctx.n));
        title->setBounds(10, 6, 400, top-10);

        controls::ScrollControl *outer=ctx.canvas->newChild<controls::ScrollControl>();
        outer->setBounds(10, top, rightX-20, ctx.size.y-top-10);

        controls::ListBox *list=ctx.canvas->newChild<controls::ListBox>();
        list->setBounds(rightX, top, ctx.size.x-rightX-10, ctx.size.y/2-top-5);

        controls::TreeControl *tree=ctx.canvas->newChild<controls::TreeControl>();
        tree->setBounds(rightX, ctx.size.y/2+5, ctx.size.x-rightX-10, ctx.size.y/2-15);

        controls::ScrollControl *page=nullptr;
        controls::TreeNode *topNode=nullptr;
        int cells=0, listRows=0, treeNodes=0;

        for(int i=0; i<ctx.n; ++i)
        {
            const Item item=g_itemMix[i%20];

            if(item == Item::ListRow)
            {
                list->addItem(format("Row %05d", listRows++));
                continue;
            }
            if(item == Item::TreeNode)
            {
                if(treeNodes%8 == 0)
                    topNode=tree->addNode(format("Node %05d", treeNodes));
                else
                    topNode->addNode(format("Leaf %05d", treeNodes));
                ++treeNodes;
                continue;
            }

            const int cell=cells%pageCells;
            if(cell == 0)
            {
                const int pageIndex=cells/pageCells;
                page=outer->newChild<controls::ScrollControl>();
                page->setBounds(0, pageIndex*310, columns*cellW+20, 300);
            }
            ++cells;

            const Rect bounds((cell%columns)*cellW+4, (cell/columns)*cellH+4, cellW-10, cellH-4);
            controls::Base *control=nullptr;

            switch(item)
            {
            case Item::Label:
            {
                controls::Label *label=page->newChild<controls::Label>();
                label->setText(format("Label %05d", i));
                control=label;
                break;
            }
            case Item::Button:
            {
                controls::Button *button=page->newChild<controls::Button>();
                button->setText(format("Button %05d", i));
                control=button;
                break;
            }
            case Item::TextBox:
            {
                controls::TextBox *textBox=page->newChild<controls::TextBox>();
                textBox->setText(format("Text %05d", i));
                control=textBox;
                break;
            }
            case Item::CheckBox:
            {
                controls::CheckBoxWithLabel *check=page->newChild<controls::CheckBoxWithLabel>();
                check->label()->setText(format("Check %05d", i));
                check->checkBox()->setChecked(i%3 == 0);
                control=check;
                break;
            }
            case Item::ListRow:
            case Item::TreeNode:
                break;
            }

            control->setBounds(bounds);
        }

        tree->expandAll();
    }
};

//-----------------------------------------------------------------------------
// hover-sweep: a ListBox of N rows as tall as the canvas; each measured frame
// moves the mouse one row down, wrapping at the last row fully inside the
// list, so every frame one row loses the hover and the next gains it. The last
// warm-up frame puts the mouse on row 0.
//-----------------------------------------------------------------------------
class HoverSweepScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_list=ctx.canvas->newChild<controls::ListBox>();
        m_list->setBounds(10, 10, 400, ctx.size.y-20);

        m_rows.reserve(size_t(ctx.n));
        for(int i=0; i<ctx.n; ++i)
            m_rows.push_back(m_list->addItem(format("Row %05d", i)));
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1 || m_rows.empty())
            return;

        if(m_visible == 0)
            m_visible=visibleRows();

        // before any layout (--warmup 0) the rows have no size yet: step down
        // the list's top instead
        if(m_visible == 0)
        {
            const Point origin=m_list->localPosToCanvas(Point(0, 0));
            moveMouse(ctx, m_mouse, Point(origin.x+20, origin.y+4+frame+1));
            return;
        }

        controls::Base *row=m_rows[size_t((frame+1)%m_visible)];
        const Point at=row->localPosToCanvas(Point(20, row->getHeight()/2));
        moveMouse(ctx, m_mouse, at);
    }

private:
    // the rows from the top that lie wholly inside the list, at least 1 once
    // laid out
    int visibleRows()
    {
        const Point listTop=m_list->localPosToCanvas(Point(0, 0));
        const int listBottom=listTop.y+m_list->getHeight();
        int count=0;

        for(controls::Base *row : m_rows)
        {
            if(row->getHeight() <= 0)
                return 0;
            if(row->localPosToCanvas(Point(0, row->getHeight())).y > listBottom)
                break;
            ++count;
        }
        return std::max(count, 1);
    }

    controls::ListBox *m_list=nullptr;
    std::vector<controls::layout::TableRow *> m_rows;
    int m_visible=0;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// set-text: N Labels in a grid of 100x20-unit cells filling the canvas width
// (rows past the canvas's bottom are off-screen but still laid out); each
// measured frame K of them, spread over the whole set, get a new string of the
// same length.
//-----------------------------------------------------------------------------
class SetTextScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int cellW=100, cellH=20;
        const int columns=std::max(1, (ctx.size.x-20)/cellW);

        m_labels.reserve(size_t(ctx.n));
        for(int i=0; i<ctx.n; ++i)
        {
            controls::Label *label=ctx.canvas->newChild<controls::Label>();
            label->setBounds(10+(i%columns)*cellW, 10+(i/columns)*cellH, cellW-4, cellH-2);
            label->setText(format("L%05d -----", i));
            m_labels.push_back(label);
        }
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0 || m_labels.empty())
            return;

        const int count=int(m_labels.size());
        const int k=std::min(std::max(ctx.k, 1), count);
        const int stride=count/k;

        for(int j=0; j<k; ++j)
        {
            const int index=(j*stride+frame)%count;
            char text[32];
            std::snprintf(text, sizeof(text), "L%05d %05d", index, frame%100000);
            m_labels[size_t(index)]->setText(text);
        }
    }

private:
    std::vector<controls::Label *> m_labels;
};

//-----------------------------------------------------------------------------
// type: a focused TextBoxMultiline, 600 units wide and the canvas's height,
// holding N words of 6 characters in paragraphs of 12 words, so each paragraph
// wraps to two lines. The caret starts at the beginning of the middle
// paragraph; each measured frame types one letter there, and every fourth a
// Backspace instead, so the text grows by half a character a frame. The caret
// blinks on the stepped clock, the same in every run.
//-----------------------------------------------------------------------------
class TypeScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        String text;
        text.reserve(size_t(ctx.n)*7);
        for(int i=0; i<ctx.n; ++i)
        {
            text+=format("w%05d", i);
            if(i+1 < ctx.n)
                text+=(i%12 == 11) ? '\n' : ' ';
        }

        size_t middle=text.find('\n', text.size()/2);
        middle=(middle == String::npos) ? text.size()/2 : middle+1;

        m_box=ctx.canvas->newChild<controls::TextBoxMultiline>();
        place(m_box, 10, 10, 600, ctx.size.y-20);
        m_box->setText(text);
        m_box->setCursorPos(int(middle));
        m_box->setCursorend(int(middle));
        m_box->focus();
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0)
            return;

        if(frame%4 == 3)
        {
            ctx.canvas->inputModifierKey(keys::Backspace, true);
            ctx.canvas->inputModifierKey(keys::Backspace, false);
        }
        else
            ctx.canvas->inputCharacter(UnicodeChar('a'+frame%26));
    }

private:
    controls::TextBoxMultiline *m_box=nullptr;
};

//-----------------------------------------------------------------------------
// scroll: a ScrollControl the canvas's height holding N Buttons, one per
// 30-unit row. A wheel notch moves the bar by its nudge, 30 units of the
// content, as a fraction of the scrollable range (content - viewable), so a
// notch scrolls 30*(1 - viewable/content) units: about one row at large N
// (29.2 at N=1000), much less at small N. The last warm-up frame puts the
// mouse over it; each measured frame turns the wheel one notch down, and once
// the bar is at the bottom one notch up, until it is back at the top. It is
// placed at a fixed size, since a ScrollControl left to its own size asks for
// all its content (issue #57) and would not scroll.
//-----------------------------------------------------------------------------
class ScrollScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_scroll=ctx.canvas->newChild<controls::ScrollControl>();
        place(m_scroll, 10, 10, 400, ctx.size.y-20);
        m_scroll->setScroll(false, true);

        for(int i=0; i<ctx.n; ++i)
        {
            controls::Button *button=m_scroll->newChild<controls::Button>();
            button->setText(format("Row %05d", i));
            button->setBounds(0, i*30, 360, 28);
        }

        for(controls::Base *child : m_scroll->getActualChildren())
            if(controls::VerticalScrollBar *bar=dynamic_cast<controls::VerticalScrollBar *>(child))
                m_bar=bar;
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame == -1 || (frame == 0 && m_mouse.x < 0))
        {
            const Point origin=m_scroll->localPosToCanvas(Point(0, 0));
            moveMouse(ctx, m_mouse, Point(origin.x+100, origin.y+m_scroll->getHeight()/2));
        }
        if(frame < 0)
            return;

        // A notch one way, or the other at the end. The wheel reports a notch
        // used even when the bar is already at its end (it clamps and still
        // notifies), so the end is told by the bar's own amount, which the
        // wheel sets at once (the content moves in the next layout).
        const float before=m_bar ? m_bar->getScrolledAmount() : 0.0f;
        ctx.canvas->inputMouseWheel(-60*m_direction);
        if(m_bar && m_bar->getScrolledAmount() == before)
        {
            m_direction=-m_direction;
            ctx.canvas->inputMouseWheel(-60*m_direction);
        }
    }

private:
    controls::ScrollControl *m_scroll=nullptr;
    controls::VerticalScrollBar *m_bar=nullptr;
    Point m_mouse=Point(-1, -1);
    int m_direction=1;      // 1 down, -1 up
};

//-----------------------------------------------------------------------------
// vlist-variable-scroll: a VirtualList in variable mode filling the canvas's
// height, 400 wide, of N items of wrapped text from one to five lines (the
// default rows, wrapped, measured as Base::wrappedTextHeight at their width
// plus their padding), turned one wheel notch down per frame. The idle
// re-measure is off (budget 0), so a frame measures only the items it brings
// into view and does the same work at any N: N is the index's size alone.
//-----------------------------------------------------------------------------
class VariableListScrollScene: public Scene
{
public:
    static constexpr int PadX=6;
    static constexpr int PadY=3;

    void build(SceneContext &ctx) override
    {
        m_list=ctx.canvas->newChild<controls::VirtualList>();
        place(m_list, 10, 10, 400, ctx.size.y-20);
        m_list->setRemeasureBudget(0);
        m_list->setRowFactory([](controls::Base *parent)
            {
                auto *row=parent->newChild<controls::internal::VirtualListRow>();

                row->setWrap(true);
                row->setPadding(Padding(PadX, PadY, PadX, PadY));
                row->setTextPadding(Padding(0, 0, 0, 0));
                return row;
            });
        m_list->setRowBinder([](controls::Base *row, size_t index)
            {
                if(controls::Label *label=dynamic_cast<controls::Label *>(row))
                    label->setText(itemText(index));
            });
        m_list->setItemMeasurer([this](size_t index, int width)
            {
                return m_list->wrappedTextHeight(m_list->getSkin()->getDefaultFont(), itemText(index),
                    width-2*PadX)+2*PadY;
            });
        m_list->setItemCount(size_t(ctx.n));
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame == -1 || (frame == 0 && m_mouse.x < 0))
        {
            const Point origin=m_list->localPosToCanvas(Point(0, 0));
            moveMouse(ctx, m_mouse, Point(origin.x+100, origin.y+m_list->getHeight()/2));
        }
        if(frame >= 0)
            ctx.canvas->inputMouseWheel(-60);
    }

private:
    // Item i: its number and 2 to 61 words, so one to five lines at 400 units
    static std::string itemText(size_t index)
    {
        static const char *const words[]={"variable", "height", "rows", "of", "wrapped", "text", "each",
            "measured", "as", "it", "comes", "into", "view"};
        const size_t count=2+(index*2654435761u>>5)%((index%4 == 0)?60:12);
        std::string text=format("Item %05d:", int(index));

        for(size_t i=0; i < count; ++i)
            text+=std::string(" ")+words[(index*7+i*3)%13];
        return text;
    }

    controls::VirtualList *m_list=nullptr;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// drag: N Labels in a grid filling the canvas, and over them one 360x300
// WindowControl holding a fixed 40 controls (20 Labels and 20 Buttons), so the
// moving subtree is the same at any N. The last warm-up frame presses on its
// title bar; each measured frame drags it 3 units right and 2 down (left and
// up for the next 30 frames, and so on), and the last one releases it.
//-----------------------------------------------------------------------------
class DragScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        labelGrid(ctx.canvas, ctx.n, 10, 10, (ctx.size.x-20)/100, "L");

        m_window=ctx.canvas->newChild<controls::WindowControl>();
        m_window->setTitle("Dragged");
        place(m_window, 200, 150, 360, 300);

        for(int i=0; i<40; ++i)
        {
            const Rect cell((i%2)*170+4, (i/2)*26+4, 160, 22);
            if(i%4 < 2)
            {
                controls::Label *label=m_window->newChild<controls::Label>();
                label->setText(format("Inside %02d", i));
                label->setBounds(cell);
            }
            else
            {
                controls::Button *button=m_window->newChild<controls::Button>();
                button->setText(format("Button %02d", i));
                button->setBounds(cell);
            }
        }
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1)
            return;

        // 40,12 from the window's corner is on its title bar, left of the
        // close button
        if(!m_pressed)
        {
            moveMouse(ctx, m_mouse, m_window->localPosToCanvas(Point(0, 0))+Point(40, 12));
            ctx.canvas->inputMouseButton(0, true);
            m_pressed=true;
        }
        if(frame < 0)
            return;

        const int sign=((frame/30)%2 == 0) ? 1 : -1;
        moveMouse(ctx, m_mouse, m_mouse+Point(3*sign, 2*sign));

        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }

private:
    controls::WindowControl *m_window=nullptr;
    Point m_mouse=Point(-1, -1);
    bool m_pressed=false;
};

//-----------------------------------------------------------------------------
// translucent-drag: drag's scene with the Window's surfaces (focused and not)
// at alpha 0xb0 for the scene's life, so the renderer's sorted pass draws the
// Window over the Labels it covers, which show through it. Each frame moves the
// Window, so the pass's set and schedule are built again every frame from the
// cells the Window covers: what it overlaps, the same at any N.
//-----------------------------------------------------------------------------
class TranslucentDragScene: public DragScene
{
public:
    TranslucentDragScene()
        : m_window(skin::textured::tokyonight::Window)
        , m_windowInactive(skin::textured::tokyonight::WindowInact)
    {
        for(skin::textured::tokyonight::Surface *surface:
            {&skin::textured::tokyonight::Window, &skin::textured::tokyonight::WindowInact})
        {
            surface->top.a=0xb0;
            surface->bottom.a=0xb0;
        }
    }
    ~TranslucentDragScene() override
    {
        skin::textured::tokyonight::Window=m_window;
        skin::textured::tokyonight::WindowInact=m_windowInactive;
    }

private:
    const skin::textured::tokyonight::Surface m_window;
    const skin::textured::tokyonight::Surface m_windowInactive;
};

//-----------------------------------------------------------------------------
// opacity-step: N Labels and, over them, a GroupBox panel of a fixed 40
// controls (Labels and Buttons, as drag's Window holds) whose opacity
// (Base::setOpacity) steps each frame through 0.3 .. 0.9, never 1, so every
// frame draws the panel's 41 controls again at a new level and the sorted
// pass draws the panel over the Labels under it: what changes is the panel,
// the same at any N, and nothing is laid out.
//-----------------------------------------------------------------------------
class OpacityStepScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        labelGrid(ctx.canvas, ctx.n, 10, 10, (ctx.size.x-20)/100, "L");

        m_panel=ctx.canvas->newChild<controls::GroupBox>();
        m_panel->setText("Panel");
        m_panel->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        place(m_panel, 200, 150, 360, 560);

        for(int i=0; i<40; ++i)
        {
            const Rect cell((i%2)*170+4, (i/2)*26+4, 160, 22);
            if(i%4 < 2)
            {
                controls::Label *label=m_panel->newChild<controls::Label>();
                label->setText(format("Inside %02d", i));
                label->setBounds(cell);
            }
            else
            {
                controls::Button *button=m_panel->newChild<controls::Button>();
                button->setText(format("Button %02d", i));
                button->setBounds(cell);
            }
        }
    }

    void step(SceneContext &, int frame) override
    {
        // the warm-up frames too, so the first measured frame is a step
        // like every other
        const int at=(frame+64)%7;

        m_panel->setOpacity(0.3f+0.1f*at, 0.9f-0.1f*at);
    }

private:
    controls::GroupBox *m_panel=nullptr;
};

//-----------------------------------------------------------------------------
// tree-toggle: a TreeControl the canvas's height with N nodes, all expanded.
// The second top-level node holds 50 leaves; the rest are groups of 10 (a
// top-level node, 3 children, 2 leaves under each). Measured frames alternate
// collapsing and expanding the second node, which hides or shows its 50
// leaves and moves every node below it.
//-----------------------------------------------------------------------------
class TreeToggleScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_tree=ctx.canvas->newChild<controls::TreeControl>();
        place(m_tree, 10, 10, 500, ctx.size.y-20);

        int made=0;
        auto group=[&](controls::TreeNode *top)
        {
            for(int c=0; c<3 && made < ctx.n; ++c)
            {
                controls::TreeNode *child=top->addNode(format("Child %05d", made++));
                for(int l=0; l<2 && made < ctx.n; ++l)
                    child->addNode(format("Leaf %05d", made++));
            }
        };

        group(m_tree->addNode(format("Node %05d", made++)));

        if(made < ctx.n)
        {
            m_toggle=m_tree->addNode(format("Toggle %05d", made++));
            for(int l=0; l<50 && made < ctx.n; ++l)
                m_toggle->addNode(format("Leaf %05d", made++));
        }

        while(made < ctx.n)
            group(m_tree->addNode(format("Node %05d", made++)));

        m_tree->expandAll();
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0 || !m_toggle)
            return;

        if(frame%2 == 0)
            m_toggle->close();
        else
            m_toggle->open();
    }

private:
    controls::TreeControl *m_tree=nullptr;
    controls::TreeNode *m_toggle=nullptr;
};

//-----------------------------------------------------------------------------
// tree-table-toggle: a TreeTable filling the canvas's height, three columns,
// with N nodes: an expanded first root holding 3 leaves, the second root, the
// toggle, holding 50 leaves and expanded, and the rest roots of their own, all
// shown, so the visible rows are about N. Measured frames alternate collapsing
// and expanding the toggle: its 50 rows leave or come back in the flattened
// index (the entries after them moved, about N of them) and the rows on screen
// below it are bound again, the same rows at any N.
//-----------------------------------------------------------------------------
class TreeTableToggleScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        using controls::TreeTable;

        m_table=ctx.canvas->newChild<TreeTable>();
        place(m_table, 10, 10, 600, ctx.size.y-20);
        m_table->setColumnCount(3);
        m_table->setColumnCaption(0, "Name");
        m_table->setColumnCaption(1, "Size");
        m_table->setColumnCaption(2, "Modified");
        m_table->setColumnWidth(0, 300);

        size_t made=0;
        const size_t n=static_cast<size_t>(std::max(ctx.n, 0));

        if(made < n)
            m_table->addNode(TreeTable::Root, made++);
        for(int i=0; i < 3 && made < n; ++i)
            m_table->addNode(0, made++);
        if(made < n)
        {
            m_toggle=made;
            m_table->addNode(TreeTable::Root, made++);
            for(int i=0; i < 50 && made < n; ++i)
                m_table->addNode(m_toggle, made++);
        }
        while(made < n)
            m_table->addNode(TreeTable::Root, made++);

        m_table->setNodeBinder([](controls::DataTableRow *row, size_t id, size_t depth)
            {
                row->setCellText(0, format("Node %06d", static_cast<int>(id)));
                row->setCellText(1, format("%d", static_cast<int>(depth)));
                row->setCellText(2, "2026-11-14 12:00");
            });
        m_table->setExpanded(0, true);
        m_table->setExpanded(m_toggle, true);
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0 || m_toggle == controls::TreeTable::NoNode)
            return;

        m_table->setExpanded(m_toggle, frame%2 != 0);
    }

private:
    controls::TreeTable *m_table=nullptr;
    size_t m_toggle=controls::TreeTable::NoNode;
};

//-----------------------------------------------------------------------------
// tree-table-insert: a TreeTable filling the canvas's height, three columns,
// with N nodes: an expanded first root holding 50 leaves and the rest roots of
// their own, all shown. Every frame, the warm-up's included (so a store or
// index that grows does it before the measured frames), alternates inserting a
// leaf under the first root at index 10, on screen, and removing it again: the
// flattened index takes or gives one entry (a memmove of the entries after
// it) and the rows on screen below it are bound again, the same rows at any N.
//-----------------------------------------------------------------------------
class TreeTableInsertScene: public Scene
{
public:
    static constexpr size_t Added=size_t(1)<<30;

    void build(SceneContext &ctx) override
    {
        using controls::TreeTable;

        m_table=ctx.canvas->newChild<TreeTable>();
        place(m_table, 10, 10, 600, ctx.size.y-20);
        m_table->setColumnCount(3);
        m_table->setColumnCaption(0, "Name");
        m_table->setColumnCaption(1, "Size");
        m_table->setColumnCaption(2, "Modified");
        m_table->setColumnWidth(0, 300);

        size_t made=0;
        const size_t n=static_cast<size_t>(std::max(ctx.n, 0));

        if(made < n)
            m_table->addNode(TreeTable::Root, made++);
        for(int i=0; i < 50 && made < n; ++i)
            m_table->addNode(0, made++);
        while(made < n)
            m_table->addNode(TreeTable::Root, made++);

        m_table->setNodeBinder([](controls::DataTableRow *row, size_t id, size_t depth)
            {
                row->setCellText(0, id == Added?String("Added node"):format("Node %06d", static_cast<int>(id)));
                row->setCellText(1, format("%d", static_cast<int>(depth)));
                row->setCellText(2, "2026-11-14 12:00");
            });
        m_table->setExpanded(0, true);
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(!m_table->getNode(0))
            return;
        if(m_table->getNode(Added))
            m_table->removeNode(Added);
        else if(frame%2 == 0)
            m_table->insertNode(0, 10, Added);
    }

private:
    controls::TreeTable *m_table=nullptr;
};

//-----------------------------------------------------------------------------
// tree-relabel: a TreeControl with an open node of 10 leaves and a closed node
// holding N leaves. Measured frames give the closed node a new label of the
// same length. Its rows count in its width though it is closed, and are
// measured again only when one of them changed, so a frame enters the same
// controls at any N.
//-----------------------------------------------------------------------------
class TreeRelabelScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_tree=ctx.canvas->newChild<controls::TreeControl>();
        place(m_tree, 10, 10, 500, ctx.size.y-20);

        controls::TreeNode *open=m_tree->addNode("Open");

        for(int l=0; l<10; ++l)
            open->addNode(format("Leaf %05d", l));
        open->open();

        m_closed=m_tree->addNode(format("Closed %05d", 0));
        for(int l=0; l<ctx.n; ++l)
            m_closed->addNode(format("Row %05d", l));
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0)
            return;

        m_closed->setText(format("Closed %05d", frame+1));
    }

private:
    controls::TreeControl *m_tree=nullptr;
    controls::TreeNode *m_closed=nullptr;
};

//-----------------------------------------------------------------------------
// add-remove: N Labels in a grid filling the canvas width. Each measured frame
// removes the oldest Label (deleted outright on even frames, delayedDelete()
// on odd ones) and adds a new one in its cell, as the canvas's last child; both
// change the tree order, so the next update phase renumbers z: its walk enters
// the canvas and the new Label, passing the clean ones, and relabels only the
// new Label (a removal leaves a gap, and walks nothing).
//-----------------------------------------------------------------------------
class AddRemoveScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const std::vector<controls::Label *> labels=labelGrid(ctx.canvas, ctx.n, 10, 10,
            (ctx.size.x-20)/100, "L");
        m_labels.assign(labels.begin(), labels.end());
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0 || m_labels.empty())
            return;

        controls::Label *oldest=m_labels.front();
        m_labels.pop_front();
        const Rect cell=oldest->getBounds();

        if(frame%2 == 0)
            delete oldest;
        else
            oldest->delayedDelete();

        controls::Label *label=ctx.canvas->newChild<controls::Label>();
        label->setBounds(cell);
        label->setText(format("A%05d -----", frame%100000));
        m_labels.push_back(label);
    }

private:
    std::deque<controls::Label *> m_labels;
};

//-----------------------------------------------------------------------------
// bring-to-front: 8 overlapping 420x320 WindowControls, cascaded 60 units
// right and 40 down, holding N Labels between them (a grid of 4 columns in
// each; most rows lie below the window and are clipped). Each measured frame
// brings the next window to the front, starting with the bottom one, which
// changes the tree order and renumbers z over the whole tree.
//-----------------------------------------------------------------------------
class BringToFrontScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int windows=8;

        for(int w=0; w<windows; ++w)
        {
            controls::WindowControl *window=ctx.canvas->newChild<controls::WindowControl>();
            window->setTitle(format("Window %d", w));
            place(window, 20+w*60, 20+w*40, 420, 320);

            const int count=ctx.n/windows+((w < ctx.n%windows) ? 1 : 0);
            labelGrid(window, count, 4, 4, 4, format("W%d.", w).c_str());
            m_windows.push_back(window);
        }
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0)
            return;

        m_windows[size_t(frame)%m_windows.size()]->bringToFront();
    }

private:
    std::vector<controls::WindowControl *> m_windows;
};

//-----------------------------------------------------------------------------
// resize: the build tree; measured frames alternate the canvas between 3/4 of
// --size and --size, with the offscreen target and the renderer's view
// resized to match, as a window's framebuffer-size callback does. A new size
// invalidates only the canvas's children, which this tree places at fixed
// bounds, so the layout enters a few controls at any N (#578); the canvas's
// clip region changes with it, so every control is rendered again, which is
// what makes the scene linear.
//-----------------------------------------------------------------------------
class ResizeScene: public MixedTreeScene
{
public:
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0)
            return;

        const Point size=(frame%2 == 0) ? Point(ctx.size.x*3/4, ctx.size.y*3/4) : ctx.size;
        setTarget(ctx, size, 1.0f);
    }
};

//-----------------------------------------------------------------------------
// scale: the build tree; measured frames step Canvas::setScale through 1.5, 2
// and 1, the canvas keeping its logical size and the target and the view
// resized to it in device pixels, as a window's content-scale callback does.
// Every text run is laid out again at the new scale.
//-----------------------------------------------------------------------------
class ScaleScene: public MixedTreeScene
{
public:
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0)
            return;

        const float scales[]={1.5f, 2.0f, 1.0f};
        setTarget(ctx, ctx.size, scales[frame%3]);
    }
};

//-----------------------------------------------------------------------------
// nested-resize: K containers nested in a chain, each docked Center (filling) in the one
// above it (the first in the canvas), the innermost and every third one out
// from it a ScrollControl scrolling vertically only (its inner panel the
// viewport's width, so its contents are resized with it), the others plain
// panels; the innermost holds N Labels docked Top, which overflow it and
// scroll. Measured frames alternate the canvas between 3/4 of --size and
// --size, as resize does, so every container and every Label gets a new width
// each frame: the work of a resize at depth K. --k is the depth (default 8).
//-----------------------------------------------------------------------------
class NestedResizeScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int depth=std::max(ctx.k, 1);
        controls::Base *parent=ctx.canvas;

        for(int level=0; level<depth; ++level)
        {
            controls::Base *container;

            if((depth-1-level)%3 == 0)
            {
                controls::ScrollControl *scroll=parent->newChild<controls::ScrollControl>();
                scroll->setScroll(false, true);
                container=scroll;
            }
            else
                container=parent->newChild<controls::Base>();

            container->setDock(DockPosition::Center);
            container->setPadding(Padding(2, 2, 2, 2));
            parent=container;
        }

        for(int i=0; i<ctx.n; ++i)
        {
            controls::Label *label=parent->newChild<controls::Label>();
            label->setDock(DockPosition::Top);
            label->setText(format("Label %05d", i));
        }
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0)
            return;

        const Point size=(frame%2 == 0) ? Point(ctx.size.x*3/4, ctx.size.y*3/4) : ctx.size;
        setTarget(ctx, size, 1.0f);
    }
};

//-----------------------------------------------------------------------------
// animate: N idle Labels in a grid left of a column holding K indeterminate
// ProgressBars and a focused TextBox, the clock stepping 1/60 s per frame: the
// bars' segments move every frame and the caret blinks. No input. The caret
// stays lit for 1.5 s (90 frames) after the focus before it starts to blink,
// so the scene warms up for 90 frames by default; its 60 measured frames then
// hold blink edges (measured frames 1 and 32).
//-----------------------------------------------------------------------------
class AnimateScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int columnX=ctx.size.x-320;

        labelGrid(ctx.canvas, ctx.n, 10, 10, (columnX-20)/100, "L");

        controls::TextBox *box=ctx.canvas->newChild<controls::TextBox>();
        place(box, columnX, 10, 300, 24);
        box->setText("Caret");
        box->focus();

        for(int i=0; i<std::max(ctx.k, 1); ++i)
        {
            controls::ProgressBar *bar=ctx.canvas->newChild<controls::ProgressBar>();
            place(bar, columnX, 44+i*24, 300, 18);
            bar->setIndeterminate(true);
        }
    }
};

//-----------------------------------------------------------------------------
// hidden-pages: a fixed header row of 20 Buttons built first, K pages holding N
// Buttons between them (the first N%K pages one more), and a fixed footer row of
// 20 Buttons built last, each page filling the canvas between the rows with its
// Buttons in a grid of 60x20-unit cells (rows past the page's bottom are
// clipped but still drawn). Every control is drawn shown in the first frame, so
// the pages' primitive slots lie between the header's and the footer's, and the
// second frame hides the pages, as a TabControl leaves the pages switched away
// from. Each frame then hovers the next header Button. The shown slots are at
// both ends of the mirror, so a chunk drawn up to its last shown slot covers
// every hidden one below it (#508).
//-----------------------------------------------------------------------------
class HiddenPagesScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int rowH=30, cellW=60, cellH=20;
        const int pages=std::max(ctx.k, 1);
        const int columns=std::max(ctx.size.x/cellW, 1);

        m_header=buttonRow(ctx, 5, "H");
        for(int page=0, built=0; page<pages; ++page)
        {
            const int count=ctx.n/pages+((page < ctx.n%pages) ? 1 : 0);
            controls::Base *host=ctx.canvas->newChild<controls::Base>();

            place(host, 0, rowH+5, ctx.size.x, ctx.size.y-2*(rowH+5));
            for(int i=0; i<count; ++i, ++built)
            {
                controls::Button *button=host->newChild<controls::Button>();
                place(button, (i%columns)*cellW, (i/columns)*cellH, cellW-4, cellH-2);
                button->setText(format("P%05d", built));
            }
            m_pages.push_back(host);
        }
        buttonRow(ctx, ctx.size.y-rowH, "F");
    }

    void step(SceneContext &ctx, int /*frame*/) override
    {
        // the first frame draws the pages shown; the second hides them
        if(m_steps++ == 1)
        {
            for(controls::Base *page : m_pages)
                page->hide();
        }

        controls::Base *button=m_header[m_hovered++%m_header.size()];
        moveMouse(ctx, m_mouse, button->localPosToCanvas(Point(button->getWidth()/2, button->getHeight()/2)));
    }

private:
    std::vector<controls::Base *> buttonRow(SceneContext &ctx, int y, const char *prefix)
    {
        const int count=20, w=std::max(ctx.size.x/count, 8);
        std::vector<controls::Base *> row;

        for(int i=0; i<count; ++i)
        {
            controls::Button *button=ctx.canvas->newChild<controls::Button>();
            place(button, i*w, y, w-4, 24);
            button->setText(prefix+format("%02d", i));
            row.push_back(button);
        }
        return row;
    }

    std::vector<controls::Base *> m_header;
    std::vector<controls::Base *> m_pages;
    int m_steps=0;
    size_t m_hovered=0;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// hidden-gaps: N Buttons in a grid of 60x20-unit cells over the canvas (rows
// past its bottom clipped but still drawn), all drawn shown in the first frame;
// the second hides every one but each (K+1)-th, so the primitive slots are runs
// of one shown slot between gaps of K hidden ones, N/(K+1) runs in all. No
// input after that. What a range costs against what a hidden slot in a merged
// gap costs is measured here, with --range-gap and --range-cap (#508).
//-----------------------------------------------------------------------------
class HiddenGapsScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int cellW=60, cellH=20;
        const int columns=std::max(ctx.size.x/cellW, 1);

        m_gap=std::max(ctx.k, 1);
        for(int i=0; i<ctx.n; ++i)
        {
            controls::Button *button=ctx.canvas->newChild<controls::Button>();
            place(button, (i%columns)*cellW, (i/columns)*cellH, cellW-4, cellH-2);
            button->setText(format("G%05d", i));
            m_buttons.push_back(button);
        }
    }

    void step(SceneContext &/*ctx*/, int /*frame*/) override
    {
        // the first frame draws every Button shown; the second hides the gaps
        if(m_steps++ != 1)
            return;
        for(size_t i=0; i<m_buttons.size(); ++i)
        {
            if(i%size_t(m_gap+1) != 0)
                m_buttons[i]->hide();
        }
    }

private:
    std::vector<controls::Base *> m_buttons;
    int m_gap=1;
    int m_steps=0;
};

//-----------------------------------------------------------------------------
// clipped-scroll: six fixed 400x200 ScrollControls tiled 3x2 in the middle of
// the canvas, holding N 30-unit Button rows between them, each scrolled to its
// content's middle, so the rows above and below each viewport reach the
// canvas's edges: on the framebuffer, but outside their clip box. No input:
// the measured frames are settled, and what they cost is the draws alone,
// which rasterise those rows only for the fragment shaders' clip test to
// discard them (#570; --clip-cull off and on).
//-----------------------------------------------------------------------------
class ClippedScrollScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        const int columns=3, rows=2, boxW=400, boxH=200, gap=20, rowH=30;
        const int count=columns*rows;
        const int left=(ctx.size.x-(columns*boxW+(columns-1)*gap))/2;
        const int top=(ctx.size.y-(rows*boxH+(rows-1)*gap))/2;

        for(int box=0; box<count; ++box)
        {
            controls::ScrollControl *scroll=ctx.canvas->newChild<controls::ScrollControl>();
            place(scroll, left+(box%columns)*(boxW+gap), top+(box/columns)*(boxH+gap), boxW, boxH);
            scroll->setScroll(false, true);

            // N rows between them, the first boxes taking the remainder
            const int boxRows=ctx.n/count+((box < ctx.n%count) ? 1 : 0);
            for(int i=0; i<boxRows; ++i)
            {
                controls::Button *button=scroll->newChild<controls::Button>();
                button->setText(format("Row %05d", i));
                button->setBounds(0, i*rowH, 360, rowH-2);
            }
            // clamped to the content by the first pass
            scroll->setVerticalScrollOffset((boxRows*rowH-boxH)/2);
        }
    }
};

}//namespace

const char *scalingName(Scaling scaling)
{
    return (scaling == Scaling::Local) ? "local" : "linear";
}

//-----------------------------------------------------------------------------
// graph-drag / graph-marquee / graph-pan / graph-zoom: a NodeGraph filling the
// canvas at zoom 1, holding N nodes in a grid of ceil(sqrt(N)) columns 200
// graph units apart and rows 140 apart, from 100 units below the graph's top
// (the band above them is empty space). Each node is a title, an input and an
// output pin and a Label body, and each node's output is linked by a Bezier to
// the next node's input in its row. Only the top-left few rows and columns
// are on screen; the rest are laid out and drawn (no culling) off it.
//-----------------------------------------------------------------------------
class GraphScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_graph=ctx.canvas->newChild<controls::NodeGraph>();
        place(m_graph, 0, 0, ctx.size.x, ctx.size.y);

        const int columns=std::max(1, int(std::ceil(std::sqrt(double(std::max(ctx.n, 1))))));
        controls::Pin *previous=nullptr;

        for(int i=0; i<ctx.n; ++i)
        {
            const int column=i%columns;
            controls::Node *node=m_graph->addNode(format("Node %05d", i),
                Point(20+column*200, 100+(i/columns)*140));
            controls::Pin *in=node->addPin(controls::PinDirection::Input, "In");
            controls::Pin *out=node->addPin(controls::PinDirection::Output, "Out");
            controls::Label *body=node->newChild<controls::Label>();

            body->setDock(DockPosition::Top);
            body->setText(format("Value %05d", i));
            if(previous && (column != 0))
                m_graph->addLink(previous, in);
            previous=out;
            if(i == 0)
                m_first=node;
        }
    }

protected:
    controls::NodeGraph *m_graph=nullptr;
    controls::Node *m_first=nullptr;
    Point m_mouse=Point(-1, -1);
};

// graph-drag: the first node dragged by its title bar, pressed in the last
// warm-up frame and released in the last measured one, 3 and 2 units a frame,
// turning back every 10: it and its one link move, nothing else.
class GraphDragScene: public GraphScene
{
public:
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1)
            return;

        if(!m_pressed)
        {
            controls::Base *bar=m_first->getTitleBar();

            moveMouse(ctx, m_mouse, bar->localPosToCanvas(Point(bar->getWidth()/2, bar->getHeight()/2)));
            ctx.canvas->inputMouseButton(0, true);
            m_pressed=true;
        }
        if(frame < 0)
            return;

        const int sign=((frame/10)%2 == 0) ? 1 : -1;
        moveMouse(ctx, m_mouse, m_mouse+Point(3*sign, 2*sign));

        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }

private:
    bool m_pressed=false;
};

// graph-marquee: a left drag from the empty band above the grid, pressed in the
// last warm-up frame and grown 6 and 4 units a frame down over the first node
// and its link, held: the marquee's slots and those of the items it
// (de)selects, nothing else.
class GraphMarqueeScene: public GraphScene
{
public:
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1)
            return;

        if(!m_pressed)
        {
            moveMouse(ctx, m_mouse, m_graph->localPosToCanvas(Point(30, 40)));
            ctx.canvas->inputMouseButton(0, true);
            m_pressed=true;
        }
        if(frame < 0)
            return;

        // held through the last frame: the release's hover hit-test walks
        // the graph's nodes and links to find what is under the mouse, every
        // one of them with no spatial index (v1), so it is not a local cost
        moveMouse(ctx, m_mouse, m_mouse+Point(6, 4));
    }

private:
    bool m_pressed=false;
};

// graph-pan: a right drag on the empty band, pressed in the last warm-up frame,
// 5 and 3 units a frame, turning back every 10: every node's slots move, with
// no layout pass.
class GraphPanScene: public GraphScene
{
public:
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1)
            return;

        if(!m_pressed)
        {
            moveMouse(ctx, m_mouse, m_graph->localPosToCanvas(Point(600, 40)));
            ctx.canvas->inputMouseButton(1, true);
            // past the pan's threshold before the measured frames
            moveMouse(ctx, m_mouse, m_mouse+Point(10, 0));
            m_pressed=true;
        }
        if(frame < 0)
            return;

        const int sign=((frame/10)%2 == 0) ? 1 : -1;
        moveMouse(ctx, m_mouse, m_mouse+Point(5*sign, 3*sign));
        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(1, false);
    }

private:
    bool m_pressed=false;
};

// graph-zoom: the wheel a notch in and a notch out in turn over the empty band:
// every node's slots move and every run is drawn at a new size, with no layout
// pass.
class GraphZoomScene: public GraphScene
{
public:
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0)
            return;

        if(frame == 0)
            moveMouse(ctx, m_mouse, m_graph->localPosToCanvas(Point(600, 40)));
        ctx.canvas->inputMouseWheel((frame%2 == 0) ? 60 : -60);
    }
};

//-----------------------------------------------------------------------------
// code-edit and code-scroll: a CodeEditor with line numbers, 600 wide and the
// canvas's height, highlighted as YAML, over a generated N-line YAML document:
// blocks of 8 lines, a top-level key ("agent_<block>:") and 7 indented ones,
// every line's text a function of its index alone, so the lines on screen are
// the same strings at any N. Only the lines on screen are controls.
//-----------------------------------------------------------------------------
String codeDocument(int lines)
{
    static const char *const keys[]={"  model: opus", "  host: worker-3", "  tags: [ui, text]",
        "  limits:", "    tokens: 12000", "    minutes: 30", "  enabled: true"};
    String text;

    text.reserve(size_t(lines)*18);
    for(int i=0; i < lines; ++i)
    {
        if(i > 0)
            text+='\n';
        if(i%8 == 0)
            text+=format("agent_%d:", i/8);
        else
            text+=keys[i%8-1];
    }
    return text;
}

class CodeEditorScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_editor=ctx.canvas->newChild<controls::CodeEditor>();
        place(m_editor, 10, 10, 600, ctx.size.y-20);
        m_editor->setLineNumbers(true);
        m_editor->setLanguage("yaml");
        m_editor->setText(codeDocument(ctx.n));
    }

protected:
    controls::CodeEditor *m_editor=nullptr;
};

// code-edit: the caret before the ':' of a top-level key near line 500 (the
// middle at N=1000; the same line, and so the same strings and line numbers
// on screen, at any larger N, with every line past it still in the
// document), the editor focused. Each measured frame is one edit there, in a
// cycle of 10: two letters typed into the key, Return (the key has no
// indent, so the new line holds the ':'), a Backspace that joins the two
// lines again, two letters, Ctrl+Z (undoing them), a letter, then End and
// " |", which opens a block scalar (the key's 7 indented lines below it in
// the block, the next key ending it: the state its line ends in changed),
// and two Backspaces and Left, which close it and put the caret back before
// the ':'. The view is scrolled in the warm-up so that the line is 20 lines
// down it. The caret blinks on the stepped clock, the same in every run.
class CodeEditScene: public CodeEditorScene
{
public:
    void build(SceneContext &ctx) override
    {
        CodeEditorScene::build(ctx);

        m_line=size_t(std::min(500, ctx.n/2)/8*8);
        m_editor->setCaret({m_line, m_editor->getDocument().line(m_line).size()-1});
        m_editor->focus();
    }

    void step(SceneContext &ctx, int frame) override
    {
        // once laid out, the caret's line a third down the view, so the block
        // the cycle opens has its lines on screen below it
        if(!m_scrolled && m_editor->getLineHeight() > 0)
        {
            m_scrolled=true;
            m_editor->setVerticalScrollOffset(
                int(m_line-std::min<size_t>(m_line, 20))*m_editor->getLineHeight());
        }
        if(frame < 0)
            return;

        auto key=[&](int key)
            {
                ctx.canvas->inputModifierKey(key, true);
                ctx.canvas->inputModifierKey(key, false);
            };

        switch(frame%m_cycle)
        {
        case 2: key(keys::Return); break;
        case 3: key(keys::Backspace); break;
        case 6:
            ctx.canvas->inputModifierKey(keys::Control, true);
            ctx.canvas->inputCharacter(UnicodeChar('Z'));
            ctx.canvas->inputModifierKey(keys::Control, false);
            break;
        case 8:
            key(keys::End);
            ctx.canvas->inputCharacter(UnicodeChar(' '));
            ctx.canvas->inputCharacter(UnicodeChar('|'));
            break;
        case 9:
            key(keys::Backspace);
            key(keys::Backspace);
            key(keys::Left);
            break;
        default: ctx.canvas->inputCharacter(UnicodeChar('a'+frame%26)); break;
        }
    }

protected:
    size_t m_line=0;
    //! The edits' cycle: 8 leaves the block scalar out.
    int m_cycle=10;
    //! The view was scrolled to the caret's line (or is to stay as built).
    bool m_scrolled=false;
};

// code-edit-wrap: code-edit's first 8 edits (no block scalar) in a wrapped
// editor (setWrap, no gutter, no language) over the same blocks with a long
// note key last, which wraps into two or three rows at the editor's width. The caret is at the end of the note near line 500,
// so the letters typed lengthen a wrapped line, now and then giving it a
// row more and moving the rows below it, and Return and Backspace (the line
// well inside the view, so they scroll nothing) add and
// take a line of the variable-height list (insertItems, removeItems). The idle
// re-measure is off, so a frame measures only the lines it edits and the ones
// that come into view, whatever N.
String wrapDocument(int lines)
{
    static const char *const keys[]={"  model: opus", "  host: worker-3", "  tags: [ui, text]",
        "  limits:", "    tokens: 12000", "    minutes: 30"};
    String text;

    text.reserve(size_t(lines)*40);
    for(int i=0; i < lines; ++i)
    {
        if(i > 0)
            text+='\n';
        if(i%8 == 0)
            text+=format("agent_%d:", i/8);
        else if(i%8 == 7)
            text+="  note: read the brief and the comments first, build in the container, run the tests"
                " under the render lock and keep each change to the lines it needs";
        else
            text+=keys[i%8-1];
    }
    return text;
}

class CodeEditWrapScene: public CodeEditScene
{
public:
    void build(SceneContext &ctx) override
    {
        // no line numbers: a gutter as wide as the line count's digits would
        // make the wrap width, and so the rows, depend on N
        m_editor=ctx.canvas->newChild<controls::CodeEditor>();
        place(m_editor, 10, 10, 600, ctx.size.y-20);
        m_editor->setRemeasureBudget(0);
        m_editor->setText(wrapDocument(ctx.n));
        m_editor->setWrap(true);

        // the note line of the block there, the last line below N=8
        const size_t lines=m_editor->getDocument().lineCount();
        const size_t line=std::min(size_t(std::min(500, ctx.n/2)/8*8+7), lines-1);

        m_editor->setCaret({line, m_editor->getDocument().line(line).size()});
        // the caret's line a few lines above the viewport's bottom: a Return
        // moves the handful of rows below it and scrolls nothing, so a frame's
        // queue stays far under the quarter of the tree at which the render
        // drain walks the tree instead of sorting (one thumb entry more or
        // less, as the content's length rounds it, changes no path)
        m_editor->scrollToItem(line+3);
        m_editor->focus();
        // code-edit's first 8 edits, with no block scalar, in this view
        m_cycle=8;
        m_scrolled=true;
    }
};

// code-scroll: the view one line down per measured frame (scrollByRows, as a
// wheel's or a bar's step lands): every row on screen moves, one line comes
// into view and one goes, with their numbers.
class CodeScrollScene: public CodeEditorScene
{
public:
    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0)
            return;

        m_editor->scrollByRows(1);
    }
};

//-----------------------------------------------------------------------------
// hex-scroll: a HexView 600x300 over N generated bytes (16 a row, each a hash
// of its offset), with its goto box and data preview, at base address
// 0x10000000 so its address column is 8 digits at any N up to 256 MiB and the
// rows on screen are the same strings at any N. Each measured frame scrolls
// it one row (scrollByRows): every row on screen moves, one row comes into
// view and is bound (one read), one goes.
//-----------------------------------------------------------------------------
class HexScrollScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_view=ctx.canvas->newChild<controls::HexView>();
        place(m_view, 10, 10, 600, 300);
        m_view->setBaseAddress(0x10000000);
        m_view->setSource(size_t(std::max(0, ctx.n)), [](size_t offset, uint8_t *buffer, size_t count)
            {
                for(size_t i=0; i < count; ++i)
                {
                    const uint32_t h=uint32_t(offset+i)*2654435761u;

                    buffer[i]=uint8_t(h >> 24);
                }
            });
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0)
            return;

        m_view->scrollByRows(1);
    }

private:
    controls::HexView *m_view=nullptr;
};

//-----------------------------------------------------------------------------
// log-append, log-append-detached and log-append-capped: a LogView 600x300,
// pre-filled with N rows, taking 17 a measured frame
// (1000 rows a second on the stepped 60 Hz clock). A row's text is a function
// of its distance from the log's end when filled (and of its sequence number
// once appended), never of N, so the rows on screen are the same strings at
// any N: wrapped text of one to four lines, a coloured call or result line,
// and every ninth a collapsed block. The idle re-measure is off, so a frame
// measures only the rows that come into view.
//
// log-append follows the log: every append frame moves every row on screen.
// log-append-detached is scrolled 300 rows up from the end: the appends
// write no row, only the thumb and the jump button's count. log-append-capped
// follows at a cap of 2000, so each appended row drops one: below N=2000 the
// log is filled up to the cap first.
//-----------------------------------------------------------------------------
controls::LogRow logBenchRow(int k)
{
    static const char *const words[]={"the", "agent", "reads", "a", "file", "and", "runs", "its", "tests",
        "then", "changes", "one", "line", "of", "the", "layout", "so", "every", "row", "wraps"};
    const int kind=((k%9)+9)%9;
    const unsigned h=unsigned(k)*2654435761u;

    if(kind == 4)
    {
        std::vector<String> lines;

        for(int i=0; i < 6+int(h>>28); ++i)
            lines.push_back(format("  %d  output line of the tool", i+1));
        return controls::LogRow::block(format("Bash: ctest -L gpu #%d", k%64), std::move(lines));
    }
    if(kind == 2)
        return controls::LogRow(format("-> Read logView.cpp (%d)", k%64), Color(0x7a, 0xa2, 0xf7));
    if(kind == 7)
        return controls::LogRow(format("<- ok, %d lines", k%64), Color(0x9e, 0xce, 0x6a));

    std::string text=format("assistant %d:", k%64);
    const int count=2+int((h>>8)%((kind == 1)?40u:10u));

    for(int i=0; i < count; ++i)
        text+=std::string(" ")+words[(unsigned(k)*7+unsigned(i)*3)%20];
    return controls::LogRow(text);
}

class LogAppendScene: public Scene
{
public:
    enum class Mode { Following, Detached, Capped };

    explicit LogAppendScene(Mode mode): m_mode(mode) {}

    static constexpr int RowsPerFrame=17;
    static constexpr int CappedRows=2000;
    //! Low enough that the bar's thumb is at its least length (half the bar's
    //! thickness) at N=1000 already, so a following log's thumb is the same
    //! at any N and moves on no frame (its rounding would land on frames set
    //! by N otherwise).
    static constexpr int Height=300;

    void build(SceneContext &ctx) override
    {
        m_log=ctx.canvas->newChild<controls::LogView>();
        place(m_log, 10, 10, 600, Height);
        m_log->setRemeasureBudget(0);
        // a cap of 2000 on a log at least that long, so every append drops
        // one (the first one the rows past it) at any N
        const int rows=(m_mode == Mode::Capped)?std::max(ctx.n, CappedRows):ctx.n;

        // row i is (rows-1-i) from the end: the same strings at the end at any N
        for(int i=0; i < rows; ++i)
            m_log->append(logBenchRow(-1-(rows-1-i)));
        if(m_mode == Mode::Capped)
            m_log->setMaxRows(CappedRows);
        if(m_mode == Mode::Detached && ctx.n > 0)
            m_log->scrollToRow(m_log->rowIdAt(size_t(std::max(0, ctx.n-300))));
    }

    void step(SceneContext &/*ctx*/, int /*frame*/) override
    {
        for(int i=0; i < RowsPerFrame; ++i)
            m_log->append(logBenchRow(m_appended++));
    }

    // Primed, the log would lay out and bind the prefilled rows at its end
    // before the first appends move them on, a history of its row pool and
    // glyph slots the log has nowhere else. Its few rows on screen never
    // leave the first index chunk, so there is nothing to prime.
    bool primesChunks() const override { return false; }

private:
    Mode m_mode;
    controls::LogView *m_log=nullptr;
    int m_appended=0;
};

//-----------------------------------------------------------------------------
// terminal-redraw, terminal-flood and terminal-scroll: a Terminal 800x420 (a
// 112-odd by 30-odd grid in the mono face), its scrollback capped at N lines
// and filled to the cap in the first warm-up frame, once the terminal has its
// grid (it does not reflow, so lines written before would stay at the
// emulator's first 80 columns). A line's text is a function of its distance
// from the end, never of N, so the lines on screen are the same at any N.
//
// terminal-redraw changes --k screen rows a frame (default 8), each written
// again where it is with the cursor saved and restored round them, as a TUI
// repaints its changed lines: k rows bound, their slots written, no scroll.
// terminal-flood writes FloodLines coloured lines a frame (about 4 KB):
// the screen scrolls by them, every shown row is bound again, and the cap
// drops as many lines from the scrollback's front (removeItems(0, k)).
// terminal-scroll scrolls the view up the scrollback a line a frame: one row
// comes into view and is bound, the rest move.
//-----------------------------------------------------------------------------
std::string terminalBenchLine(int k)
{
    static const char *const words[]={"build", "ok", "warning:", "src/terminal.cpp", "ctest", "passed",
        "the", "agent", "reads", "a", "file", "and", "runs", "its", "tests", "0.42s"};
    const unsigned h=unsigned(k)*2654435761u;
    std::string text=format("\x1b[33m%04d\x1b[0m ", ((k%10000)+10000)%10000);
    const int count=4+int((h>>8)%12u);

    for(int i=0; i < count; ++i)
    {
        const char *word=words[(unsigned(k)*7+unsigned(i)*3)%16];

        if(i%5 == 2)
            text+=format("\x1b[%dm", 31+int((h>>(i%16))%6u))+word+"\x1b[0m ";
        else
            text+=std::string(word)+" ";
    }
    return text;
}

class TerminalScene: public Scene
{
public:
    enum class Mode { Redraw, Flood, Scroll };

    explicit TerminalScene(Mode mode): m_mode(mode) {}

    //! terminal-flood's lines a frame
    static constexpr int FloodLines=48;

    void build(SceneContext &ctx) override
    {
        m_terminal=ctx.canvas->newChild<controls::Terminal>();
        place(m_terminal, 10, 10, 800, 420);
        m_terminal->setScrollbackLines(size_t(std::max(ctx.n, 1)));
        m_lines=std::max(ctx.n, 1);
    }

    void step(SceneContext &ctx, int frame) override
    {
        const int rows=m_terminal->getGridRows();

        // the first warm-up frame, the grid known: the scrollback to its cap
        // and the screen below it, line i (lines-1-i) from the end
        if(!m_filled)
        {
            const int lines=m_lines+rows;
            std::string fill;

            for(int i=0; i < lines; ++i)
                fill+=terminalBenchLine(-1-(lines-1-i))+"\r\n";
            m_terminal->feed(fill);
            m_filled=true;
            return;
        }

        switch(m_mode)
        {
        case Mode::Redraw:
        {
            const int k=std::max(1, std::min(ctx.k, rows));
            std::string bytes="\x1b" "7";

            for(int i=0; i < k; ++i)
                bytes+=format("\x1b[%d;1H\x1b[2K", 1+(i*rows)/k)+terminalBenchLine(frame*k+i);
            m_terminal->feed(bytes+"\x1b" "8");
            break;
        }
        case Mode::Flood:
        {
            std::string bytes;

            for(int i=0; i < FloodLines; ++i)
                bytes+=terminalBenchLine(m_fed++)+"\r\n";
            m_terminal->feed(bytes);
            break;
        }
        case Mode::Scroll:
            // the next warm-up frame, the fill laid out at the end: a
            // following terminal keeps its end at the bottom every layout
            if(m_terminal->isFollowing())
            {
                m_terminal->setFollowing(false);
                break;
            }
            m_terminal->setVerticalScrollOffset(std::max(0,
                m_terminal->getVerticalScrollOffset()-m_terminal->getLineHeight()));
            break;
        }
    }

private:
    Mode m_mode;
    controls::Terminal *m_terminal=nullptr;
    int m_lines=0;
    int m_fed=0;
    bool m_filled=false;
};

//-----------------------------------------------------------------------------
// chart-append: a Chart filling the canvas, its x range fixed to 0..N+64 and
// its value range to 0..100, the legend off, with one line series of N points
// (x = i, y a function of i). Each frame, warm-up included, appends the next
// point, so the measured frames' appends are at the same distance from the
// first at any N: the new segment's slot and the one before it (its joint)
// are written, nothing is laid out, and no tick moves. The chart's renderer
// still walks every point to compare it with what its slot holds, which no
// counter sees.
//-----------------------------------------------------------------------------
class ChartAppendScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_chart=ctx.canvas->newChild<controls::Chart>();
        place(m_chart, 10, 10, ctx.size.x-20, ctx.size.y-20);
        m_chart->setLegendVisible(false);
        m_chart->setXAxisType(controls::ChartXAxisType::Value);
        m_chart->setXRange(0.0, double(ctx.n+64));
        m_chart->setYRange(controls::ChartAxisSide::Left, 0.0, 100.0);
        m_series=m_chart->addSeries("values", controls::ChartSeriesType::Line);

        std::vector<controls::ChartPoint> points;

        points.reserve(size_t(ctx.n));
        for(int i=0; i<ctx.n; ++i)
            points.emplace_back(double(i), value(i));
        m_chart->setSeriesPoints(m_series, std::move(points));
        m_next=ctx.n;
    }

    void step(SceneContext &/*ctx*/, int /*frame*/) override
    {
        m_chart->appendPoint(m_series, double(m_next), value(m_next));
        ++m_next;
    }

private:
    static double value(int i)
    {
        return double(10+(i*37)%80);
    }

    controls::Chart *m_chart=nullptr;
    size_t m_series=0;
    int m_next=0;
};

//-----------------------------------------------------------------------------
// timeline-hover: a Timeline filling the canvas, its x range fixed to one day,
// with N bars over 100 lanes (N/100 a lane, the first N%100 lanes one more),
// each lane's day cut into as many equal stretches as it has bars and each
// bar 60 % of its stretch, so no two overlap. Each frame, the last warm-up one
// included, moves the mouse to the middle of a bar of one of the eight lanes
// at the top, another bar each frame: the hover look's one slot is written
// and the hit test is the lane from y and a binary search of that lane's
// bars, the same work at any N.
//-----------------------------------------------------------------------------
class TimelineHoverScene: public Scene
{
public:
    static constexpr int Lanes=100;

    void build(SceneContext &ctx) override
    {
        m_timeline=ctx.canvas->newChild<controls::Timeline>();
        place(m_timeline, 10, 10, ctx.size.x-20, ctx.size.y-20);
        m_timeline->setUtcOffset(controls::axis::fixedUtcOffset(0));
        m_timeline->setXRange(0.0, 86400.0);

        for(int lane=0; lane < Lanes; ++lane)
        {
            m_timeline->addLane(format("lane %03d", lane));

            const int bars=ctx.n/Lanes+((lane < ctx.n%Lanes) ? 1 : 0);

            if(bars == 0)
                continue;

            const double stretch=86400.0/bars;

            for(int k=0; k < bars; ++k)
            {
                const double start=stretch*k+stretch*0.2;

                m_timeline->addBar(size_t(lane), controls::TimelineBar(start, start+stretch*0.6, uint64_t(k)));
            }
        }
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1)
            return;

        const size_t lane=size_t((frame+1)%8);
        const size_t count=m_timeline->getBarCount(lane);
        gweni::Rect rect;

        if(count == 0 || !m_timeline->getBarRect(lane, size_t((frame+1)*7)%count, rect))
            return;
        moveMouse(ctx, m_mouse, m_timeline->localPosToCanvas(Point(rect.x+rect.w/2, rect.y+rect.h/2)));
    }

private:
    controls::Timeline *m_timeline=nullptr;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// curve-key-drag: a CurveEditor filling the canvas over one Smooth curve of N
// keys, key i at time i and a value that is a function of i alone, the view
// 20 keys wide around key 500 (N/2 below N=1000), so the keys on screen are
// the same at any N from 1000 on. That key is pressed in the last warm-up
// frame and dragged 3 and 2 units a frame, turning back every 10, between its
// neighbours, snapping to the minor ticks: a changed frame rewrites the
// spans its edit changes (two each side of it, their neighbours Smooth),
// its disc, the guide and the footer fields' glyphs; a held snap writes
// nothing. Hit and snap searches binary-search the nearby keys.
//-----------------------------------------------------------------------------
class CurveKeyDragScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        std::vector<Curve::Key> keys;

        for(int i=0; i < ctx.n; ++i)
        {
            Curve::Key key;

            key.time=double(i);
            key.value=0.5+0.3*std::sin(double(i)*0.7)+0.1*std::sin(double(i)*2.3);
            keys.push_back(key);
        }
        m_curve.setKeys(std::move(keys));
        m_key=size_t((ctx.n >= 1000)?500:ctx.n/2);

        m_editor=ctx.canvas->newChild<controls::CurveEditor>();
        place(m_editor, 0, 0, ctx.size.x, ctx.size.y);
        m_editor->addCurve(&m_curve);
        m_editor->setView(double(m_key)-10.0, double(m_key)+10.0, 0.0, 1.0);
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -1 || (m_key >= m_curve.keyCount()))
            return;

        if(!m_pressed)
        {
            const Curve::Key &key=m_curve.key(m_key);
            const PointF local=m_editor->curveToLocal(CurvePoint{key.time, key.value});
            const Point origin=m_editor->getPlot()->localPosToCanvas();

            moveMouse(ctx, m_mouse, Point(origin.x+int(std::lround(local.x)), origin.y+int(std::lround(local.y))));
            ctx.canvas->inputMouseButton(0, true);
            m_pressed=true;
        }
        if(frame < 0)
            return;

        const int sign=((frame/10)%2 == 0) ? 1 : -1;
        moveMouse(ctx, m_mouse, m_mouse+Point(3*sign, 2*sign));

        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }

private:
    Curve m_curve;
    size_t m_key=0;
    controls::CurveEditor *m_editor=nullptr;
    Point m_mouse=Point(-1, -1);
    bool m_pressed=false;
};

//-----------------------------------------------------------------------------
// reorder-drag: a VirtualList of N 20-unit rows, 300x400, its items reordered
// by drag and drop (a VirtualListReorder keyed by index: the app's key
// functions are O(1) here, and are not called on a move or a scroll frame
// anyway). The drag starts in the warm-up (a press on item 2 and a move of 6
// units); the measured frames move the cursor 7 units down a frame for 10
// frames, crossing gaps, then rest it in the viewport's bottom band, the list
// auto-scrolling 10 units a frame, and the last one releases it there. Every
// frame's work is the indicator, the veil and the rows the scroll brings into
// view, at any N.
//-----------------------------------------------------------------------------
class ReorderDragScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_list=ctx.canvas->newChild<controls::VirtualList>();
        place(m_list, 10, 10, 300, 400);
        m_list->setRowHeight(20);
        m_list->setRowBinder([](controls::Base *row, size_t index)
            {
                if(controls::Label *label=gweni_cast<controls::Label>(row))
                    label->setText(format("Task %06d", static_cast<int>(index%1000000)));
            });
        m_list->setItemCount(static_cast<size_t>(ctx.n));
        m_reorder=controls::VirtualListReorder::attach(m_list,
            [](size_t index) { return static_cast<uint64_t>(index); },
            [this](uint64_t key) {
                return (key < m_list->getItemCount()) ? static_cast<size_t>(key) : controls::VirtualList::NoItem;
            });
        m_reorder->setAutoScrollSpeed(600.0f);
        m_reorder->setOnItemDropped([this](const controls::ItemDrop &) { ++m_drops; });
    }

    void step(SceneContext &ctx, int frame) override
    {
        const Point origin=m_list->localPosToCanvas(Point(150, 0));

        if(frame == -2)
        {
            moveMouse(ctx, m_mouse, origin+Point(0, 45));
            ctx.canvas->inputMouseButton(0, true);
            return;
        }
        if(frame == -1)
        {
            moveMouse(ctx, m_mouse, origin+Point(6, 45));
            return;
        }
        if(frame < 0)
            return;

        // down the list across its gaps, then at rest in the bottom band (the
        // band's outer edge: the whole speed)
        if(frame < 10)
            moveMouse(ctx, m_mouse, origin+Point(6, 52+7*frame));
        else if(frame == 10)
            moveMouse(ctx, m_mouse, origin+Point(6, 399));

        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }

private:
    controls::VirtualList *m_list=nullptr;
    controls::VirtualListReorder *m_reorder=nullptr;
    Point m_mouse=Point(-1, -1);
    int m_drops=0;
};

//-----------------------------------------------------------------------------
// tree-drag: a TreeTable filling the canvas's height, three columns, with N
// nodes: an expanded first root holding 30 leaves and the rest roots of their
// own, all shown, its nodes dragged and dropped (a TreeTableReorder, its drops
// counted, not applied). The drag of the first root's third leaf starts in
// the warm-up (a press and a move of 6 units); the measured frames move the
// cursor 5 units down a frame across the leaves' rows, so the place goes from
// a gap to a drop into a leaf and on, some frames keeping it, the last frame
// releasing it. Every frame's work is the indicator's (and the veil's) at any
// N: the rows under the cursor are the same leaves. The first warm-up frame
// widens the table so the rows end on a 64-unit boundary, the overlap index's
// cells, so the drop into a row shares no cell with the scroll bar's thumb.
//-----------------------------------------------------------------------------
class TreeDragScene: public Scene
{
public:
    static constexpr size_t Leaves=30;
    static constexpr size_t FirstLeaf=size_t(1)<<30;

    void build(SceneContext &ctx) override
    {
        using controls::TreeTable;

        m_table=ctx.canvas->newChild<TreeTable>();
        place(m_table, 10, 10, 600, ctx.size.y-20);
        m_table->setColumnCount(3);
        m_table->setColumnCaption(0, "Name");
        m_table->setColumnCaption(1, "Size");
        m_table->setColumnCaption(2, "Modified");
        m_table->setColumnWidth(0, 300);

        const size_t n=static_cast<size_t>(std::max(ctx.n, 1));

        m_table->addNode(TreeTable::Root, 0);
        for(size_t i=0; i < Leaves; ++i)
            m_table->addNode(0, FirstLeaf+i);
        for(size_t id=1; id < n; ++id)
            m_table->addNode(TreeTable::Root, id);

        m_table->setNodeBinder([](controls::DataTableRow *row, size_t id, size_t depth)
            {
                row->setCellText(0, format("Node %06d", static_cast<int>(id%1000000)));
                row->setCellText(1, format("%d", static_cast<int>(depth)));
                row->setCellText(2, "2026-11-14 12:00");
            });
        m_table->setExpanded(0, true);
        m_reorder=m_table->setNodesReorderable(true);
        m_reorder->setOnNodesDropped([this](const controls::TreeTableReorder::NodeDrop &) { ++m_drops; });
    }

    void step(SceneContext &ctx, int frame) override
    {
        // the leaves' rows: item 1 the first leaf, the third leaf at item 3
        controls::DataTableRow *row=m_table->rowForItem(1);

        if(!row)
            return;

        const Point origin=row->localPosToCanvas(Point(row->getWidth()/2, 0));
        const int height=row->getHeight();

        // The rows' right edge on a 64-unit boundary (the sorted pass's
        // overlap cells, at scale 1): the drop-into frame, translucent, shares
        // no cell with the scroll bar's thumb, whose length follows N
        if(frame == -3)
        {
            const int right=row->localPosToCanvas(Point(row->getWidth(), 0)).x;

            m_table->setWidth(m_table->getWidth()+(64-right%64)%64);
            return;
        }
        if(frame == -2)
        {
            moveMouse(ctx, m_mouse, origin+Point(0, 2*height+height/2));
            ctx.canvas->inputMouseButton(0, true);
            return;
        }
        if(frame == -1)
        {
            moveMouse(ctx, m_mouse, origin+Point(6, 2*height+height/2));
            return;
        }
        if(frame < 0)
            return;

        moveMouse(ctx, m_mouse, origin+Point(6, 3*height+5*frame));
        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }

private:
    controls::TreeTable *m_table=nullptr;
    controls::TreeTableReorder *m_reorder=nullptr;
    Point m_mouse=Point(-1, -1);
    int m_drops=0;
};

//-----------------------------------------------------------------------------
// tree-filter: a TreeTable filling the canvas's height, three columns, with N
// nodes named by the app (setFilterText): a first root holding 20 leaves
// named "match-<k>", the rest roots named "Node <id>". Each measured frame sets
// the next query of a cycle, "match", "match-1", "match-1" with a kind test
// (a predicate) and "match" again: the shown rows are the first root and some
// of its 20 leaves, the same at any N, so the rows bound and the slots written
// are local. The filter's pass is over every node, once per query change, by
// design (TreeTable::setFilter): its allocations follow N.
//-----------------------------------------------------------------------------
class TreeFilterScene: public Scene
{
public:
    static constexpr size_t Leaves=20;
    static constexpr size_t FirstLeaf=size_t(1)<<30;

    void build(SceneContext &ctx) override
    {
        using controls::TreeTable;

        m_table=ctx.canvas->newChild<TreeTable>();
        place(m_table, 10, 10, 600, ctx.size.y-20);
        m_table->setColumnCount(3);
        m_table->setColumnCaption(0, "Name");
        m_table->setColumnCaption(1, "Size");
        m_table->setColumnCaption(2, "Modified");
        m_table->setColumnWidth(0, 300);

        const size_t n=static_cast<size_t>(std::max(ctx.n, 1));

        m_table->addNode(TreeTable::Root, 0);
        for(size_t i=0; i < Leaves; ++i)
            m_table->addNode(0, FirstLeaf+i);
        for(size_t id=1; id < n; ++id)
            m_table->addNode(TreeTable::Root, id);

        m_table->setNodeBinder([this](controls::DataTableRow *row, size_t id, size_t depth)
            {
                row->setCellText(0, name(id));
                row->setCellText(1, format("%d", static_cast<int>(depth)));
                row->setCellText(2, "2026-11-14 12:00");
            });
        m_table->setFilterText([this](size_t id) { return name(id); });
    }

    void step(SceneContext &/*ctx*/, int frame) override
    {
        if(frame < 0)
            return;

        switch(frame%4)
        {
        case 0:
            m_table->setFilter(String("match"));
            break;
        case 1:
            m_table->setFilter(String("match-1"));
            break;
        case 2:
            // the even leaves of "match-1": the app's own test
            m_table->setFilter([this](size_t id)
                {
                    return id >= FirstLeaf && (id-FirstLeaf)%2 == 0 && name(id).find("match-1") != String::npos;
                });
            break;
        default:
            m_table->setFilter(String("match"));
            break;
        }
    }

private:
    static String name(size_t id)
    {
        if(id >= FirstLeaf)
            return format("match-%d", static_cast<int>(id-FirstLeaf));
        return format("Node %06d", static_cast<int>(id%1000000));
    }

    controls::TreeTable *m_table=nullptr;
};

//-----------------------------------------------------------------------------
// multi-select: a 300x400 VirtualList of N items in multiple selection (its
// index keys), 20 units a row, so items 0..19 are on screen at any N. Each
// measured frame is one gesture of a cycle of four on those rows: a click on
// item 2, a Shift+click on item 12 (the range 2..12), a Ctrl+click on item 7
// (off again) and a Ctrl+click on item 15 (added). Each one marks the rows
// whose selected look changed and the hover's, the same at any N; the next
// cycle's click clears what the last one left.
//-----------------------------------------------------------------------------
class MultiSelectScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        m_list=ctx.canvas->newChild<controls::VirtualList>();
        place(m_list, 10, 10, 300, 400);
        m_list->setRowHeight(20);
        m_list->setRowBinder([](controls::Base *row, size_t index)
            {
                if(controls::Label *label=gweni_cast<controls::Label>(row))
                    label->setText(format("Item %06d", static_cast<int>(index%1000000)));
            });
        m_list->setItemCount(static_cast<size_t>(ctx.n));
        m_list->setSelectionMode(controls::SelectionMode::Multiple);
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame < 0)
            return;

        static const int items[]={2, 12, 7, 15};
        const int phase=frame%4;
        const Point at=m_list->localPosToCanvas(Point(150, 20*items[phase]+10));
        const int modifier=phase == 1?keys::Shift:keys::Control;

        moveMouse(ctx, m_mouse, at);
        if(phase != 0)
            ctx.canvas->inputModifierKey(modifier, true);
        ctx.canvas->inputMouseButton(0, true);
        ctx.canvas->inputMouseButton(0, false);
        if(phase != 0)
            ctx.canvas->inputModifierKey(modifier, false);
    }

private:
    controls::VirtualList *m_list=nullptr;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// table-cell-edit: a 400x300 source-mode DataTable of N items in three
// columns, its Name column edited in a TextBox, 20 units a row, so items 0..13
// are on screen at any N. A cycle of four frames on item 2+(cycle%5): F2 on
// the focused table opens the editor over its Name cell, a letter is typed,
// Return commits (the app keeps the text and rebinds the item), and the Name
// and Value columns swap places (moveColumn). Each frame's work is the
// editor's, the edited row's or the moved columns' cells on screen, the same
// at any N.
//-----------------------------------------------------------------------------
class TableCellEditScene: public Scene, public event::Handler
{
public:
    void build(SceneContext &ctx) override
    {
        m_table=ctx.canvas->newChild<controls::DataTable>();
        place(m_table, 10, 10, 400, 300);
        m_table->setColumnCount(3);
        m_table->setRowHeight(20);
        m_table->setRowBinder([this](controls::DataTableRow *row, size_t item)
            {
                auto it=m_names.find(item);

                row->setCellText(0, format("%06d", static_cast<int>(item%1000000)));
                row->setCellText(1, it != m_names.end() ? it->second : format("Item %06d", static_cast<int>(item%1000000)));
                row->setCellText(2, format("%d", static_cast<int>(item%97)));
            });
        m_table->setItemCount(static_cast<size_t>(ctx.n));
        m_table->setColumnEditor(1, [](controls::Base *parent) -> controls::Base *
            {
                return parent->newChild<controls::TextBox>();
            });
        m_table->onCellEdit.add(this, &TableCellEditScene::edited);
    }

    void step(SceneContext &ctx, int frame) override
    {
        auto key=[&ctx](int code)
            {
                ctx.canvas->inputModifierKey(code, true);
                ctx.canvas->inputModifierKey(code, false);
            };

        if(frame == -1)
        {
            m_table->setSelectedItem(2, false);
            m_table->focus();
            m_table->setFocusedColumn(1);
            return;
        }
        if(frame < 0)
            return;

        switch(frame%4)
        {
        case 0:
            m_table->setSelectedItem(2+(frame/4)%5, false);
            m_table->setFocusedColumn(1);
            key(keys::F2);
            break;
        case 1: ctx.canvas->inputCharacter(UnicodeChar('a'+frame%26)); break;
        case 2: key(keys::Return); break;
        default:
            m_table->moveColumn(m_table->getColumnPosition(1), m_table->getColumnPosition(2));
            break;
        }
    }

private:
    void edited(event::Info info)
    {
        if(info.integer != static_cast<size_t>(controls::EditPhase::Commit))
            return;

        const size_t item=static_cast<size_t>(info.point.y);

        // a fixed length, so the row's text keeps its size
        m_names[item]=info.string.substr(info.string.size() > 11 ? info.string.size()-11 : 0);
        m_table->rebindItem(item);
    }

    controls::DataTable *m_table=nullptr;
    std::map<size_t, String> m_names;
};

//-----------------------------------------------------------------------------
// sequencer-drag: a Sequencer filling the canvas, 20 tracks of N clips between
// them at 10 frames a second, the view fixed to the first 20 seconds, so the
// clips on screen are the same at any N. Track 0's first two clips are at 0..1
// and 2..3 s, and every other clip k of a track from 8+2k to 9+2k s. Track
// 0's clip 1 is pressed in the warm-up and moved past the drag threshold; each
// measured frame moves it MouseStep units on (over a frame at the view's
// scale, so it snaps to another whole frame every frame), its edges kept
// from 2 to under 7 s, with no other edge, key or the playhead within the
// snap distance, the last one releasing it. Every frame's work is the dragged
// clip's slot, at any N.
//-----------------------------------------------------------------------------
class SequencerDragScene: public Scene
{
public:
    static constexpr int Tracks=20;
    static constexpr int MouseStep=8;

    void build(SceneContext &ctx) override
    {
        m_seq=ctx.canvas->newChild<controls::Sequencer>();
        place(m_seq, 10, 10, ctx.size.x-20, ctx.size.y-20);
        m_seq->setFrameRate(10.0);

        const int perTrack=std::max(2, (ctx.n+Tracks-1)/Tracks);

        m_seq->setTimeRange(0.0, 8.0+2.0*perTrack);
        m_seq->setViewRange(0.0, 20.0);
        for(int track=0; track < Tracks; ++track)
        {
            m_seq->addTrack(format("track %02d", track), uint64_t(track));

            const int clips=ctx.n/Tracks+((track < ctx.n%Tracks) ? 1 : 0);
            int k=0;

            if(track == 0)
            {
                m_seq->addClip(0, 0.0, 1.0, String(), 0);
                m_seq->addClip(0, 2.0, 3.0, String(), 1);
                k=2;
            }
            for(; k < clips; ++k)
                m_seq->addClip(size_t(track), 8.0+2.0*k, 9.0+2.0*k, String(), uint64_t(track)*1000000+k);
        }
    }

    void step(SceneContext &ctx, int frame) override
    {
        gweni::Rect rect;

        if(frame == -2)
        {
            if(!m_seq->getClipRect(0, 1, rect))
                return;
            m_origin=m_seq->localPosToCanvas(Point(rect.x+rect.w/2, rect.y+rect.h/2));
            moveMouse(ctx, m_mouse, m_origin);
            ctx.canvas->inputMouseButton(0, true);
            return;
        }
        if(frame == -1)
        {
            moveMouse(ctx, m_mouse, m_origin+Point(4, 0));
            return;
        }
        if(frame < 0)
            return;

        moveMouse(ctx, m_mouse, m_origin+Point(4+MouseStep*(frame+1), 0));
        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }

private:
    controls::Sequencer *m_seq=nullptr;
    Point m_origin;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// overlay-fade: N Labels under an auto-hiding OverlayPanel of a fixed 20
// Buttons in the canvas's top-right corner, and a Button the mouse rests on
// off the panel. In a 28-frame cycle (the warm-up's frames included) the
// mouse moves onto the panel, which fades back in, and 14 frames later back
// onto the Button, after which the panel's 0.05 s delay passes and it fades
// out: each fade frame draws the panel's 21 controls again at a new level,
// the same at any N, and lays nothing out.
//-----------------------------------------------------------------------------
class OverlayFadeScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        labelGrid(ctx.canvas, ctx.n, 10, 10, (ctx.size.x-20)/100, "L");

        m_rest=ctx.canvas->newChild<controls::Button>();
        m_rest->setText("Rest");
        place(m_rest, 20, ctx.size.y-60, 120, 30);

        m_panel=ctx.canvas->newChild<controls::OverlayPanel>();
        m_panel->setTitle("Overlay");
        m_panel->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        m_panel->setSize(300, 300);
        m_panel->setAnchor(Corner::TopRight, Point(-10, 10));
        for(int i=0; i<20; ++i)
        {
            controls::Button *button=m_panel->newChild<controls::Button>();
            button->setText(format("Option %02d", i));
            button->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
            button->setBounds((i%2)*140, (i/2)*24, 130, 20);
        }
        m_panel->setAutoHide(0.05);
    }

    void step(SceneContext &ctx, int frame) override
    {
        const int at=(frame+64)%28;

        if(at == 0)
            moveMouse(ctx, m_mouse, Point(ctx.size.x-150, 100));
        else if(at == 14)
            moveMouse(ctx, m_mouse, Point(60, ctx.size.y-45));
    }

private:
    controls::OverlayPanel *m_panel=nullptr;
    controls::Button *m_rest=nullptr;
    Point m_mouse=Point(-1, -1);
};

//-----------------------------------------------------------------------------
// drawer-slide: an Overlay-mode Drawer on the left edge of a host filling the
// canvas, 20 Buttons in its content, beside a body of N Labels. In a 14-frame
// cycle (the warm-up's frames included) the drawer is opened or closed by
// setOpen, and its content slides over the body for 12 frames, each a pure
// move of the content in the floating band: the same at any N, the body
// neither laid out nor drawn.
//-----------------------------------------------------------------------------
class DrawerSlideScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        controls::Base *host=ctx.canvas->newChild<controls::Base>();
        host->setDock(DockPosition::Center);
        m_drawer=host->newChild<controls::Drawer>();
        m_drawer->setMode(controls::DrawerMode::Overlay);
        m_drawer->setOpenSize(300);
        for(int i=0; i<20; ++i)
        {
            controls::Button *button=m_drawer->getContent()->newChild<controls::Button>();
            button->setText(format("Asset %02d", i));
            button->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
            button->setBounds(8, 8+i*24, 200, 20);
        }
        controls::Base *body=host->newChild<controls::Base>();
        body->setDock(DockPosition::Center);
        labelGrid(body, ctx.n, 10, 10, (ctx.size.x-60)/100, "L");
    }

    void step(SceneContext &, int frame) override
    {
        const int at=(frame+70)%14;

        if(at == 0)
            m_drawer->setOpen(!m_drawer->isOpen());
    }

private:
    controls::Drawer *m_drawer=nullptr;
};

//-----------------------------------------------------------------------------
// thumb-scroll: an 800x600 ThumbnailGrid of N 112x104 cells, every item's
// image a handle the resolver fills at once with one of ImageKinds 32x24 PNGs
// (item % ImageKinds, a prime, so a cell bound to another item gets other
// bytes) and every seventh a badge, scrolled one row a frame
// (scrollByRows(1)): the cells on screen move, one row comes into view, is
// bound and its images asked for and loaded (a texture each), and the cells
// that left give their textures back; the same at any N.
//-----------------------------------------------------------------------------

namespace
{

uint32_t pngCrc(const std::vector<uint8_t> &bytes)
{
    uint32_t crc=0xffffffffu;

    for(uint8_t byte : bytes)
    {
        crc^=byte;
        for(int k=0; k<8; ++k)
            crc=(crc&1)?0xedb88320u^(crc >> 1):crc >> 1;
    }
    return ~crc;
}

void putBigEndian(std::vector<uint8_t> &bytes, uint32_t value)
{
    for(int shift=24; shift >= 0; shift-=8)
        bytes.push_back(static_cast<uint8_t>(value >> shift));
}

void putPngChunk(std::vector<uint8_t> &png, const char *type, const std::vector<uint8_t> &data)
{
    std::vector<uint8_t> body(type, type+4);

    body.insert(body.end(), data.begin(), data.end());
    putBigEndian(png, static_cast<uint32_t>(data.size()));
    png.insert(png.end(), body.begin(), body.end());
    putBigEndian(png, pngCrc(body));
}

//! A width x height RGB gradient, blue throughout, as a PNG with a stored
//! (uncompressed) zlib stream: what the decoder needs, in a few lines.
std::vector<uint8_t> gradientPng(int width, int height, uint8_t blue)
{
    std::vector<uint8_t> raw;

    for(int y=0; y<height; ++y)
    {
        raw.push_back(0);
        for(int x=0; x<width; ++x)
        {
            raw.push_back(static_cast<uint8_t>(x*255/width));
            raw.push_back(static_cast<uint8_t>(y*255/height));
            raw.push_back(blue);
        }
    }

    std::vector<uint8_t> zlib={0x78, 0x01, 0x01,
        static_cast<uint8_t>(raw.size()), static_cast<uint8_t>(raw.size() >> 8),
        static_cast<uint8_t>(~raw.size()), static_cast<uint8_t>(~raw.size() >> 8)};
    uint32_t a=1, b=0;

    for(uint8_t byte : raw)
    {
        a=(a+byte)%65521;
        b=(b+a)%65521;
    }
    zlib.insert(zlib.end(), raw.begin(), raw.end());
    putBigEndian(zlib, (b << 16)|a);

    std::vector<uint8_t> png={0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> header;

    putBigEndian(header, static_cast<uint32_t>(width));
    putBigEndian(header, static_cast<uint32_t>(height));
    header.insert(header.end(), {8, 2, 0, 0, 0});
    putPngChunk(png, "IHDR", header);
    putPngChunk(png, "IDAT", zlib);
    putPngChunk(png, "IEND", {});
    return png;
}

}//namespace

class ThumbScrollScene: public Scene
{
public:
    static constexpr int ImageKinds=11;

    void build(SceneContext &ctx) override
    {
        for(int kind=0; kind<ImageKinds; ++kind)
            m_pngs.push_back(gradientPng(32, 24, static_cast<uint8_t>(100+kind*12)));

        m_grid=ctx.canvas->newChild<controls::ThumbnailGrid>();
        place(m_grid, 10, 10, 800, 600);
        m_grid->setCellSize(112, 104);
        m_grid->setGap(8);
        m_grid->setCellBinder([](controls::Base *cell, size_t index)
            {
                auto *thumbnail=static_cast<controls::ThumbnailCell *>(cell);

                thumbnail->setText(format("Asset %d", static_cast<int>(index%1000)));
                thumbnail->setBadgeCount(index%7 == 0?static_cast<int>(index%9)+1:0);
            });
        m_grid->setImageResolver([this](size_t index)
            {
                std::shared_ptr<ImageHandle> handle=ImageHandle::create();

                handle->setBytes(m_pngs[index%m_pngs.size()]);
                return handle;
            });
        m_grid->setItemCount(static_cast<size_t>(ctx.n));
    }

    void step(SceneContext &, int) override
    {
        m_grid->scrollByRows(1);
    }

private:
    controls::ThumbnailGrid *m_grid=nullptr;
    std::vector<std::vector<uint8_t>> m_pngs;
};

// N real property rows: only the first is edited, so a frame's layout and
// slot writes must stay local even with thousands of siblings.
class PropertySliderScene: public Scene
{
public:
    explicit PropertySliderScene(bool entry): m_entry(entry) {}
    void build(SceneContext &ctx) override
    {
        // The edited row is topmost, as the dragged window in DragScene:
        // releasing the mouse must not measure a reverse sibling hit scan.
        for(int i=std::max(ctx.n, 1)-1; i>=0; --i)
        {
            auto *row=ctx.canvas->newChild<controls::PropertySlider>();
            place(row, 20, 20+i*32, 450, 24);
            row->setRange(1, 10000);
            row->setHardRange(0.1f, 20000);
            row->setScale(controls::SliderScale::Log);
            row->setFormat("%.0f");
            row->setUnits("Hz");
            row->setDefaultValue(1000);
            row->setFloatValue(100);
            if(i == 0)
                m_row=row;
        }
    }
    void step(SceneContext &ctx, int frame) override
    {
        if(frame < -2)
            return;
        if(m_entry)
        {
            // Allocate the reusable box in warm-up; measured frames open and
            // close that box, rather than timing the first allocation.
            if(frame%2 == 0)
                m_row->getField()->beginEdit();
            else
            {
                ctx.canvas->inputModifierKey(keys::Escape, true);
                ctx.canvas->inputModifierKey(keys::Escape, false);
            }
            return;
        }
        if(!m_pressed)
        {
            auto *bar=m_row->getSlider()->getSliderBar();
            moveMouse(ctx, m_mouse, bar->localPosToCanvas(Point(bar->getWidth()/2, bar->getHeight()/2)));
            ctx.canvas->inputMouseButton(0, true);
            m_pressed=true;
        }
        if(frame < 0)
            return;
        moveMouse(ctx, m_mouse, m_mouse+Point((frame/10)%2 == 0?3:-3, 0));
        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }
private:
    controls::PropertySlider *m_row=nullptr;
    bool m_entry=false, m_pressed=false;
    Point m_mouse{-1, -1};
};

//-----------------------------------------------------------------------------
// property-edit: a PropertyGrid filling the canvas, N int rows (DragNumbers)
// in expanded groups of 20, scrolled to its end in the first warm-up frame and
// its last row dragged: pressed in the last warm-up frame, then moved 3 units
// a frame, 10 frames right and 10 left (the value 100..130, so its text keeps
// its width), released in the last measured one. A frame writes the row's
// slots (the number's glyphs, its reset once it differs from its default),
// lays nothing out and reaches the grid's onEdit, the same at any N: the rows
// are real controls, but the edit stays in its row. The last row, so the
// release's hover hit test finds it in the body's last group first.
//-----------------------------------------------------------------------------
class PropertyEditScene: public Scene
{
public:
    static constexpr int GroupRows=20;

    void build(SceneContext &ctx) override
    {
        m_grid=ctx.canvas->newChild<controls::PropertyGrid>();
        m_grid->setDock(DockPosition::Center);

        const int n=std::max(ctx.n, 1);
        controls::PropertyGroup *group=nullptr;

        for(int i=0; i < n; ++i)
        {
            if(i%GroupRows == 0)
                group=m_grid->addGroup("Group "+std::to_string(i/GroupRows));

            controls::PropertyRow *row=m_grid->addRow(group, "Value "+std::to_string(i), "int");

            row->setValueText("100");
            row->setDefaultValueText("100");
            m_row=row;
        }
    }
    void step(SceneContext &ctx, int frame) override
    {
        if(frame == -3)
        {
            m_grid->getScroll()->scrollToBottom();
            return;
        }
        if(frame < -1)
            return;
        if(!m_pressed)
        {
            controls::Base *editor=m_row->getEditor();

            moveMouse(ctx, m_mouse, editor->localPosToCanvas(Point(editor->getWidth()/2, editor->getHeight()/2)));
            ctx.canvas->inputMouseButton(0, true);
            m_pressed=true;
        }
        if(frame < 0)
            return;
        moveMouse(ctx, m_mouse, m_mouse+Point((frame/10)%2 == 0?3:-3, 0));
        if(frame == ctx.frames-1)
            ctx.canvas->inputMouseButton(0, false);
    }
private:
    controls::PropertyGrid *m_grid=nullptr;
    controls::PropertyRow *m_row=nullptr;
    bool m_pressed=false;
    Point m_mouse{-1, -1};
};

//-----------------------------------------------------------------------------
// dock-preview: a DockSpace filling the canvas, four leaves (left, right, top
// and bottom of the middle) holding N Labels between them, and a "drag" panel
// of its own in the middle whose tab is pressed and dragged past the threshold
// in the warm-up, so the space holds the input. Each measured frame moves the
// mouse to the next of a cycle of the drop targets: each leaf's Center, Left
// and Top compass targets, the space's four edge targets and a point on no
// target. A frame writes only the overlay's slots (the targets of the group
// under the mouse, the lit one and the preview), hit-tests nothing and lays
// nothing out, at any N; the drag is never let go (the scene's canvas, deleted
// with it held, ends it).
//-----------------------------------------------------------------------------
class DockPreviewScene: public Scene
{
public:
    void build(SceneContext &ctx) override
    {
        static const char *const Names[]={"left", "right", "top", "bottom"};

        m_space=ctx.canvas->newChild<controls::DockSpace>();
        m_space->setDock(DockPosition::Center);
        for(int i=0; i < 4; ++i)
        {
            controls::DockPanel *panel=m_space->newPanel(Names[i], Names[i]);
            const int count=ctx.n/4+((i < ctx.n%4) ? 1 : 0);

            labelGrid(panel, count, 4, 4, 3, "Label ");
            m_panels.push_back(panel);
        }
        m_drag=m_space->newPanel("drag", "Drag me");
        m_drag->newChild<controls::Label>()->setText("dragged");
        m_space->dock(m_drag, nullptr, controls::DockArea::Center);
        m_space->dock(m_panels[2], m_drag, controls::DockArea::Top, 0.3f);
        m_space->dock(m_panels[3], m_drag, controls::DockArea::Bottom, 0.3f);
        m_space->dock(m_panels[0], nullptr, controls::DockArea::Left, 0.25f);
        m_space->dock(m_panels[1], nullptr, controls::DockArea::Right, 0.25f);
    }

    void step(SceneContext &ctx, int frame) override
    {
        if(frame == -3)
        {
            const Rect tab=m_drag->getTabButton()->getCanvasBounds();

            moveMouse(ctx, m_mouse, Point(tab.x+tab.w/2, tab.y+tab.h/2));
            ctx.canvas->inputMouseButton(0, true);
            return;
        }
        if(frame == -2)
        {
            moveMouse(ctx, m_mouse, m_mouse+Point(0, 20));
            return;
        }
        if(frame == -1)
        {
            // the cycle, worked out once the layout has placed every group
            const controls::DockLayout &layout=m_space->getLayout();
            static const controls::DockArea Areas[]={controls::DockArea::Center,
                controls::DockArea::Left, controls::DockArea::Top};
            static const controls::DockArea Edges[]={controls::DockArea::Left,
                controls::DockArea::Top, controls::DockArea::Right, controls::DockArea::Bottom};

            for(controls::DockPanel *panel:m_panels)
            {
                for(controls::DockArea area:Areas)
                {
                    const Rect r=m_space->compassTargetRect(layout.groupOf(panel->getId()), area);
                    m_targets.push_back(Point(r.x+r.w/2, r.y+r.h/2));
                }
            }
            for(controls::DockArea area:Edges)
            {
                const Rect r=m_space->edgeTargetRect(area);
                m_targets.push_back(Point(r.x+r.w/2, r.y+r.h/2));
            }
            const Rect left=m_panels[0]->getCanvasBounds();
            m_targets.push_back(Point(left.x+left.w/2, left.y+8));
            return;
        }
        if(frame < 0 || m_targets.empty())
            return;
        moveMouse(ctx, m_mouse, m_targets[size_t(frame)%m_targets.size()]);
    }

private:
    controls::DockSpace *m_space=nullptr;
    controls::DockPanel *m_drag=nullptr;
    std::vector<controls::DockPanel *> m_panels;
    std::vector<Point> m_targets;
    Point m_mouse=Point(-1, -1);
};

const std::vector<SceneInfo> &scenes()
{
    static const std::vector<SceneInfo> list=
    {
        {"build", "construct an N-item tree of mixed controls under a bold title and run its first frame",
            true, 1000, 0, 1, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new MixedTreeScene()); }, true},
        {"idle", "the build tree, settled, with no input",
            true, 1000, 5, 10, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new MixedTreeScene()); }},
        {"property-slider-drag", "drag the first logarithmic PropertySlider among N real rows",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new PropertySliderScene(false)); }},
        {"property-edit", "drag the first DragNumber row of a PropertyGrid of N rows in groups of 20",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new PropertyEditScene()); }},
        {"property-slider-entry", "open and cancel typed entry in the first PropertySlider among N real rows",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new PropertySliderScene(true)); }},
        {"hover-sweep", "move the mouse one row down a ListBox of N rows per frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new HoverSweepScene()); }},
        {"set-text", "K of N Labels get a new string of the same length per frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new SetTextScene()); }},
        {"type", "type into the middle of a focused TextBoxMultiline of N wrapped words",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TypeScene()); }},
        {"scroll", "turn the wheel one notch per frame over a ScrollControl of N Button rows",
            true, 1000, 3, 20, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new ScrollScene()); }},
        {"vlist-variable-scroll", "turn the wheel one notch per frame over a variable-height VirtualList of N wrapped rows",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new VariableListScrollScene()); }},
        {"drag", "drag a Window of 40 controls by its title bar over N Labels",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new DragScene()); }},
        {"translucent-drag", "drag a translucent Window of 40 controls by its title bar over N Labels",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TranslucentDragScene()); }},
        {"opacity-step", "step the opacity of a 40-control panel over N Labels per frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new OpacityStepScene()); }},
        {"overlay-fade", "fade an auto-hiding 20-Button OverlayPanel over N Labels out and back in by the mouse",
            true, 1000, 3, 28, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new OverlayFadeScene()); }},
        {"drawer-slide", "slide an Overlay Drawer of 20 Buttons open and closed over a body of N Labels",
            true, 1000, 3, 28, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new DrawerSlideScene()); }},
        {"tree-toggle", "collapse and expand a 50-leaf node near the top of an N-node TreeControl",
            true, 1000, 3, 20, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new TreeToggleScene()); }},
        {"tree-table-toggle", "collapse and expand a 50-row node near the top of an N-node TreeTable",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TreeTableToggleScene()); }},
        {"tree-table-insert", "insert a leaf under and remove it from an expanded node near the top of an N-node TreeTable",
            true, 1000, 4, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TreeTableInsertScene()); }},
        {"tree-relabel", "relabel a closed TreeControl node holding N rows per frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TreeRelabelScene()); }},
        {"add-remove", "add one Label and delete another per frame among N",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new AddRemoveScene()); }},
        {"bring-to-front", "bring the next of 8 Windows holding N Labels to the front per frame",
            true, 1000, 3, 16, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new BringToFrontScene()); }},
        {"resize", "the build tree, the canvas resized between 3/4 of --size and --size per frame",
            true, 1000, 3, 10, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new ResizeScene()); }},
        {"scale", "the build tree at Canvas::setScale 1.5, 2 and 1 in turn",
            true, 1000, 3, 9, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new ScaleScene()); }},
        {"nested-resize", "N Labels in Center-docked panels and ScrollControls nested K deep, the canvas resized per frame",
            true, 1000, 3, 10, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new NestedResizeScene()); }, false, 8},
        {"animate", "K indeterminate ProgressBars and a blinking caret among N idle Labels",
            true, 1000, 90, 60, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new AnimateScene()); }},
        {"hidden-pages", "hover a header Button above K hidden pages of N Buttons, shown slots at both ends",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new HiddenPagesScene()); }},
        {"hidden-gaps", "N Buttons, all hidden but every K+1-th: runs of one shown slot between gaps of K",
            true, 1000, 3, 20, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new HiddenGapsScene()); }},
        {"code-edit", "type, break and join lines, undo and open and close a block scalar at line 500 of a highlighted CodeEditor of N YAML lines",
            true, 1000, 3, 24, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new CodeEditScene()); }},
        {"code-edit-wrap", "code-edit's edits at the end of a wrapped line in a wrapped CodeEditor of N lines",
            true, 1000, 3, 24, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new CodeEditWrapScene()); }},
        {"code-scroll", "scroll a highlighted CodeEditor of N YAML lines with line numbers one line per frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new CodeScrollScene()); }},
        {"hex-scroll", "scroll a HexView of N bytes one row per frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new HexScrollScene()); }},
        {"log-append", "append 17 rows a frame to a following LogView of N wrapped rows",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new LogAppendScene(LogAppendScene::Mode::Following)); }},
        {"log-append-detached", "append 17 rows a frame to a LogView of N wrapped rows scrolled 300 rows up",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new LogAppendScene(LogAppendScene::Mode::Detached)); }},
        {"log-append-capped", "append 17 rows a frame to a following LogView of N rows capped at 2000",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new LogAppendScene(LogAppendScene::Mode::Capped)); }},
        {"terminal-redraw", "rewrite K rows of a Terminal's screen a frame, its scrollback N lines at the cap",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TerminalScene(TerminalScene::Mode::Redraw)); }, false, 8},
        {"terminal-flood", "feed 48 coloured lines a frame to a following Terminal, its scrollback N lines at the cap",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TerminalScene(TerminalScene::Mode::Flood)); }},
        {"terminal-scroll", "scroll a Terminal's view up its N-line scrollback a line a frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TerminalScene(TerminalScene::Mode::Scroll)); }},
        {"clipped-scroll", "six 400x200 ScrollControls of N Button rows between them, scrolled to the middle, settled",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new ClippedScrollScene()); }},
        {"graph-drag", "drag the first of N linked nodes in a NodeGraph by its title bar",
            true, 300, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new GraphDragScene()); }},
        {"graph-marquee", "grow a marquee from a NodeGraph's empty space over the first of N linked nodes",
            true, 300, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new GraphMarqueeScene()); }},
        {"graph-pan", "pan a NodeGraph of N linked nodes with a right drag",
            true, 300, 3, 20, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new GraphPanScene()); }},
        {"chart-append", "append a point per frame to a Chart's line of N points in a fixed x range",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new ChartAppendScene()); }},
        {"timeline-hover", "move the mouse onto another bar per frame of a Timeline of N bars over 100 lanes",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TimelineHoverScene()); }},
        {"graph-zoom", "zoom a NodeGraph of N linked nodes a wheel notch in and out in turn",
            true, 300, 3, 20, Scaling::Linear,
            []{ return std::unique_ptr<Scene>(new GraphZoomScene()); }},
        {"reorder-drag", "drag an item of an N-item VirtualList across its gaps, then let it auto-scroll",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new ReorderDragScene()); }},
        {"curve-key-drag", "drag and snap a key of a CurveEditor's curve of N Smooth keys, between its neighbours",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new CurveKeyDragScene()); }},
        {"thumb-scroll", "scroll an 800x600 ThumbnailGrid of N image cells one row a frame",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new ThumbScrollScene()); }},
        {"tree-drag", "drag a node of an N-node TreeTable across the gaps and into the rows of an expanded root's leaves",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TreeDragScene()); }},
        {"tree-filter", "set the next query of a cycle per frame on an N-node TreeTable whose matches are 20 leaves",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TreeFilterScene()); }},
        {"multi-select", "a click, a Shift+click range and Ctrl+click toggles on screen in a multiple-selection VirtualList of N items",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new MultiSelectScene()); }},
        {"dock-preview", "drag a DockSpace tab across the drop targets of four leaves holding N Labels between them",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new DockPreviewScene()); }},
        {"table-cell-edit", "open, type into and commit a cell editor and swap two columns on screen in a source-mode DataTable of N items",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new TableCellEditScene()); }},
        {"sequencer-drag", "drag a clip along its gap a step per frame in a Sequencer of N clips over 20 tracks",
            true, 1000, 3, 20, Scaling::Local,
            []{ return std::unique_ptr<Scene>(new SequencerDragScene()); }},
    };
    return list;
}

}//namespace bench
}//namespace gweni

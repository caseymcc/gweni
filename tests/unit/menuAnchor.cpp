/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  A MenuItem's menu is placed from its item on every layout pass (#517). A
 *  MenuStrip item's menu opened with openMenu() before any frame is drawn has
 *  its top-left at (the item's canvas x, the item's bottom + 1) once the first
 *  frames have settled, the place an opening after layout gives, at canvas
 *  scales 1, 1.5 and 2; opened first before any frame, then closed and opened
 *  again, it is at that same place every time. An item that moves while its
 *  menu is open (an earlier item's text grown, the canvas resized under a strip
 *  on the right) has its menu at its new place on the next settled frame, each
 *  frame laying out in at most one pass, and a frame where nothing moved runs
 *  no layout pass, enters no control and writes no slot. A Top-docked sibling
 *  grown over the strip's panel moves it (a pure move, which lays out neither
 *  it nor the strip): the open menu, and a submenu open under it, are at their
 *  items' new places in that frame, in one pass and with no layout-verify
 *  difference, and the next frame lays out and writes nothing (#574), at canvas
 *  scales 1, 1.5 and 2; with the strip in a ZoomPanel, so are both after a pan
 *  and after a zoom, which move the items with no layout pass, placed from
 *  the items' drawn rects. Those run with layout verification on and off (its full pass
 *  would put a lagging menu right before the checks). A submenu opens to the
 *  right of its item, its top at the item's top, and on the item's left where
 *  the canvas's right edge leaves it no room. Popup::placement's Left mirrors
 *  Right (on the anchor's left, on its right where the area's left edge leaves
 *  no room, bottom-aligned at the bottom), and its leftward out-parameter says
 *  which side each placement took, before it was kept inside the area: a Right
 *  flipped, a Left kept, a Below right-aligned, a context menu flipped to the
 *  cursor's left (#573). A submenu opens on the side the menu holding its
 *  item went in this pass: in a four-level chain whose second level flips at
 *  the right edge, the third and fourth open on their items' left though the
 *  right has room, and no two menus but a submenu and its parent overlap; a
 *  canvas grown wide enough brings every level back to the right in that
 *  frame, in one pass, and one narrowed again flips them back, with layout
 *  verification on and off; a level whose left has no room goes right, and
 *  its submenu with it. A context menu flipped to the cursor's left and a
 *  strip menu right-aligned at the right edge open their submenus on the
 *  left, and a canvas grown wide enough puts both back on the right in one
 *  pass. Directly reopening a context menu at a flipped or genuinely clamped
 *  cursor, or retargeting a shown anchored menu with openNextTo(), closes
 *  its own descendant chain immediately, drops each hidden follower on the
 *  next update, and leaves unrelated menus open. The parent and a reopened
 *  chain settle at their new placements with no work on the unchanged frame.
 *
 *  openMenu() anchors the menu to its item (Menu::openNextTo, self-placed on
 *  the canvas at the size the canvas gives a menu it places) until the menu
 *  is hidden, a setPos() after it (which then wins, kept inside the canvas,
 *  the item's moves taking it nowhere) or an openAt() (at the cursor, flipped
 *  at the right edge as a context menu).
 *
 *  The canvas follows the open anchored menus (Canvas::anchoredMenus(): the
 *  open strip menu and its open submenus, nothing else): a frame whose pass
 *  lays out the strip places the menu in that pass, at the item's new place;
 *  three levels of submenus, opened before any frame and moved with the
 *  strip, each follow their item; a menu numbered before its strip (the strip
 *  brought to the front after it opened) still ends at its item, each frame
 *  in one pass. Hiding the strip closes its menu and the submenu
 *  open under it; deleting the strip, delayed or outright, or a control a menu
 *  was opened next to closes the menu, and the list holds no deleted menu or
 *  closed one after the next frame, a canvas deleted with menus open
 *  included.
 */
#include "headlessFixture.h"

#include <gweni/controls/menu.h>
#include <gweni/controls/menuItem.h>
#include <gweni/controls/menuStrip.h>
#include <gweni/controls/popup.h>
#include <gweni/controls/zoomPanel.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <vector>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::MenuStrip *strip=nullptr;
    controls::MenuItem *file=nullptr;
    controls::MenuItem *edit=nullptr;
    //! In File's menu, with a submenu of its own.
    controls::MenuItem *recent=nullptr;

    //! With Holder::BelowTop, a 20-unit Base docked Top on the canvas, above
    //! the strip's panel.
    controls::Base *top=nullptr;
    //! With Holder::Zoomed, the ZoomPanel holding the strip.
    controls::ZoomPanel *zoom=nullptr;

    //! Where the strip is.
    enum class Holder
    {
        //! on the canvas
        Canvas,
        //! in a 150-unit panel docked on the canvas's right, so its items move
        //! with the canvas's width and sit near its right edge
        RightPanel,
        //! in a panel docked Center under a 20-unit Base docked Top (top), so
        //! a new height of that Base moves the panel alone, a pure move
        BelowTop,
        //! in a 300x200 ZoomPanel (zoom) at (20, 30), its content 300x200, so
        //! a pan or zoom moves its items with no layout pass
        Zoomed
    };

    //! A 400x300 canvas at \p scale with a strip of File and Edit, each with a
    //! menu, File's holding Recent, which has a submenu, held by \p holder.
    explicit Scene(float scale=1.0f, Holder holder=Holder::Canvas)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setScale(scale);
        canvas->setSize(400, 300);

        controls::Base *parent=canvas;

        if(holder == Holder::RightPanel)
        {
            parent=canvas->newChild<controls::Base>();
            parent->setDock(DockPosition::Right);
            parent->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
            parent->setWidth(150);
        }
        else if(holder == Holder::BelowTop)
        {
            top=canvas->newChild<controls::Base>();
            top->setDock(DockPosition::Top);
            top->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
            top->setHeight(20);
            parent=canvas->newChild<controls::Base>();
            parent->setDock(DockPosition::Center);
        }
        else if(holder == Holder::Zoomed)
        {
            zoom=canvas->newChild<controls::ZoomPanel>();
            zoom->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
            zoom->setBounds(20, 30, 300, 200);
            zoom->setContentSize(Point(300, 200));
            parent=zoom;
        }

        strip=parent->newChild<controls::MenuStrip>();
        file=strip->addItem("File");
        edit=strip->addItem("Edit");

        controls::Menu *fileMenu=file->getMenu();

        fileMenu->addItem("New");
        recent=fileMenu->addItem("Recent");
        recent->getMenu()->addItem("a much longer file name.txt");
        recent->getMenu()->addItem("b.txt");
        edit->getMenu()->addItem("Undo");
        edit->getMenu()->addItem("Redo");
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        delete canvas;
    }

    //! Both phases, so every pending state change is drawn and cleared.
    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    //! Frames until one runs no layout pass (at most 4), each laying out in
    //! at most one pass.
    void settle()
    {
        for(int i=0; i < 4; ++i)
        {
            frame();
            CHECK(canvas->getLayoutStats().passes <= 1);
            CHECK_FALSE(canvas->getLayoutStats().renderLayout);

            if(canvas->getLayoutStats().passes == 0)
                return;
        }
        FAIL("layout did not settle in 4 frames");
    }
};

Rect canvasRect(controls::Base *control)
{
    const Point origin=control->localPosToCanvas(Point(0, 0));
    return Rect(origin.x, origin.y, control->getWidth(), control->getHeight());
}

//! Where a strip item's menu belongs: at the item's left, 1 below it.
Point belowItem(controls::MenuItem *item)
{
    const Rect r=canvasRect(item);
    return Point(r.x, r.y+r.h+1);
}

Point topLeft(controls::Base *control)
{
    return Point(control->getX(), control->getY());
}

//! A control's top-left is \p p, x and y checked on their own so a failure
//! shows both.
#define CHECK_AT(control, p) \
    do { \
        const Point at_=(p); \
        CHECK((control)->getX() == at_.x); \
        CHECK((control)->getY() == at_.y); \
    } while(false)

//! A strip of one item, its menu and a chain of submenus under it, one item
//! a level (\p texts: level i's item, the last level's leaf), on a canvas whose
//! width and a Left-docked spacer (pushing the strip right, so the chain has
//! room on its left) are set by place().
struct Chain
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    controls::Base *spacer=nullptr;
    controls::MenuItem *top=nullptr;
    //! items[i] is in menus[i] and opens menus[i+1]; menus[0] is top's.
    std::vector<controls::MenuItem *> items;
    std::vector<controls::Menu *> menus;
    //! The menus' widths, measured by measure().
    std::vector<int> widths;

    explicit Chain(const std::vector<String> &texts)
    {
        canvas=new controls::Canvas(&skin);
        canvas->setSize(4000, 400);
        spacer=canvas->newChild<controls::Base>();
        spacer->setDock(DockPosition::Left);
        spacer->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
        spacer->setWidth(10);

        controls::Base *panel=canvas->newChild<controls::Base>();

        panel->setDock(DockPosition::Center);

        controls::MenuStrip *strip=panel->newChild<controls::MenuStrip>();

        top=strip->addItem("Top");
        menus.push_back(top->getMenu());

        for(size_t i=0; i+1 < texts.size(); ++i)
        {
            items.push_back(menus.back()->addItem(texts[i]));
            menus.push_back(items.back()->getMenu());
        }
        menus.back()->addItem(texts.back());
    }

    Chain(const Chain &)=delete;
    Chain &operator=(const Chain &)=delete;

    ~Chain()
    {
        delete canvas;
    }

    void frame()
    {
        canvas->updateCanvas();
        canvas->renderCanvas();
    }

    void settle()
    {
        for(int i=0; i < 4; ++i)
        {
            frame();
            CHECK(canvas->getLayoutStats().passes <= 1);

            if(canvas->getLayoutStats().passes == 0)
                return;
        }
        FAIL("layout did not settle in 4 frames");
    }

    //! Opens the whole chain, then every menu's width, on the wide canvas.
    void open()
    {
        top->openMenu();

        for(controls::MenuItem *item : items)
            item->openMenu();
        settle();

        for(controls::Menu *menu : menus)
        {
            REQUIRE(menu->visible());
            widths.push_back(menu->getWidth());
        }
    }

    //! A canvas \p width wide with the strip \p left units in.
    void place(int width, int left)
    {
        canvas->setSize(width, 400);
        spacer->setWidth(left);
    }

    //! Where the strip's item starts.
    int topX()
    {
        return canvasRect(top).x;
    }

    //! Where items[i] ends.
    int itemRight(size_t i)
    {
        const Rect r=canvasRect(items[i]);
        return r.x+r.w;
    }
};

//! Level \p i (from 1) of \p chain sits on its item's left, top to top.
bool onLeft(Chain &chain, size_t i)
{
    const Rect item=canvasRect(chain.items[i-1]);
    controls::Menu *menu=chain.menus[i];

    return (menu->getX()+menu->getWidth() == item.x) && (menu->getY() == item.y);
}

//! Level \p i (from 1) of \p chain sits on its item's right, top to top.
bool onRight(Chain &chain, size_t i)
{
    const Rect item=canvasRect(chain.items[i-1]);
    controls::Menu *menu=chain.menus[i];

    return (menu->getX() == item.x+item.w) && (menu->getY() == item.y);
}

bool overlap(controls::Base *a, controls::Base *b)
{
    return (a->getX() < b->getX()+b->getWidth()) && (b->getX() < a->getX()+a->getWidth())
        && (a->getY() < b->getY()+b->getHeight()) && (b->getY() < a->getY()+a->getHeight());
}

//! No two open menus of the chain overlap but a submenu and the menu holding
//! its item, which it overlaps only past its item's edge (the menu's padding).
void checkNoOverlap(Chain &chain)
{
    for(size_t i=0; i < chain.menus.size(); ++i)
    {
        for(size_t j=i+2; j < chain.menus.size(); ++j)
        {
            CAPTURE(i);
            CAPTURE(j);
            CHECK_FALSE(overlap(chain.menus[i], chain.menus[j]));
        }
    }
}

//! A settled frame with the menu open: no layout pass, no control entered,
//! no slot written.
template<class SceneT>
void checkSettled(SceneT &scene)
{
    scene.frame();
    CHECK(scene.canvas->getLayoutStats().passes == 0);
    CHECK(scene.canvas->getLayoutStats().visited == 0);
    CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
    CHECK(scene.renderer.frameStats().textSlotsWritten == 0);
}

}//namespace

TEST_CASE("Menu anchor: a strip menu opened before any frame opens below its item, as one opened after layout")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene early(scale);
        early.edit->openMenu();
        early.settle();

        Scene late(scale);
        late.settle();
        late.edit->openMenu();
        late.settle();

        controls::Menu *earlyMenu=early.edit->getMenu();
        controls::Menu *lateMenu=late.edit->getMenu();

        REQUIRE(earlyMenu->visible());
        REQUIRE(lateMenu->visible());
        // behind the strip's 5-unit left padding and the File item
        REQUIRE(canvasRect(early.edit).x > 5);
        CHECK_AT(earlyMenu, belowItem(early.edit));
        CHECK_AT(lateMenu, belowItem(late.edit));
        CHECK_AT(earlyMenu, topLeft(lateMenu));
        checkSettled(early);
        checkSettled(late);
    }
}

TEST_CASE("Menu anchor: a strip menu opened, closed and opened again opens at the same place")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene scene(scale);
        controls::Menu *menu=scene.edit->getMenu();

        scene.edit->openMenu();
        scene.settle();

        const Point first=topLeft(menu);

        CHECK_AT(menu, belowItem(scene.edit));

        for(int i=0; i < 3; ++i)
        {
            CAPTURE(i);
            scene.edit->closeMenu();
            scene.settle();
            CHECK_FALSE(menu->visible());
            scene.edit->openMenu();
            scene.settle();
            CHECK(menu->visible());
            CHECK_AT(menu, first);
            checkSettled(scene);
        }
    }
}

TEST_CASE("Menu anchor: an open strip menu follows its item when an earlier item's text grows")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene scene(scale);
        controls::Menu *menu=scene.edit->getMenu();

        scene.settle();
        scene.edit->openMenu();
        scene.settle();

        const Rect before=canvasRect(scene.edit);

        CHECK_AT(menu, belowItem(scene.edit));
        checkSettled(scene);

        scene.file->setText("File with a much longer caption");
        scene.file->sizeToContents();
        // the strip laid out, the menu is placed in the same pass, after it
        scene.frame();
        CHECK(scene.canvas->getLayoutStats().passes == 1);
        CHECK_AT(menu, belowItem(scene.edit));
        scene.settle();

        REQUIRE(canvasRect(scene.edit).x > before.x);
        CHECK(menu->visible());
        CHECK_AT(menu, belowItem(scene.edit));
        checkSettled(scene);
    }
}

TEST_CASE("Menu anchor: an open strip menu follows its item when the canvas is resized")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene scene(scale, Scene::Holder::RightPanel);
        controls::Menu *menu=scene.file->getMenu();

        scene.settle();
        scene.file->openMenu();
        scene.settle();

        const Rect before=canvasRect(scene.file);

        CHECK_AT(menu, belowItem(scene.file));

        for(int width : {340, 460, 400})
        {
            CAPTURE(width);
            scene.canvas->setSize(width, 300);
            scene.settle();

            const Rect item=canvasRect(scene.file);

            REQUIRE(item.x == before.x+width-400);
            CHECK(menu->visible());
            CHECK_AT(menu, belowItem(scene.file));
            // kept inside the canvas
            CHECK(menu->getX()+menu->getWidth() <= width);
            checkSettled(scene);
        }
    }
}

TEST_CASE("Menu anchor: a submenu opens on its item's right, its top at the item's top")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene scene(scale);
        controls::Menu *submenu=scene.recent->getMenu();

        scene.settle();
        scene.file->openMenu();
        scene.settle();
        scene.recent->openMenu();
        scene.settle();

        const Rect item=canvasRect(scene.recent);

        REQUIRE(submenu->visible());
        REQUIRE(item.x+item.w+submenu->getWidth() <= 400);
        CHECK(submenu->getX() == item.x+item.w);
        CHECK(submenu->getY() == item.y);
        checkSettled(scene);
    }
}

TEST_CASE("Menu anchor: a submenu opens on its item's left where the canvas's right edge leaves no room")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene scene(scale, Scene::Holder::RightPanel);
        controls::Menu *submenu=scene.recent->getMenu();

        scene.settle();
        scene.file->openMenu();
        scene.settle();
        scene.recent->openMenu();
        scene.settle();

        const Rect item=canvasRect(scene.recent);

        REQUIRE(submenu->visible());
        // past the right edge on the right, room on the left
        REQUIRE(item.x+item.w+submenu->getWidth() > 400);
        REQUIRE(item.x-submenu->getWidth() >= 0);
        CHECK(submenu->getX()+submenu->getWidth() == item.x);
        CHECK(submenu->getY() == item.y);
        // left of its parent menu, over at most its padding
        CHECK(submenu->getX() < scene.file->getMenu()->getX());
        checkSettled(scene);
    }
}

TEST_CASE("Menu anchor: Popup::placement Left mirrors Right, and says which side each placement went")
{
    using controls::Popup;
    using controls::PopupPlacement;

    const Rect area(0, 0, 400, 300);
    const Point size(80, 50);
    const int gap=Popup::Gap;
    bool leftward=false;

    // placed with leftward set true and false first, so it must be written
    auto place=[&](const Rect &anchor, const Point &at, PopupPlacement side)
    {
        bool fromFalse=false;

        leftward=true;
        Popup::placement(anchor, at, area, side, gap, &fromFalse);
        const Point pos=Popup::placement(anchor, at, area, side, gap, &leftward);
        CHECK(leftward == fromFalse);
        return pos;
    };
    auto same=[](const Point &a, const Point &b) { return a.x == b.x && a.y == b.y; };

    // left of the anchor, top edges aligned
    CHECK(same(place(Rect(200, 30, 60, 20), size, PopupPlacement::Left), Point(200-gap-80, 30)));
    CHECK(leftward);
    // no room on the left: on the right
    CHECK(same(place(Rect(40, 30, 60, 20), size, PopupPlacement::Left), Point(40+60+gap, 30)));
    CHECK_FALSE(leftward);
    // exactly room on the left: stays there
    CHECK(same(place(Rect(80+gap, 30, 60, 20), size, PopupPlacement::Left), Point(0, 30)));
    CHECK(leftward);
    // past the bottom: bottom edges aligned, on either side
    CHECK(same(place(Rect(200, 270, 60, 20), size, PopupPlacement::Left), Point(200-gap-80, 290-50)));
    CHECK(leftward);
    CHECK(same(place(Rect(40, 270, 60, 20), size, PopupPlacement::Left), Point(40+60+gap, 290-50)));
    CHECK_FALSE(leftward);
    // room on neither side: on the right, kept inside against the right edge;
    // leftward is the side taken, not the position kept inside
    CHECK(same(place(Rect(10, 100, 380, 20), Point(390, 50), PopupPlacement::Left), Point(400-390, 100)));
    CHECK_FALSE(leftward);
    // an area not at the origin: its left edge is area.x
    {
        const Rect inner(100, 100, 200, 200);

        leftward=true;
        CHECK(same(Popup::placement(Rect(150, 120, 20, 20), size, inner, PopupPlacement::Left, gap, &leftward),
            Point(150+20+gap, 120)));
        CHECK_FALSE(leftward);
        leftward=false;
        CHECK(same(Popup::placement(Rect(250, 120, 20, 20), size, inner, PopupPlacement::Left, gap, &leftward),
            Point(250-gap-80, 120)));
        CHECK(leftward);
    }

    // Right: on the right is not leftward, flipped to the left is
    CHECK(same(place(Rect(20, 30, 60, 20), size, PopupPlacement::Right), Point(20+60+gap, 30)));
    CHECK_FALSE(leftward);
    CHECK(same(place(Rect(300, 30, 60, 20), size, PopupPlacement::Right), Point(300-gap-80, 30)));
    CHECK(leftward);
    // room on neither side: flipped, kept inside at the left edge, still leftward
    CHECK(same(place(Rect(10, 100, 380, 20), Point(390, 50), PopupPlacement::Right), Point(0, 100)));
    CHECK(leftward);

    // Below: left-aligned is not leftward, above it neither, right-aligned is
    CHECK(same(place(Rect(20, 30, 60, 20), size, PopupPlacement::Below), Point(20, 30+20+gap)));
    CHECK_FALSE(leftward);
    CHECK(same(place(Rect(20, 260, 60, 20), size, PopupPlacement::Below), Point(20, 260-gap-50)));
    CHECK_FALSE(leftward);
    CHECK(same(place(Rect(350, 30, 40, 20), size, PopupPlacement::Below), Point(390-80, 30+20+gap)));
    CHECK(leftward);
    CHECK(same(place(Rect(350, 260, 40, 20), size, PopupPlacement::Below), Point(310, 260-gap-50)));
    CHECK(leftward);

    // without the out-parameter, the same places
    CHECK(same(Popup::placement(Rect(200, 30, 60, 20), size, area, PopupPlacement::Left), Point(200-gap-80, 30)));
    CHECK(same(Popup::placement(Rect(300, 30, 60, 20), size, area, PopupPlacement::Right), Point(300-gap-80, 30)));

    // a context menu at the cursor: leftward exactly when flipped to its left
    for(const Point &cursor : {Point(10, 20), Point(350, 20), Point(10, 280), Point(390, 290)})
    {
        CAPTURE(cursor.x);
        CAPTURE(cursor.y);
        bool menuLeftward=cursor.x < 200;
        const Point at=controls::Menu::placement(cursor, size, area, &menuLeftward);

        CHECK(same(at, controls::Menu::placement(cursor, size, area)));
        CHECK(menuLeftward == (cursor.x+size.x > 400));
        CHECK(menuLeftward == (at.x+size.x == cursor.x));
    }
}

TEST_CASE("Menu anchor: openMenu anchors the menu to its item until it is hidden, a request or openAt")
{
    Scene scene;
    controls::Menu *menu=scene.edit->getMenu();

    scene.settle();
    CHECK(menu->getAnchor() == nullptr);

    scene.edit->openMenu();
    CHECK(menu->getAnchor() == scene.edit);
    CHECK(menu->getPlacement() == controls::Placement::Owner);
    scene.settle();
    CHECK_AT(menu, belowItem(scene.edit));

    SUBCASE("hidden")
    {
        scene.edit->closeMenu();
        CHECK(menu->getAnchor() == nullptr);
        scene.edit->openMenu();
        CHECK(menu->getAnchor() == scene.edit);
    }

    SUBCASE("a setPos after it wins, kept inside the canvas")
    {
        menu->setPos(200, 150);
        scene.settle();
        CHECK(menu->getAnchor() == nullptr);
        CHECK_AT(menu, Point(200, 150));

        // the item moving takes it nowhere
        scene.file->setText("File with a much longer caption");
        scene.file->sizeToContents();
        scene.settle();
        CHECK_AT(menu, Point(200, 150));

        menu->setPos(390, 150);
        scene.settle();
        CHECK_AT(menu, Point(400-menu->getWidth(), 150));
    }

    SUBCASE("openAt places it at the cursor instead")
    {
        menu->openAt(Point(100, 120));
        CHECK(menu->getAnchor() == nullptr);
        scene.settle();
        CHECK_AT(menu, Point(100, 120));

        // flipped to the cursor's left at the right edge, as a context menu
        menu->openAt(Point(390, 120));
        scene.settle();
        CHECK_AT(menu, Point(390-menu->getWidth(), 120));
    }
}

TEST_CASE("Menu anchor: a menu opened next to its item is the size the canvas gave it before")
{
    Scene scene;
    controls::Menu *anchored=scene.edit->getMenu();
    // the same items in a menu the canvas places
    controls::Menu *placed=scene.canvas->newChild<controls::Menu>();

    placed->addItem("Undo");
    placed->addItem("Redo");
    scene.settle();
    scene.edit->openMenu();
    placed->openAt(Point(200, 100));
    scene.settle();

    CHECK(anchored->getPlacement() == controls::Placement::Owner);
    CHECK(placed->getPlacement() == controls::Placement::Parent);
    CHECK(anchored->getWidth() == placed->getWidth());
    CHECK(anchored->getHeight() == placed->getHeight());
    CHECK(anchored->getHeight() > 0);
}

namespace
{

//! Whether \p menu is in the canvas's followed menus.
bool followed(Scene &scene, controls::Menu *menu)
{
    const std::vector<controls::Menu *> &menus=scene.canvas->anchoredMenus();
    return std::find(menus.begin(), menus.end(), menu) != menus.end();
}

//! A context menu with one or two descendants, opened without hover or
//! keyboard selection, and an unrelated menu that must stay open.
struct ReopeningScene: Scene
{
    controls::Base *box=nullptr;
    controls::Menu *menu=nullptr;
    controls::Menu *unrelated=nullptr;
    std::vector<controls::MenuItem *> owners;
    std::vector<controls::Menu *> descendants;

    explicit ReopeningScene(int depth=1)
    {
        canvas->setSize(1200, 400);
        box=canvas->newChild<controls::Base>();
        box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        box->setBounds(10, 100, 80, 30);
        menu=box->createContextMenu();

        controls::Menu *parent=menu;

        for(int i=0; i < depth; ++i)
        {
            controls::MenuItem *item=parent->addItem(i == 0 ? "a much longer item name here" : "Deeper");

            owners.push_back(item);
            parent=item->getMenu();
            descendants.push_back(parent);
        }
        parent->addItem("Leaf");
        unrelated=canvas->newChild<controls::Menu>();
        unrelated->addItem("Unrelated");
        canvas->inputMouseMoved(1190, 390, 0, 0);
        settle();
    }

    void openDescendants()
    {
        for(controls::MenuItem *item : owners)
            item->openMenu();
        settle();

        for(size_t i=0; i < owners.size(); ++i)
        {
            controls::Menu *parent=i == 0 ? menu : descendants[i-1];

            REQUIRE(descendants[i]->visible());
            REQUIRE(owners[i]->isMenuOpen());
            REQUIRE_FALSE(owners[i]->isHovered());
            REQUIRE_FALSE(parent->isKeyboardNavigating());
            REQUIRE(owners[i]->isHighlighted());
            REQUIRE(followed(*this, descendants[i]));
        }
        checkSettled(*this);
    }

    void checkClosed()
    {
        REQUIRE(menu->visible());
        CHECK(unrelated->visible());

        for(size_t i=0; i < owners.size(); ++i)
        {
            CAPTURE(i);
            CHECK_FALSE(owners[i]->isHovered());
            CHECK(descendants[i]->hidden());
            CHECK_FALSE(owners[i]->isMenuOpen());
            CHECK_FALSE(owners[i]->isHighlighted());
        }
        frame();
        CHECK(canvas->getLayoutStats().passes <= 1);

        for(controls::Menu *descendant : descendants)
            CHECK_FALSE(followed(*this, descendant));
        settle();
        checkSettled(*this);
    }

    void checkReopened()
    {
        openDescendants();
        controls::Menu *parent=menu;
        const Rect area(0, 0, canvas->getWidth(), canvas->getHeight());

        for(size_t i=0; i < owners.size(); ++i)
        {
            CAPTURE(i);
            controls::Menu *child=descendants[i];
            const auto side=parent->isLeftward() ? controls::PopupPlacement::Left
                : controls::PopupPlacement::Right;
            const Point at=controls::Popup::placement(canvasRect(owners[i]),
                Point(child->getWidth(), child->getHeight()), area, side, 0);

            CHECK_AT(child, at);
            parent=child;
        }
        checkSettled(*this);
    }
};

void checkContextReopening(bool clamp, int depth)
{
    ReopeningScene scene(depth);

    scene.menu->openAt(Point(10, 100));
    scene.settle();
    scene.openDescendants();
    scene.unrelated->openAt(Point(10, 300));
    scene.settle();

    const Point size(scene.menu->getWidth(), scene.menu->getHeight());
    const Rect area(0, 0, scene.canvas->getWidth(), scene.canvas->getHeight());
    const Point cursor(clamp ? -25 : area.w-1, 100);
    const Point expected=controls::Menu::placement(cursor, size, area);

    if(clamp)
    {
        // It fits on the cursor's right: keepInside must actually clamp x,
        // rather than this being another right-edge flip.
        REQUIRE(cursor.x+size.x <= area.w);
        REQUIRE(cursor.x < area.x);
        REQUIRE(expected.x == area.x);
        REQUIRE(expected.x != cursor.x);
        REQUIRE(expected.x != cursor.x-size.x);
    }
    else
    {
        REQUIRE(cursor.x+size.x > area.w);
        REQUIRE(expected.x == cursor.x-size.x);
    }

    // Direct application call: deliberately no canvas->closeMenus().
    scene.menu->openAt(cursor);
    scene.checkClosed();
    CHECK_AT(scene.menu, expected);
    CHECK(scene.menu->isLeftward() == !clamp);
    scene.checkReopened();
}

}//namespace

TEST_CASE("Menu anchor: reopening a context menu at a flipped cursor closes its submenu")
{
    checkContextReopening(false, 1);
}

TEST_CASE("Menu anchor: reopening a context menu at a clamped cursor closes its submenu")
{
    checkContextReopening(true, 1);
}

TEST_CASE("Menu anchor: reopening a context menu closes every descendant in its submenu chain")
{
    checkContextReopening(false, 2);
}

TEST_CASE("Menu anchor: reopening an anchored menu next to a different anchor closes its descendants")
{
    ReopeningScene scene(2);
    controls::Base *destination=scene.canvas->newChild<controls::Base>();

    destination->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    destination->setBounds(1100, 160, 60, 30);
    scene.menu->openNextTo(scene.box, controls::PopupPlacement::Below, 3);
    scene.settle();
    scene.openDescendants();
    scene.unrelated->openAt(Point(10, 300));
    scene.settle();

    // An invalid destination preserves the entire open chain.
    const auto detached=std::unique_ptr<controls::Base>(controls::newControl<controls::Base>());

    scene.menu->openNextTo(detached.get(), controls::PopupPlacement::Below, 3);
    CHECK(scene.menu->getAnchor() == scene.box);
    for(controls::Menu *descendant : scene.descendants)
        CHECK(descendant->visible());
    checkSettled(scene);

    scene.menu->openNextTo(destination, controls::PopupPlacement::Below, 7);
    scene.checkClosed();
    CHECK(scene.menu->getAnchor() == destination);
    CHECK(followed(scene, scene.menu));
    CHECK(scene.canvas->anchoredMenus().size() == 1);

    auto checkPlacement=[&]()
    {
        const Rect area(0, 0, scene.canvas->getWidth(), scene.canvas->getHeight());
        const Point at=controls::Popup::placement(canvasRect(destination),
            Point(scene.menu->getWidth(), scene.menu->getHeight()), area,
            controls::PopupPlacement::Below, 7);

        CHECK_AT(scene.menu, at);
    };

    checkPlacement();
    // The reopened menu still follows its new anchor.
    destination->setPos(1000, 180);
    scene.settle();
    checkPlacement();
    checkSettled(scene);
    scene.checkReopened();
}

TEST_CASE("Menu anchor: the canvas follows only the open anchored menus")
{
    Scene scene;
    controls::Menu *fileMenu=scene.file->getMenu();
    controls::Menu *submenu=scene.recent->getMenu();
    // a context menu is the canvas's popup, not followed
    controls::Base *box=scene.canvas->newChild<controls::Base>();

    box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    box->setBounds(250, 200, 40, 20);

    controls::Menu *context=box->createContextMenu();

    context->addItem("Pin");
    scene.settle();
    CHECK(scene.canvas->anchoredMenus().empty());

    scene.file->openMenu();
    scene.recent->openMenu();
    CHECK(scene.canvas->anchoredMenus().size() == 2);
    CHECK(followed(scene, fileMenu));
    CHECK(followed(scene, submenu));
    // opened again: once in the list
    scene.recent->openMenu();
    CHECK(scene.canvas->anchoredMenus().size() == 2);
    scene.settle();
    checkSettled(scene);

    context->openAt(Point(250, 200));
    CHECK_FALSE(followed(scene, context));

    scene.recent->closeMenu();
    scene.frame();
    CHECK(scene.canvas->anchoredMenus().size() == 1);
    CHECK(followed(scene, fileMenu));

    scene.canvas->closeMenus();
    scene.frame();
    CHECK(scene.canvas->anchoredMenus().empty());
}

TEST_CASE("Menu anchor: three levels of submenus each follow their item")
{
    for(float scale : {1.0f, 1.5f, 2.0f})
    {
        CAPTURE(scale);

        Scene scene(scale);
        controls::MenuItem *deeper=scene.recent->getMenu()->addItem("Deeper");
        controls::MenuItem *deepest=deeper->getMenu()->addItem("Deepest");

        deepest->getMenu()->addItem("Leaf");

        // all opened before any frame
        scene.file->openMenu();
        scene.recent->openMenu();
        deeper->openMenu();
        deepest->openMenu();
        CHECK(scene.canvas->anchoredMenus().size() == 4);
        scene.settle();

        auto check=[&]()
        {
            CHECK_AT(scene.file->getMenu(), belowItem(scene.file));

            for(controls::MenuItem *item : {scene.recent, deeper, deepest})
            {
                const Rect r=canvasRect(item);
                controls::Menu *menu=item->getMenu();

                CHECK(menu->visible());
                CHECK(menu->getY() == r.y);
                // right of the item, or on its left at the canvas's edge
                CHECK(((menu->getX() == r.x+r.w) || (menu->getX()+menu->getWidth() == r.x)));
            }
        };

        check();
        checkSettled(scene);

        // the strip's first item moves the whole chain
        controls::Base *spacer=scene.strip->getParent()->newChild<controls::Base>();

        spacer->setDock(DockPosition::Top);
        spacer->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
        spacer->setHeight(20);
        // above the strip
        spacer->sendToBack();
        scene.settle();

        CHECK(canvasRect(scene.file).y >= 20);
        check();
        checkSettled(scene);
    }
}

TEST_CASE("Menu anchor: a submenu chain that flipped left goes on opening left")
{
    const bool verify=controls::layoutVerifyEnabled();
    const size_t verifyFailures=controls::layoutVerifyFailures();

    // with verification too: its full pass would put a lagging level right
    // before the checks, so both
    for(bool verifying : {false, true})
    {
        CAPTURE(verifying);
        controls::setLayoutVerify(verifying);

        // (a) the second level flips at the right edge; the third and fourth then
        // open on their items' left, where on their own they fit on the right
        Chain chain({"Recent files", "a much longer file name.txt", "Deeper", "Leaf item"});

        chain.open();

        const std::vector<int> &w=chain.widths;
        // room on the left for levels 1..3 (each on its item's left, within a
        // menu's padding of its parent's left edge)
        const int left=w[1]+w[2]+w[3]+20;

        // the second level runs past the right edge by one unit
        chain.place(4000, left);
        chain.settle();
        chain.place(chain.itemRight(0)+w[1]-1, left);
        chain.settle();

        const int width=chain.canvas->getWidth();

        REQUIRE(chain.menus[0]->getX() == chain.topX());
        CHECK_FALSE(chain.menus[0]->isLeftward());
        CHECK(onLeft(chain, 1));
        CHECK(chain.menus[1]->isLeftward());

        for(size_t i : {2, 3})
        {
            CAPTURE(i);
            // on its own the right side would have room
            const Rect item=canvasRect(chain.items[i-1]);

            CHECK(item.x+item.w+w[i] <= width);
            CHECK(onLeft(chain, i));
            CHECK(chain.menus[i]->isLeftward());
        }
        checkNoOverlap(chain);
        checkSettled(chain);

        // (b) a canvas wide enough for the whole chain on the right: every level
        // there in that frame, in one layout pass, and leftward no more
        chain.place(width+w[1]+w[2]+w[3]+20, left);
        chain.frame();
        CHECK(chain.canvas->getLayoutStats().passes == 1);
        CHECK_FALSE(chain.canvas->getLayoutStats().renderLayout);

        for(size_t i : {1, 2, 3})
        {
            CAPTURE(i);
            CHECK(onRight(chain, i));
            CHECK_FALSE(chain.menus[i]->isLeftward());
        }
        checkNoOverlap(chain);
        checkSettled(chain);

        // narrow again: the chain flips back in that frame, in one pass
        chain.place(width, left);
        chain.frame();
        CHECK(chain.canvas->getLayoutStats().passes == 1);

        for(size_t i : {1, 2, 3})
        {
            CAPTURE(i);
            CHECK(onLeft(chain, i));
        }
        checkNoOverlap(chain);
        checkSettled(chain);
    }

    CHECK(controls::layoutVerifyFailures() == verifyFailures);
    controls::setLayoutVerify(verify);
}

TEST_CASE("Menu anchor: a leftward submenu's submenu with no room on its left goes right")
{
    // (c) as above, but the third level's left leaves the fourth no room
    Chain chain({"Recent files", "a much longer file name.txt", "Deeper", "Leaf item"});

    chain.open();

    const std::vector<int> &w=chain.widths;
    const int left=w[1]+w[2]+w[3]/2;

    chain.place(4000, left);
    chain.settle();
    chain.place(chain.itemRight(0)+w[1]-1, left);
    chain.settle();

    CHECK(onLeft(chain, 1));
    CHECK(onLeft(chain, 2));
    CHECK(chain.menus[2]->isLeftward());

    const Rect item=canvasRect(chain.items[2]);

    REQUIRE(item.x-w[3] < 0);
    REQUIRE(item.x+item.w+w[3] <= chain.canvas->getWidth());
    CHECK(onRight(chain, 3));
    CHECK_FALSE(chain.menus[3]->isLeftward());
    checkSettled(chain);
}

TEST_CASE("Menu anchor: a context menu flipped left of the cursor opens its submenus on the left")
{
    // (e) a wide context menu flipped at the right edge, its submenu narrower,
    // so on its item's right it would fit
    Scene scene;
    const int width=800;

    scene.canvas->setSize(width, 300);

    controls::Base *box=scene.canvas->newChild<controls::Base>();

    box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    box->setBounds(10, 100, 380, 100);

    controls::Menu *context=box->createContextMenu();
    controls::MenuItem *more=context->addItem("a much longer item name here");
    controls::Menu *submenu=more->getMenu();

    submenu->addItem("x");
    scene.settle();

    // measured at the canvas's left first
    context->openAt(Point(10, 100));
    scene.settle();
    more->openMenu();
    scene.settle();
    REQUIRE(submenu->getX() == canvasRect(more).x+canvasRect(more).w);
    CHECK_FALSE(context->isLeftward());

    const int contextWidth=context->getWidth();
    const int submenuWidth=submenu->getWidth();

    REQUIRE(submenuWidth < contextWidth);

    // a cursor where the menu flips to its left, the submenu fitting either side
    const int cursorX=width-(contextWidth+submenuWidth)/2;

    REQUIRE(cursorX+contextWidth > width);
    REQUIRE(cursorX-contextWidth-submenuWidth >= 0);
    // as a right press does, the open menus closed first
    scene.canvas->closeMenus();
    scene.settle();
    context->openAt(Point(cursorX, 100));
    scene.settle();
    more->openMenu();
    scene.settle();

    REQUIRE(context->visible());
    CHECK(context->getX()+contextWidth == cursorX);
    CHECK(context->isLeftward());

    const Rect item=canvasRect(more);

    REQUIRE(submenu->visible());
    CHECK(item.x+item.w+submenuWidth <= width);
    CHECK(submenu->getX()+submenuWidth == item.x);
    CHECK(submenu->getY() == item.y);
    CHECK(submenu->isLeftward());
    checkSettled(scene);

    // a canvas wide enough for it at the cursor: placed in layout() (the
    // canvas places it), it is placed before its submenu reads it, so both
    // are on the right in that frame, in one layout pass, and back again
    for(int canvasWidth : {cursorX+contextWidth+submenuWidth+10, width})
    {
        CAPTURE(canvasWidth);
        scene.canvas->setSize(canvasWidth, 300);
        scene.frame();
        CHECK(scene.canvas->getLayoutStats().passes == 1);
        CHECK_FALSE(scene.canvas->getLayoutStats().renderLayout);

        const bool flipped=(canvasWidth == width);
        const Rect moved=canvasRect(more);

        CHECK(context->isLeftward() == flipped);
        CHECK(context->getX() == (flipped ? cursorX-contextWidth : cursorX));
        CHECK(submenu->getY() == moved.y);
        CHECK(submenu->isLeftward() == flipped);

        if(flipped)
            CHECK(submenu->getX()+submenuWidth == moved.x);
        else
            CHECK(submenu->getX() == moved.x+moved.w);
        checkSettled(scene);
    }
}

TEST_CASE("Menu anchor: a strip menu right-aligned at the right edge opens its submenus on the left")
{
    // (f) the strip's menu wider than the room right of its item, so it is
    // right-aligned with it; its submenu narrow enough for the item's right
    Chain chain({"a much longer menu item name", "x"});

    chain.open();

    const std::vector<int> &w=chain.widths;
    // room on the left for the menu right-aligned and its submenu
    const int left=w[0]+w[1]+20;

    chain.place(4000, left);
    chain.settle();

    const Rect top=canvasRect(chain.top);

    // the menu runs past the right edge by a unit: right-aligned
    chain.place(top.x+w[0]-1, left);
    chain.settle();

    controls::Menu *menu=chain.menus[0];

    REQUIRE(menu->visible());
    CHECK(menu->getX()+menu->getWidth() == top.x+top.w);
    CHECK(menu->isLeftward());

    const Rect item=canvasRect(chain.items[0]);

    CHECK(item.x+item.w+w[1] <= chain.canvas->getWidth());
    CHECK(onLeft(chain, 1));
    CHECK(chain.menus[1]->isLeftward());
    checkSettled(chain);

    // wide enough for it left-aligned: its submenu on the right again
    chain.place(top.x+w[0]+w[1]+10, left);
    chain.frame();
    CHECK(chain.canvas->getLayoutStats().passes == 1);
    CHECK(menu->getX() == top.x);
    CHECK_FALSE(menu->isLeftward());
    CHECK(onRight(chain, 1));
    checkSettled(chain);
}

TEST_CASE("Menu anchor: a menu numbered before its strip still ends at its item")
{
    Scene scene;
    controls::Menu *menu=scene.edit->getMenu();

    scene.settle();
    scene.edit->openMenu();
    scene.settle();
    // the strip after its menu among the canvas's children
    scene.strip->bringToFront();
    scene.settle();

    const controls::Base::List &children=scene.canvas->getChildren();

    REQUIRE(std::find(children.begin(), children.end(), menu)
        == std::find_if(children.begin(), children.end(),
            [&](controls::Base *c) { return c == menu || c == scene.strip; }));
    CHECK_AT(menu, belowItem(scene.edit));

    scene.file->setText("File with a much longer caption");
    scene.file->sizeToContents();
    scene.settle();
    CHECK_AT(menu, belowItem(scene.edit));
    checkSettled(scene);
}

TEST_CASE("Menu anchor: hiding the strip closes its menu and the submenu under it")
{
    Scene scene;
    controls::Menu *fileMenu=scene.file->getMenu();
    controls::Menu *submenu=scene.recent->getMenu();

    scene.settle();
    scene.file->openMenu();
    scene.recent->openMenu();
    scene.settle();
    REQUIRE(submenu->visible());

    scene.strip->setHidden(true);
    scene.settle();
    CHECK_FALSE(fileMenu->visible());
    CHECK_FALSE(submenu->visible());
    CHECK_FALSE(scene.file->isMenuOpen());
    CHECK(scene.canvas->anchoredMenus().empty());

    // shown again, it opens its menus where they belong
    scene.strip->setHidden(false);
    scene.settle();
    CHECK_FALSE(fileMenu->visible());
    scene.file->openMenu();
    scene.settle();
    CHECK_AT(fileMenu, belowItem(scene.file));
}

TEST_CASE("Menu anchor: deleting the anchor closes the menu and leaves nothing in the list")
{
    SUBCASE("the strip, delayed")
    {
        Scene scene;
        scene.file->openMenu();
        scene.recent->openMenu();
        scene.settle();
        scene.strip->delayedDelete();
        scene.settle();
        CHECK(scene.canvas->anchoredMenus().empty());
        CHECK(scene.renderer.doubleReleased == 0);
    }

    SUBCASE("the strip, outright")
    {
        Scene scene;
        scene.file->openMenu();
        scene.recent->openMenu();
        scene.settle();
        delete scene.strip;
        scene.settle();
        CHECK(scene.canvas->anchoredMenus().empty());
    }

    SUBCASE("a control a menu was opened next to")
    {
        Scene scene;
        controls::Base *box=scene.canvas->newChild<controls::Base>();

        box->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        box->setBounds(100, 100, 50, 20);

        controls::Menu *menu=scene.canvas->newChild<controls::Menu>();

        menu->addItem("One");
        menu->openNextTo(box, controls::PopupPlacement::Below, 1);
        scene.settle();
        CHECK_AT(menu, Point(100, 121));

        // moved, then deleted
        box->setPos(120, 100);
        scene.settle();
        CHECK_AT(menu, Point(120, 121));

        delete box;
        CHECK(menu->hidden());
        CHECK(menu->getAnchor() == nullptr);
        scene.settle();
        CHECK(scene.canvas->anchoredMenus().empty());
    }

    SUBCASE("the canvas, with its menus open")
    {
        // ~Scene deletes the canvas: no entry outlives a menu
        Scene scene;
        scene.file->openMenu();
        scene.recent->openMenu();
        scene.settle();
        REQUIRE(scene.canvas->anchoredMenus().size() == 2);
    }
}

TEST_CASE("Menu anchor: an open menu and submenu follow their item in the frame a sibling's layout moves it")
{
    const bool verify=controls::layoutVerifyEnabled();
    const size_t verifyFailures=controls::layoutVerifyFailures();

    // without verification too: its full pass would put a lagging follower
    // right before the checks see it
    for(bool verifying : {false, true})
    {
        CAPTURE(verifying);
        controls::setLayoutVerify(verifying);

        for(float scale : {1.0f, 1.5f, 2.0f})
        {
            for(bool submenu : {false, true})
            {
                CAPTURE(scale);
                CAPTURE(submenu);

                Scene scene(scale, Scene::Holder::BelowTop);
                controls::Menu *menu=scene.file->getMenu();
                controls::Menu *sub=scene.recent->getMenu();

                scene.settle();
                scene.file->openMenu();
                scene.settle();

                if(submenu)
                {
                    scene.recent->openMenu();
                    scene.settle();
                }

                const Rect before=canvasRect(scene.file);

                REQUIRE(before.y == 20);
                CHECK_AT(menu, belowItem(scene.file));
                checkSettled(scene);

                // a pure move of the strip's panel: neither it nor the strip is
                // laid out, the menus are placed in the same pass
                scene.top->setHeight(60);
                scene.frame();
                REQUIRE(canvasRect(scene.file).y == 60);
                CHECK(scene.canvas->getLayoutStats().passes == 1);
                CHECK_FALSE(scene.canvas->getLayoutStats().renderLayout);
                CHECK(menu->visible());
                CHECK_AT(menu, belowItem(scene.file));

                if(submenu)
                {
                    const Rect item=canvasRect(scene.recent);

                    CHECK(sub->visible());
                    CHECK(sub->getX() == item.x+item.w);
                    CHECK(sub->getY() == item.y);
                }

                scene.frame();
                CHECK(scene.canvas->getLayoutStats().passes == 0);
                CHECK(scene.canvas->getLayoutStats().visited == 0);
                CHECK(scene.renderer.frameStats().primitiveSlotsWritten == 0);
                CHECK(scene.renderer.frameStats().textSlotsWritten == 0);
            }
        }
    }
    CHECK(controls::layoutVerifyFailures() == verifyFailures);
    controls::setLayoutVerify(verify);
}

TEST_CASE("Menu anchor: an open menu and submenu follow their item in a ZoomPanel's pan and zoom in that frame")
{
    const bool verify=controls::layoutVerifyEnabled();
    const size_t verifyFailures=controls::layoutVerifyFailures();

    // without verification too: its full pass would put a lagging menu
    // right before the checks see it
    for(bool verifying : {false, true})
    {
        CAPTURE(verifying);
        controls::setLayoutVerify(verifying);

        for(float scale : {1.0f, 1.5f, 2.0f})
        {
            CAPTURE(scale);

            Scene scene(scale, Scene::Holder::Zoomed);
            controls::Menu *menu=scene.file->getMenu();
            controls::Menu *sub=scene.recent->getMenu();
            const Rect area(0, 0, scene.canvas->getWidth(), scene.canvas->getHeight());

            scene.settle();
            scene.file->openMenu();
            scene.settle();
            scene.recent->openMenu();
            scene.settle();

            // where each belongs: from its item as it is drawn
            auto check=[&]()
            {
                const Point below=controls::Popup::placement(scene.file->getCanvasBounds(),
                    Point(menu->getWidth(), menu->getHeight()), area, controls::PopupPlacement::Below, 1);
                const Point right=controls::Popup::placement(scene.recent->getCanvasBounds(),
                    Point(sub->getWidth(), sub->getHeight()), area, controls::PopupPlacement::Right, 0);

                CHECK(menu->visible());
                CHECK(sub->visible());
                CHECK_AT(menu, below);
                CHECK_AT(sub, right);
            };

            check();
            checkSettled(scene);

            const Rect before=scene.file->getCanvasBounds();

            // each moves the item with no layout pass but the menus' own
            scene.zoom->setPan(PointF(17.0f, 9.0f));
            scene.frame();
            REQUIRE(scene.file->getCanvasBounds().x != before.x);
            CHECK(scene.canvas->getLayoutStats().passes <= 1);
            check();
            checkSettled(scene);

            scene.zoom->setZoom(1.5f);
            scene.frame();
            CHECK(scene.canvas->getLayoutStats().passes <= 1);
            check();
            checkSettled(scene);
        }
    }
    CHECK(controls::layoutVerifyFailures() == verifyFailures);
    controls::setLayoutVerify(verify);
}

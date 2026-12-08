/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  SegmentedButtons in a column (setOrientation(Vertical)), with the real
 *  (un-init()'d) textured skin on a recording StubRenderer. The segments are
 *  one above the other in the order they were added, each its preferred
 *  height and the widest one's width, each one after the first starting
 *  Joint units above the previous one's bottom edge; the column's preferred
 *  size is theirs and its padding. Only the column's ends are rounded: the
 *  first segment is square at its bottom, the last at its top, the inner
 *  ones at both, and a segment after the first is drawn from Joint units
 *  into its bounds with no top border, so the shared row is the segment
 *  above's border alone. Focused after the first, its third slot paints its
 *  top joint in SegmentFocus's border: a rect of no height at its fill's top
 *  edge, NoBorderTop with the border width as its reach, hidden once it is
 *  unfocused. Up and Down move the exclusive selection with the focus, a
 *  move writing the two segments' slots alone, and in one layout pass.
 *  Turned back to a row, the segments have their first bounds and edges
 *  again. A Fixed row whose first segment is the widest, whose bounds the
 *  turn leaves as they were, still draws that segment's new ends.
 */
#include "headlessFixture.h"

#include <gweni/controls/segmentedButtons.h>
#include <gweni/inputHandler.h>
#include <gweni/platforms/platform.h>
#include <gweni/skins/textured/texturedSkin.h>
#include <gweni/skins/textured/tokyoNight.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <set>
#include <vector>

using namespace gweni;
using controls::SegmentedButton;
using controls::SegmentedButtons;
namespace tn=skin::textured::tokyonight;

namespace
{

class Recorder: public test::StubRenderer
{
public:
    using test::StubRenderer::drawRoundedRect;

    struct Draw
    {
        Rect rect;
        Color top, border;
        uint8_t edges;
        float reach;
    };

    void drawRoundedRect(size_t primitiveId, Rect rect, float radius, float border, Color top,
        Color bottom, Color borderColor, int zIndex) override
    {
        draws[primitiveId]={rect, top, borderColor, 0, 0.0f};
        hidden.erase(primitiveId);
        touched.push_back(primitiveId);
        test::StubRenderer::drawRoundedRect(primitiveId, rect, radius, border, top, bottom,
            borderColor, zIndex);
    }

    void drawRoundedRect(size_t primitiveId, Rect rect, float radius, float border, Color top,
        Color bottom, Color borderColor, int zIndex, uint8_t edges, float reach) override
    {
        drawRoundedRect(primitiveId, rect, radius, border, top, bottom, borderColor, zIndex);
        draws[primitiveId].edges=edges;
        draws[primitiveId].reach=reach;
    }

    void drawIcon(size_t primitiveId, Rect rect, int kind, int direction, Color color, int zIndex) override
    {
        hidden.erase(primitiveId);
        touched.push_back(primitiveId);
        test::StubRenderer::drawIcon(primitiveId, rect, kind, direction, color, zIndex);
    }

    void hidePrimitive(size_t primitiveId) override
    {
        hidden.insert(primitiveId);
        touched.push_back(primitiveId);
        test::StubRenderer::hidePrimitive(primitiveId);
    }

    std::map<size_t, Draw> draws;
    std::set<size_t> hidden;
    std::vector<size_t> touched;
};

struct Scene
{
    Recorder renderer;
    skin::textured::TexturedSkin skin{&renderer};
    controls::Canvas *canvas=nullptr;
    SegmentedButtons *row=nullptr;
    float clock=nextClock();

    static float nextClock()
    {
        static float start=700.0f;

        start+=1000.0f;
        return start;
    }

    Scene()
    {
        platform::setTimeSource([this]() { return clock; });
        controls::setLayoutVerify(true);
        canvas=new controls::Canvas(&skin);
        canvas->setSize(640, 480);
        row=canvas->newChild<SegmentedButtons>();
        row->setPos(20, 20);
        for(const char *text : {"A", "Wider one", "Ccc", "Dd"})
            row->addSegment(text);
        settle();
    }

    Scene(const Scene &)=delete;
    Scene &operator=(const Scene &)=delete;

    ~Scene()
    {
        HoveredControl=nullptr;
        KeyboardFocus=nullptr;
        MouseFocus=nullptr;
        delete canvas;
        controls::setLayoutVerify(false);
        platform::setTimeSource(nullptr);
    }

    const controls::LayoutStats &frame()
    {
        renderer.touched.clear();
        canvas->updateCanvas();
        canvas->renderCanvas();
        return canvas->getLayoutStats();
    }

    void settle()
    {
        for(int i=0; i < 3; ++i)
            frame();
    }

    void key(int key)
    {
        input::onKeyEvent(canvas, key, true);
        input::onKeyEvent(canvas, key, false);
    }

    static std::vector<size_t> slotsOf(const controls::Base *control)
    {
        std::vector<size_t> primitives, texts;

        control->getSkinControl()->appendIds(primitives, texts);
        REQUIRE(primitives.size() == 3);
        return primitives;
    }

    const Recorder::Draw &fillOf(int index)
    {
        const size_t id=slotsOf(row->getSegment(index))[0];

        REQUIRE(renderer.draws.count(id) == 1);
        return renderer.draws.at(id);
    }

    const Recorder::Draw *focusJointOf(int index)
    {
        const size_t id=slotsOf(row->getSegment(index))[2];

        if(renderer.hidden.count(id) || !renderer.draws.count(id))
            return nullptr;
        return &renderer.draws.at(id);
    }

    std::set<int> segmentsTouched()
    {
        std::set<int> segments;

        for(size_t id : renderer.touched)
        {
            bool found=false;

            for(int i=0; i < row->segmentCount(); ++i)
            {
                const std::vector<size_t> slots=slotsOf(row->getSegment(i));

                if(std::find(slots.begin(), slots.end(), id) != slots.end())
                {
                    segments.insert(i);
                    found=true;
                }
            }
            if(!found)
                segments.insert(-1);
        }
        return segments;
    }
};

bool sameColor(const Color &a, const Color &b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

const uint8_t kTopJoined=renderer::SquareTopLeft|renderer::SquareTopRight|renderer::NoBorderTop;
const uint8_t kBottomJoined=renderer::SquareBottomLeft|renderer::SquareBottomRight;

}//namespace

TEST_CASE("Segmented column: the segments are one above the other, each the widest one's width")
{
    Scene scene;
    SegmentedButtons *row=scene.row;

    row->setOrientation(SegmentedButtons::Orientation::Vertical);
    scene.settle();
    CHECK(row->isVertical());

    int widest=0;
    for(int i=0; i < row->segmentCount(); ++i)
        widest=std::max(widest, row->getSegment(i)->getPreferredSize().width);
    CHECK(widest > row->getSegment(0)->getPreferredSize().width);

    const Padding &padding=row->getPadding();
    int y=padding.top;

    for(int i=0; i < row->segmentCount(); ++i)
    {
        const SegmentedButton *segment=row->getSegment(i);
        INFO("segment " << i);

        CHECK(segment->getX() == padding.left);
        CHECK(segment->getWidth() == widest);
        CHECK(segment->getHeight() == segment->getPreferredSize().height);
        CHECK(segment->getY() == y);
        if(i > 0)
            CHECK(segment->getY() == row->getSegment(i-1)->bottom()-SegmentedButtons::Joint);
        y=segment->bottom()-SegmentedButtons::Joint;
    }
    CHECK(row->getPreferredSize().width == widest+padding.left+padding.right);
    CHECK(row->getPreferredSize().height == y+SegmentedButtons::Joint+padding.bottom);
    CHECK(row->getHeight() == row->getPreferredSize().height);
}

TEST_CASE("Segmented column: only its ends are rounded, each joint drawn by the segment above")
{
    Scene scene;
    SegmentedButtons *row=scene.row;

    row->setOrientation(SegmentedButtons::Orientation::Vertical);
    scene.settle();

    CHECK(scene.fillOf(0).edges == kBottomJoined);
    CHECK(scene.fillOf(1).edges == (kTopJoined|kBottomJoined));
    CHECK(scene.fillOf(2).edges == (kTopJoined|kBottomJoined));
    CHECK(scene.fillOf(3).edges == kTopJoined);

    for(int i=0; i < row->segmentCount(); ++i)
    {
        const SegmentedButton *segment=row->getSegment(i);
        const Rect bounds=segment->getRenderBounds();
        const Rect drawn=scene.fillOf(i).rect;
        const int joint=(i == 0)?0:SegmentedButtons::Joint;
        INFO("segment " << i);

        CHECK(drawn.x == bounds.x);
        CHECK(drawn.w == bounds.w);
        CHECK(drawn.y == bounds.y+joint);
        CHECK(drawn.h == bounds.h-joint);
        if(i > 0)
            CHECK(segment->getY()+drawn.y-bounds.y == row->getSegment(i-1)->bottom());
    }
}

TEST_CASE("Segmented column: the focused segment's top joint is in the focus colour")
{
    Scene scene;
    SegmentedButtons *row=scene.row;

    row->setOrientation(SegmentedButtons::Orientation::Vertical);
    scene.settle();
    row->getSegment(1)->focus();
    row->setSelected(1, true);
    scene.frame();

    const Recorder::Draw &fill=scene.fillOf(1);
    const Recorder::Draw *joint=scene.focusJointOf(1);

    CHECK(sameColor(fill.border, tn::SegmentFocus.border));
    REQUIRE(joint != nullptr);
    CHECK(joint->rect.y == fill.rect.y);
    CHECK(joint->rect.h == 0);
    CHECK(joint->rect.x == fill.rect.x);
    CHECK(joint->rect.w == fill.rect.w);
    CHECK((joint->edges&renderer::NoBorderTop) != 0);
    CHECK((joint->edges&renderer::NoBorderLeft) == 0);
    CHECK(joint->reach == doctest::Approx(tn::SegmentOn.borderWidth));
    CHECK(sameColor(joint->top, tn::SegmentFocus.border));
    CHECK(scene.focusJointOf(0) == nullptr);
    CHECK(scene.focusJointOf(2) == nullptr);

    KeyboardFocus->unfocus();
    scene.frame();
    CHECK(scene.focusJointOf(1) == nullptr);
}

TEST_CASE("Segmented column: Up and Down move the selection with the focus, writing the two segments")
{
    Scene scene;
    SegmentedButtons *row=scene.row;

    row->setOrientation(SegmentedButtons::Orientation::Vertical);
    scene.settle();
    row->getSegment(0)->focus();
    scene.settle();

    for(int to : {1, 2, 3, 3})
    {
        INFO("to " << to);
        const int from=row->getSelectedIndex();

        scene.key(keys::Down);
        const controls::LayoutStats &stats=scene.frame();
        CHECK(row->getSelectedIndex() == to);
        CHECK(row->indexOf(KeyboardFocus) == to);
        CHECK(stats.passes == 0);
        if(from != to)
            CHECK(scene.segmentsTouched() == std::set<int>({from, to}));
        else
            CHECK(scene.renderer.touched.empty());
    }
    scene.key(keys::Up);
    scene.frame();
    CHECK(row->getSelectedIndex() == 2);
    CHECK(row->indexOf(KeyboardFocus) == 2);
}

TEST_CASE("Segmented column: turned back to a row, the segments are as they were")
{
    Scene scene;
    SegmentedButtons *row=scene.row;
    std::vector<Rect> before;
    std::vector<uint8_t> edges;

    for(int i=0; i < row->segmentCount(); ++i)
    {
        before.push_back(row->getSegment(i)->getBounds());
        edges.push_back(scene.fillOf(i).edges);
    }

    row->setOrientation(SegmentedButtons::Orientation::Vertical);
    scene.settle();
    CHECK(row->getSegment(1)->getY() > row->getSegment(0)->getY());
    row->setOrientation(SegmentedButtons::Orientation::Horizontal);
    scene.settle();
    for(int i=0; i < row->segmentCount(); ++i)
    {
        INFO("segment " << i);
        CHECK((row->getSegment(i)->getBounds() == before[i]));
        CHECK(scene.fillOf(i).edges == edges[i]);
    }
}

TEST_CASE("Segmented column: a row turned whose widest segment is first draws that segment's ends again")
{
    Scene scene;

    // a Fixed row whose first segment is the widest: turned to a column and
    // back, that segment's bounds stay as they were, so only setOrientation
    // can draw its new corner mask
    scene.row->delayedDelete();
    scene.row=scene.canvas->newChild<SegmentedButtons>();
    SegmentedButtons *row=scene.row;

    row->setPos(20, 20);
    row->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
    row->setSize(300, 200);
    for(const char *text : {"The widest one", "B", "Cc"})
        row->addSegment(text);
    scene.settle();
    const uint8_t rowEdges=scene.fillOf(0).edges;
    const Rect rowBounds=row->getSegment(0)->getBounds();

    row->setOrientation(SegmentedButtons::Orientation::Vertical);
    scene.settle();
    CHECK((row->getSegment(0)->getBounds() == rowBounds));
    CHECK(scene.fillOf(0).edges == kBottomJoined);
    row->setOrientation(SegmentedButtons::Orientation::Horizontal);
    scene.settle();
    CHECK(scene.fillOf(0).edges == rowEdges);
}

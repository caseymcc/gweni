/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 *
 *  Inspection's geometry query, without application input or a GL context:
 *  frontmost visible geometry regardless of input policy, actual children,
 *  clips and attached children, nested transformed spaces and canvas scale,
 *  popup/modal layers, runtime lifetime safety and cached lookup inactivity.
 *  Queries run after layout; geometry, tree and explicit hover invalidation
 *  refresh a resting point without consuming ordinary hover's stale flag.
 */
#include "headlessFixture.h"

#include <gweni/controls/popup.h>
#include <gweni/controls/zoomPanel.h>
#include <gweni/tools/inspector.h>

#include <doctest/doctest.h>

using namespace gweni;

namespace
{

struct Scene
{
    test::StubRenderer renderer;
    test::StubSkin skin{&renderer};
    controls::Canvas canvas{&skin};
    tools::Inspector *inspector;

    Scene()
    {
        canvas.setSize(1024, 768);
        inspector=tools::Inspector::open(&canvas);
    }

    template<typename T=controls::Base>
    T *add(controls::Base *parent, const Rect &bounds)
    {
        T *control=parent->newChild<T>();
        control->setSizeFlags({SizeFlag::Fixed, SizeFlag::Fixed});
        control->setBounds(bounds.x, bounds.y, bounds.w, bounds.h);
        return control;
    }

    void frame()
    {
        canvas.updateCanvas();
        canvas.renderCanvas();
    }

    controls::Base *at(int x, int y) { return inspector->targetAt(Point(x, y)); }
};

// Ordinary input deliberately cannot find this control.
class NoHit: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(NoHit, controls::Base) {}
    controls::Base *getControlAt(int, int, bool) override { return nullptr; }
};

class ClipPanel: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(ClipPanel, controls::Base) {}
    Rect clip{0, 0, 30, 30};
    const Rect *getChildClipRect(const controls::Base *) const override { return &clip; }
    void changeClip(const Rect &rect)
    {
        clip=rect;
        addStateChangeRecursive(controls::StateChange_Geometry);
    }
};

class Unclipped: public controls::Base
{
public:
    GWENI_CONTROL_INLINE(Unclipped, controls::Base) {}
    bool shouldClip() override { return false; }
};

}//namespace

TEST_CASE("Inspector picking: frontmost visible geometry ignores input policy and tools")
{
    Scene s;
    auto *back=s.add(&s.canvas, Rect(10, 10, 100, 100));
    auto *front=s.add<NoHit>(&s.canvas, Rect(30, 30, 100, 100));
    front->setDisabled(true);
    front->setMouseInputEnabled(false);
    s.frame();

    CHECK(s.at(40, 40) == front);
    CHECK(s.at(15, 15) == back);
    CHECK(s.at(200, 200) == nullptr);
    CHECK(s.at(200, 200) == nullptr); // cached empty is empty, id 0 is a real control
    front->hide();
    s.frame();
    CHECK(s.at(40, 40) == back);
    front->show();
    back->bringToFront();
    s.frame();
    CHECK(s.at(40, 40) == back);
    // An inspector occludes the app beneath it; its highlight alone does not.
    auto *embedded=s.add<tools::Inspector>(back, Rect(0, 0, 80, 80));
    embedded->highlight()->setBounds(0, 0, 90, 90);
    embedded->highlight()->show();
    s.frame();
    CHECK(s.at(40, 40) == nullptr);
    embedded->hide();
    embedded->highlight()->show();
    s.frame();
    CHECK(s.at(40, 40) == back);
}

TEST_CASE("Inspector picking: clips overlap and attached overflow match visible geometry")
{
    Scene s;
    auto *back=s.add(&s.canvas, Rect(0, 0, 200, 200));
    auto *panel=s.add<ClipPanel>(&s.canvas, Rect(20, 20, 80, 80));
    auto *child=s.add(panel, Rect(10, 10, 60, 60));
    s.frame();
    CHECK(s.at(40, 40) == child);
    CHECK(s.at(60, 60) == panel); // outside the per-child clip
    CHECK(s.at(105, 105) == back); // outside the parent's clip
    panel->changeClip(Rect(0, 0, 0, 0));
    s.frame();
    CHECK(s.at(40, 40) == panel); // fully clipped child

    auto *attached=s.add(panel, Rect(0, 0, 20, 20));
    attached->attachTo(panel, Corner::BottomRight);
    s.frame();
    CHECK(s.at(105, 105) == attached); // incoming clip, not anchor's bounds/child clip

    auto *unclipped=s.add<Unclipped>(&s.canvas, Rect(220, 20, 20, 20));
    auto *overflow=s.add(unclipped, Rect(25, 0, 20, 20));
    s.frame();
    CHECK(s.at(250, 25) == overflow);
    CHECK(s.at(270, 25) == nullptr);

    auto *holder=s.add(&s.canvas, Rect(300, 20, 100, 100));
    auto *anchor=s.add(holder, Rect(0, 0, 30, 30));
    auto *badge=s.add(anchor, Rect(0, 0, 20, 20));
    badge->attachTo(anchor, Corner::BottomRight);
    auto *later=s.add(holder, Rect(20, 20, 40, 40));
    s.frame();
    REQUIRE(badge->getAttachedZIndex() > later->getZIndex());
    CHECK(s.at(335, 55) == badge); // reserved overlay z beats later sibling

    auto *edge=s.add(&s.canvas, Rect(0, 0, 20, 20));
    edge->attachTo(&s.canvas, Corner::TopLeft);
    s.frame();
    CHECK(s.at(2, 2) == edge);
    CHECK(s.at(-2, -2) == nullptr); // the framebuffer's clip cannot be escaped
    CHECK(s.at(-2, -2) == nullptr);
}

TEST_CASE("Inspector picking: actual parents nested transforms and scale keep logical coordinates")
{
    Scene s;
    s.canvas.setScale(1.5f);
    auto *outer=s.add<controls::ZoomPanel>(&s.canvas, Rect(20, 10, 300, 250));
    outer->setContentSize(Point(200, 150));
    outer->setZoom(1.5f);
    outer->setPan(PointF(10, 5));
    auto *inner=s.add<controls::ZoomPanel>(outer, Rect(30, 20, 80, 60));
    inner->setContentSize(Point(100, 100));
    inner->setZoom(2);
    inner->setPan(PointF(4, 2));
    auto *deep=s.add(inner, Rect(4, 2, 10, 4));
    s.frame();
    REQUIRE(deep->getActualParent() != deep->getParent());
    CHECK(s.at(94, 55) == deep); // 20+10+(30+4+4*2)*1.5, 10+5+(20+2+2*2)*1.5
    CHECK(s.at(94, 68) != deep);
    inner->setPan(PointF(40, 2));
    s.frame();
    CHECK(s.at(94, 55) != deep);
    CHECK(s.at(148, 55) == deep);
}

TEST_CASE("Inspector picking: popup and modal layers limit eligible geometry")
{
    Scene s;
    auto *back=s.add(&s.canvas, Rect(0, 0, 300, 300));
    auto *modal=s.add(&s.canvas, Rect(30, 30, 100, 100));
    s.canvas.pushModal(modal);
    s.frame();
    CHECK(s.at(40, 40) == modal);
    CHECK(s.at(10, 10) == nullptr);
    auto *popup=s.add<controls::Popup>(&s.canvas, Rect(0, 0, 60, 40));
    popup->open(modal);
    s.frame();
    const Point pos=popup->localPosToCanvas();
    CHECK(s.at(pos.x+2, pos.y+2) == popup);
    popup->close();
    s.canvas.popModal(modal);
    modal->hide();
    s.frame();
    CHECK(s.at(40, 40) == back);
}

TEST_CASE("Inspector picking: resting queries invalidate on changes and stop scanning when settled")
{
    Scene s;
    auto *back=s.add(&s.canvas, Rect(0, 0, 200, 200));
    auto *front=s.add(&s.canvas, Rect(20, 20, 40, 40));
    for(int i=0; i < 6; ++i)
        s.frame();
    CHECK(s.inspector->targetLookupVisits() == 0); // open alone never scans
    CHECK(s.at(25, 25) == front);
    const size_t visits=s.inspector->targetLookupVisits();
    REQUIRE(visits > 0);
    for(int i=0; i < 4; ++i)
    {
        s.frame();
        CHECK(s.at(25, 25) == front);
        CHECK(s.inspector->targetLookupVisits() == visits);
    }
    front->setPos(80, 80);
    s.frame();
    CHECK(s.at(25, 25) == back);
    CHECK(s.inspector->targetLookupVisits() > visits);
    front->setPos(20, 20);
    s.frame();
    CHECK(s.at(25, 25) == front);
    front->hide();
    s.frame();
    CHECK(s.at(25, 25) == back);
    front->show();
    front->sendToBack();
    s.frame();
    CHECK(s.at(25, 25) == back);
    // Independent revisions do not consume the ordinary hover contract.
    s.canvas.takeHoverStale();
    const size_t before=s.inspector->targetLookupVisits();
    s.canvas.hoverMayHaveMoved();
    CHECK(s.at(25, 25) == back);
    CHECK(s.inspector->targetLookupVisits() > before);
    CHECK(s.canvas.takeHoverStale());
}

TEST_CASE("Inspector picking: deletion pending deletion and detachment retire cached identities")
{
    Scene s;
    auto *back=s.add(&s.canvas, Rect(0, 0, 200, 200));
    auto *front=s.add(&s.canvas, Rect(20, 20, 40, 40));
    s.frame();
    REQUIRE(s.at(25, 25) == front);
    delete front;
    CHECK(s.at(25, 25) == back); // no update needed to retire a freed pointer
    auto *pending=s.add(&s.canvas, Rect(20, 20, 40, 40));
    s.frame();
    REQUIRE(s.at(25, 25) == pending);
    pending->delayedDelete();
    CHECK(s.at(25, 25) == back);
    s.frame();
    auto *parent=s.add(&s.canvas, Rect(20, 20, 40, 40));
    auto *child=s.add(parent, Rect(0, 0, 30, 30));
    s.frame();
    REQUIRE(s.at(25, 25) == child);
    parent->delayedDelete();
    CHECK(s.at(25, 25) == back); // ancestor queued, not only target
    s.frame();
    auto *detached=s.add(&s.canvas, Rect(20, 20, 40, 40));
    s.frame();
    REQUIRE(s.at(25, 25) == detached);
    detached->setParent(nullptr);
    CHECK(s.at(25, 25) == back);
    delete detached;

    auto *moved=s.add(&s.canvas, Rect(20, 20, 40, 40));
    auto *destination=s.add(&s.canvas, Rect(250, 250, 100, 100));
    s.frame();
    REQUIRE(s.at(25, 25) == moved);
    moved->setParent(destination);
    s.frame();
    CHECK(s.at(25, 25) == back);
    CHECK(s.at(275, 275) == moved);
}

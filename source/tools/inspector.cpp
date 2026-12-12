/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#include <gweni/tools/inspector.h>
#include <gweni/tools/toolSupport.h>

#include <gweni/anim.h>
#include <gweni/gweni.h>
#include <gweni/inputHandler.h>
#include <gweni/dragAndDrop.h>
#include <gweni/controls/separator.h>
#include <gweni/platforms/baseRender.h>
#include <gweni/skin.h>
#include <gweni/utility.h>

#include <algorithm>
#include <cmath>
#include <set>

namespace gweni
{
namespace tools
{

namespace
{

//! A node's caption: the control's type, its name if it has one, its id.
String caption(controls::Base *control)
{
    const String &name=control->getName();

    if(name.empty())
        return format("%s #%zu", control->getTypeName(), control->getControlId());
    return format("%s '%s' #%zu", control->getTypeName(), name.c_str(), control->getControlId());
}

String idList(const char *what, const std::vector<size_t> &ids)
{
    // a long list ends in its count, so the line stays one line
    constexpr size_t Shown=12;
    String line=what;

    if(ids.empty())
        return line+" none";
    for(size_t i=0; i < ids.size() && i < Shown; ++i)
        line+=format(" %zu", ids[i]);
    if(ids.size() > Shown)
        line+=format(" ... (%zu)", ids.size());
    return line;
}

const char *yesNo(bool b)
{
    return b?"yes":"no";
}

//! The InspectorNodes directly under node (a placeholder is none).
std::vector<InspectorNode *> childNodes(controls::TreeNode *node)
{
    std::vector<InspectorNode *> nodes;

    for(controls::Base *child : node->GetChildNodes())
    {
        if(InspectorNode *inspectorNode=gweni_cast<InspectorNode>(child))
            nodes.push_back(inspectorNode);
    }
    return nodes;
}

}//namespace

// The canvas owns this small, drawing-free control, rather than the inspector:
// cancelling/deleting the window must not let a held release reach the app.
// Runtime ids let it outlive the inspector without following a stale pointer.
class InspectorPickCapture: public controls::Base, public controls::InputCapture
{
public:
    GWENI_CONTROL_INLINE(InspectorPickCapture, controls::Base)
    {
        setExcludedFromStats(true);
        setMouseInputEnabled(false);
        setKeyboardInputEnabled(false);
        setTabable(false);
#if GWENI_ANIMATE
        anim::add(this, new RefreshAnimation<InspectorPickCapture>());
#endif
    }
    GWENI_DRAWS_NOTHING

    ~InspectorPickCapture() override
    {
        if(canvas && (canvas->inputCapture() == this))
            canvas->setInputCapture(nullptr);
    }

    Inspector *owner() const
    {
        Inspector *inspector=gweni_cast<Inspector>(controls::Base::getControlById(inspectorId));
        if(!inspector || !canvas || (inspector->getCanvas() != canvas) || !inspector->visible())
            return nullptr;
        for(controls::Base *at=inspector; at && (at != canvas); at=at->getActualParent())
            if(canvas->isPendingDelete(at))
                return nullptr;
        return inspector;
    }

    void refresh()
    {
        if(!canvas || (canvas->inputCapture() != this))
        {
            buttons.clear(); keys.clear(); touches.clear();
            cancel();
        }
        else if(!owner())
            cancel();
    }

    void cancel()
    {
        active=false;
        // Never clear a capture installed by somebody else.
        if(buttons.empty() && keys.empty() && touches.empty())
        {
            if(canvas && (canvas->inputCapture() == this))
            {
                canvas->setInputCapture(nullptr);
                // The browser need not send another move before the next
                // click. Restore position/hover once interception has drained,
                // without dispatching a synthetic application mouse move.
                if(point.x >= 0 && point.y >= 0)
                    input::onMouseMoved(canvas, point.x, point.y, 0, 0);
                else
                    input::onMouseLeft(canvas);
            }
            if(!retiring)
            {
                retiring=true;
                delayedDelete();
            }
        }
    }

    void captureMouseMoved(int x, int y, int, int) override
    {
        point=Point(x, y);
        refresh();
    }
    void captureMouseLeave() override { point=Point(-1, -1); }
    void captureMouseButton(int button, bool down) override
    {
        if(down) buttons.insert(button);
        else buttons.erase(button);
        refresh();
        if(active && down && (button == 0))
        {
            if(Inspector *inspector=owner())
            {
                if(controls::Base *target=inspector->targetAt(point))
                {
                    inspector->select(target);
                    inspector->cancelPicking();
                }
            }
        }
        if(!active) cancel();
    }
    void captureKey(int key, bool down) override
    {
        if(down) keys.insert(key);
        else keys.erase(key);
        refresh();
        if(down && (key == gweni::keys::Escape)) cancel();
        if(!active) cancel();
    }
    void captureTouch(int id, TouchPhase phase, float x, float y) override
    {
        point=Point(int(std::lround(x)), int(std::lround(y)));
        if(phase == TouchPhase::Down) touches.insert(id);
        if((phase == TouchPhase::Up) || (phase == TouchPhase::Cancel)) touches.erase(id);
        refresh();
        if(!active) cancel();
    }
    void captureCanvasDeleted(controls::Canvas *) override { canvas=nullptr; active=false; }

    controls::Canvas *canvas=nullptr;
    size_t inspectorId=size_t(-1);
    bool active=true;
    bool retiring=false;
    Point point;
    std::set<int> buttons, keys, touches;
};

///////////////////////////////////////////////////////////////////////////
// InspectorNode

GWENI_CONTROL_CONSTRUCTOR(InspectorNode)
{}

void InspectorNode::bind(Inspector *inspector, controls::Base *target)
{
    m_inspector=inspector;
    m_targetId=target->getControlId();
    setText(caption(target));

    std::vector<controls::Base *> children;

    inspector->childrenOf(target, children);
    // a placeholder node shows the toggle until the node is first opened
    if(!children.empty())
        addNode("...");
}

void InspectorNode::open()
{
    if(!m_populated && m_inspector && m_inspector->onCanvas(target()))
    {
        m_populated=true;
        m_inspector->deleteChildNodes(this);
        m_inspector->populate(this, target(), {});
    }
    ParentClass::open();
}

void InspectorNode::setSelected(bool b, bool fireEvents)
{
    ParentClass::setSelected(b, fireEvents);
    if(b && m_inspector && (m_inspector->selected() != target()) && m_inspector->onCanvas(target()))
        m_inspector->select(target());
}

///////////////////////////////////////////////////////////////////////////
// Inspector

GWENI_CONTROL_CONSTRUCTOR(Inspector)
{
    setExcludedFromStats(true);
    setTitle("Inspector");
    setSize(560, 400);
    setDeleteOnClose(true);

    controls::Base *actions=newChild<controls::Base>();
    actions->setDock(DockPosition::Top);
    actions->setHeight(30);
    actions->setSizeFlags({SizeFlag::Expand, SizeFlag::Fixed});
    m_pickButton=actions->newChild<controls::Button>("inspector-pick");
    m_pickButton->setText("Pick control");
    m_pickButton->setDock(DockPosition::Left);
    m_pickButton->setWidth(100);
    m_pickButton->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
    m_pickButton->onPressCaller.add(this, &Inspector::pickPressed);
    m_pickStatus=actions->newChild<controls::Label>();
    m_pickStatus->setDock(DockPosition::Center);
    m_pickStatus->setMargin(Margin(6, 0, 0, 0));
    m_pickStatus->setText("Choose a visible application control");

    m_tree=newChild<controls::TreeControl>();
    m_tree->setDock(DockPosition::Left);
    m_tree->setSizeFlags({SizeFlag::Fixed, SizeFlag::Expand});
    m_tree->setWidth(250);
    m_tree->setMargin(Margin(0, 0, 4, 0));

    m_panel=newChild<controls::Base>();
    m_panel->setDock(DockPosition::Center);

    for(int i=0; i < CounterLines; ++i)
    {
        controls::Label *label=m_panel->newChild<controls::Label>();

        label->setDock(DockPosition::Top);
        label->setText(" ");
        m_counters.push_back(label);
    }

    controls::Separator *separator=m_panel->newChild<controls::Separator>();

    separator->setDock(DockPosition::Top);
    separator->setMargin(Margin(0, 4, 0, 4));

    for(int i=0; i < DetailLines; ++i)
    {
        controls::Label *label=m_panel->newChild<controls::Label>();

        label->setDock(DockPosition::Top);
        label->setText(" ");
        m_details.push_back(label);
    }

    // next to the inspector, so it goes wherever the inspector is shown; on the
    // canvas, above everything
    if(controls::Base *parent=getParent())
    {
        m_highlight=parent->newChild<InspectorHighlight>();
        m_highlight->m_inspector=this;
        if(controls::Canvas *canvas=dynamic_cast<controls::Canvas *>(parent))
            canvas->addOverlay(m_highlight);
    }

#if GWENI_ANIMATE
    anim::add(this, new RefreshAnimation<Inspector>());
#endif
}

event::Caller Inspector::onOpenChangedCaller;

Inspector::~Inspector()
{
    // Notification observers must already see a closed inspector.
    hide();
    notifyClosed();
    cancelPicking();
    if(auto *canvas=dynamic_cast<controls::Canvas *>(controls::Base::getControlById(m_updateCanvasId)))
        canvas->onUpdateComplete.removeHandler(this);
    // a sibling: its parent may be deleting its children, so it goes later
    if(m_highlight)
    {
        m_highlight->m_inspector=nullptr;
        m_highlight->hide();
        // A detached parent has no delayed-delete queue. If its destructor
        // is already walking its children, leave this sibling to that walk:
        // immediate deletion here would invalidate its next iterator.
        controls::Base *parent=m_highlight->getActualParent();
        if(!parent || (controls::Base::getControlById(parent->getControlId()) == parent))
            m_highlight->delayedDelete();
    }
}

///////////////////////////////////////////////////////////////////////////
// InspectorHighlight

GWENI_CONTROL_CONSTRUCTOR(InspectorHighlight)
{
    setExcludedFromStats(true);
    setMouseInputEnabled(false);
    setKeyboardInputEnabled(false);
    setTabable(false);
    hide();
}

InspectorHighlight::~InspectorHighlight()
{
    if(m_inspector)
    {
        m_inspector->m_highlight=nullptr;
        m_inspector->m_highlightTargetId=size_t(-1);
    }
}

Inspector *Inspector::find(controls::Canvas *canvas)
{
    if(!canvas)
        return nullptr;
    for(controls::Base *child : canvas->getActualChildren())
    {
        Inspector *inspector=gweni_cast<Inspector>(child);

        // one closed (close() or its button) and left for its delayed delete
        // is gone already
        if(inspector && inspector->visible() && !canvas->isPendingDelete(inspector))
            return inspector;
    }
    return nullptr;
}

Inspector *Inspector::open(controls::Canvas *canvas)
{
    if(Inspector *inspector=find(canvas))
        return inspector;
    if(!canvas)
        return nullptr;

    Inspector *inspector=canvas->newChild<Inspector>();

    inspector->setPos(std::max(0, canvas->getWidth()-inspector->getWidth()-10), 10);
    // the tree now, so its nodes can be opened and selected at once; the
    // counters wait for the first refresh, in the next update phase, where
    // the previous frame's canvas and renderer counts are one frame's
    inspector->refreshTree();
    inspector->m_notifiedCanvasId=canvas->getControlId();
    event::Info info(canvas);
    info.integer=1;
    onOpenChangedCaller.call(canvas, info);
    return inspector;
}

void Inspector::close(controls::Canvas *canvas)
{
    if(Inspector *inspector=find(canvas))
    {
        inspector->hide();
        inspector->delayedDelete();
    }
}

bool Inspector::toggle(controls::Canvas *canvas)
{
    if(find(canvas))
    {
        close(canvas);
        return false;
    }
    return open(canvas) != nullptr;
}

void Inspector::setLine(controls::Label *label, const String &text)
{
    if(setLabelText(label, text))
        ++m_textSets;
}

bool Inspector::beginPicking()
{
    controls::Canvas *canvas=getCanvas();
    if(!canvas || !visible() || canvas->isPendingDelete(this))
        return false;
    if(picking() || m_pickRequested)
        return true;
    if(canvas->inputCapture() || canvas->touchInProgress()
        || (draganddrop::isDragging() && (draganddrop::dragCanvas() == canvas)))
        return false;
    // Only an activation gesture belonging to this inspector may defer. A
    // touch's canvas capture, or an application mouse/key hold, is refused.
    if(canvas->inputInProgress())
    {
        const auto within=[this](controls::Base *control)
        {
            for(; control; control=control->getActualParent())
                if(control == this) return true;
            return false;
        };
        const bool mouseHeld=input::isLeftMouseDown() || input::isRightMouseDown() || input::isMiddleMouseDown();
        // A Button calls onPress during release: the global down bit is
        // already clear but MouseFocus still identifies that activation.
        if(((mouseHeld || MouseFocus) && !within(MouseFocus))
            || (!mouseHeld && !MouseFocus && !within(KeyboardFocus)))
            return false;
    }
    m_pickFeedback.clear();
    m_pickRequested=true;
    m_pickCanvasId=canvas->getControlId();
    m_pickEscapeSerial=canvas->escapePressSerial();
    return true;
}

bool Inspector::picking() const
{
    auto *capture=gweni_cast<InspectorPickCapture>(controls::Base::getControlById(m_pickCaptureId));
    return capture && capture->active && capture->canvas && (capture->canvas->inputCapture() == capture);
}

void Inspector::cancelPicking()
{
    m_pickRequested=false;
    if(auto *capture=gweni_cast<InspectorPickCapture>(controls::Base::getControlById(m_pickCaptureId)))
        capture->cancel();
    m_pickCaptureId=size_t(-1);
    m_pickTargetId=size_t(-1);
    m_pickFeedback.clear();
}

void Inspector::setParent(controls::Base *parent)
{
    if(parent == getParent()) return;
    cancelPicking();
    ParentClass::setParent(parent);
    m_revealSelection=false;
    if(m_highlight)
    {
        m_highlight->hide();
        m_highlightTargetId=size_t(-1);
        if(parent)
        {
            if(auto *canvas=m_highlight->getCanvas())
                canvas->removeOverlay(m_highlight);
            m_highlight->setParent(parent);
            if(auto *canvas=dynamic_cast<controls::Canvas *>(parent))
                canvas->addOverlay(m_highlight);
        }
    }
    syncUpdateSubscription();
}

void Inspector::notifyClosed()
{
    const size_t id=m_notifiedCanvasId;
    m_notifiedCanvasId=size_t(-1);
    if(auto *canvas=dynamic_cast<controls::Canvas *>(controls::Base::getControlById(id)))
    {
        event::Info info(canvas);
        info.integer=0;
        onOpenChangedCaller.call(canvas, info);
    }
}

void Inspector::onVisibleChanged()
{
    ParentClass::onVisibleChanged();
    if(!visible())
    {
        notifyClosed();
        cancelPicking();
        if(m_highlight) m_highlight->hide();
    }
}

void Inspector::refreshPicking()
{
    controls::Canvas *canvas=getCanvas();
    if(auto *capture=gweni_cast<InspectorPickCapture>(controls::Base::getControlById(m_pickCaptureId)))
        capture->refresh();
    if(!m_pickRequested) return;
    if(!canvas || (canvas->getControlId() != m_pickCanvasId) || !visible()
        || canvas->isPendingDelete(this) || canvas->inputCapture()
        || (canvas->escapePressSerial() != m_pickEscapeSerial))
    {
        m_pickRequested=false;
        return;
    }
    if(canvas->inputInProgress()) return;
    auto *capture=canvas->newChild<InspectorPickCapture>();
    capture->canvas=canvas;
    capture->inspectorId=getControlId();
    capture->point=input::getMousePosition();
    m_pickCaptureId=capture->getControlId();
    m_pickRequested=false;
    canvas->setInputCapture(capture);
}

void Inspector::refresh()
{
    refreshPicking();
    m_canvas=getCanvas();
    if(!m_canvas)
        return;

    if(!selected()) m_selectedId=size_t(-1);
    refreshTree();
    refreshCounters();
    refreshDetails();
    refreshHighlight();
    refreshPickAction();
    syncUpdateSubscription();
}

void Inspector::pickPressed(event::Info)
{
    if(!beginPicking())
        m_pickFeedback="Finish the gesture or close the other input tool";
    refreshPickAction();
}

void Inspector::refreshPickAction()
{
    const String text=picking()?"Click a control; Escape cancels":
        m_pickRequested?"Waiting for activation to finish":
        !m_pickFeedback.empty()?m_pickFeedback:
        getCanvas() && getCanvas()->inputCapture()?"Close the other input tool before picking":
        "Choose a visible application control";
    setLine(m_pickStatus, text);
}

void Inspector::syncUpdateSubscription()
{
    controls::Canvas *canvas=getCanvas();
    const bool needed=canvas && visible() && (picking() || m_revealSelection);
    auto *subscribed=dynamic_cast<controls::Canvas *>(controls::Base::getControlById(m_updateCanvasId));
    if(subscribed && (!needed || (subscribed != canvas)))
    {
        subscribed->onUpdateComplete.removeHandler(this);
        m_updateCanvasId=size_t(-1);
    }
    if(needed && (m_updateCanvasId != canvas->getControlId()))
    {
        canvas->onUpdateComplete.add(this, &Inspector::afterUpdate);
        m_updateCanvasId=canvas->getControlId();
    }
}

void Inspector::afterUpdate(event::Info info)
{
    if(!visible() || (getCanvas() != controls::Base::getControlById(m_updateCanvasId)))
    {
        if(m_highlight) m_highlight->hide();
        // An ancestor may have left this canvas, so this inspector's normal
        // animation cannot disconnect it there. Never erase a Caller handler
        // inside its callback: retire the subscription in the next update.
        const size_t id=getControlId();
        info.controlCaller->getCanvas()->post([id]()
        {
            if(auto *inspector=gweni_cast<Inspector>(controls::Base::getControlById(id)))
                inspector->syncUpdateSubscription();
        });
        return;
    }
    if(picking())
    {
        auto *capture=gweni_cast<InspectorPickCapture>(controls::Base::getControlById(m_pickCaptureId));
        controls::Base *target=targetAt(capture->point);
        m_pickTargetId=target?target->getControlId():size_t(-1);
    }
    if(m_revealSelection) revealSelection();
    refreshHighlight();
}

void Inspector::revealSelection()
{
    m_revealSelection=false;
    if(auto *node=nodeFor(selected()))
    {
        auto *scroller=m_tree->scroller();
        const Rect viewport=scroller->getViewport();
        const Rect row=node->GetButton()->getCanvasBounds();
        const Point top=scroller->canvasPosToLocal(Point(row.x, row.y));
        int offset=scroller->getVerticalScrollOffset();
        if(top.y < viewport.y) offset+=top.y-viewport.y;
        else if(top.y+row.h > viewport.y+viewport.h)
            offset+=top.y+row.h-viewport.y-viewport.h;
        scroller->setVerticalScrollOffset(offset);
    }
}

void Inspector::refreshTree()
{
    m_canvas=getCanvas();
    if(!m_canvas)
        return;
    // Revisions are canvas-local. An embedded ancestor can move without
    // calling Inspector::setParent(), and select() may run before refresh().
    if(!m_treeBuilt || (m_treeCanvasId != m_canvas->getControlId())
        || (m_canvas->treeSerial() != m_treeSerial))
    {
        m_treeCanvasId=m_canvas->getControlId();
        m_treeSerial=m_canvas->treeSerial();
        syncTree();
        m_treeBuilt=true;
    }
}

void Inspector::refreshHighlight()
{
    if(!m_highlight)
        return;

    // the row under the mouse, if it is one of this inspector's
    controls::Base *target=nullptr;

    const bool pick=picking();
    if(pick) target=controls::Base::getControlById(m_pickTargetId);
    for(controls::Base *at=pick?nullptr:HoveredControl; at; at=at->getParent())
    {
        InspectorNode *node=gweni_cast<InspectorNode>(at);

        if(node && (node->m_inspector == this))
        {
            target=node->target();
            break;
        }
    }
    if(!target && !pick)
        target=selected();
    // a node's target was on the canvas when the tree was last brought in
    // line; one deleted since moved treeSerial(), which refresh() checked
    if(target && !onCanvas(target)) target=nullptr;
    m_highlightTargetId=target?target->getControlId():size_t(-1);

    if(!target || !target->visible() || !visible())
    {
        if(!m_highlight->hidden())
            m_highlight->hide();
        return;
    }

    controls::Base *parent=m_highlight->getActualParent();
    const Rect onCanvas=target->getCanvasBounds();
    const Point at=parent?parent->canvasPosToLocal(Point(onCanvas.x, onCanvas.y)):Point(onCanvas.x, onCanvas.y);
    const Point end=parent?parent->canvasPosToLocal(Point(onCanvas.x+onCanvas.w, onCanvas.y+onCanvas.h)):
        Point(onCanvas.x+onCanvas.w, onCanvas.y+onCanvas.h);
    const int edge=InspectorHighlight::Edge;
    const Rect rect(at.x-edge, at.y-edge, end.x-at.x+2*edge, end.y-at.y+2*edge);
    const Rect &bounds=m_highlight->getBounds();

    if((bounds.x != rect.x) || (bounds.y != rect.y) || (bounds.w != rect.w) || (bounds.h != rect.h))
        m_highlight->setBounds(rect);
    if(m_highlight->hidden())
        m_highlight->show();
}

void Inspector::ownIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const
{
    appendSubtreeIds(this, primitiveIds, textIds);
    if(m_highlight)
        appendSubtreeIds(m_highlight, primitiveIds, textIds);
}

void Inspector::refreshCounters()
{
    const controls::CanvasFrameStats &frame=m_canvas->previousFrameStats();

    setLine(m_counters[UpdateLine], format("update: %zu z visited, %zu z changed, %zu animations",
        frame.update.zVisited, frame.update.zChanged, frame.update.animsRun));
    setLine(m_counters[LayoutLine], format("layout: %d passes%s, %zu entered, %zu measures",
        frame.layout.passes, frame.layout.renderLayout?" (+render phase)":"",
        frame.layout.visited, frame.layout.measureCalls));
    if(frame.layout.redirtiedType)
        setLine(m_counters[RedirtiedLine], format("re-dirtied by %s #%zu", frame.layout.redirtiedType,
            frame.layout.redirtiedId));
    else
        setLine(m_counters[RedirtiedLine], "re-dirtied by none");
    setLine(m_counters[RenderLine], format("render: %zu rendered, %zu changed",
        frame.render.visited, frame.render.controls));
    setLine(m_counters[ChangesLine], format("created %zu, visibility %zu, geometry %zu, background %zu, text %zu",
        frame.render.created, frame.render.visibility, frame.render.geometry, frame.render.background,
        frame.render.text));

    renderer::Base *render=getSkin()?getSkin()->getRenderer():nullptr;
    const AppFrameWrites writes=appFrameWrites(m_canvas, render);

    if(!writes.counted)
    {
        setLine(m_counters[SlotsLine], "slots written: not counted");
        setLine(m_counters[UploadsLine], "uploads: not counted");
        return;
    }
    setLine(m_counters[SlotsLine], format("slots written: %zu primitive, %zu text", writes.primitiveSlots,
        writes.glyphSlots));
    // a frame only the inspector wrote in uploaded nothing of the app's
    setLine(m_counters[UploadsLine], format("uploads: %zu calls, %zu bytes", writes.uploadCalls,
        writes.uploadBytes));
}

void Inspector::refreshDetails()
{
    controls::Base *control=selected();

    if(!control)
    {
        setLine(m_details[NameLine], "no control selected");
        for(int i=NameLine+1; i < DetailLines; ++i)
            setLine(m_details[i], " ");
        return;
    }

    const Rect &bounds=control->getBounds();
    const Point onCanvas=control->localPosToCanvas();
    // depthLayersOf() and overlayLayers() are not const; reading them changes nothing
    skin::Control *skinControl=const_cast<skin::Control *>(control->getSkinControl());
    const size_t layers=skinControl?skinControl->depthLayersOf(control):1;
    const size_t overlays=skinControl?skinControl->overlayLayers():0;
    std::vector<size_t> primitives;
    std::vector<size_t> texts;

    if(skinControl)
        skinControl->appendIds(primitives, texts);

    const int pending=control->getStateChange();
    String names;
    const struct { int flag; const char *name; } flags[]=
    {
        {controls::StateChange_Created, "Created"},
        {controls::StateChange_Visibility, "Visibility"},
        {controls::StateChange_Geometry, "Geometry"},
        {controls::StateChange_Background, "Background"},
        {controls::StateChange_Text, "Text"},
        {controls::StateChange_Caret, "Caret"},
    };

    for(const auto &flag : flags)
    {
        if(pending & flag.flag)
            names+=String(names.empty()?"":" ")+flag.name;
    }

    setLine(m_details[NameLine], caption(control));
    setLine(m_details[BoundsLine], format("bounds %d,%d %dx%d, on canvas %d,%d", bounds.x, bounds.y,
        bounds.w, bounds.h, onCanvas.x, onCanvas.y));
    setLine(m_details[ZLine], format("z %d (%zu layers), overlay z %d (%zu layers)", control->getZIndex(),
        layers, control->getOverlayZIndex(), overlays));
    setLine(m_details[PrimitivesLine], idList("primitive ids:", primitives));
    setLine(m_details[TextIdsLine], idList("text ids:", texts));
    setLine(m_details[PendingLine], String("pending: ")+(names.empty()?"none":names));
    // a control that does not clip as one may clip its children to rects of
    // its own (a Label's, getChildClipRect())
    const char *clips=yesNo(control->shouldClip());

    if(!control->shouldClip())
    {
        for(controls::Base *child : control->getChildren())
        {
            if(control->getChildClipRect(child))
            {
                clips="per child";
                break;
            }
        }
    }
    setLine(m_details[StateLine], format("hidden %s, visible %s, disabled %s, clips %s", yesNo(control->hidden()),
        yesNo(control->visible()), yesNo(control->isDisabled()), clips));
}

void Inspector::select(controls::Base *control)
{
    m_canvas=getCanvas();
    if(control && !onCanvas(control)) control=nullptr;
    // A lazy row may be born selected below. Clear the old row first so
    // that population cannot leave both rows selected.
    if(controls::Base *previous=selected())
        if(previous != control)
            if(auto *node=nodeFor(previous))
                node->setSelected(false, false);
    m_selectedId=control?control->getControlId():size_t(-1);
    refreshTree();

    InspectorNode *node=control?nodeFor(control):nullptr;

    if(control && m_canvas && onCanvas(control))
    {
        // open the way down to it: its ancestors from the canvas's child on
        std::vector<controls::Base *> path;

        for(controls::Base *at=control->getActualParent(); at && (at != m_canvas); at=at->getActualParent())
            path.push_back(at);
        if(!m_treeBuilt)
        {
            syncTree();
            m_treeSerial=m_canvas->treeSerial();
            m_treeBuilt=true;
        }
        for(auto at=path.rbegin(); at != path.rend(); ++at)
        {
            InspectorNode *ancestor=nodeFor(*at);

            if(!ancestor)
                break;
            if(!ancestor->isOpen())
                ancestor->open();
        }
        node=nodeFor(control);
    }

    if(!node || !node->isSelected())
    {
        m_tree->deselectAll();
        if(node)
            node->setSelected(true);
    }
    m_revealSelection=control != nullptr;
    syncUpdateSubscription();
    if(m_canvas)
        refreshDetails();
}

controls::Base *Inspector::selected() const
{
    auto *control=controls::Base::getControlById(m_selectedId);
    return onCanvas(control)?control:nullptr;
}

controls::Base *Inspector::highlightTarget() const
{
    auto *control=controls::Base::getControlById(m_highlightTargetId);
    return onCanvas(control)?control:nullptr;
}

controls::Base *Inspector::targetAt(const Point &canvasPoint)
{
    controls::Canvas *canvas=getCanvas();

    if(!canvas)
    {
        m_targetCached=false;
        return nullptr;
    }
    const uint64_t geometry=canvas->inspectionSerial();
    const unsigned tree=canvas->treeSerial();

    if(m_targetCached && (m_targetCanvasId == canvas->getControlId())
        && (m_targetGeometrySerial == geometry) && (m_targetTreeSerial == tree)
        && (m_targetPoint.x == canvasPoint.x) && (m_targetPoint.y == canvasPoint.y))
        return controls::Base::getControlById(m_targetId);

    controls::Base *target=nullptr;
    int frontZ=-1;
    const auto contains=[](const PointF &point, const Rect &rect)
        {
            return (point.x >= rect.x) && (point.y >= rect.y)
                && (point.x < rect.x+rect.w) && (point.y < rect.y+rect.h);
        };
    // incoming says the point is in the region this control renders in
    // before its own shouldClip(). Attached children use precisely that
    // region; ordinary children also inherit the control's own clip.
    const auto walk=[&](const auto &self, controls::Base *control,
        const PointF &local, bool incoming) -> void
        {
            ++m_targetLookupVisits;
            if(!incoming || control->hidden() || canvas->isPendingDelete(control)
                || gweni_cast<InspectorHighlight>(control)
                || gweni_cast<InspectorPickCapture>(control))
                return;

            const bool inside=contains(local, Rect(0, 0, control->getWidth(), control->getHeight()));

            // An attached control may draw above its anchor's later siblings
            // at a reserved overlay z. Child order alone cannot decide this.
            if(inside && (control != canvas) && (control->getAttachedZIndex() >= frontZ))
            {
                // Inspector windows occlude the application beneath them but
                // are never targets. Their sibling highlight is nonblocking.
                target=gweni_cast<Inspector>(control)?nullptr:control;
                frontZ=control->getAttachedZIndex();
            }
            if(gweni_cast<Inspector>(control)) return;
            const bool childrenClip=incoming && (!control->shouldClip() || inside);
            const PointF childPoint=control->transformsChildren()?control->toChildSpace(local):local;

            for(controls::Base *child : control->getActualChildren())
            {
                if((control == canvas) && !canvas->modalAllows(child))
                    continue;

                const bool attached=child->isAttached() && !control->transformsChildren();
                bool childClip=attached?incoming:childrenClip;

                if(!attached)
                {
                    if(const Rect *clip=control->getChildClipRect(child))
                        childClip=childClip && contains(childPoint, *clip);
                }
                if(childClip)
                    self(self, child, PointF(childPoint.x-child->getX(), childPoint.y-child->getY()),
                        childClip);
            }
        };

    walk(walk, canvas, PointF(canvasPoint),
        contains(PointF(canvasPoint), Rect(0, 0, canvas->getWidth(), canvas->getHeight())));
    m_targetCanvasId=canvas->getControlId();
    m_targetGeometrySerial=geometry;
    m_targetTreeSerial=tree;
    m_targetPoint=canvasPoint;
    m_targetCached=true;
    m_targetId=target?target->getControlId():size_t(-1);
    return target;
}

InspectorNode *Inspector::nodeFor(const controls::Base *control) const
{
    std::vector<controls::TreeNode *> stack={m_tree};

    while(!stack.empty())
    {
        controls::TreeNode *node=stack.back();

        stack.pop_back();
        for(InspectorNode *child : childNodes(node))
        {
            if(child->target() == control)
                return child;
            stack.push_back(child);
        }
    }
    return nullptr;
}

std::vector<String> Inspector::counterLines() const
{
    std::vector<String> lines;

    for(controls::Label *label : m_counters)
        lines.push_back(label->getText());
    return lines;
}

std::vector<String> Inspector::detailLines() const
{
    std::vector<String> lines;

    for(controls::Label *label : m_details)
        lines.push_back(label->getText());
    return lines;
}

void Inspector::childrenOf(const controls::Base *parent, std::vector<controls::Base *> &out) const
{
    out.clear();
    for(controls::Base *child : parent->getActualChildren())
    {
        if((child != this) && (child != m_highlight) && !gweni_cast<InspectorPickCapture>(child))
            out.push_back(child);
    }
}

bool Inspector::onCanvas(const controls::Base *control) const
{
    const auto *canvas=const_cast<Inspector *>(this)->getCanvas();
    if(!control || !canvas) return false;
    for(const controls::Base *at=control; at; at=at->getActualParent())
    {
        if(canvas->isPendingDelete(at)) return false;
        if(at == canvas) return true;
    }
    return false;
}

void Inspector::collectOpen(controls::TreeNode *node, std::vector<const controls::Base *> &out) const
{
    for(InspectorNode *child : childNodes(node))
    {
        if(child->populated() && child->isOpen())
            out.push_back(child->target());
        collectOpen(child, out);
    }
}

void Inspector::populate(controls::TreeNode *node, controls::Base *parent,
    const std::vector<const controls::Base *> &open)
{
    controls::TreeNode *under=node?node:m_tree;
    std::vector<controls::Base *> children;

    childrenOf(parent, children);
    for(controls::Base *child : children)
    {
        // as TreeNode::addNode makes a node, of this type
        InspectorNode *childNode=under->newChild<InspectorNode>();

        childNode->setDock(DockPosition::Top);
        childNode->setRoot(under == m_tree);
        childNode->setTreeControl(m_tree);
        m_tree->onNodeAdded(childNode);
        childNode->bind(this, child);
        if(child == selected())
            childNode->ParentClass::setSelected(true);
        if(std::find(open.begin(), open.end(), child) != open.end())
        {
            childNode->m_populated=true;
            deleteChildNodes(childNode);
            populate(childNode, child, open);
            childNode->ParentClass::open();
        }
    }
}

void Inspector::deleteChildNodes(controls::TreeNode *node)
{
    const std::vector<controls::Base *> children(node->GetChildNodes().begin(), node->GetChildNodes().end());

    for(controls::Base *child : children)
    {
        // its slots are cleared in the next flush, under ids it held at the
        // last one: a tool's if nobody has taken them again by then, the
        // app's if an app control has (Canvas::excludedSlots())
        delete child;
    }
}

void Inspector::syncTree()
{
    std::vector<controls::Base *> wanted;

    childrenOf(m_canvas, wanted);

    std::vector<InspectorNode *> nodes=childNodes(m_tree);
    bool same=(nodes.size() == wanted.size());

    for(size_t i=0; same && i < nodes.size(); ++i)
        same=(nodes[i]->target() == wanted[i]);

    if(same)
    {
        // each target is one of the canvas's children: followed safely
        for(InspectorNode *node : nodes)
            syncChildren(node);
        return;
    }

    std::vector<const controls::Base *> open;

    collectOpen(m_tree, open);
    deleteChildNodes(m_tree);
    populate(nullptr, m_canvas, open);
}

void Inspector::syncChildren(InspectorNode *node)
{
    std::vector<controls::Base *> wanted;

    childrenOf(node->target(), wanted);

    if(!node->populated())
    {
        const bool hasPlaceholder=!node->GetChildNodes().empty();

        if(hasPlaceholder == !wanted.empty())
            return;
        if(wanted.empty())
            deleteChildNodes(node);
        else
            node->addNode("...");
        return;
    }

    std::vector<InspectorNode *> nodes=childNodes(node);
    bool same=(nodes.size() == wanted.size());

    for(size_t i=0; same && i < nodes.size(); ++i)
        same=(nodes[i]->target() == wanted[i]);

    if(same)
    {
        for(InspectorNode *child : nodes)
            syncChildren(child);
        return;
    }

    std::vector<const controls::Base *> open;

    collectOpen(node, open);
    deleteChildNodes(node);
    populate(node, node->target(), open);
}

}//namespace tools
}//namespace gweni

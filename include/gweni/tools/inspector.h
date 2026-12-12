/*
 *  Gweni
 *  Copyright (c) 2010 Facepunch Studios
 *  MIT License, see LICENSE
 */
#ifndef _gweni_tools_inspector_h_
#define _gweni_tools_inspector_h_

#include <gweni/controls/canvas.h>
#include <gweni/controls/label.h>
#include <gweni/controls/treeControl.h>
#include <gweni/controls/treeNode.h>
#include <gweni/controls/windowControl.h>
#include <gweni/tools/toolSupport.h>

#include <vector>

namespace gweni
{
namespace tools
{

class Inspector;
class InspectorPickCapture;

//! A node of the Inspector's tree: one control, its children's nodes made only
//! when it is first opened (a placeholder node until then shows its toggle).
class GWENI_EXPORT InspectorNode: public controls::TreeNode
{
public:
    GWENI_CONTROL(InspectorNode, controls::TreeNode);
public:

    //! The live runtime identity this node shows, or null after deletion.
    //! The inspector checks canvas ancestry and queued deletion before use.
    controls::Base *target() const { return controls::Base::getControlById(m_targetId); }
    //! Its children's nodes are made (it was opened once).
    bool populated() const { return m_populated; }

    void open() override;
    void setSelected(bool b, bool fireEvents=true) override;

private:
    friend class Inspector;

    //! Shows target under inspector, with a placeholder child if it has children.
    void bind(Inspector *inspector, controls::Base *target);

    Inspector *m_inspector=nullptr;
    size_t m_targetId=size_t(-1);
    bool m_populated=false;
};

//! The Inspector's highlight box: a frame drawn just outside the control the
//! inspector points at (the picker target, or outside picking the hovered
//! node's, else the selected one). On the
//! canvas it is an overlay (Canvas::addOverlay), numbered above every other
//! control but the ToolTip box. It takes no input, and is excluded from the
//! frame counts like the inspector. Its renderer draws its four edges; it
//! moves, and so draws, only when its target's rect changes.
class GWENI_EXPORT InspectorHighlight: public controls::Base
{
public:
    GWENI_CONTROL(InspectorHighlight, controls::Base);
public:
    ~InspectorHighlight() override;

    //! The edges' thickness, in logical units, outside the target's rect.
    static constexpr int Edge=2;

private:
    friend class Inspector;
    Inspector *m_inspector=nullptr;
};

//! A window on a canvas showing what the canvas is made of and what its last
//! frame did (docs/architecture.md, "The inspector"):
//! - the control tree, a node per control (type, name, id), each node's
//!   children made when it is opened;
//! - the selected control's type, bounds, z and layers, primitive and text ids,
//!   pending state changes and hidden/disabled/clip state;
//! - the previous frame's counters: Canvas::previousFrameStats() (z renumber,
//!   animations, layout passes and entries, the controls rendered and their
//!   state changes) and the renderer's slots written and uploaded.
//!
//! It shows the app's work alone. Its window is setExcludedFromStats(), so
//! none of its own controls count in the canvas's counters, and the slots
//! every tool on the canvas wrote (its own, a StatsOverlay's) are taken out of
//! renderer::Base::writtenPrimitiveIds() and writtenTextIds() by the ids their
//! controls held as that frame's flush ended, or held at the flush before and
//! gave back, an id the app took again being the app's (Canvas::excludedSlots(),
//! appFrameWrites()).
//! Uploads cannot be split by id: they are shown for a frame the app wrote
//! slots in, as that frame's whole uploads, and as 0 for a frame only the
//! tools wrote in. It refreshes in the update phase, from an animation of
//! its own (excluded too), and sets a label only when its string changes, so
//! over a settled app it settles: it shows 0, and the frames after write 0.
//!
//! Inspection is opt-in: the library binds no key, and an app opens and closes
//! it (open(), close(), toggle()). The visible Pick control action temporarily
//! intercepts input: hover highlights visible geometry, left press selects and
//! reveals its existing hierarchy row, and Escape retains the prior selection.
//! Selection consumes its release too. Another capture or application gesture
//! prevents arming; the status line explains the conflict. Closing/hiding or
//! deleting it cancels and drains held input before releasing interception.
//! Details are read-only; runtime ids do not persist across runs.
//!
//! Its counters need Canvas::updateCanvas() and renderCanvas(), which record
//! previousFrameStats(): on a controls::WindowCanvas, which runs neither, they
//! read '-' and 0.
class GWENI_EXPORT Inspector: public controls::WindowControl
{
public:
    GWENI_CONTROL(Inspector, controls::WindowControl);
public:
    ~Inspector() override;
    //! Moving the inspector cancels picking and keeps its sibling highlight
    //! with its new parent (hidden while detached).
    void setParent(controls::Base *parent) override;

    //! The canvas's inspector, made and shown if it has none. Its tree is
    //! made at once; its counters are first set by its first refresh, in the
    //! next update phase, where the canvas's previous frame and the
    //! renderer's writes are one frame's.
    static Inspector *open(controls::Canvas *canvas);
    //! Hides the canvas's inspector and deletes it (delayed), if it has one;
    //! from then on find() no longer finds it.
    static void close(controls::Canvas *canvas);
    //! close() if find() finds one, else open(). Returns whether it is open.
    static bool toggle(controls::Canvas *canvas);
    //! The canvas's inspector, or null; one closed (close() or its close
    //! button), hidden, or waiting for its delayed delete is not found
    //! (Canvas::isPendingDelete()), so toggle() or open() after a close in
    //! one frame makes a new one.
    static Inspector *find(controls::Canvas *canvas);
    //! Canvas-managed inspector opened/closed (including its close button).
    //! info.control is the canvas, info.integer is 1 or 0. Embedded inspectors
    //! do not send this notification. Applications can follow it without polling.
    static event::Caller onOpenChangedCaller;

    //! Shows control's details and selects its node, opening the nodes of its
    //! ancestors so it has one, then revealing its row after layout; null
    //! selects nothing. Runtime identities last only for this process.
    void select(controls::Base *control);
    controls::Base *selected() const;

    //! The frontmost visible application control at a logical canvas point,
    //! or null over empty space. Call after updateCanvas() has laid out and
    //! numbered the controls. Uses actual children, their clips and transformed
    //! spaces, including disabled, mouse-disabled
    //! and attached controls. Inspector windows block targets beneath their
    //! visible bounds; their highlights take no part. Skips pending deletions.
    //! The canvas's modal policy still applies. This is geometry, not a
    //! pixel/alpha test, and never dispatches application input.
    //!
    //! Explicit queries and active picking only: opening an inspector schedules
    //! no target lookup. Active picking refreshes after layout and z ordering.
    //! An unchanged point and canvas revisions reuse a runtime control id;
    //! ids are never reused. No cached control pointer is followed.
    controls::Base *targetAt(const Point &canvasPoint);
    //! Geometry nodes visited by targetAt(), for checking lookup inactivity
    //! independently of renderer writes.
    size_t targetLookupVisits() const { return m_targetLookupVisits; }

    //! Requests temporary input interception, armed in a later update only
    //! after the activation gesture has finished. Returns false for another
    //! capture, a drag/touch or an unfinished application gesture. A gesture
    //! on this inspector may finish normally before arming; Escape during
    //! that wait cancels the request too. No capture owner
    //! is replaced. Embedded inspectors use the same canvas-local policy.
    bool beginPicking();
    //! Cancels a pending or active request, retaining selection. Held buttons,
    //! keys and touch contacts begun under picking are consumed through their
    //! release, even when this inspector is hidden, removed or deleted.
    void cancelPicking();
    bool picking() const;
    bool pickingPending() const { return m_pickRequested; }
    //! Visible action, with status explaining activation conflicts or Escape.
    controls::Button *pickButton() const { return m_pickButton; }
    String pickStatus() const { return m_pickStatus->getText(); }

    //! Reads the previous frame's counters and the selected control's state
    //! and sets what changed. Its animation calls it once a frame, at the start
    //! of the canvas's update phase; without GWENI_ANIMATE the app calls it.
    void refresh();

    controls::TreeControl *tree() const { return m_tree; }
    //! The node showing control, or null (not made, its parent never opened).
    InspectorNode *nodeFor(const controls::Base *control) const;
    //! The lines it shows, in order: the counters, then the details.
    std::vector<String> counterLines() const;
    std::vector<String> detailLines() const;
    //! The Label setText() calls refresh() made since the inspector was opened.
    size_t textSets() const { return m_textSets; }

    //! The persistent sibling highlight (an overlay for a canvas inspector;
    //! an embedded inspector's parent clips it), and its live target on the
    //! current canvas, or null.
    InspectorHighlight *highlight() const { return m_highlight; }
    controls::Base *highlightTarget() const;

    //! The primitive and text ids the inspector's own controls hold, its
    //! highlight box's included.
    void ownIds(std::vector<size_t> &primitiveIds, std::vector<size_t> &textIds) const;

    //! The counter lines, one Label each.
    enum CounterLine
    {
        UpdateLine,
        LayoutLine,
        RedirtiedLine,
        RenderLine,
        ChangesLine,
        SlotsLine,
        UploadsLine,
        CounterLines
    };
    //! The detail lines, one Label each.
    enum DetailLine
    {
        NameLine,
        BoundsLine,
        ZLine,
        PrimitivesLine,
        TextIdsLine,
        PendingLine,
        StateLine,
        DetailLines
    };

private:
    friend class InspectorNode;
    friend class InspectorHighlight;
    friend class InspectorPickCapture;
    void notifyClosed();
    size_t m_notifiedCanvasId=size_t(-1);
    void refreshPicking();
    void pickPressed(event::Info);
    void afterUpdate(event::Info);
    void syncUpdateSubscription();
    void refreshPickAction();
    void revealSelection();
    size_t m_updateCanvasId=size_t(-1);
    bool m_revealSelection=false;
    controls::Button *m_pickButton=nullptr;
    controls::Label *m_pickStatus=nullptr;
    String m_pickFeedback;
    size_t m_pickTargetId=size_t(-1);
    void onVisibleChanged() override;
    bool m_pickRequested=false;
    size_t m_pickCanvasId=size_t(-1);
    uint64_t m_pickEscapeSerial=0;
    size_t m_pickCaptureId=size_t(-1);

    void setLine(controls::Label *label, const String &text);
    //! Brings the tree in line when the canvas identity or treeSerial() moved.
    void refreshTree();
    void refreshCounters();
    void refreshDetails();
    //! Points the highlight at the picker target, or outside picking at the
    //! hovered node's control, else the selected one, and updates its rect.
    void refreshHighlight();
    //! Brings the tree's nodes in line with the canvas's tree.
    void syncTree();
    //! Makes node's (or, null, the tree's top-level) child nodes for parent's
    //! children, the targets in open being opened again.
    void populate(controls::TreeNode *node, controls::Base *parent,
        const std::vector<const controls::Base *> &open);
    void syncChildren(InspectorNode *node);
    //! Deletes node's child nodes; the slots the next flush clears under the
    //! ids they held are a tool's (Canvas::excludedSlots()), those under an id
    //! the app took again before that flush the app's.
    void deleteChildNodes(controls::TreeNode *node);
    //! The controls a node of parent lists: its actual children, less the
    //! inspector itself.
    void childrenOf(const controls::Base *parent, std::vector<controls::Base *> &out) const;
    void collectOpen(controls::TreeNode *node, std::vector<const controls::Base *> &out) const;
    //! Whether control is still on the canvas, by walking down from it.
    bool onCanvas(const controls::Base *control) const;

    controls::Canvas *m_canvas=nullptr;
    controls::TreeControl *m_tree=nullptr;
    controls::Base *m_panel=nullptr;
    std::vector<controls::Label *> m_counters;
    std::vector<controls::Label *> m_details;
    size_t m_selectedId=size_t(-1);
    InspectorHighlight *m_highlight=nullptr;
    size_t m_highlightTargetId=size_t(-1);
    unsigned m_treeSerial=0;
    size_t m_treeCanvasId=size_t(-1);
    bool m_treeBuilt=false;
    size_t m_textSets=0;
    size_t m_targetCanvasId=0;
    size_t m_targetId=size_t(-1);
    Point m_targetPoint;
    uint64_t m_targetGeometrySerial=0;
    unsigned m_targetTreeSerial=0;
    bool m_targetCached=false;
    size_t m_targetLookupVisits=0;
};

}//namespace tools
}//namespace gweni

#endif//_gweni_tools_inspector_h_

/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_curveEditor_h_
#define _gweni_controls_curveEditor_h_

#include <gweni/controls/base.h>
#include <gweni/controls/valueEditor.h>
#include <gweni/curve.h>

#include <memory>
#include <vector>

namespace gweni
{
namespace controls
{

class CurveEditor;
class DragNumber;
class Menu;
class MenuItem;

namespace internal
{

//! A CurveEditor's plot: the rect its curves are drawn in, which takes the
//! mouse, the wheel and the keys for the editor (each goes to
//! getEditor()). It holds the keyboard focus a press gives it.
class GWENI_EXPORT CurvePlot: public Base
{
public:

    GWENI_CONTROL(CurvePlot, Base);

public:

    CurveEditor *getEditor() const;
    //! The editor's curve count changed: the plot's depth layers with it.
    void layersChanged() { zOrderChanged(); }

    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;
    void onMouseClickLeft(int x, int y, bool down) override;
    void onMouseDoubleClickLeft(int x, int y) override;
    void onMouseClickRight(int x, int y, bool down) override;
    void onMouseLeave() override;
    bool onMouseWheeled(int delta) override;
    bool onMouseWheeledH(int delta) override;
    InputCapture *pressGesture(int button) override;

    bool onKeyDelete(bool down) override;
    bool onKeyLeft(bool down) override;
    bool onKeyRight(bool down) override;
    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;
    bool onKeyEscape(bool down) override;
    bool onChar(gweni::UnicodeChar c) override;

    //! Its editor's Ctrl+C and Ctrl+V, taken only while it has the focus.
    bool AccelOnlyFocus() override { return true; }
};

}//namespace internal

//! One key of one of a CurveEditor's curves.
struct CurveKeyRef
{
    size_t curve=0;
    size_t key=0;

    bool operator==(const CurveKeyRef &other) const { return (curve == other.curve) && (key == other.key); }
    bool operator!=(const CurveKeyRef &other) const { return !(*this == other); }
};

//! What changed in one curve since its renderer last drew it, in the order it
//! happened (CurveEditor::pendingEdits()): a splice of its spans (as
//! Curve::lastChange() gives one), a splice of its keys, or a key whose look
//! (hovered, selected) changed, at its index then.
struct CurveEditorEdit
{
    enum class Kind
    {
        Spans,
        Keys,
        KeyLook
    };

    Kind kind=Kind::Spans;
    //! the splice: [first, first+removed) replaced by [first, first+inserted);
    //! a KeyLook's key is first
    size_t first=0;
    size_t removed=0;
    size_t inserted=0;
};

//! A function-curve editor (Unity's AnimationCurve window, the ImGui curve
//! editors): one or more gweni::Curves the app owns (addCurve()), drawn
//! over a grid in a plot and edited in place, with a footer row of two
//! DragNumbers for the selected key's time and value.
//!
//! The view is an x range (time) and a y range (value) mapped onto the
//! plot's rect on the CPU (curveToLocal(), localToCurve()): x0 at the plot's
//! left edge, x1 at its right, y0 at its bottom and y1 at its top. Keys,
//! handles and strokes keep their size on screen at any zoom. A zoom or pan
//! changes the view alone: no layout pass, every curve drawn again.
//!
//! The mouse, on the plot:
//! - the wheel zooms about the cursor, WheelStep a notch, both axes, Ctrl
//!   held the x axis only, Shift (the canvas's horizontal wheel) the y axis
//!   only;
//! - a middle or right drag, or a left one with Space held, pans once the
//!   mouse is PanThreshold units from the press; a right press let go before
//!   that is a right-click, which on a key selects it (unless it is selected)
//!   and opens the key menu: the four tangent modes, Broken and Delete,
//!   applying to the selection;
//! - a left press on a key selects it as NodeGraph does: alone, Shift adding
//!   it, Ctrl toggling it; then a drag moves the selection in time and value
//!   (Shift locking it to the axis the mouse moved most), keys passing other
//!   keys reordered; the pressed key snaps to minor grid ticks on either
//!   unlocked axis and other unselected keys' times within SnapDistance plot
//!   units (Alt or setSnapping(false) turns it off), moving its group with it.
//!   Escape puts every key back; a plain click on a key
//!   of a selection makes it the selection;
//! - a left press on a selected Free key's tangent handle drags that tangent
//!   (both while the key is not broken); Escape puts it back;
//! - a left press on empty space starts a marquee, which selects the keys it
//!   touches (added to the selection with Shift or Ctrl), Escape giving the
//!   selection back, as does a marquee ended before its release (by
//!   curveChanged(), clearCurves(), a disable, a hide or the mouse taken),
//!   which fires nothing; let go where it was pressed, it clears the
//!   selection (not with Shift or Ctrl);
//! - a double-click on or near a curve (CurveHitDistance on screen from its
//!   value at the mouse's time) adds a key there, at the curve's value
//!   (Curve::addKey(time)), and selects it.
//!
//! The keys, with the plot focused: Delete removes the selection; the arrows
//! nudge it by one plot unit's worth of time (Left/Right) or value (Up/Down),
//! Shift ten; A frames every key, F the selection (Unity's); Escape cancels a
//! drag or a marquee.
//!
//! onChanged fires once per key a user's edit changed (a drag frame that
//! moves it, a nudge, a field, an added or removed key, a menu's mode or
//! Broken), \p info.point (curve, key), the key's index after the edit (a
//! removed key's before it). onSelectionChanged fires once per user action
//! that changed the selection. The app's own calls (setSelection(),
//! clearSelection(), curveChanged()) fire nothing; after editing a curve
//! itself the app calls curveChanged(). An event handler may call a user-edit
//! command (addKeyAt(), deleteSelection(), nudgeSelection(), setSelectionMode(),
//! setSelectionBroken(), setSelectedTime()/Value()); that nested command uses
//! its usual preconditions and stops the outer action's remaining edits and
//! gesture even if it changes nothing. deleteSelection() and nudgeSelection()
//! refuse to edit during a gesture, so a nested call from a drag ends the drag
//! without deleting or nudging. Reporting an app edit or replacing the curves
//! also stops the outer action: its indices may no longer identify the same
//! keys. Changing the selection stops a loop over that selection and prevents
//! a press from starting a drag or key menu. An add's pending selection event
//! still fires after curveChanged(), unless the handler changes the selection.
//! A wheel zoom during a
//! drag or a marquee keeps its press on the same point of the curve, so the
//! raw drag target stays under the cursor before snapping.
class GWENI_EXPORT CurveEditor: public Base
{
public:

    GWENI_CONTROL(CurveEditor, Base);

    //! The plot and the fields draw themselves.
    GWENI_DRAWS_NOTHING

public:

    //! How far, in canvas units, the mouse moves from a press before a right
    //! or middle press pans and a left one on empty space is a marquee.
    static constexpr int PanThreshold=3;
    //! The zoom factor of one wheel notch (60).
    static constexpr double WheelStep=1.1;
    //! A key's marker's side, and how far from its centre a press hits it.
    static constexpr int KeySize=8;
    static constexpr float KeyHitRadius=6.0f;
    //! A tangent handle's distance from its key, on screen, and its marker.
    static constexpr float HandleLength=40.0f;
    static constexpr int HandleSize=6;
    static constexpr float HandleHitRadius=5.0f;
    //! How far above or below a curve a double-click adds a key to it.
    static constexpr float CurveHitDistance=6.0f;
    //! The snap radius in plot units, independent of the view's zoom.
    static constexpr int SnapDistance=6;
    //! The minimum gap between the grid's minor ticks, in plot units.
    static constexpr float GridMinGap=12.0f;
    //! The narrowest span the view keeps on each axis.
    static constexpr double MinViewSpan=1e-9;
    //! The footer row under the plot.
    static constexpr int FieldWidth=96;
    static constexpr int Gap=4;
    //! The share of the keys' extent A and F leave around them on each side.
    static constexpr double FramePadding=0.1;

    ~CurveEditor() override;

    //! \sect{Curves}
    //! Adds \p curve (the app's, kept alive by it while the editor shows it),
    //! drawn in the theme surface \p surface (CurveCurve<i%4> by default), and
    //! returns its index.
    size_t addCurve(Curve *curve, const String &surface="");
    //! Removes every curve; the selection goes with them, with no event.
    void clearCurves();
    size_t curveCount() const { return m_curves.size(); }
    Curve *getCurve(size_t index) const;
    const String &getCurveSurface(size_t index) const;
    //! The app edited curve \p index: it is drawn again, and the selection and
    //! hover drop the keys it no longer has, with no event.
    void curveChanged(size_t index);
    //! \}

    //! \sect{View}
    //! The x range (time) and the y range (value) the plot shows; each span
    //! kept at least MinViewSpan, the ends swapped when given backwards.
    void setView(double x0, double x1, double y0, double y1);
    double viewX0() const { return m_x0; }
    double viewX1() const { return m_x1; }
    double viewY0() const { return m_y0; }
    double viewY1() const { return m_y1; }
    //! Bumped by every change of the view.
    uint64_t viewSerial() const { return m_viewSerial; }
    //! A curve point in the plot's own units, and back.
    gweni::PointF curveToLocal(const CurvePoint &point) const;
    CurvePoint localToCurve(const gweni::PointF &local) const;
    //! Plot units per curve unit on each axis.
    double scaleX() const;
    double scaleY() const;
    //! The minor grid step on an axis, shared by its drawing and snap search.
    double minorStep(Dim dim) const;
    //! Zooms by \p factorX and \p factorY (above 1 in) about \p at, a point in
    //! the plot's units: the curve point drawn there stays there.
    void zoomAt(double factorX, double factorY, const gweni::PointF &at);
    //! Moves the view by \p delta plot units: the content moves with it.
    void panBy(const gweni::PointF &delta);
    //! The view around every key, or the selected ones (every key with none
    //! selected), FramePadding of their extent each side; a single time or
    //! value gets a span of 1 around it. Nothing with no key.
    void frameAll();
    void frameSelection();
    //! \}

    //! \sect{Selection and hover}
    bool isSelected(size_t curve, size_t key) const;
    std::vector<CurveKeyRef> getSelection() const;
    size_t selectionSize() const;
    //! The app's selection: none of these fire onSelectionChanged.
    void setSelection(const std::vector<CurveKeyRef> &keys);
    void select(size_t curve, size_t key, bool selected=true);
    void clearSelection();
    //! The key under the resting mouse, if any.
    bool getHoveredKey(CurveKeyRef &key) const;
    //! Snapping is on by default; Alt temporarily turns it off during a drag.
    void setSnapping(bool snapping);
    bool getSnapping() const { return m_snapping; }
    //! The active drag's guide, along a time (X) or value (Y) coordinate.
    //! The nearer target is shown when acquiring a guide (time on a tie);
    //! that guide stays while its target holds, so a move keeping the snapped
    //! position writes nothing even if the other axis's target is nearer.
    bool getSnapGuide(Dim &dim, double &value) const;
    //! Whether \p key shows its tangent handles (a selected Free key), and
    //! where they are in the plot's units.
    bool showsHandles(size_t curve, size_t key) const;
    void handlePositions(size_t curve, size_t key, gweni::PointF &in, gweni::PointF &out) const;
    //! How many keys show their handles now (selected Free keys).
    size_t shownHandleCount() const;
    //! \}

    //! \sect{Hit tests, in the plot's units}
    //! The key whose marker is nearest \p at within KeyHitRadius (the first
    //! curve's on a tie, matching the discs' draw order).
    bool keyAt(const gweni::PointF &at, CurveKeyRef &key) const;
    //! A shown handle within HandleHitRadius of \p at: \p out says which.
    bool handleAt(const gweni::PointF &at, CurveKeyRef &key, bool &out) const;
    //! The curve whose value at \p at's time is drawn nearest it, within
    //! CurveHitDistance (a later curve's on a tie).
    bool curveAt(const gweni::PointF &at, size_t &curve) const;
    //! \}

    //! \sect{The user's edits}
    //! Each is as the mouse and keys make it, firing onChanged (and
    //! onSelectionChanged where the selection changes).
    //! Adds a key to \p curve at \p time, on the curve, and makes it the
    //! selection; returns its index.
    size_t addKeyAt(size_t curve, double time);
    //! Removes the selected keys; false with none.
    bool deleteSelection();
    //! Moves the selected keys by \p dt in time and \p dv in value.
    void nudgeSelection(double dt, double dv);
    //! Sets each selected key's mode, or its Broken (making it Free).
    void setSelectionMode(Curve::TangentMode mode);
    void setSelectionBroken(bool broken);
    //! Moves the single selected key to \p time or \p value (the fields do).
    void setSelectedTime(double time);
    void setSelectedValue(double value);
    //! \}

    //! \sect{Gestures, from the plot}
    //! A left press, a move and a release at canvas points.
    void pressAt(const gweni::Point &canvasPoint);
    void dragTo(const gweni::Point &canvasPoint);
    void release();
    //! Escape: a drag or a marquee is cancelled; false when neither is on.
    bool cancelGesture();
    void doubleClickAt(const gweni::Point &canvasPoint);
    //! A right press at a canvas point: a key under it selected (if it was
    //! not) and the key menu set on the plot, to open; elsewhere none.
    void rightPressAt(const gweni::Point &canvasPoint);
    void hoverAt(const gweni::Point &canvasPoint);
    void clearHover();
    void wheel(int delta, bool horizontal);

    //! Whether the left button drags keys, a tangent, or a marquee.
    bool draggingKeys() const;
    bool draggingTangent() const;
    bool marqueeActive() const;
    //! The marquee's rect in the plot's units, once the mouse has moved
    //! PanThreshold from the press; empty otherwise.
    gweni::Rect getMarqueeRect() const;
    //! Whether a pan gesture has the mouse and has moved the view.
    bool panning() const;
    //! The key menu, made by the first right-click on a key.
    Menu *getKeyMenu() const;
    //! \}

    //! \sect{For the renderer}
    //! What changed in curve \p index since the last clearPendingEdits(), in
    //! order; pendingAll() says to draw the whole curve again instead (a new
    //! curve, the app's edit, a log that grew past MaxPendingEdits).
    const std::vector<CurveEditorEdit> &pendingEdits(size_t index) const;
    bool pendingAll(size_t index) const;
    void clearPendingEdits();
    static constexpr size_t MaxPendingEdits=256;
    //! \}

    internal::CurvePlot *getPlot() const { return m_plot; }
    DragNumber *getTimeField() const { return m_timeField; }
    DragNumber *getValueField() const { return m_valueField; }

    void setDisabled(bool active) override;
    //! Neither disabled nor read-only (asValueEditor()->setReadOnly()): a key
    //! or handle drag, an add, a nudge, a delete and the key menu are taken.
    bool takesEdits();
    void readOnlyChanged();
    //! Hidden, a gesture ends.
    void onVisibleChanged() override;

    void arrange(skin::Base *skin, Dim dim) override;

    gweni::event::Caller onChanged;
    gweni::event::Caller onSelectionChanged;

    //! The user's edits as one lifecycle each (docs/architecture.md -> "The
    //! edit lifecycle"), the part in event::Info::control: a key or tangent
    //! drag on the plot (Begin on its first motion, an Update per move that
    //! changed a key, Commit on the release or whatever else ends it, Cancel
    //! after Escape put the keys back), the plot's arrows, Delete, a
    //! double-click's add and the key menu's entries (discrete, the plot),
    //! and the time and value fields' edits (the field). A marquee changes
    //! no key and is no edit. Its value as text is every curve's keys, a
    //! line a curve: "0 0.5 smooth, 1 1.5 free 0.2 -0.2" (time, value, mode,
    //! and a Free key's in and out tangents; "broken" for a broken Free
    //! key), set back through each curve's setKeys() (curveChanged(), and
    //! onChanged fires for each curve it changed, as for a user's change);
    //! Ctrl+C and Ctrl+V on the focused plot copy and paste it.
    ValueEditor *asValueEditor() override { return &m_edits; }

protected:

    friend class internal::CurvePlot;
    class PanGesture;

    struct CurveEntry
    {
        Curve *curve=nullptr;
        String surface;
        //! the selected keys' indices, sorted
        std::vector<size_t> selected;
        std::vector<CurveEditorEdit> edits;
        bool all=true;
    };

    //! The view changed: the plot draws again; nothing lays out.
    void viewChanged();
    //! Records an edit of curve \p index (and marks the plot).
    void logEdit(size_t index, const CurveEditorEdit &edit);
    void logLook(size_t curve, size_t key);
    void logAll(size_t index);
    //! The splice key \p from moving to \p to on \p curve makes: every index
    //! the editor keeps (the selection, the hover, the drag) follows it.
    void keyMoved(size_t curve, size_t from, size_t to);
    void keyRemoved(size_t curve, size_t index);
    void keyInserted(size_t curve, size_t index);
    //! Curve \p curve's key \p index moved to (time, value) as a user's edit,
    //! logged, its new index returned; \p changed whether anything moved.
    size_t moveKey(size_t curve, size_t index, double time, double value, bool &changed);
    void fireChanged(size_t curve, size_t key);
    void fireSelectionChanged();
    //! The selection as it is now, for a gesture to compare with or restore.
    std::vector<std::vector<size_t>> snapshotSelection() const;
    void restoreSelection(const std::vector<std::vector<size_t>> &snapshot);
    //! Sets \p curve's selection, logging each key whose state changed.
    void setCurveSelection(size_t curve, std::vector<size_t> selected);
    //! The footer shows the single selected key, blank and disabled else.
    void syncFields();
    void frameKeys(bool selectedOnly);
    //! The keys of every curve inside the rect, in the plot's units.
    void keysIn(const gweni::PointF &min, const gweni::PointF &max,
        std::vector<std::vector<size_t>> &found) const;
    //! The canvas point in the plot's units.
    gweni::PointF plotPoint(const gweni::Point &canvasPoint) const;
    void updateMarquee();
    //! The press in the plot's units, in the view as it is now.
    gweni::PointF pressPoint() const;
    //! Ends the gesture; a moved marquee's selection is given back first.
    void endGesture();
    //! Ends the gesture, keeping what it did (the release's and Escape's).
    void finishGesture();
    //! A pan for a press of \p button (CurvePlot::pressGesture()), or null.
    InputCapture *startPan(int button);
    //! Every dragged key to its press position plus (\p dt, \p dv).
    void applyDrag(double dt, double dv);
    //! The nearest minor tick or, on X, unselected key time within
    //! SnapDistance plot units of \p value. Ticks win exact ties; otherwise
    //! the first curve's first key wins. With none, \p target stays at value
    //! and this returns false. The search changes no curve or drawing state.
    bool snapAxis(double value, Dim dim, double &target) const;
    void setSnapGuide(bool shown, Dim dim=Dim::X, double value=0.0);
    //! A user's tangent of \p ref, its out one or its in one.
    void setTangent(const CurveKeyRef &ref, bool out, double slope);
    void onTimeFieldChanged(event::Info info);
    void onFieldEdit(event::Info info);
    //! \p change, run as the user's discrete edit on the plot: Begin, Update
    //! and Commit when it changed a key (fired onChanged).
    void userEdit(const std::function<void()> &change);
    String keysText() const;
    //! keysText()'s form back, a line a curve; blank text (an empty
    //! clipboard) is refused, never every key deleted.
    bool setKeysText(const String &text);
    void onValueFieldChanged(event::Info info);
    void onMenuMode(event::Info info);
    void onMenuBroken(event::Info info);
    void onMenuDelete(event::Info info);
    void wheelAt(int delta, bool horizontal, const gweni::Point &mouse, bool ctrl, bool shift);

    std::vector<CurveEntry> m_curves;
    //! App edits and user-edit entry points invalidate an outer action's indices.
    uint64_t m_modelSerial=0;
    //! Moved by every change of the selection (the user's or the app's), so
    //! a loop over the selection's ranks stops when a handler changes it.
    uint64_t m_selectionSerial=0;
    double m_x0=0.0;
    double m_x1=1.0;
    double m_y0=0.0;
    double m_y1=1.0;
    uint64_t m_viewSerial=0;

    bool m_hovered=false;
    CurveKeyRef m_hover;
    bool m_snapping=true;
    bool m_snapGuide=false;
    Dim m_snapDim=Dim::X;
    double m_snapValue=0.0;

    enum class Gesture
    {
        None,
        Keys,
        Tangent,
        Marquee
    };

    struct DraggedKey
    {
        CurveKeyRef ref;
        double time=0.0;
        double value=0.0;
    };

    Gesture m_gesture=Gesture::None;
    //! the press in the curve's units: a zoom or pan mid-gesture keeps it
    //! on the point of the curve it was made at
    CurvePoint m_pressAt;
    //! the mouse in the plot's units
    gweni::PointF m_mouse;
    bool m_moved=false;
    //! Shift or Ctrl held at a marquee's press; a plain press on a key of a
    //! selection (made the selection on a release without a move)
    bool m_additive=false;
    bool m_pressedSelected=false;
    CurveKeyRef m_pressedKey;
    std::vector<DraggedKey> m_dragged;
    //! the time step the last drag frame applied
    double m_dragDt=0.0;
    std::vector<std::vector<size_t>> m_snapshot;
    //! the tangent drag's key, side and its tangents at the press
    CurveKeyRef m_tangentKey;
    bool m_tangentOut=false;
    double m_tangentIn=0.0;
    double m_tangentOutStart=0.0;

    std::unique_ptr<PanGesture> m_pan;
    //! the key menu, a canvas child, held by id
    size_t m_menuId=0;
    size_t m_brokenItemId=0;
    //! set while the editor sets the fields, whose events it ignores
    bool m_syncing=false;
    ValueEditor m_edits{this};
    //! onChanged's calls so far: what tells a user's action changed a key.
    uint64_t m_changeCount=0;
    //! A field's change moved a key since its edit's last Update (a field's
    //! key step changes the key before its Begin).
    bool m_fieldChanged=false;

    internal::CurvePlot *m_plot=nullptr;
    DragNumber *m_timeField=nullptr;
    DragNumber *m_valueField=nullptr;
};

}//namespace controls
}//namespace gweni
#endif//_gweni_controls_curveEditor_h_

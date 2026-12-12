/*
  * Gweni
  * Copyright (c) 2010 Facepunch Studios
  * See license in gweni.h
 */


#ifndef _gweni_controls_splitcontainer_h_
#define _gweni_controls_splitcontainer_h_

#include <gweni/gweni.h>
#include <gweni/controls/base.h>
#include <gweni/controls/splitterBar.h>

namespace gweni
{
namespace controls
{

//! The split arithmetic of a SplitContainer, headless: where the bar of a
//! split \p extent units long goes, from the split's state. The container
//! keeps one and asks it on every layout, so a resize keeps what the app set
//! (a fraction or a fixed pane's size) rather than the last pixels.
struct GWENI_EXPORT SplitState
{
    //! No pane: neither is fixed, or neither is collapsed.
    static constexpr int NoPane=-1;

    //! The bar's thickness along the split, in units.
    int barSize=5;
    //! Where the bar sits, as a fraction of the room it has (the extent less
    //! the bar): 0 the first pane empty, 1 the second. Used while no pane is
    //! fixed.
    float fraction=0.5f;
    //! The pane whose size the split keeps (0 or 1), or NoPane.
    int fixedPane=NoPane;
    //! The fixed pane's size in units.
    int fixedSize=0;
    //! The least size of each pane, in units, honoured while the extent has
    //! room for both.
    int minimum[2]={0, 0};
    //! The largest size of each pane, in units, 0 for none: held while the
    //! other pane can take the rest, and below the minimums (a minimum over a
    //! maximum wins). When both maximums together are less than the room it
    //! is shared in their proportion.
    int maximum[2]={0, 0};
    //! The collapsed pane (0 or 1), or NoPane. A collapsed pane is 0 units and
    //! the bar sits at its edge of the extent; the fraction and the fixed size
    //! are left as they were, so restoring gives the split back.
    int collapsed=NoPane;

    //! Where each part goes along the extent: the first pane at 0, the bar at
    //! `barPos`, the second pane after it to the extent's end.
    struct Geometry
    {
        int first=0;     //!< the first pane's size (the bar's position)
        int barPos=0;    //!< the bar's position, == first
        int bar=0;       //!< the bar's thickness, the extent's if that is less
        int secondPos=0; //!< the second pane's position, barPos+bar
        int second=0;    //!< the second pane's size
    };

    //! The room the bar moves in: max(0, extent-barSize).
    int room(int extent) const;

    //! The bar's position the state asks for along \p extent, before the
    //! minimums: the fixed first pane's size, the room less the fixed second
    //! pane's, or round(room*fraction), each kept to [0, room].
    int wantedPosition(int extent) const;

    //! The bar's position along \p extent with the maximums and then the
    //! minimums applied: kept to
    //! [minimum[0], room-minimum[1]] while that range is not empty; when the
    //! extent is too small for both, the room is shared in the minimums'
    //! proportion (half each when both are 0), so the bar stays inside the
    //! extent and can still be reached. A collapsed pane puts it at its edge.
    int position(int extent) const;

    //! The whole placement along \p extent.
    Geometry geometry(int extent) const;

    //! Takes a bar position the user moved the bar to (a drag, a key) into
    //! the state, clamped to what position() would give back for it: the fixed
    //! pane's new size when one is fixed, else the new fraction. Uncollapses.
    void setPosition(int position, int extent);

    bool operator==(const SplitState &other) const;
    bool operator!=(const SplitState &other) const { return !(*this == other); }
};

class SplitContainer;

namespace internal
{

//! A SplitContainer's bar: a SplitterBar whose drag, Escape and double-click
//! are its container's. A press takes the keyboard focus, so Escape reaches
//! it while the drag lasts.
class GWENI_EXPORT SplitContainerBar: public SplitterBar
{
public:

    GWENI_CONTROL(SplitContainerBar, SplitterBar);

public:
    void onMouseClickLeft(int x, int y, bool down) override;
    //! Stops the container's drag silently, keeping its current split and
    //! retaining capture until physical release.
    void mousePressCancelled() override;
    void onMouseMoved(int x, int y, int deltaX, int deltaY) override;
    void onMouseDoubleClickLeft(int x, int y) override;
    //! Cancels a drag; otherwise not taken, so it goes on up (a dialog's).
    bool onKeyEscape(bool down) override;

    //! The arrows along the split move the bar (SplitContainer::keyMove);
    //! the other two are not taken.
    bool onKeyLeft(bool down) override;
    bool onKeyRight(bool down) override;
    bool onKeyUp(bool down) override;
    bool onKeyDown(bool down) override;

    //! Ends the press with nothing changed: the look at rest, the mouse free.
    void releasePress();

private:
    SplitContainer *getContainer() const;
};

}//namespace internal

//! Two panes side by side or one above the other, with a SplitterBar between
//! them that resizes them.
//!
//! The panes are getFirst() and getSecond(), plain containers the app fills,
//! or the app's own controls given with setPane(). They and the bar are
//! owner-placed by layout() from the container's size and its SplitState, so
//! the generic arrange leaves them alone and a pane's own layout is laid out
//! at the size the split gives it. A pane can hold another SplitContainer.
//!
//! The split is either a fraction of the room the bar has, kept as the
//! container resizes (setSplitFraction), or one pane's size in units, kept
//! instead (setFixedSize). setMinimumSize() keeps a pane from being made
//! smaller than that while the container has room for both minimums.
//! setCollapsed() folds a pane to nothing with the bar at its edge, and
//! restoring it gives back the split it had.
class GWENI_EXPORT SplitContainer: public controls::Base
{
public:

    GWENI_CONTROL(SplitContainer, controls::Base);

public:
    //! A container: its bar is a SplitterBar and its panes draw themselves.
    GWENI_DRAWS_NOTHING

    //! Horizontal: the panes left and right of an upright bar; Vertical: the
    //! panes above and below a level one.
    enum class Orientation
    {
        Horizontal,
        Vertical
    };

    void setOrientation(Orientation orientation);
    Orientation getOrientation() const { return m_orientation; }
    bool isVertical() const { return m_orientation == Orientation::Vertical; }

    //! The pane containers the constructor makes, until setPane() replaces
    //! one. A deleted or detached pane leaves a null slot. \p i is 0 (left
    //! or top) or 1 (right or bottom).
    controls::Base *getFirst() const { return m_panes[0]; }
    controls::Base *getSecond() const { return m_panes[1]; }
    controls::Base *getPane(int i) const;

    //! Puts \p control in pane \p i, made this container's child and
    //! owner-placed. The pane it replaces is deleted if it is the one the
    //! constructor made, and given back to the generic arrange otherwise (it
    //! stays this container's child: the caller owns it). A null \p control
    //! leaves the pane empty.
    void setPane(int i, controls::Base *control);

    SplitterBar *getBar() const;

    //! The bar's position as a fraction of the room it has, 0..1 (clamped);
    //! the split is kept as that fraction from now on (no pane is fixed).
    void setSplitFraction(float fraction);
    float getSplitFraction() const { return m_state.fraction; }

    //! Keeps pane \p pane at \p units as the container resizes (the other
    //! pane takes the rest). SplitState::NoPane goes back to the fraction.
    void setFixedSize(int pane, int units);
    int getFixedPane() const { return m_state.fixedPane; }
    int getFixedSize() const { return m_state.fixedSize; }

    //! The least size of pane \p pane, in units (0 by default).
    void setMinimumSize(int pane, int units);
    int getMinimumSize(int pane) const;

    //! The largest size of pane \p pane, in units (0, the default: none).
    void setMaximumSize(int pane, int units);
    int getMaximumSize(int pane) const;

    //! The bar's thickness along the split, in units (5 by default).
    void setBarSize(int units);
    int getBarSize() const { return m_state.barSize; }

    //! Folds pane \p pane to nothing (hidden, the bar at its edge), or gives
    //! it back with the split it had. Collapsing one pane restores the other.
    void setCollapsed(int pane, bool collapsed);
    bool isCollapsed(int pane) const { return m_state.collapsed == pane; }
    int getCollapsedPane() const { return m_state.collapsed; }

    //! The pane a double-click on the bar collapses, and a second one
    //! restores (SplitState::NoPane, the default: a double-click does nothing).
    void setCollapseOnDoubleClick(int pane);
    int getCollapseOnDoubleClick() const { return m_collapseOnDoubleClick; }

    //! What an arrow key on the focused bar moves it, in units, and with
    //! Shift held.
    static constexpr int KeyStep=10;
    static constexpr int CoarseKeyStep=100;

    //! Moves the bar \p delta units along the split, as an arrow key does
    //! (away from a collapsed pane's edge too, which gives it back), firing
    //! onSplitChanged if the split changed. Nothing during a drag.
    void keyMove(int delta);

    //! Whether the user is dragging the bar.
    bool isDragging() const { return m_dragging; }

    //! Ends a drag with the split it had at the press, firing nothing. False
    //! when there is no drag.
    bool cancelDrag();

    //! Fired when the user changed the split: once on the release of a drag
    //! that moved the bar (not on its frames), on an arrow key that moved it
    //! and on a double-click's collapse or restore. None of the setters fires
    //! it.
    event::Caller onSplitChanged;

    //! The split's whole state, as layout() reads it.
    const SplitState &getState() const { return m_state; }

    //! The bar's position along the split for the container's current size.
    int getSplitPosition() const;

    //! The container's extent along the split: its width when Horizontal, its
    //! height when Vertical.
    int splitExtent() const;

    //! Places the panes and the bar from the state and this control's size.
    void layout(skin::Base *skin) override;

protected:
    friend class internal::SplitContainerBar;

    void onChildRemoved(controls::Base *child) override;

    //! The state changed: lays the container out again.
    void stateChanged();
    //! Each pane hidden while it is the collapsed one.
    void syncPaneVisibility();

    //! Takes \p next as the state if it puts the bar somewhere else (giving
    //! a collapsed pane back), laying the container out again; false, the
    //! state left as it was, otherwise.
    bool moveBar(SplitState next);

    //! The bar's press: a drag starts at \p hold, the press's distance along
    //! the split from the bar's leading edge.
    void beginDrag(int hold);
    //! A move of the drag to \p local (this control's coordinates).
    void dragTo(const Point &local);
    //! The release: fires onSplitChanged if the split changed.
    void endDrag();
    void barDoubleClicked();

    Orientation m_orientation=Orientation::Horizontal;
    SplitState m_state;
    internal::SplitContainerBar *m_bar=nullptr;
    controls::Base *m_panes[2]={nullptr, nullptr};
    //! Whether pane i is the container the constructor made, deleted when
    //! setPane() replaces it.
    bool m_ownPane[2]={true, true};
    int m_collapseOnDoubleClick=SplitState::NoPane;

    bool m_dragging=false;
    //! The press's distance from the bar's leading edge along the split.
    int m_dragHold=0;
    //! The state at the press, given back by cancelDrag().
    SplitState m_dragStart;
};

}//namespace controls
}//namespace gweni

#endif//_gweni_controls_splitcontainer_h_

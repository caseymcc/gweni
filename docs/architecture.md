# gweni architecture

## Goal

gweni is a retained-mode GUI whose **UI logic is fully decoupled from the rendering
API**. Layout, padding, docking, hover/highlight/focus state, hit-testing and the
control tree all live in the API-agnostic core (`gweni::controls`, `gweni::skin`,
`gweni::event`). Drawing is delegated to a pluggable renderer that implements one
abstract interface, so the same UI runs on OpenGL today and Vulkan (or any other
backend) later with no changes to control or skin code.

The design target is that the per-frame cost scales with **what changed**, not with
the size of the UI: a static UI that isn't being interacted with should cost almost
nothing to present.

## The two-phase frame

Once the canvas and a skin/renderer are initialized, the host app loop calls two
methods per frame (see `examples/openglcore/openglcore.cpp`):

```cpp
canvas->updateCanvas();   // 1. logic: layout + state tracking (no draw calls)
canvas->renderCanvas();   // 2. render: issue only the draw-state changes needed
```

### 1. `updateCanvas()` — logic / layout

`Canvas::updateCanvas()` runs `Canvas::doThink()`, then, if the tree order changed,
`renumberZRecursive()` over the tree (`source/controls/canvas.cpp`,
`source/controls/base.cpp`). This phase:

- processes input-driven state (hover/focus/press), animations and delayed deletes,
- runs layout/docking so every control has up-to-date bounds,
- assigns each control a draw order (`m_zIndex`),
- records *what changed* on each control as a **state-change bitmask**
  (`StateChange_Created | _Visibility | _Geometry | _Background | _Text`, in
  `include/gweni/controls/base.h`). A control with `StateChange_Nothing` needs no
  render work.

No rendering-API calls happen here.

Like the render walk, it enters only what changed. There is no per-control `think()`:
`Canvas::doThink()` runs the delayed deletes, `anim::think(this)` (the animations), the
layout passes and `input::onCanvasThink`. A keyboard focus that is hidden or takes no keyboard
input is unfocused (`input::dropLostKeyboardFocus`, through `Base::unfocus()`) before the
passes, so what its `onLostKeyboardFocus()` changes (a `DragNumber` ending its edit) is laid
out in them, and again after them, for a holder the layout hid, laying out once more if that
dirtied layout. A frame nothing invalidated runs no pass, and a
pass enters only the dirty paths: the controls invalidated or given new bounds, and the
way down to them. Every walk over children goes through `Base::doCalculateSize`/
`doArrange`, which skip a clean control, keeping its preferred size and bounds. A parent
of 16 children or more keeps the ones that changed since it last laid them out, and while
they are few and none is docked, it measures, places and enters those alone: the rest
cannot have moved (`docs/layout.md` → "Which children a pass enters", issue #430). A pure
move does not dirty the moved control's subtree (`docs/layout.md` → "Which controls a
pass enters", which also says what a `calculateSize()` may read for its cached result to
stay valid; issue #321).
`LayoutStats::visited` (`layout_visited=` in `ControlTest --stats` and `gweni_bench`)
counts the controls the frame's passes entered, one per `calculateSize()` and one per
`arrange()` in each axis, so four per dirty control and 0 on a settled frame;
`LayoutStats::childrenScanned` (`layout_children_scanned=`) the children the generic
layout loops (`Base::sizeOfChildren`, `arrangeHorizontal`/`arrangeVertical`, `arrange`,
`doArrange`'s dirty-child check, `LayoutItem`'s, a wrapped `Text`'s lines) went over,
entered or not;
`LayoutStats::measureCalls` (`measure_calls=`) counts the renderer `measureText()` and
`lineHeight()` calls the controls made, every one through `Base::measureText()` or
`Base::measureLineHeight()` (`tests/unit/layoutVisited.cpp`, `tests/unit/layoutWalk.cpp`).
An unwrapped `Text` with a string measures it once and keeps the size, its height
being that line box; only an empty one asks for `lineHeight(font)`, also kept
(`tests/unit/textLineHeight.cpp`). A `Text` measures again only when its string, its
font (pointer or value), its renderer or the renderer's `textLayoutSerial()` changed,
not for another `calculateSize()` and not for a new scale, `measureText()` being in
canvas units, so a resize or `Canvas::setScale` relayout measures nothing
(`docs/layout.md` → "Text", `tests/unit/textMeasure.cpp`). A wrapped `Text` wraps an edit again by the
paragraph, from the bytes `setText` found changed, and syncs only the line children of
the lines that changed, so typing into a long `TextBoxMultiline` measures and allocates
for its paragraph, not the document (`docs/layout.md` → "Text"; a string with no `'\n'`
is one paragraph). Those measures are made where the edit is, mostly in the input
phase (`TextBox::insertText` asks for the caret's place), so `gweni_bench` splits
`measure_calls` by phase (`measure_calls_input`, `_update`, `_render`), and
`ControlTest --stats`'s `measure_calls=` counts everything since the last frame line;
`LayoutStats::measureCalls` holds the update phase's and a render-phase layout's.
An invalidation (`Base::invalidate()`) marks the control and its logical parents up to
the canvas; a new scale invalidates a whole subtree in one walk that enters each
control once, with no walk up from each, and takes the way out of the subtree once
(`docs/layout.md` → "Which children a pass enters", **Invalidating a whole subtree**;
issue #519). A new size invalidates only the children the control holds (its inner
panel's included), and below them each control whose bounds its arrange changes
invalidates its own children in turn, so the canvas's resize invalidates the canvas's
children alone; inside a layout pass neither that nor the resized control walks up to
the canvas, since every ancestor is being arranged (**A new size invalidates the
children**, **No way up in a pass**; issue #578). `controls::invalidateCalls()` counts the calls (`invalidations=` in
`ControlTest --stats`, `invalidations` and its `_input`/`_update`/`_render` shares in
`gweni_bench`), none from a `Base::setExcludedFromStats()` subtree or a control with no
parent that is not a canvas (one being made).
`GWENI_LAYOUT_VERIFY=1` (ControlTest `--verify-layout`)
checks every frame's layout against a pass that enters every control.
The animation registry (`source/anim.cpp`) holds only
animations with work to do: a `TextBox`'s caret blink from the focus arriving until it
leaves, a `ProgressBar`'s while it cycles or is indeterminate at a non-zero speed, and a
timed animation (`anim_widthIn`, `anim::pos::X`, `anim::tools::Remove`, ...) until it
finishes. `anim::think(canvas)` runs, in the order they were added, those whose control
is on that canvas (`getCanvas()`, looked up when it runs, so a control moved to another
canvas animates there and one on no canvas, or on a hidden canvas, does not run), so
with several canvases each animation runs once a frame, in its own canvas's update
phase before that canvas's layout. An animation may add or cancel animations, or delete
controls, from inside its `think()`: removal waits until the loop ends.
`anim::cancel(control, animation)` removes one animation and leaves the control's
others. `UpdateStats::animsRun` (`anims_run=` in `ControlTest --stats` and
`gweni_bench`) counts the animations a canvas's update ran: 0 on a settled frame with no
focused TextBox and no moving bar (Demo's 1 is LogViewDemo's stream, which stays
registered on its hidden page and waits there; a hidden moving bar has none).
`tests/unit/animations.cpp` pins it. The z indices are numbered depth-first, each control taking its
skin Control's `depthLayers()`, and that numbering only changes with the tree order, so
the canvas renumbers only on a frame after the tree order changed
(`Canvas::zOrderDirty()`). `Base` reports each order change itself, for the control it
happens to: `addChild`/`addChildOfLayout`/`removeChild` (so a reparent through
`setParent` and a delete, delayed or not, too), `bringToFront`,
`sendToBack`, `bringNextToControl`, and a skin Control assigned or released (`setSkin`,
whose new Control may report other `depthLayers()`). A control off any canvas reports
nothing; attaching it is an `addChild` on the canvas's tree. A renumber enters only the
part of the tree the change can relabel and relabels only what it put out of order, and
marks `StateChange_Geometry` on exactly the controls whose z index changed (see "Gapped
z labels" and "Which controls a renumber enters" below).
`Canvas::renumberZOrder()` runs it at the end of `updateCanvas()` and again in
`renderCanvas()` right after `renderPhaseLayout()`, so a control that pass created (a
wrapped `Text`'s lines) is numbered before the walk draws it; it is not left at the
constructor's z 0, which is the depth-clear value and draws nothing. When the order did
not change both calls return at once.
`UpdateStats::zVisited` (`Canvas::getUpdateStats()`, `ControlTest --stats` prints it as
`z_visited=`) counts the controls it entered: Demo's first frame 2668, a settled one 0,
`gweni_bench --scene add-remove` 3 a frame at any N (the canvas, the new Label and its
text).
`UpdateStats::zChanged` (`z_changed=` in `gweni_bench`) counts those whose z or overlay
z it changed: the controls added or moved and the few after them up to a free gap.
`tests/unit/updateWalk.cpp`, `tests/unit/renderPhaseZ.cpp` and `tests/unit/zWalk.cpp`
pin them.

**Gapped z labels.** The numbering keeps tree order as draw order, but it hands z out
with gaps, so an order change rewrites the slots of what it moved and not of every
control after it (`Base::renumberZRecursive`, `Canvas::renumberZOrder()`). A cursor walks
the tree depth-first; each range (a control's `depthLayers()`, then its subtree, then
its `overlayLayers()`) keeps its z if that is still at or past the cursor, and otherwise
takes the cursor, which then moves past the range. So:
- the canvas's first numbering, and a compaction, give every range the cursor and leave
  `Canvas::ZGap` (7) free after it: stride 8 for a one-layer control (less for a tree
  too large for that, below);
- a control added between two numbered ones takes the next free z, packed; the ones
  after it keep theirs as soon as the cascade reaches a gap, so adding k controls in the
  middle changes about k z indices however large the tree (`tests/unit/zRelabel.cpp`);
- a removal leaves a gap and changes none;
- a moved subtree (`bringToFront`, `sendToBack`, `bringNextToControl`, a reparent through
  `addChild`, `keepOverlaysLast()` moving the popup or the tooltip box) gives up its
  labels (`Base::zOrderMoved`, a flag on its root) and takes new ones where it now is,
  since keeping them would put it out of order with what it passed;
- past the highest z the last numbering used no kept label can follow, so a range taken
  there leaves a gap at no cost but range: `ZGap` for a control numbered for the first
  time, `Canvas::MovedZGap` (1) for a moved one, which takes new z at the top of the
  range on every move (a Window brought to the front);
- a `depthLayers()` change (a skin swap) is absorbed by the cascade like an insert.

The labels therefore depend on the edits that led to a tree, and two trees that look
the same can draw at other z values in the same order; the determinism test still holds,
since the same edits give the same labels. ControlTest's mirror comparisons rank each
z among the drawn ones for that reason. When a pass runs past the renderer's
`maxZIndex()` (65535 in `OpenGLCore`, `renderer::Base::maxZIndex()`), one full pass
compacts the tree with the largest gap up to `ZGap` that spreads it over at most half
the range, leaving the other half for what is added or moved to the end before the
next compaction, packed when the tree barely fits, and clamped (with ties, one warning
on stderr) when even packed it does not. The first numbering takes that same gap
(`Canvas::spreadZGap`, a count of the tree's ranges before it), so a tree that `ZGap`
would spread over more than half the range gets the smaller gap from its first frame,
and one that `ZGap` would run past the range is not numbered past it and compacted in
the same frame, a second walk of the whole tree (the demo shell built with
`--eager-pages`, over 8000 controls, was one). A compaction costs a whole-tree rewrite once:
`gweni_bench --scene bring-to-front --n 2000` (4120 controls, a 515-control Window
moved to the end per frame) compacts once in about 32 frames.

**Which controls a renumber enters.** A walk that kept every label of a subtree would
leave the cursor at that subtree's end and change nothing in it, so the walk does not
enter such a subtree (`ZNumbering::skipClean` in `Base::renumberZRecursive`). Each
control caches that end, `m_zEnd` (the end of its last range: its overlay range, else
its last child's end, else its own range), set as the walk leaves it. A control whose
child list changed (an add, a removal, a move among its siblings, `keepOverlaysLast()`)
or whose skin Control was assigned or released marks itself and its `m_actualParent`
chain `m_zDirty` (`Base::zOrderChanged`), and a new control starts dirty. The walk then passes a child in O(1),
jumping the cursor to its `m_zEnd`, when the child is clean, not under a moved control
and its z is still at or past the cursor; it enters a dirty one, a moved subtree whole,
and a clean one the cascade from an insert reaches into (its z behind the cursor),
which is relabelled. So an insert enters the path to it, itself and its cascade
(`tests/unit/zWalk.cpp`: no more than depth + 1 + `zChanged`, the same count in a tree
of 61 controls as in one of 2401), and a move the path and the moved subtree. A
removal walks nothing: every label left is still in order, so `Base::zChildRemoved`
only moves the `m_zEnd` of the parent back, and of each ancestor whose last range it
was, and the canvas takes its new highest z from its own end. Three cases still enter
every control: the first numbering and a compaction (full passes), the pass after
`Canvas::invalidateZOrder()` (a skin Control's `depthLayers()` or `overlayLayers()`
changed on its own, in a control the canvas cannot name), and the pass after a
clamped one, whose ties are out of order. The walk still scans every child of each
control it enters, as the render walk does (#407): `add-remove` enters 3 controls
but passes each of the canvas's N children. `tests/unit/zWalk.cpp` runs 300 random
edits on two identical trees, one renumbered with `Canvas::invalidateZOrder()` before
each pass, and checks that every label is the same in both.

#### Hidden and visible

A control's `hidden()` is its own flag, what `setHidden`/`hide`/`show` last set on it,
and `visible()` is whether it is drawn: neither it nor any control on its
`m_actualParent` chain (inner panels included) hidden. Each control caches the second
half (`m_ancestorHidden`), so `visible()` is one test. Hiding or showing a control never
writes its descendants' own flags, so the children a control hid for its own reasons (a
`ComboBox`'s closed list, a `TabControl`'s other pages, a collapsed `TreeNode` or
`CollapsibleCategory`, a `ScrollControl`'s unneeded bar, a `setClosable(false)` close
button, `VirtualList`'s spare rows) stay hidden when a hidden page or window holding them
is shown. `setHidden` marks `StateChange_Visibility` on each control whose `visible()`
changed and stops at a descendant that hid itself, so showing a page with a collapsed
10 000-node tree enters none of the tree; under a hidden ancestor it changes the own
flag and marks nothing. Attaching a child (`addChild`, `addChildOfLayout`, so `setParent`
and `newChild` too) sets its cached flag from the new parent's `visible()`, and detaching
it clears it, so a child moved out of a hidden parent into a shown one is drawn.

Only the shown control is invalidated. The layout pass skips a hidden control's subtree
(`hidden()` children in `calculateSize`/`arrange`), and an `invalidate()` raised inside it
meanwhile stays pending on that control (`m_needsLayout`) and on the canvas, so the pass
of the frame it is shown lays it out. A `setHidden` override (`WindowControl`'s
`bringToFront`, `Menu`'s `onVisibilityChanged`) runs only for that control's own hide or
show; code that must follow an ancestor's, as the context menu, the popup and the tooltip
do, reads its owner's `visible()` in the update phase. `tests/unit/hiddenState.cpp` pins
it.

#### Detaching and deleting

Detaching a control (`setParent(nullptr)`, `removeChild()`, `removeAllChildren()`)
deletes nothing: the caller owns what it detached, and it keeps its id, its skin
Control's primitive and text ids and its slots as they were last written, so a detached
subtree is still drawn there until it is deleted or attached again. What a control
*clears* is deleted instead (#923): `ScrollControl::clear()` (so `TreeControl::clear()`)
`delayedDelete()`s every child of its inner panel, and `CollapsibleCategory::remove(name)`
/ `remove(button)` the entry, so the next update phase gives their ids back and their
slots go. They used to detach, leaving the content alive off the tree, its pixels where
they were (`tests/clearGhost.cpp`, `tests/unit/clearDeletes.cpp`). A subclass whose own
parts are in its inner panel keeps them (`tests/unit/clearKeepsParts.cpp`):
`VirtualList::clear()` is `setItemCount(0)` (the pooled rows kept), `CodeEditor`'s
`setText("")`, `HexView`'s `setSource(0, {})`, `LogView`'s its rows, `MarkdownView`'s
`setMarkdown("")`, a `MarkdownCodeScroll`'s, a `SearchComboBox` list's
(`internal::SearchComboBoxList`, its options list the box's) and a `Chart` legend's
(`internal::ChartLegend`, its rows the chart's) nothing, and `ScrollControl::clear()` skips a
`Reorderable`'s drop indicator and veil; a row-mode `DataTable`'s rows leave its list as
they are deleted (`DataTable::rowDeleted`). `controls::liveControlCount()` is the controls
alive, on a canvas or not, which is how ControlTest's `--check-teardown` and
`--scenario demo-cycle` find a control that outlives its owner.

#### Lazy pages

A `controls::LazyPage` (`controls/lazyPage.h`) is a page whose controls are made when it
is first shown: `setBuilder(fn)` gives it a `std::function<void(LazyPage *)>` that adds
them (`newChild()`s on the page). `TabControl::addPage(text, builder, options)`,
`PageControl::addPage(builder, options)` and `Stepper::addStep(title, subtitle, builder,
options)` make their page one, placed (and hidden unless it is the current page) before
the builder is set; any other container takes one as its page or content, since all a
LazyPage reacts to is its own `visible()`. The old overloads are unchanged:
`addPage(text, nullptr)` still takes `Base *` (a null-pointer conversion is a standard
one, `std::function`'s from `nullptr` user-defined).

- **Build.** The builder runs once in `onVisibleChanged()` as `visible()` turns true, or in
  `setBuilder()` on a page visible already (a first tab, page 0: a control visible from
  construction gets no `onVisibleChanged()`). A page shown from input, a post, a timer or
  an animation builds before that frame's layout and z renumber, so the frame that shows
  it lays it out in its one pass and draws it: there is no blank frame. A page under a
  hidden ancestor builds only once its own `visible()` is true; a builder making a
  TabControl with a lazy first tab builds both in one call. A page on no canvas builds
  on the same rule, as an eager page filled before it is attached. A guard keeps the
  builder and the releaser from running inside each other or themselves; what the page
  is once the builder returns (shown, hidden) is acted on then (a releaser that shows the
  page leaves it shown and empty, as `release()` of a shown page does). The containers
  are not re-entrant from a builder (issue #929): one that selects another tab of a
  TabControl or step of a Stepper leaves that one current, but the outer call goes on
  after it (the strip scrolled to the tab pressed first; `onStepChanged` for the inner
  change before the outer one), and `PageControl::showPage()` called from a builder
  leaves no page shown.
- **Keep** (`Release::Never`, the default): built once, the controls stay, hidden or
  shown, until the page is deleted.
- **Release when hidden** (`Release::WhenHidden`, `setReleaseDelay(seconds)`, 0 by
  default): the hide starts a `Canvas::after()` timer the page owns; when it fires the page
  is checked again, and if it is still not `visible()` (its own hide or an ancestor's)
  the releaser runs, every child is `delayedDelete()`d and the page is unbuilt. Timers
  run after the posts and before `doThink()`'s delayed deletes, so the controls go in that
  update, before its layout, and every id they held is back. Delay 0 releases in the
  update after the hide: a button on the page whose click selects another page finishes
  its handler on a live control. A show before the timer fires cancels it, and a second
  hide starts the delay again (a serial makes a stale timer, one left on a canvas the
  page moved from, do nothing). Shown after a release, the builder runs again. A
  `release()` of a shown page hides each child before its delayed delete, so nothing
  draws it or hits it meanwhile. A release waits for a canvas: a hidden page on none
  keeps its controls. Focus, hover, mouse capture, popups and context menus of the
  released controls go as for any deleted control.
- **Deletion calls nothing.** A page deleted (its tab closed, its container or canvas
  deleted) takes its controls with it and runs neither its builder nor its releaser: the
  timer is owned by the page (`~Base` cancels it), and one firing for a page that or whose
  ancestor waits for its delayed delete does nothing (`closeTab()` hides the closed tab's
  page as it selects the next one, and the update's timers run before its deletes).
- **In a layout pass.** A page shown inside a layout pass would build in the pass and
  dirty it again. No page container shows a page from its layout (the ToolBar, the
  Breadcrumb and `TabControl::handleOverflow` show their own parts that way, not pages),
  and `--verify-layout` would report one that did.
- **z labels.** A page built after the canvas's first numbering is an insert, so its
  controls take packed labels (above, "Gapped z labels"), and an insert inside it later
  cascades through the rest of the page instead of stopping at the next gap. Measured by
  `--scenario lazy-pages` on LazyPagesDemo's Nested page (20 controls; 24 in its eager
  build, whose hidden inner page is built too): a Label inserted at the front of the page
  changes 24 z labels when it was built lazily, 2 when it was built eagerly. An app adding
  a large subtree mid-tree has the same cost today; gaps for an inserted subtree are
  later work in the z numbering.

`tests/unit/lazyPage.cpp` pins the call counts and the id deltas, and `--scenario
lazy-pages` (`controltest_lazy_pages`) holds each page's first frame to the same page in
an eager LazyPagesDemo (`LazyPagesDemo::eager(true)`): its shown controls' listing, its
shown slots by owner and its pixels.

**The demo shell's lazy pages.** Each page of the demo shell (`Demo`,
`examples/demo/demo.{h,cpp}`: the OpenGLCore window, `demo.html`, ControlTest's
`--control Demo`) is a LazyPage that keeps its controls (`Demo::addDemo`, through
`PageControl::addPage(builder)`), so a start-up builds the shell and the page it shows,
and a pick in the demo list builds that page in the pick's frame, once. The page area
(`DemoCenter`) is hidden while the pages are added and shown with the first page shown
(`Demo::showCenter()`: a pick, `showDemo()` for `--demo` or the stored page, else a post
before the first update shows page 0), so a start-up on another page builds that page
alone. A page is built shown, where an eager page was built hidden, so a control its
demo focuses as it is made would keep the focus (the hero's Blend ComboBox, given its
value, focuses itself, and its Properties row drew its editing look); `Demo::buildPage`
gives the focus back to whatever held it before the build, as no eager page kept it.
Measured on the release trees (`OpenGLCore --headless --frames 2`, the hero's start-up
page, medians of 5 native runs and 6 of `OpenGLCore.html` in the release web tree):

| | eager, native | lazy, native | eager, web | lazy, web |
|---|---|---|---|---|
| controls (the public tree) | 6098 | 621 | 6098 | 621 |
| primitive / text ids | 6942 / 3298 | 576 / 298 | 6942 / 3298 | 576 / 298 |
| `newChild<Demo>()` | 709 ms | 0.5 ms | 1002 ms | 5.8 ms |
| first frame: update | 1.2 ms | 1.1 ms | 5.6 ms | 7.6 ms |
| first frame: render less the flush | 28.3 ms | 1.5 ms | 55.5 ms | 3.7 ms |
| first frame: flush | 13.1 ms | 10.7 ms | 4.5 ms | 1.4 ms |

`Demo::setEagerPages(true)` (ControlTest's and OpenGLCore's `--eager-pages`, read when
the shell is built) gives the shell that builds every page up front, which the tests of
every page use: `controltest_missing_resources*`/`openglcore_missing_resources*`, whose
complete case fails on a page that logs, `window_idle_demo`, which fails on a hidden page
that keeps the loop drawing, and `controltest_demo_eager_pages`, the whole tree's
`--stats --require-one-pass --verify-layout`.

#### Hover and mouse capture

`HoveredControl` is the control under the mouse, kept by `input::onMouseMoved`
(`UpdateHoveredControl`, `source/inputHandler.cpp`): a move hit-tests the canvas
(`getControlAt`) and gives the old control `onMouseLeave` and the new one
`onMouseEnter`, each of which fires `onHoverLeave`/`onHoverEnter` and `redraw()`s that
control. **While a control on the canvas holds the mouse (`MouseFocus`, taken by a
press: Button, Dragger and its subclasses, the scroll bar tracks, TextBox selection, the
colour controls), it is the hovered control**: a move hit-tests nothing and sends no
leave or enter, so a drag repaints only what the captured control changes itself (a
slider thumb drag changes the thumb alone each frame) and the controls the cursor crosses
fire no hover events. A capture taken while another control is hovered gives that one a
single leave. When the capture ends, hover is hit-tested once: after a click whose
delivery cleared `MouseFocus` (`onMouseClicked`), and when `onCanvasThink` drops it
because its holder is hidden; the old holder is repainted unhovered in that frame. Since
the holder is hovered wherever the mouse is, `isHovered()` cannot tell a release on a
control from one off it: `Button` tests the release point against its own bounds
(`containsCanvasPoint`), so a press let go off the button is no click.
`tests/unit/mouseCapture.cpp` pins it.

`Base::mousePressCancelled()` resets only a holder's local press state: Button
clears depression, Dragger clears its drag state, and DataTableColumnGrip stops
resizing. It retains `MouseFocus` and emits no synthetic up, click or drag-end
event. SplitContainer's bar also stops its owner's drag, keeping the current split
without firing `onSplitChanged`; its physical release ends retained capture even
after depression has been cleared. When `Base::setDisabled(true)` changes a
control, it checks the captured holder's ancestor chain; if the changed control
contains the holder and the holder's own virtual `isDisabled()` is now true, it
calls this hook immediately.
Thus disabling a SegmentedButtons row cancels its held segment, while disabling
an ordinary panel leaves an otherwise enabled child Button's press intact.
Re-enabling does not revive a cancelled press. The physical release still reaches
the original holder, records the button going up and ends capture; a Button sends
its `onUpCaller` once, but cannot click, toggle or select from that cancelled press.
Disabled controls refuse new presses.

If the holder becomes invisible, `onCanvasThink` calls the same hook before
dropping capture and refreshing hover. Hiding and showing entirely between updates
preserves capture. VirtualList row recycling and Chip becoming non-clickable also
use the hook, then release capture immediately as before. Controls with existing
immediate cancellation paths keep them: for example, disabling a Slider commits
its value edit and releases its thumb's capture immediately. Cancellation is
input/update work, redrawing only controls whose local state changes; rendering
does no press cleanup. `tests/unit/mouseCapture.cpp` and
`tests/unit/segmentedButtons.cpp` cover these lifetimes.

The hit test itself is `Base::getControlAt`: the control's own hidden and bounds
checks, then every child in reverse child order (the last one holding the point wins),
then the control itself. That is one call per child of every control under the point,
and each call is one hit-test visit, counted by the running `input::hitTestVisits()`
(never reset; `gweni_bench` prints it per frame as `hit_tests=`, and `bench_scaling`
holds it flat in the local scenes). A long list would make a move cost one visit per
row, so `layout::Table` (a ListBox's rows) overrides it: while its children are all
docked Top and the shown, non-empty ones lie in child order by y without overlapping
the next, at most one row holds the point, and a binary search over a vector of those
rows finds it, so a move over a ListBox costs the same few dozen visits at 1 000 rows
as at 10 000. Anything else (before the first layout, a row moved over another, a child
not docked Top) walks every child as `Base` does. The vector is rebuilt on the first
hit test after a child is added, removed, moved, resized (`onChildBoundsChanged`),
hidden or shown (`onChildHiddenChanged`, which `Base::setHidden` calls on the parent),
so the answer is the walk's for the bounds as they are, whether the table is laid out
or not. `tests/unit/tableHitTest.cpp` compares the two at every point over a table in
each of those states.

#### The tooltip: a canvas-level overlay

A tooltip is a retained control like any other, decided in this phase. Each canvas owns
at most one `controls::ToolTip` box (`include/gweni/controls/toolTip.h`, a padded
`Label` painting the theme's `Tooltip` surface), created the first time a tooltip is
shown and reused for every control after that. `Base::setToolTipText` only stores the
text, and `setToolTip(control)` keeps that control as a hidden child of its owner, so
neither creates anything. `Canvas::updateToolTip`, run by `doThink()` before the layout
passes, compares the control whose tooltip the hovered control shows (its own, else its
parent's) with the one it has: a new one starts the delay (`Canvas::setToolTipDelay`,
0.5 s of `platform::getTimeInSeconds()`, so the stepped clock in captures), and once
the delay has passed the box is filled in (the text, or the owner's own control moved
into the box), sized from the measured text and placed by `ToolTip::placement`: below
the owner's bounds with the left edges aligned, above them when there is no room below,
pulled inside the canvas's right and left edges. It is anchored to the control and not
to the mouse, so moving the mouse inside the control writes nothing. Moving straight to
another control with a tooltip refills the same box at once. Leaving, a press (until the
mouse is on another control; `Canvas::inputMouseButton` takes the control under the mouse
at the press, so a move and a press in one frame count), the cursor leaving the window
(`input::GLFW3::processCursorEnter` → `Canvas::inputMouseLeave` → `input::onMouseLeft`,
which stops hovering unless a drag holds the mouse focus), and the owner being hidden,
disabled, deleted or losing its tooltip hide it with `setHidden`, so its slots are hidden,
not freed. The box is
placed before layout, so it is laid out in the frame's one pass; it is placed from the
owner's bounds of the frame before, so when the owner moves (a scroll, a re-layout) the
box follows one frame later. On a frame where
nothing about it changes the step walks up from the hovered control to its canvas and
marks no control.

**Its z: the canvas's last child.** The box has to draw above every control, an open
`Menu`, a dialog on the modal stack and a toast included, and be clipped to the canvas alone. It is a child of the
canvas, so its clip region is the canvas's, and it is kept as the canvas's **last**
child: `Canvas::keepOverlaysLast()` moves it back to the end of the child list just
before each z renumber. Every change of the child order (a `Menu` added or opened with
`bringToFront`, a modal pushed, any `addChild`) asks for a renumber anyway, so this costs
nothing on other frames, and the depth-first numbering then gives the box and its text
the highest z values in the tree. A reserved z range above the tree was the other
choice; it would need a ceiling that no tree reaches and a second numbering for the
overlays, while the last-child rule reuses the one numbering there is. The popup (below)
takes the place just before it, and the controls registered with `Canvas::addOverlay` (the
inspector's highlight box) go between the popup's Menus and the box, in the order they were
added. GWEN's drag-and-drop
preview, which re-rendered the dragged control after the walk at the mouse offset, was
deleted rather than moved here: the only drag that set it hid that control first, so it
never drew anything.

**A tool's tooltip is the tool's work.** While the box shows the tooltip of a control in
a `setExcludedFromStats()` subtree (a stats overlay's name cell), the box is flagged
too, from before the show changes it, through its hide, to the next show for a control
that is not, so a tool's tooltip counts in none of the frame's counters and an app's
counts as always; `Canvas::toolTipShownForId()` names the control the box last showed a
tooltip for, for the tool to take the box's slots out ("The stats overlay" → "Only its
names take the mouse").

#### Persistent floating panels

`controls::OverlayPanel` (`controls/overlayPanel.h`) is a canvas child that
stays over the app while popups, floating menus, modals, toasts, tools and the
tooltip stay above it. `Canvas::addFloatingPanel()` registers this band;
`keepFloatingPanelsInPlace()` preserves the order within each band before the
existing modal and popup rules run. It only relabels controls that pass a lower
band. Removing a child unregisters it. This is separate from `addOverlay()`,
whose tools and toast host are above modals; a modal blocks a floating panel's
input just as it blocks the app.

`setAnchor(Corner, offset)` chooses a canvas corner,
`setAnchor(OverlayEdge, offset)` an edge centre, and
`setAnchor(control, PopupPlacement, offset)` follows an app control using
`Popup::placement()`, and `setAnchor(control, Corner|OverlayEdge, offset)`
puts it inside that control's drawn rect at its corner or edge centre (a panel
over an app's viewport, `isAnchoredInside()`). Offsets are signed canvas units and the resulting
position is kept inside the canvas. The panel is `Placement::Owner`: its own
arrange sizes and positions it before arranging its content. Control anchors
are held by id; deletion or removal from its canvas falls back to the last
canvas corner or edge setting. As with popups, the canvas enters anchored
panels in an app layout pass and checks for pure moves before layout, so an
ancestor's dock move or a ZoomPanel pan is followed in that frame. A settled
frame runs no layout or animation and renders no control.

`setPassThrough(true)` lets the background and gaps pass input to the app;
only mouse-enabled children take it. The panel adds no hit-test visit and
does not enter children outside the pointer's bounds. Mouse-disabled structural
parts (including its content) are searched without a visit, so a content gap
stays transparent too. `setOpacity()` sets the panel and its contents' levels
through the existing opacity path, with no layout.

It derives from `CollapsiblePanel`, reusing its header, actions, content,
lazy builder and user-only `onExpandedChanged` event. `setTitle()` names its
header; children made on the panel go into `getContent()`. `setExpanded(false)`
folds it to the header plus its padding, preserving its anchor and expanded
request. A fixed requested height is its expanded height; the reveal hook uses
the room under the header for an animated fold too. Neither the app's expansion
setter nor its opacity setter fires a change event.

`setAutoHide(seconds)` waits that long with no mouse in its bounds, then fades
to zero over `OverlayPanel::FadeSeconds` (0.2 seconds). The canvas tracks this
geometrically, including pass-through gaps, after input and after layout:
moving under a resting pointer restores it too. A modal blocks this hover.
The delay is a single owned `Canvas::after()` timer, cancelled on entry; no
animation runs while waiting. Only an actual fade registers an animation.
Hover fades back to the app's opacity, turning a partial fade around from its
current level. Every fade step uses the existing opacity setter, writes only
changed slots in the panel subtree and lays nothing out. At zero, the panel
still hit-tests, so hovering restores it. Once either end is reached the
animation is cancelled; settled open and faded frames write no slots.

The app's `OverlayPanel::setOpacity(surface, text)` changes its unfaded levels
even during a fade, including calls through `Base*`; the two-level opacity
setter and `clearOpacity()` are virtual so this dispatches normally.
`clearOpacity()` restores inheritance. The fade multiplies
these levels, leaving a descendant's own opacity independent as usual.
Zero, negative or non-finite auto-hide delays disable the feature and restore
the app's levels. Hiding or detaching cancels its timer and fade; showing or
attaching starts a fresh delay. Deleting it cancels the owned timer and animation.

The panel is the canvas's child, not its creator's: a page that makes panels
(OverlayPanelDemo) hides them while it is not `visible()` and deletes them
with itself, by id, leaving them to the canvas when the canvas is going.
`--scenario overlay-panel` holds the placement, pass-through, fade, band and
fold to their costs; `gweni_bench --scene overlay-fade` holds a fade's frames
to the panel's 21 controls over any N.

#### The drawer: an edge panel that pushes or slides over

`controls::Drawer` (`controls/drawer.h`) is a panel on one edge of its parent
(`setEdge(OverlayEdge)`, Left by default), docked to that edge. Closed, it is
its strip, `internal::DrawerStrip` (a Button, `setCollapsedSize()` thick, 24 by
default, 0 hiding it): a band with a chevron at its start pointing the way a
toggle moves the drawer, the title on a Top or Bottom edge and, on a Left or
Right one, an icon strip of `addStripButton()` buttons, which take their own
clicks. A click elsewhere on the strip, or Space or Return on their release
while it is focused, is the user's toggle (`toggleByUser()`, then
`onOpenChanged`); `setOpen()` fires nothing. The strip draws with the
CollapsiblePanel header's surfaces. Open, its content (`getContent()`, an
`internal::DrawerContent` on the Panel surface) shows beside the strip, the
whole drawer `setOpenSize()` thick.

The content sits in `internal::DrawerSheet`. In **Push** mode (the default)
the sheet is the drawer's child, docked to fill what the strip leaves, hidden
while closed, and the drawer's preferred thickness is its open or collapsed
size: a toggle invalidates the drawer, so one pass lays out the drawer and the
content beside it. In **Overlay** mode the drawer stays docked at the strip's
size and the sheet moves to the canvas, in the floating panel band
(`Canvas::addFloatingPanel()`), owner-placed by its own arrange beside the
strip's canvas rect (followed like an anchored OverlayPanel: entered before
each app pass, checked for pure moves), the content's thickness across and the
strip's length along. The content keeps its size inside the sheet, which clips
it, and slides out from under the strip over `Drawer::SlideSeconds` (0.2 s,
eased): each step is `Base::placeChildPos` of the content, a pure move, so the
pass enters the canvas, the sheet and the content alone (12 entries) and the
renderer rewrites the content subtree's slots alone. The slide's animation is
registered only while it moves; it jumps when the drawer is not `visible()`,
has not been laid out yet, `setAnimated(false)` or `GWENI_ANIMATE` is off. The
sheet takes input only inside the content's current rect, passing the rest to
the app with no hit-test visit, and is hidden once a close ends.

Since a floating sheet is not under the drawer, the content is not the
drawer's inner panel: an app makes its controls with
`drawer->getContent()->newChild<T>()`. The drawer keeps the sheet in step:
`setSkin` (a drawer built in its page's constructor floats its sheet before it
has a skin), `setOpacity`/`clearOpacity`, its visibility (hidden or under a
hidden ancestor) and its parent go to the sheet, a sheet whose drawer left
its canvas is taken back, and deleting the drawer `delayedDelete()`s it (left
to the canvas while the canvas is going). `--scenario drawer` holds a Push
toggle to one pass, an Overlay slide to pure moves inside the drawer's ids and
pixels, and the frame and the ids back; `gweni_bench --scene drawer-slide`
holds a slide's frames to the content over any N.

#### The popup: a panel next to an anchor, one per canvas

`controls::Popup` (`include/gweni/controls/popup.h`) is imgui's `BeginPopup`: a panel of
controls (its children, docked or placed like any control's) that the canvas shows over
everything else next to an **anchor** control, a colour picker under its swatch or a list
of tabs under its button. `popup->open(anchor, PopupPlacement::Below|Right)` hands it to
`Canvas::showPopup`, which closes the popup shown before, moves it onto the canvas if it
was made elsewhere, shows it, brings it to the front and fires `onOpen`. The canvas shows
**one popup at a time**, and its context menu (below) is the same slot:
`Canvas::shownPopup()` / `popupAnchor()` are whichever is open, `closePopup()` closes
either, `shownContextMenu()` is the shown popup when it is a context menu. A popup opened
with `PopupPlacement::CanvasTop` has no anchor (`popupAnchor()` null): it is placed at
the canvas's top centre, `Popup::CanvasTopInset` down, a press anywhere outside it closes
it, and the canvas leaves it out of the followers it enters in every pass (the command
palette's, below). A popup's
textured renderer paints one `tokyonight::Menu` surface, a context menu's panel.

**It closes** on `close()` or `setHidden(true)` (both through `closePopup`, which fires
`onClose`), on a press of either button that is not on the popup, on its anchor or on an
`Menu` opened over it, a ComboBox's list in it (`Canvas::overPopup`: a floating `Menu`
after the popup among the canvas's children; a menu bar, a `MenuStrip`, is outside the
popup like any control, and it never closes) (`Canvas::popupPressed`, called by `input::onMouseClicked` before the press is
delivered, which it still is), on Escape (`Canvas::escapePopup`: a Menu open over it, a
ComboBox's list in it, closes first; a keyboard focus inside the popup is offered the key
before, by `input::onKeyEvent`, and nothing closes if it takes it: a DragNumber's edit
cancels, a SearchComboBox's query gives the value back, and the next Escape closes), when the update phase finds its anchor hidden or
disabled (`Canvas::updatePopup`, the step that also forgets a context menu closed as
menus close), when the anchor is deleted (`Canvas::popupControlDeleted` from `~Base`, a
delayed delete included), and when it is deleted itself (no `onClose` then). A press on
the anchor is the anchor's, so a button toggles its popup (`isOpen() ? close() :
open(this)`). Closing a popup closes the Menus open over it. **Ownership: a popup has an
owner.** It is a child of the canvas (opening one made elsewhere moves it there), so
closing only hides it and the canvas deletes it with its other children; it is not a
child of the control that made it, and that control owns it instead, as
`createContextMenu()`'s control owns its menu. `Base::createPopup()` makes a popup on the
control's canvas owned by the control (null with no canvas), and `Popup::setOwner(owner)`
makes any popup a control's (null: no owner's), `getOwner()` says whose. The owner keeps
one pointer, `Base::m_ownedPopups`, the head of a list threaded through the popups'
`m_nextOwned`, so the cost per control is that of `m_contextMenu`; `~Popup` takes a popup
off it. `~Base`, right after `dropContextMenu()`, empties the list
(`Base::dropOwnedPopups`) and goes by each popup's own canvas, not the owner's, so an
owner taken off the canvas (`setParent(nullptr)`) behaves the same: while that canvas is
deleting its children (`Canvas::releasingChildren()`) it does nothing, the canvas
deleting the popup, before or after the owner's window, whichever it came to first;
otherwise it closes the popup if the canvas shows it and `delayedDelete()`s it, delayed
because this can run from an event of one of the popup's own controls (an owner and its
popup in one delete batch, either first, are each deleted once: `PreDeleteCanvas` takes a
deleted control off the list); with no canvas it deletes it outright. So a control that
makes a popup has no cleanup of its own (ColorEdit, TabControl's tab list and `PopupDemo`,
which once `delayedDelete()`d their popups in their destructors: a canvas tearing down
had freed the popup first whenever a `bringToFront` had put the creator's window after it,
#490).

**It places itself, in its own arrange.** A popup is owner-placed
(`Placement::Owner`), so the canvas's arrange neither moves nor sizes it, and its own
`arrange(dim)` does both before its subtree is arranged: the size the canvas would give a
dock-None child (`policyResize`: its content, or its request by its size flags), then
the position `Popup::placement(anchorRect, size, canvas, side)` gives. `Below` puts it
`Popup::Gap` under the anchor with the left edges aligned, above it where it would run
past the bottom, with the right edges aligned where it would run past the right edge;
`Right` puts it beside the anchor with the top edges aligned, on its left, bottom edges
aligned, likewise; then `Menu::keepInside`. Each axis needs only that axis's size, final
when its arrange runs, and the anchor is arranged before it in the same pass (the popup
comes after the anchor's top-level ancestor among the canvas's children), so it is
right in the frame's one pass. **The canvas enters it in every pass the app runs while it
is open** (#574): `Canvas::enterFollowers`, at the top of each iteration of
`layoutUntilClean` (the update phase's passes and the render phase's), invalidates the
open popup and the open anchored menus (below) between passes, so not as a re-dirty. A
pass can move the anchor without entering it or the popup: a Top-docked sibling grown
moves the anchor's top-level panel, a pure move that dirties neither the panel nor
anything under it, and a popup decided on before the pass would sit at its old place for
a frame. Entering it costs each open follower's measure and arrange (the canvas is
already dirty) in each pass of a frame that lays out anyway; a frame with no pass pays
nothing. A pass the
canvas runs for `setExcludedFromStats()` subtrees alone (an Inspector's or a
StatsOverlay's refresh) enters none: those tools are placed after the app and hold no
anchor, so they move none, and entering a follower would make their pass the app's.
The test is the canvas's own `layoutEntryCounted()`, which only an invalidation from
outside every excluded subtree sets. Besides that, `updatePopup` lays it out again before
the pass when the anchor's canvas rect is not the one it was last placed by, for an
anchor that moves with no pass: a ZoomPanel's pan or zoom, which moves it through the
render transform. A zero-size anchor is a point: `Menu::placement(cursor, ...)`
is `Popup::placement` of the cursor with no gap. The position is computed, never asked
for, unlike `Menu::openAt`'s cursor: the canvas's generic arrange puts a dock-None child
at its requested position on every pass, which is why a popup is Owner rather than a
child placed in `layout()`.

**Its z.** `keepOverlaysLast` puts a shown popup after every other canvas child but the
Menus that were after it (a ComboBox list opened from inside it stays above it) and the
ToolTip box, which stays last: so the z renumber numbers the popup above the whole tree
and under a tooltip, and a control added to the canvas after it opened still goes under
it. Opening touches only the popup's subtree and the anchor (`controltest_popup`): a
popup made on the canvas moves nothing else in the child order, and one made inside a
page takes new z values when it is moved out, while the page's later siblings keep
theirs.

A popup holding a `ComboBox` shows it with its list closed: `Base::setHidden` sets the
popup's own flag only, and the list the box keeps as a child until it first opens keeps
its own (see "Hidden and visible").

#### The context menu: a right-click opens a Menu at the cursor

`Base::setContextMenu(menu)` gives a control a `Menu` that a right-button press on it,
or on a descendant with none of its own, opens (`Canvas::contextMenuOwnerFor` walks up
from the hovered control to the nearest one with a menu, and finds nothing for a
disabled or hidden one or for a part of an open menu). It is decided in input, not in a
think: `input::onMouseClicked` first closes the open menus, as for any press not on a
menu, then delivers the press to the control, and only then, for a right press, calls
`Canvas::showContextMenu`, which fires the owner's `onContextMenu` (so the application
can fill in or disable items), re-parents the menu to the canvas if it is elsewhere and
calls `Menu::openAt(cursor)`. A context menu is the canvas's **popup** (above): opening
one closes the popup shown, a Popup or another context menu, so a right-click while one
context menu is open closes it and opens the next, and the canvas keeps one open at a time
(`shownContextMenu()`, `contextMenuOwner()`, and `shownPopup()`/`popupAnchor()`). It closes
as every menu does (a press outside it, an item chosen), on Escape (`input::onKeyEvent`
takes the press before the focused control does, and only while a popup is open), when
the update phase finds its owner hidden or disabled (`Canvas::updatePopup`, one pointer
check in `doThink()`, before the tooltip step), when a Popup opens, and when the owner is
deleted.

`Menu::openAt()` and `Menu::openNextTo()` close the menu's own submenu chain
recursively through `closeAll()` before bringing it to the front, including when
it is already shown. Unrelated menus stay open. An `openNextTo()` anchor with no
canvas leaves the menu and its submenus unchanged.

**Placement waits for the size.** A menu that has been hidden has not been laid out, so
its size is not known when it opens. `openAt` shows it, brings it to the front and
records the cursor; `Menu::layout` places it, in the layout pass of that frame, with the
pure `Menu::placement(cursor, size, canvas)`: at the cursor, on the cursor's left where
it would run past the right edge, above it where it would run past the bottom, then
`Menu::keepInside`. `layout()` runs at the start of the X arrange, with the height of the
pass before, and again in the Y arrange once a new height is set (see
`docs/layout.md`), so the second run puts it right, in the frame's one pass. Every other
menu the canvas places (a ComboBox list, and a position asked for with
`setPos`/`setBounds` after `openAt` or `openNextTo`) is only kept inside the canvas by
`keepInside`, never flipped. `Menu::open(pos)` opens at the mouse through `openAt`, so a popup opened
that way (the Properties colour selector) now flips up near the bottom instead of
running past it.

**A menu made as it opens.** A control whose `Base::providesContextMenu()` is true is
an owner for `contextMenuOwnerFor` (and the right-press walk in `input::onMouseClicked`)
though `getContextMenu()` is null: `showContextMenu` calls `contextMenuOpening()` on the
owner first, where it sets its menu. A `PropertyRow` does so with its split owner's one
shared menu (`Properties::getRowMenu()`, a hidden canvas child made on the first right
press, held by id and `delayedDelete()`d with the Properties), cleared and filled for
that row each time, so a grid of hundreds of rows holds one Menu.

**A MenuItem's menu is placed from its item** (#517). `MenuItem::openMenu` opens a strip
item's menu below the item, 1 unit off it, and a submenu on its item's right, top to top,
through `Menu::openNextTo(anchor, side, gap)`, which records the anchor instead of a
point and makes the menu self-placed on the canvas (`Placement::Owner`, as a Popup is).
`Menu::arrange` places it with `Popup::placement` from the anchor's canvas rect, flipped
(above the item, on its left) and kept inside the canvas: in X in the X arrange and in both
axes in the Y arrange, since a ScrollControl, a `MenuStrip` or a `Menu` included, arranges
its items in X in its own Y arrange, so the item's x is final only then. The side is
carried down the chain (#573), as in Win32 and GTK: a menu is leftward
(`Menu::isLeftward()`) when its placement in this pass went left of where its side
starts it (`Popup::placement`'s `leftward`: a submenu on its item's left, a context menu
flipped to the cursor's left, a strip menu right-aligned with its item), and a submenu
whose item is in a leftward menu is placed as `PopupPlacement::Left`, on its item's left,
going right only where that would run past the canvas's left edge; it is worked out from
where the parent went in this pass, so a canvas grown wide enough brings the whole chain
back to the right in that pass, and nothing is kept from when the menu opened. A menu opened
before the first layout therefore opens where the item is laid out, and every opening at
the same place. While it is open the canvas follows it (`Canvas::anchoredMenus()`, the
open strip menu and its open submenus, in the order they opened, checked by
`Canvas::updateAnchoredMenus` after the popup step) as it follows a popup: every pass the
app runs enters it (`Canvas::enterFollowers`, above), so it is placed in that same pass,
after the item (it was brought to the front when it opened), wherever the pass moved the
item, a pure move of a top-level panel included; and the update phase invalidates it
when the anchor's canvas rect is not what it was last placed for, a move with no pass (a
ZoomPanel's pan or zoom). A submenu's item is in its parent menu, earlier in the list,
so a chain of submenus follows a moved strip in one frame. A frame with nothing laid
out looks at those few pointers and invalidates nothing. A menu whose anchor is no
longer `visible()` closes, with the submenus under it;
deleting the anchor closes it (`Canvas::menuAnchorDeleted`, from `~Base`); a closed menu,
or one placed some other way, leaves the list in the next update phase and a deleted one
at once (`~Menu`). A menu numbered before its strip (the strip brought to the front after
it opened) is placed from where the item was in that pass and put right on the next
frame, each frame in one pass.

**Its z** is the one every opened menu gets: `bringToFront` makes it the canvas's last
child but one, and the tooltip box stays last (`keepOverlaysLast`), so a tooltip draws
over an open context menu. Opening renumbers z, which marks the controls whose z changed;
the menus a demo creates come after its content, so those are hidden menus, which render
nothing, and the frame writes only the opened menu's subtree.

**Ownership.** A menu passed to `setContextMenu` stays its creator's: deleting the
control only closes it, one menu can be set on several controls, and deleting the menu
clears it from all of them (`Menu::~Menu` walks its `m_contextOwners`). A menu made by
`Base::createContextMenu()` (a hidden `Menu` on the canvas) belongs to the control: it is
deleted with it, or when another menu is set, through `delayedDelete`, since this can
run from one of the menu's own item events; a canvas tearing down deletes it with its
other children, and while it does (`Canvas::m_releasingChildren`) a deleted owner only
hides its open menu, because the submenus `closeAll()` would reach may already be gone.

#### Menu keyboard navigation

A `Menu` takes no keys unless the code opening it asks (#632). `openNextTo(anchor, side,
gap, focus)` and `openAt(cursor, focus)` take a `MenuFocus`: `None` (the default, every
menu as it was, so a `ComboBox`'s list, a context menu and a `MenuStrip`'s menus take no
focus and react to no key, and a list whose keys belong to a text field keeps them
there), `FirstItem` (the keyboard focus and the first enabled item highlighted: an open
from a key), or `Menu` (the focus and nothing highlighted until a key or the mouse moves
it: an open from a click, WinUI's pointer open). `Menu::startKeyboardNavigation()` does
the same for a menu already shown. While it navigates the menu turns its own keyboard
input on (`input::dropLostKeyboardFocus` drops a focus that takes none) and restores it
when it ends.

The keys are WinUI's and Win32's: Up and Down move the highlight over the shown, enabled
`MenuItem`s (`Menu::navigableItems()`: dividers, disabled and hidden items are skipped),
wrapping, from none to the first or the last; Home and End go to the first and the last;
Return and Space choose the highlighted item as a click does (`doAction()`: a checkable
item toggles, the canvas closes every menu, then `onMenuItemSelected` fires), or, for an
item with a submenu, open it as Right does, and do nothing for an item disabled or hidden
since it was highlighted; Right opens the highlighted item's submenu
navigating in turn (`MenuFocus::FirstItem`), the item staying highlighted in its parent
(its submenu is open); Left closes a submenu back to its item, and does nothing in the
first menu; Escape closes one level; Tab is taken, so the focus stays in the menu. A
key's release goes where its press went, so the Space that opened a menu from a button
does not choose in it. A move closes a submenu the mouse had opened on the item it
leaves. A submenu the mouse (or a click on its item) opens under a navigating menu
navigates too, with nothing highlighted (`MenuItem::openMenu` passes `MenuFocus::Menu`),
so it takes the focus from its parent menu: a press on one of its items keeps the focus
in the chain that gives it back, and after a press let go off its item its keys still
work, Escape closing one level at a time.

**One highlight.** The keyboard highlight is the hover's look (`MenuHover`, no new
surface). `MenuItem::isHighlighted()` is what the textured `MenuItem` renderer reads:
pressed, its submenu open, or hovered, except that while its menu navigates by keyboard
it is the menu's highlighted item (`Menu::getHighlightedItem()`, held as a control id, so
a deleted item is none) instead of the hovered one, and `MenuItem::updateColors` gives
that item the hover's text colour. The mouse moving onto an enabled item highlights it
(`Menu::onHoverItem`), so mouse and keys move one highlight; a disabled item takes none.
`setHighlightedItem` redraws the item it leaves and the one it reaches and nothing else,
so a highlight move writes the two items' slots. Started and ended, the item under a
resting mouse is redrawn, its look moving between the hover and the highlight.

**The focus goes back.** At the start the menu keeps the control that had the keyboard
focus (by id). When the menu is hidden, however it closes (Escape, a pick, a press
elsewhere, `Canvas::closeMenus`, its anchor hidden), navigation ends and, if the menu
still holds the focus, it goes back to that control. A submenu took it from its parent
menu, and both may close in one `closeMenus()` in either order, so a hidden menu passes
it on to the control it took it from, and a pick in a submenu gives the focus back to
the button that opened the first menu. A chosen item closes the menus before its
`onMenuItemSelected` runs, so the focus is back on the opener by then, and a dialog the
handler opens records the opener as the control to give it back to, not a menu hidden
by the time the dialog closes. So does any modal pushed while a navigating menu holds
the focus (a canvas accelerator's dialog, a timer's, a post's): `Canvas::pushModal`
closes the popup and the menus before it reads the focus, so what it records is the
control the menu gave it back to. A control that is gone, hidden, taking no keyboard
input (a DropDownButton being disabled) or refused by a modal gets nothing and the
focus is dropped. Not yet: a highlight moved past the
viewport of a menu that scrolls does not scroll it into view.

#### The split and drop-down buttons

`controls::DropDownButton` is a `Button` whose press opens `getMenu()`, a `Menu` it makes
on the canvas on first use (hidden; held by id, so one the app deletes is none) and the
app fills: `Menu::openNextTo(menuAnchor(), Below, 1, focus)`, so the canvas places it
below the button, flips it above and keeps it inside the canvas, and follows the button
while it is open as every anchored menu does. A click opens it with `MenuFocus::Menu`,
Space, Return, Alt+Down and F4 (`keys::F4`, `Base::onKeyF4`, from `GLFW_KEY_F4`) with
`MenuFocus::FirstItem`; either way the menu gives the focus back to the button. A press
on the button while its menu is open closes it: the button is a menu component
(`isMenuComponent()`, as a `MenuStrip` item is), so `input::onMouseClicked` does not
close every menu before the press, and its own press decides (`openMenu` closes the
other open menus first). While the menu is open the button is pressed (`isDepressed()`),
redrawn from the menu's `onVisibilityChanged`. Disabling it closes the menu and, as
`Switch::setDisabled` does, turns its keyboard input and Tab stop off and drops the
focus, so a click on a disabled one focuses nothing and the menu's hand-back skips it
(enabling it gives them back; the arrow part of a SplitButton never takes either). A press on
the open button let go off it presses nothing, so the menu stays open with the focus
on the button; there Escape, Space, Return, Alt+Down and F4 close it. Its textured
renderer draws
`buttonSurface()` (the Button surface of a state, shared with every Button's renderer)
and the down chevron (icon kind 1, direction 0) at z+1, `ChevronSize` square
`ChevronInset` from its right edge, in the right text padding's `ChevronRoom`.

`controls::SplitButton` is two parts in one row, owner-placed in its arrange:
`internal::SplitButtonMain`, a `Button` as wide as its content, and
`internal::SplitButtonArrow`, a `DropDownButton` `ArrowWidth` wide, `Divider` unit apart.
Neither part takes the keyboard focus: a press finds the `SplitButton` as the nearest
ancestor taking keyboard input, so the control is one Tab stop, Space and Return press
the main part, and Alt+Down and F4 open the menu. The main part fires `onPress` (and
`onToggle` with `setIsToggle(true)`, WinUI's ToggleSplitButton), the arrow part opens and
closes the menu, and neither fires the other's. The arrow's menu opens below the whole
control, left-aligned with it (`SplitButtonArrow::menuAnchor()`). `setMainItem(item)`
makes a menu item the main action (the "last used" pattern): the main part shows its
text and a press fires its `onMenuItemSelected` after `onPress`. `setDisabled` disables
both parts, closes the menu and takes the control's keyboard input, Tab stop and focus
away; with the menu open and the focus on the control (a press on the open arrow let go
off it), Escape, Alt+Down and F4 close it, and Space and Return close it before pressing
the main part, as a click on the main part does.

Each part has its own renderer and slots, so a hover or press of one writes its slots
alone: the main part draws its `buttonSurface()` square on its right with no border there
(`SquareTopRight|SquareBottomRight|NoBorderRight`), the arrow part mirrored with its
chevron at z+1, and the `SplitButton` itself draws the `Divider`-unit column between them
in the `SplitButtonDivider` surface (the Button border colour), so the two read as one
outline. Both parts take the control's focus as their own (`buttonSurface(part,
focused)`), the focus change redrawing them. While the control is focused the divider is
`ButtonFocus`'s border colour and while it is disabled the disabled main part's, the
colour both parts' borders are then, so the outline has no notch at its top and bottom
rows; `Base::focus()`, `unfocus()` and `setDisabled()` redraw the control, and so the
divider. SplitButtonDemo shows both kinds, and
`--scenario split-button` holds them to their slots.

#### The breadcrumb

`controls::Breadcrumb` (`controls/breadcrumb.h`) is a path of items, the last one the
current location (WinUI's BreadcrumbBar, MUI's Breadcrumbs). Each item is an
`internal::BreadcrumbItem`, a `Button` that draws as a flat link, and each item but the
first has an `internal::BreadcrumbSeparator` before it: a `Label` that is either a right
chevron (icon kind 1, direction 3) or `setSeparatorText`'s text. Both are owner-placed in
the Breadcrumb's arrange. `setItems`, `push(text, name)` and `popTo(index)` keep every
item they do not add or remove, with its controls and slots: `setItems` sets new text
only on the shared items whose label changed, and a removed item and its separator are
hidden and then `delayedDelete()`d, so an `onItemClicked` handler may `popTo` its own
item. The app's id or name for an item is `getItemData` (`setItemData`), as
SearchComboBox's options have one; it draws nothing. The last item is plain text in
`BreadcrumbCurrentText` and takes no input unless `setLastItemClickable(true)`. A click,
or Return or Space on a focused item, fires `onItemClicked` with the path index in
`info.integer`. Navigation is the app's: a handler calls `popTo` or `push`.

**Collapsing.** The Breadcrumb's preferred width is always the whole path's. Which items
show is decided in its X arrange, as `TabControl::arrange` → `handleOverflow()` decides
the tab overflow: under a `PlacementScope`, from its final width and the parts'
preferred widths, before the parts are placed. Hiding or showing a part changes no
preferred size. While the path does not fit, the items after the first
`getItemsBeforeCollapse()` (1) collapse into an `internal::BreadcrumbEllipsis`, one more
per step towards the current item, until the rest fits or only
`getItemsAfterCollapse()` (1, at least 1) items are left after it. A collapsed item and
its separator are hidden; the first collapsed item's separator stays, before the
ellipsis. With no items before (0), the ellipsis comes first. If even the least collapse
does not fit, the last item is cut at the right edge: gweni's `Text` has no ellipsis
truncation, so the item is placed narrower and its `Label` clips its text to its bounds
(`isLastItemCut()`). Every part is narrowed at that edge; a separator suppresses its
8×8 chevron when its allocated width or height is below 8, so none draws past
it. That is why the Breadcrumb clips nothing (`shouldClip()` false): a clipping control
whose width changes re-stamps the clip box of every slot under it
(`Base::childRegionChanged`), and a resize would rewrite every part's slots. With no
clip, a width that moves items in or out of the menu lays out in one pass and writes
the slots of the parts it hides, shows or moves and the ellipsis's alone. A clipping
container an app puts around it still costs that re-stamp; BreadcrumbDemo's resizable
box clips nothing for that reason. The collapsed range is `getCollapsedBegin()` to
`getCollapsedEnd()`, and a change of it hit-tests the hover again
(`Canvas::hoverMayHaveMoved`). Removing a tail clamps that range immediately,
keeping the new trailing items outside it and hiding and closing an empty ellipsis.
A menu reopened before the next layout therefore cannot read removed items.

**The ellipsis.** `internal::BreadcrumbEllipsis` is a `DropDownButton` showing "…",
drawn as an item (its own renderer, the item surfaces, no chevron; its menu open is its
pressed look). Its menu lists the collapsed items in path order, and a pick fires
`onItemClicked` with that item's index. It is filled as it opens: `DropDownButton::openMenu`
is virtual, and every open goes through it. It is filled again only when the collapsed
range's start or its labels differ from what it was last filled with
(`getMenuBuildCount()`); the old items are hidden and `delayedDelete()`d. An open menu
is never filled again: one left open across an edit or a resize that keeps the
collapsed set stays as it is, and one whose set changed is closed (`menuStale`, below).

**The keyboard** is WinUI's. The path is one Tab stop (`getTabStop()`): the focused
part, else the first shown clickable item or the ellipsis. Left and Right move between
the shown clickable items and the ellipsis, and Home and End go to the first and the
last of them; the keys bubble up from the focused part. Return and Space activate an
item. On the ellipsis they open its menu with its first item highlighted, as Alt+Down
and F4 do (`MenuFocus::FirstItem`). The menu gives the focus back to the ellipsis when
it closes. The path's own edits keep the keyboard in it: when `popTo`, `setItems` or
`setLastItemClickable` takes the focus from its part (the item activated becomes the
current one, which takes none, or a pick's pop empties the collapse and hides the
focused ellipsis), the focus goes to the last shown focusable part, the nearest one
before the current item, and is dropped only when none is left (`keepFocus`), so Tab
and the arrows go on working after an `onItemClicked` handler navigates. A layout
that hides the focused part hands the focus on too (`passFocusOn`, after the X
arrange's placement): a collapsing item gives it to the ellipsis, and the ellipsis,
hidden once the path fits (a resize, or a pick's pop that left a smaller collapse
the next layout undoes), to the first item it reveals, also when its open menu
holds the focus (the menu, whose anchor is now hidden, is closed by the canvas in
the next update, `Canvas::updateAnchoredMenus`, and finds the focus gone from it,
so it hands back nothing; a close in the pass would re-dirty it). A part the right
edge takes whole (shown, but placed at no width past the cut last item) is not drawn,
so it takes no focus either: Tab, the arrows and End pass over it (so Return cannot
open the menu of an ellipsis that is not there), and a narrowing that clips the
focused part that far, or the ellipsis whose open menu has the focus, hands the focus
on to a part still drawn: a clipped item, which is not in the ellipsis, to the last
drawn focusable part (`keepFocus`), the ellipsis as a hidden one does; a path too
narrow to draw any part drops it. The open menu's focus is the path's for its edits
too (`pathFocused`): a `popTo` or `setItems` while the menu holds it keeps it in the
path as above. The menu lists the collapsed items as they were when it was filled,
so one that no longer does (an edit or a layout changed the collapsed range or a
collapsed label) or whose ellipsis the right edge took whole is stale (`menuStale`)
and is closed, not refilled under the user: at once after an edit (`closeStaleMenu`,
its focus handed back to the ellipsis if it still shows), and in the next update
after a layout (`postMenuCheck`, a `Canvas::post`, since a close in the pass would
re-dirty it and the anchor may still be shown). Disabling the path closes
the menu, releases focus and turns off its items' keyboard and mouse input; enabling
it restores input according to each item's click policy, including items pushed
while disabled.

**The renderer.** An item's and the ellipsis's one slot paints `BreadcrumbItem`
(transparent), `BreadcrumbItemHover` or `BreadcrumbItemDown`; a non-clickable item hides
its slot. While focused it paints `BreadcrumbItemFocus`'s ring, over that surface's own
fill at rest and over the hover's or press's fill otherwise. The ring needs a fill
because style 4's border takes its fill's alpha. A click focuses an item, so it shows
the focus look until the focus moves. The separator's slot is the chevron in
`BreadcrumbSeparator`, hidden when it shows text in that colour. Item text is
`BreadcrumbText`, and hover and press change no text colour, so they write the item's
surface slot alone. Disabled items, including the current one and the ellipsis, use
`BreadcrumbDisabledText`; the separators keep `BreadcrumbSeparator`. All these colours
and surfaces are registered in the theme editor, including ThemeEditorDemo.
BreadcrumbDemo has a deep path in a box a slider resizes, a `/`-separated path, and a
path whose clicks `popTo` the item, with a "Push folder" button; `tests/unit/breadcrumb.cpp`
and `--scenario breadcrumb` hold it to its slots.

#### The toolbar and its overflow

`controls::ToolBar` (`include/gweni/controls/toolBar.h`, Qt's QToolBar, WinUI's
CommandBar) is one row of items, each made through it: `addButton(text, icon)` (a
`ToolButton`, a flat Button laid out as its icon and its text, which the toolbar's
`setDisplay(IconOnly | TextOnly | IconAndText)` picks from, Qt's `toolButtonStyle`; in
IconOnly the text is its tooltip, the tooltip it had before (or one the app sets
meanwhile, `ToolButton::setToolTipText`) put aside and given back after), `addToggle` (one with `setIsToggle`), `addSeparator`
(a vertical `Separator`, horizontal in a vertical bar), `addDropDown` and `addSplitButton` (an
`internal::ToolBarDropDown` and `internal::ToolBarSplitButton`, the #632 controls with
the toolbar's Tab stop rule below) and `addControl(control, overflowText)` (anything, a
search box; a control that is already an item, or the overflow button, is left as it is, so
no control is an item twice). The items are its children in item order, the overflow button
(`internal::ToolBarOverflowButton`, a `DropDownButton` showing the chevron alone) its last
child, and all of them owner-placed: the toolbar sets their bounds and their visibility.
They go left to right `Spacing` apart inside its padding, each its preferred width; a
separator takes `SeparatorSlot` units with its rule in the middle, `SeparatorInset` short
of the content's top and bottom; every item is the content height but an addControl one,
centred at its preferred height.

**What overflows.** Each item has an `OverflowPriority` (`setOverflowPriority`; WinUI's
`IsDynamicOverflowEnabled` and `DynamicOverflowOrder`): `AlwaysShow` never goes, `Normal`
goes when the bar is too narrow, from the end one at a time, `AlwaysOverflow` is always in
the menu (so its button shows at any width). An addControl item with no overflow text has
no menu form and stays as an AlwaysShow one. A separator has no priority: it shows only
between two shown items with no shown separator since the first, so the row never starts
or ends with one nor shows two together. The preferred width (`fullWidth()`) is the
width that shows every item but the AlwaysOverflow ones, with the overflow button they
force, and the height the tallest item's, whatever is shown, so no overflow
changes a preferred size; `minimumWidth()` is the AlwaysShow items' and the button's, never more than `fullWidth()` (a Normal item narrower than the button shows instead of it).
Below that, when even the AlwaysShow items do not fit, the overflow button stays at the
bar's right edge, inside it, so the menu stays in reach of the mouse (the hit test enters
no point outside a control's bounds); the AlwaysShow items are placed at their widths all
the same, those that do not fit running on under the button (the last child, drawn and hit
in front of them) and past the bar's edge, drawn there but out of the mouse's reach.
ToolBarDemo's width slider never takes its toolbar there: its least value is above the
toolbar's `minimumWidth()`, and its handler clamps to it.

**Decided in the X arrange.** Which items show needs only the toolbar's width (final in
its X arrange) and its items' preferred widths, so `ToolBar::arrange` decides it there
before Base's arrange enters the items, as `TabControl::handleOverflow` does: under a
`PlacementScope`, it hides the overflowed items, shows the others and the button, and
places them. `setHidden` inside an arrange does re-dirty layout without the scope (the
pass runs twice, the toolbar named as having re-dirtied it); with it, the visibility is
placement and a width change is one pass that `--verify-layout` finds nothing in. The
toolbar measures its hidden items in its `calculateSize` too (Base measures only the
shown ones), so an item whose text changed while it was in the menu comes back at its new
width. Their y and heights wait for the Y arrange. A change of the overflowed set calls
`Canvas::hoverMayHaveMoved()`, as VirtualList's placement does, so an item hidden from
under a resting mouse is no longer hovered and the overflow button come under it is.

**It does not clip.** `ToolBar::shouldClip()` is false, as a Label's is. A toolbar that
clipped would give every item a clip box of its bounds, so each width change would give
every shown item a new clip box and rewrite its slot; not clipping, a width change writes
the slots of the items it hid or showed, the overflow button's and the bar's own (its
surface) alone. A clipping container narrowed around a toolbar still re-stamps everything
under it: that is the resize's cost, not the toolbar's. ToolBarDemo therefore narrows the
toolbar itself.

**The overflow menu** is the overflow button's Menu, filled by
`ToolBar::prepareOverflowMenu` from `DropDownButton::aboutToOpenMenu`, a protected hook
`openMenu()` calls after closing the other menus and before opening it. It is built from
the overflowed items in order, and built again only when the overflowed set changed since
(`getOverflowSerial()`, raised by the arrange and by an item removed, or when the button's
Menu is another one than it was built in;
`getMenuBuildCount()`): a tool button an entry with its text and icon, a toggle a checkable entry,
an overflowed separator a `MenuDivider` (never first, last or doubled), a drop-down a
submenu of copies of its menu's items (`MenuItem::hasMenu()` tells a submenu without
making one; submenus are copied whole, each copied submenu's entry kept in step with
its original as a leaf's is), a SplitButton a submenu with its main action, then
a divider and its menu's items if it has any, and an addControl item its overflow text, whatever control it is (a Button or a
DropDownButton added that way is a plain entry too, never pressed or copied).
A rebuild sets the menu back to a fresh Menu's width before adding the entries, which
widen it (`Menu::onAddItem` only grows it), so the menu is as wide as its entries, never
the widest set it held before. The entries are
mapped to their items by control ids. Each open brings every entry's text (a drop-down's and a
SplitButton's submenu entry and the main action's included), disabled state,
checkability and check up to date with its item. A tool button or SplitButton main
action changed to a toggle becomes checkable; one no longer toggling loses its check.
A changed label resizes the menu holding its entry from the current contents, growing
or shrinking it without replacing entries, including copied submenus. Only menus whose
entry text changed are resized, before the opening layout pass. So a toggle the app
turned while it was overflowed shows in the next open, and a disabled item's entry is
disabled. A copied entry whose original menu item was hidden or deleted since the build
is disabled (enabled again once its original shows), and a tool button with no text (an
icon button) is its tooltip in the menu. Choosing an entry closes
the menus, flips a checkable entry's check (`MenuItem::onPress`), then fires what pressing
the item fires: a tool button's own `onPress` (a toggle flipping its state, which its
entry's check is set from again), the SplitButton main part's, a drop-down item's
`onPress` (so its `onMenuItemSelected`), and then the toolbar's `onOverflowItemChosen`
with the toolbar item in `info.control`, an addControl item's only event (its control is not pressed, so a Switch
added that way is not toggled). So the app wires
each action once. A menu left open while a layout changes the overflowed set (the bar
narrowed or widened with it open, its button still shown) would list items back in the bar
or miss ones gone into it, so the arrange posts a check (`ToolBar::postMenuCheck`, as the
Breadcrumb's: a close inside the pass would re-dirty it) and the next update closes it, not
refilled, since its rows and highlight would change under the user; a focus it held goes
back to the overflow button (Menu's hand-back), and the next open lists the new set. A
width change that keeps the set leaves it open. A hidden button's menu the canvas closes
itself. Not yet: an entry's text, check and disabled state are brought up to date as the
menu opens, not while it stays open, and changes to a drop-down's menu structure (adding,
removing or reordering items) show only once the overflowed set changes.

**The keyboard.** The tool items (tool buttons, drop-downs, split buttons and the overflow
button) are one Tab stop, `getTabStop()`: the last focused while it is shown and enabled
(each item's `onKeyboardFocus` tells the toolbar), else the first that is; each one's
`isTabable()` is whether it is that stop. Left, Right, Home and End bubble from the
focused item to the toolbar, which moves the focus over the shown, enabled tool items in
order, the overflow button last, stopping at the ends, and passing over separators,
disabled items and addControl items (a search box keeps its own arrows and Tab stop).
Space and Return press a tool button; on the overflow button they open its menu with the
first entry highlighted, Menu's keyboard navigation. A tool button disabled takes no
keyboard input or Tab and gives up the focus at once (as `DropDownButton::setDisabled`
does), and its Space and Return press nothing, so an Undo disabled while focused fires no
`onPress`. A text set on an icon button later shows or hides the icon as the display
says (TextOnly shows the icon only while there is no text).

A width change that hides the focused control hands the focus on, as the Breadcrumb's
layout does: `ToolBar::arrange` notes which item holds the focus (itself or through a
part, a SplitButton's or a search box's) before `handleOverflow()` and, outside the
`PlacementScope`, gives it to what now shows that item: an item gone into the menu to
the overflow button (so the Tab stop is there and Tab comes back in at it; a drop-down or
split button item whose own open menu, or a submenu of it, holds the focus counts as
focused, the canvas closing that menu in the next update, which finds the focus moved on
and leaves it), a hidden
overflow button, or its open menu (or a submenu of it, opened by Right) holding the focus
(closed by the canvas in the next update), to the first tool item the widening gave back, else the first shown one. The
focus moves change no layout, so the frame stays one pass; without this the hidden
control kept the focus until the layout ended, when the input code dropped it, and Tab
came back in at the first item.

**The renderers** draw the bar on the `ToolBar` surface and a tool button in one slot:
`ToolButton` at rest (the bar's fill, its border that colour too, so a button shows only
while it is hovered, pressed or on), `ToolButtonHover`, `ToolButtonDown`, and `ToolButtonOn`
for a toggle that is on (disabled too, as a Button's on look is, so the bar shows the state
the menu's check does; its text dimmed), with `ButtonFocus`'s border while it is focused. The overflow
button draws the same surfaces (Down while its menu is open) and the down chevron at
z+1. Separators, drop-downs and split buttons keep their own renderers.

**A column.** `setOrientation(ToolBar::Orientation::Vertical)` (a tool palette down the
side of a viewport) lays the same items out top to bottom: each its preferred height and
the content width (an addControl item its preferred width, centred), the separators
horizontal rules `SeparatorInset` short of the sides (`setOrientation` turns the ones
already made), the overflow decided along the bar's height, from the bottom, with the
overflow button at the bottom across the bar; its chevron points right and its menu opens
on its right (`DropDownButton::menuPlacement()`, a protected virtual, `Below` by
default). Up and Down move the focus there, and Left and Right are not taken (in a row the
other way round). Everything above holds with the axes swapped (`along()`,
`itemLength`, `fullLength()`/`minimumLength()`, which `fullWidth()`/`minimumWidth()`
are a row's names for), with one more step: the decision is made in the Y arrange, when
the height is final, so the X arrange, which comes first, places every item across the
bar, the hidden ones too, and arranges them (`doArrange`: Base's arrange passes hidden
children over), so an item the Y arrange shows again has its parts laid out at the
bar's width; the Y arrange arranges the still-hidden ones too, so they do not stay
dirty. Without that, an item shown after a width change kept its old Text placement,
which `--verify-layout` reports. A height change is one pass.

**Alignment.** `setAlignment(ToolBarAlignment::Start | Center | End)` (an overload beside
Base's `setAlignment(Alignment)`, which places the bar in its parent; the getter is
`getItemAlignment()`) places the block of shown items in the room left once the overflow
button and its `Spacing` are taken out: at the start (the default), in its middle, or
against the button; the button stays at the end. With no spare room (the items need more
than the bar has) it is Start's. ToolBarDemo shows an editor's toolbar whose width a
slider sets, an icon-only one, a vertical palette in a row of a fixed height (a clipping
container resized around it would give every item a new clip box) and a centred and an
end-aligned bar; `--scenario toolbar` holds a width step and a palette's height step to
their moved items' slots.

#### The modal stack: what a dialog blocks

A canvas keeps a stack of modals (`Canvas::pushModal`, `popModal`, `topModal`,
`modalCount`, `isModal`). A modal is a child of the canvas (`pushModal` moves one made
elsewhere there); while the stack is not empty, the top modal and what is above it are
all the mouse and keyboard reach. What is above it is decided by kind, not by where the
mouse went last (`Canvas::aboveModals`): the shown popup, every floating `Menu` (a
ComboBox's list, a context menu), closed `Popup`s, the overlays (`addOverlay`: the toast
host, the inspector's highlight, a StatsOverlay), the `ToolTip` box and every
`setExcludedFromStats()` subtree (a tool, an Inspector's window).
`Canvas::modalAllows(control)` is that rule for any control; the canvas itself is never
allowed, and a control on another canvas always is.

**Input.** The hit test (`Canvas::getControlAt`, an override of Base's) tests the
canvas's children from the front and stops after the top modal, skipping the app
children it passes on the way (a shown app child left above the modals for one frame).
So the hover (`input::onMouseMoved`), a press, the wheel, a context menu and a tooltip
(`toolTipOwnerFor`, `contextMenuOwnerFor`) never reach a control under a modal; the same
check guards each of them where they are delivered, for the frame between a push and
the next hit test (`pushModal` marks the hover stale, so the end of that update phase
hit-tests it again). A press made before the push is not cut off: the control holding
the mouse (`MouseFocus`) still gets its moves and its release. The keyboard focus cannot
leave the top modal: `Base::focus()` on a control it does not allow does nothing, the
push takes the focus from such a control, and a key with no allowed focus goes to the
top modal itself (`input::onKeyEvent`). Tab walks inside it (`Base::nextTabable` roots at
the top modal, or at the canvas child above it a control is in: a Popup opened from it).
The canvas's accelerators are looked up in the top modal's subtree, not the app's.
Escape goes to `Canvas::escapePopup()` first (after a focus inside the shown popup), as
without a modal; then to the focused
control, whose `onKeyEscape` bubbles up to the modal's if it does not take it (a
DragNumber's edit box cancels its edit, a LogView clears its selection), so an Escape
that nothing inside takes closes the dialog. Closing on Escape before the focused control
saw it would make every in-place edit in a dialog close the dialog.

**Order and z.** The modals are kept, in stack order, right after the last shown child of
the app's (including persistent floating panels; `Canvas::keepModalsInPlace`,
after the floating bands in `keepOverlaysLast`): above the app,
below the popups, the floating menus, the tools, the overlays and the ToolTip box. A
hidden child between them is skipped, so a closed ComboBox list or Popup does not make
the modals move; an app child shown again after the push (`Canvas::onChildHiddenChanged`)
or added to the canvas puts them after it again in the next renumber. A modal is moved
only when it is out of place, so opening one renumbers its own subtree and nothing else.
`WindowControl::touch()` does not bring a modal window to the front: it is above the app
already.

**Leaving.** `popModal` takes a control off the stack wherever it is in it; for the top
one it gives the keyboard focus back to the control that held it at the push (by control
id, so a deleted one is not followed; only if it is visible and allowed, and only if the
focus is free: none, inside the leaving modal, or not allowed any more), and marks the
hover stale. A modal below the top that leaves first hands the one above it its own
focus to give back when that one recorded a focus inside it, or none (`eraseModal`): a
large dialog closed by a timer under its confirm still gives the app its focus back when
the confirm goes. A modal deleted outright leaves the stack in `~Base` and gets its focus
back in the next update phase, after its subtree is gone; a modal pushed before that phase
records that focus as its own to give back (`pushModal` finds none to take). One hidden is popped by the next
update phase (`Canvas::updateModals`), and one taken off the canvas at once
(`Canvas::onChildRemoved`), so deleting it before that phase leaves nothing on the stack.
Neither step runs on a hidden canvas, whose update phase stops early, so a modal (or a
toast) gone while it is hidden is no work (`nextWorkTime()`) until it is shown. A canvas
deleting its children forgets the stack without restoring anything.

`WindowControl::makeModal()`/`destroyModal()` are thin calls onto the stack (the
`internal::Modal` control, which had no textured renderer, is gone with `modal.h`); a
modal window's Escape closes it as its close button does, and hiding it pops it. Its
constructor takes the focus as the window is made, so `makeModal` hands the stack the
control that held it before (`pushModal(control, focusReturn)`), also when the app has
focused a field in the window by then. The interaction
scenario presses WindowDemo's "Modal Window" (`window_modal_*`).

**Two input rules the dialogs needed.** A single-line `TextBox` passes the Return
*press* on to its parents (it returned true before), so a dialog's default button takes
Enter from a field; the release is still the box's (it moves to the next control and fires
`onEnter`). And a key's release goes only to the control its press went to
(`KeyData::PressTarget`): Enter closing a dialog gives the focus back to an app TextBox,
which would otherwise act on a release it never saw go down. A multiline TextBox, a
CodeEditor, a DragNumber and a Selectable keep Return; a Selectable takes only its own
(`KeyboardFocus` is the row), so a field in a row (a DataTableRow cell) does not press the
row on Enter, and the press goes on to a dialog above it.

**The backdrop is opt-in.** By default nothing is drawn between a modal and the app: what
is under it stays as it is, and only its input is blocked. `Canvas::setModalScrim(true)`
draws a scrim: an `internal::ModalScrim` canvas child (`controls/modalScrim.h`),
owner-placed over the whole canvas, one slot in the translucent theme surface
`ModalScrim` (in `tokyonight::surfaceRegistry()`, so a theme file and the ThemeEditor set
it), shown while the stack is not empty and kept by `keepModalsInPlace` just before the
top modal, so the modals below the top one are under it too and it moves as modals are
pushed and popped. It takes no mouse or keyboard input (the stack already blocks the
app), and the app's text shows through it dimmed, since the renderer's sorted pass
draws the runs behind a translucent slot before it ("Translucent slots: the sorted
pass"). Off, it is deleted and nothing of it is left (`tests/unit/modalScrim.cpp`,
`tests/modalBackdrop.cpp`).

#### Dialogs: `dialogs::Dialog` and the standard dialogs

`dialogs::Dialog` (`controls/dialogs/dialog.h`) is a canvas child hidden until `open()`
shows it and pushes it on the modal stack: a title bar (`internal::DialogTitleBar`, a
`Dragger`) with its title and a `WindowCloseButton`, an optional wrapped message
(`setMessage`), a content area (`getContent()`, a `ScrollControl` that scrolls
vertically) and an optional footer row of buttons (`internal::DialogFooter`, hidden until
`addButton`, its buttons left to right in the order added, each taking the keyboard
focus, which the textured skin shows with the `ButtonFocus` surface).

**Placement.** It is owner-placed (`Placement::Owner`): its own arrange sizes and places
it, one axis per arrange, as a Popup does, so a canvas resize or `setScale` centres and
clamps it in the pass that lays the canvas out, with nothing of the app's laid out for it.
Its width and height are each an `Extent`: its content's preferred size (the default),
units (`Extent::units(1200)`) or a fraction of the canvas (`Extent::fraction(0.92f)`),
never more than the canvas. It is centred until the user drags it by its title bar
(`dragTo`, which clamps it inside the canvas and keeps the place across resizes); a drag
frame is a pure move, one pass entering the canvas and the dialog alone.

**Closing.** `close(result)` hides it, pops it (which gives the focus back), calls the
result handler (`setResultHandler`, `std::function<void(Result, const String &)>`) once,
then `onClose`, then `delayedDelete()`s it unless `setDeleteOnClose(false)` or the handler
(or `onClose`) opened it again, as a prompt that sends a bad value back does. The handler is
moved out before it runs, and `close` does nothing while closing or closed, so it fires
exactly once whatever it does; it may open another dialog or delete the control that
opened this one, and one that deletes this dialog outright stops `close` before
`onClose`. Escape, the close button, `close()` and `setHidden(true)` close it with its
cancel result (`setCancelResult`). Deleting it, or its canvas, calls no handler.
`onKeyReturn` presses the focused footer button, else the default button
(`setDefaultButton`); `open()` focuses `setInitialFocus`'s control, else the default
button.

**The message is not in the ScrollControl.** A wrapped text inside a ScrollControl is
measured at the width of the previous pass (the ScrollControl's Y arrange lays its content
out after every calculateSize has run; its comment says so), which left a confirm as tall
as a narrower wrap. `setMessage` is a wrapped Label docked Top under the title bar, the
dialog's own child, measured at this pass's width, in one pass.

**Its look** is four surfaces in `tokyonight::surfaceRegistry()`: `Dialog` (the panel, a
window's with a stronger border), `DialogTitle` and `DialogFooter` (strips inside the
border, their outer corners rounded) and `DialogShadow`. The shadow is
`Dialog::ShadowSize` (4) units below and right of the panel and inside the dialog's
bounds, so the canvas clamps it with the panel. The shipped one is opaque; a theme that
gives it alpha gets a shadow that dims what is under it, the app's text included
(the sorted pass, `tests/modalBackdrop.cpp`). The panel is drawn at `z+1` over
the shadow (`depthLayers()` 2).

**The standard dialogs** (`controls/dialogs/query.h`): `message(canvas, title, text,
onResult)` (OK; its cancel result Ok), `confirm(canvas, title, text, Buttons::YesNo |
OkCancel, onResult)` (No and Yes, or Cancel and OK; the cancel result No or Cancel) and
`prompt(canvas, title, text, initial, onResult)` (a `PromptDialog`: a single-line field
and Cancel and OK; the handler gets the field's text with Ok and "" with Cancel). Each
opens at once and returns the dialog, a handle to `close(result)` or `close()` until its
handler has run. The text wraps at `dialogs::TextWidth` (360) units, the default button
is the rightmost (OK, Yes) and Enter chooses it, a prompt opens with its field focused
and its text selected, and the content is hidden. A dialog opened over another (a confirm
from a large dialog) is modal to it, and closing it hands the input and the focus back.

DialogDemo opens each; LargeDialogDemo opens a 1200 x 0.92 dialog holding a form and a
LogView over a page whose counter a canvas timer ticks while it is open (and only then,
so an idle window draws nothing), with a confirm to stack on it. `--scenario dialog`
holds each open frame to the dialog's ids, each settled frame to nothing, a change behind
the large dialog to that Label's ids and no pixel inside the dialog, and each close to
the frame before the open.

#### Toasts: `Canvas::notify`

`Canvas::notify(kind, text)` and `notify(kind, text, ToastOptions{timeout, title})` show a
`controls::Toast` (`controls/toast.h`) in the canvas's one toast host
(`internal::ToastHost`, made the first time): a stack owner-placed `Toast::Gap` (8) units
in from the canvas's top-right corner (at the left edge of a canvas narrower than that),
`Toast::Width` (320) wide and as high as its toasts. The toasts are docked Bottom in the order they came, so the newest is at the top
and removing one closes its gap towards the corner. The host is a canvas overlay
(`addOverlay`): above every modal, popup and menu, below the ToolTip box, so a tooltip
still draws over a toast. It draws nothing and takes no mouse, so the mouse between and
around the toasts reaches the app; a toast takes the mouse but no keyboard focus, and a
press on one leaves the app's focus where it was (`Canvas::inToastHost`, read by
`input::onMouseClicked`).

A toast is an optional title in its kind's colour (`Colors.Toast`, the theme's
`ToastInfo`, `ToastPositive`, `ToastWarning` and `ToastNegative` text colours; the text is
`ToastText`), a text wrapped at the toast's width, and a close button, on the opaque
`Toast` surface with an accent strip of its kind's surface down its left edge (`z+1`).

**Lifetime.** Each kind has a default timeout (Info and Positive 4 s, Warning 6 s,
Negative 8 s; `setToastTimeout`), a call may give its own, and 0 keeps it until it is
dismissed. The deadlines are on the **toast clock** (`toastClock()`): the canvas clock
less the time the stack was paused. While the canvas's hovered control is in the host
(a toast, its text, its close button) the stack is paused: the update phase records when
the pause began, and when the hover leaves it adds the time paused to the total, so every
toast resumes with the time it had left; that is moving every deadline by the paused
time, without touching each toast. The update phase's toast step (`Canvas::updateToasts`,
after the tooltip step, before layout) compares the clock with the earliest deadline,
once a frame, and dismisses what is due: expiry is no animation (`anims_run=0` while
toasts show), and `nextWorkTime()` returns the first time the comparison holds, so an idle
window wakes for it and not before. More than `setToastLimit()` (5) shown drops the
oldest, hovered or not.

**Removal.** `Toast::dismiss()` (its close button's press, the expiry, the limit) hides
it at once, so the others close the gap in that frame's layout, and `delayedDelete()`s
it, so the next frame gives back every id it took; the canvas marks the hover stale, so
what is under a resting mouse after a removal is hovered. A click on a toast's body does
nothing. The host stays once made; it holds its own control's one id.

ToastDemo has a button per kind, a multi-line toast and a sticky one; `--scenario toast`
holds the stack, the pause (its entry, held and exit frames write nothing), the expiry
(the frame before them back, and the ids) and the sticky toast's close.

### 2. `renderCanvas()` — render

`Canvas::renderCanvas()` brackets the frame with `renderer->begin()` / `end()` and,
after `renderPhaseLayout()` and the z renumber, renders the controls waiting in the
**pending-render queue** (`Canvas::renderPendingControls()` → `Base::drainRenderQueue()`
→ each one's hooks → `Base::render()`). For each control, `Base::render()`:

- returns immediately if `getStateChange() == StateChange_Nothing` (nothing to do),
- on `StateChange_Created`, calls the skin renderer's `generate()` to **allocate
  primitives** for that control,
- calls the skin renderer's `update()` to **re-emit only the changed draw state**,

and the drain clears the control's state-change mask once its hooks have returned.
So an unchanged control issues no renderer calls at all; a changed control only
rewrites its own primitives.

**The queue.** `addStateChange()` (not virtual, so no subclass can set bits without
it) puts the control at the end of one process-global `std::vector<Base *>`, unless it
is queued already: each control keeps its index, `m_renderQueueIndex` (-1 when it is
not queued), so the push is O(1) and a control is in the queue once. `setSkin()`,
which sets `StateChange_Created` itself, queues it the same way. `~Base`, as the last
thing it does, nulls its slot through that index, and a drain compacts the vector,
so the queue never hands out a deleted control. Nothing happens on attach: a control
created or changed off any canvas keeps its entry until it is on one that renders.
One UI thread uses it, as the id banks in `primitiveIds.h` (`controls::queuedRenderCount()`
for tests; another thread hands work over through `Canvas::post`, "Threads, posts and
the idle loop"). A canvas renders the queued controls on its own tree and nothing else, so a
settled frame renders no control and a hover renders the controls it repaints, not
their ancestors. `ChangeStats::visited` counts the controls rendered (`visited=` in
`ControlTest --stats` and gweni_bench): Demo's first frame renders 4150 and a settled
one 0, and one changed row of a 10 000-row ListBox renders that row, with no
sibling scanned. `tests/unit/renderWalk.cpp` pins it.

**The drain** (`Base::drainRenderQueue(skin, zTied, treeSize)`, shared by `Canvas`
and `WindowCanvas`):

1. *Root state.* It reads the render offset and clip region the canvas has just set on
   the renderer, rather than assuming them: (0, 0) and `getBounds()` for a `Canvas`,
   (-x, -y) and `getRenderBounds()` for a `WindowCanvas`. It leaves the renderer at
   that state when it is done, as the recursive walk did, for whatever the canvas
   draws after.
2. *A dense frame walks the tree.* When the queue holds a quarter of the tree or more
   (the first frame, a resize, a scale; `treeSize` is the canvas's estimate,
   `m_zHigh / (1 + m_zGap)`, one control per gapped range of its last numbering), the
   drain walks the tree once in preorder, as the recursive walk did but with no skip,
   rendering the queued controls it meets with the state steps 4 and 5 describe: that
   costs a few instructions per clean control where a sort and a chain per dirty one
   would cost more (`tools/profile.sh resize --n 1000`: 30.29 M render instructions,
   against 30.31 M for the recursive walk, where sorting every entry cost 34.3 M). A
   tree change from a hook stops the walk at once, without stepping on through a list
   the hook may have changed, and what it had not reached goes through steps 3 and 4.
3. *Order.* Otherwise it sorts the entries by `getZIndex()`, ties by queue order: not
   at all if they are in z order already, else a stable radix sort on the bytes z uses
   (`sortRenderOrder`), O(entries). z is the tree's
   preorder (a parent before its children, each child's subtree before the next
   child's) and strictly increasing, because the renumber that has just run
   (`renumberZOrder()`, after `renderPhaseLayout()`) gives every control a range after
   the one before it in preorder, gaps or not, and leaves a clean subtree's labels only
   when they are still in that order ("Which controls a renumber enters"). So `generate()`
   allocates ids, and the skin writes slots, in the same order as a walk of the tree,
   and the pixels are byte for byte the same. When the renumber clamped
   (`Canvas::m_zClamped`: a tree too large for the depth range, whose last ranges tie)
   the drain walks the tree, as in step 2, instead of sorting.
4. *State.* For each entry it follows `m_actualParent` up to the nearest control on its
   **ancestor stack**: the levels of the previous entry's chain, each holding the
   offset and region that control's children render in. The root is always the
   stack's first level. It pops back to that ancestor and pushes the levels below it,
   each as the recursive walk computed them: the control's bounds' origin added to the
   offset, the region narrowed to its bounds if it `shouldClip()`, and a child's region
   narrowed further by its parent's `getChildClipRect()` (a ScrollControl's viewport).
   Since the entries come in preorder, a parent is usually on the stack, and the entry
   rendered last is pushed when the next one is its child (a leaf costs no level): a
   change over many controls costs O(entries), not O(entries × depth). A control's level is found from its `m_renderStackLevel`,
   trusted only if that level still holds it, so the stack is never cleared control by
   control and holds pointers it compares but never dereferences.
5. *Hooks.* `renderUnder()` and `render()` run at the parent's offset and region,
   `renderOver()` and `renderFocus()` with the control's own offset added, in the
   parent's region, as in the recursive walk. They run one after the other, before the
   control's children: the walk ran `renderOver()` and `renderFocus()` after the
   subtree, which no override depends on (each draws only its own control, or nothing).
   A hook runs only for a control that is queued, never for a clean ancestor of one,
   so a look that depends on descendants' state cannot be picked in a hook: a
   `PropertyRow` and its label, whose look (Normal, Hover, Editing) follows the hover
   anywhere in the row and its property's keyboard focus, are redrawn from
   `onDescendantInteraction()`, which `Base` calls on every ancestor of a control whose
   hover or keyboard focus changed, in the update phase (the input handler too, where it
   moves either without an enter, a leave or a `focus()`), and only when the look
   changed. The hover moves on before the old control hears its leave, as the focus
   does in `focus()`, so an ancestor told of the leave already sees where the hover
   went, and the mouse moving between a row's label and its value marks nothing.
6. *Clearing.* After the hooks have returned, the control's state and index are
   cleared, so a change it raised on itself from its own hooks is cleared with it, as
   before.
7. *Carried entries.* An entry whose chain ends somewhere else (detached, or on another
   canvas) stays queued for a later drain, the one of the canvas it is on then. An
   entry queued during the drain (a hook raising a change on another control) is
   rendered after the sorted ones, in the order they came, up to a cap (the number of
   entries the drain began with, at least 256), so hooks that keep queueing each other
   end the frame; the rest waits for the next one. `ChangeStats::renderCarried`
   (`render_carried=`) counts the entries left: 0 in every Demo frame, and constant at
   any N in every gweni_bench scene (`bench_scaling` checks both counters).

The drain allocates nothing once its vectors (the queue, the order and its radix
scratch, the stack and the chain, kept from frame to frame) have grown.

**The render walk only draws.** Adding, removing, reordering or deleting a control
belongs to the update phase or to layout, never to a `render()`, `renderUnder()`,
`renderOver()` or `renderFocus()`. The rule is checked in every build.
`Canvas::renderCanvas()` and `WindowCanvas`'s render hold a `RenderWalkScope` around
the drain only, after `renderPhaseLayout()` (layout may create controls before the
drain: a wrapped `Text` builds its line children there), and the drain holds one of
its own. The drain keeps the control whose hooks are running in a global. While a
scope is open, `Base::addChild()`, `addChildOfLayout()`, `removeChild()` (and so
`setParent()`), `bringToFront()`, `sendToBack()`, `bringNextToControl()` and `~Base`
each print one line on stderr the first time an (operation, type) pair is seen:

```
gweni: <Type>#<id> <operation> during the render walk (rendering <Type>#<id>)
```

They also record it in `controls::renderWalkMutations()` (`resetRenderWalkMutations()`
forgets the record, for tests). `~Base` sees the type as `Base`, because the derived
destructors have run. Outside a scope the check is one branch. ControlTest exits
non-zero when the record is not empty, as it does for `typesWithoutSkinRenderer()`,
so `controltest_teardown` and `controltest_one_pass_each` fail on an offence in any
demo.

**The guard reports a tree change; the queue survives it.** Outside the dense walk
(which stops at the change, step 2) the drain follows no list a hook could change
under it: it holds queue slots, which a deleted control nulls,
and checks its entry's slot after each hook, so a hook that deletes the control being
rendered (with its parent, say) ends that control's turn without another call on it.
Every reported change also bumps a counter the drain reads before each entry: if it
moved, the stack is rebuilt from the root, since it may name a control that moved or
was deleted. A control detached by a hook is carried, and rendered once it is on a
canvas again. What that frame draws for the controls the hook moved is still not
defined (they may render at their old place, or not until the next frame), which is
why it is reported; but nothing is touched after it is freed, and the drain ends
(`tests/unit/renderWalk.cpp` deletes and detaches queued controls from a `render()`;
the ASAN tree checks the memory).

## Threads, posts and the idle loop

gweni is one-UI-thread: the controls, the render queue, the id banks and the renderer
are used by the thread that calls `updateCanvas()` and `renderCanvas()`, and by no
other. The one thing in the library another thread may call is a canvas's post queue.
With it, timers and `Canvas::nextWorkTime()`, a window can sleep while its canvas is
settled and wake for a post, a timer, an input or a deadline (#584). This is for an
app left open for days and fed from other threads, such as a dashboard whose HTTP
callbacks arrive on a worker.

**The clock is a double.** `platform::getTimeInSeconds()` is a `double` of seconds
since start, and so is `setTimeSource(std::function<double()>)`. So are the stored
times: a `TimedAnimation`'s start and end, the caret's next blink, the tooltip's start,
the key repeats, the last click, the ProgressBar's last frame, the stats overlay's
refresh, an undo step's time and the CodeEditor's auto-scroll. A `float` of seconds
steps by 7.8 ms after a day and by 0.25 s after a month, and that is not enough for a
caret, a tooltip delay or a timer. Durations (`setToolTipDelay`, the repeat delays)
and per-frame deltas (`Animation::run(float)`) stay `float`, and a time source
returning a `float` still converts. The stepped clocks of the captures, ControlTest,
OpenGLCore and the bench count whole steps and read them as `steps*(1.0/60)`, so a
capture's frame k has the same time in every run and every tree. No sample moved.
`tests/unit/longClock.cpp` runs the caret, the tooltip, a key repeat, a
`TimedAnimation` and a timer 30 days in, on 1/60 s steps.

**Posts.** `Canvas::post(fn)` hands a function to the UI thread from any thread. It
goes to the canvas's `gweni::PostQueue` (`include/gweni/postQueue.h`), a mutex and a
vector. `updateCanvas()` runs the queue first thing, before `doThink()`, so a post runs
after the input the loop has just delivered. `run()` swaps the vector out under the
lock and calls the functions outside it, in the order they were queued:
- FIFO per thread, and across threads the order in which they took the lock;
- a function posted while the posts run waits for the next update, so one that posts
  itself again cannot keep a frame from ending.

`postHandle()` is the queue as a `std::shared_ptr`, for a worker that may outlive the
canvas. `~Canvas` closes the queue first: it destroys what is still queued (on the
UI thread, outside the lock, since a capture's destructor may post) and drops the wake
handler, and after that every `post()` through the handle returns `false` and does
nothing. Without pthreads (the web tree) the mutex compiles to nothing and the same
code builds. `tests/unit/postQueue.cpp` covers it: 8 threads × 10 000 posts each run
once on the updating thread, in each thread's order and in lock order (a sequence
number taken under the lock), a post from a post runs in the next update, and a post
after the canvas is deleted returns false (clean in the ASAN tree; helgrind is clean
on the queue, and TSAN cannot run on the container's kernel).

**The wake handler.** `Canvas::setWakeHandler(fn)` is called when a `post()` finds the
queue empty, from the posting thread and outside the lock, so it must be safe on any
thread. On the UI thread it is also called when a timer is added with an earlier
deadline than any pending one. The core never wakes anything itself: the loop helper
installs `glfwPostEmptyEvent()` (natively) or sets a frame-wanted flag (on the web).

**Timers.** `Canvas::after(seconds, fn, owner)` fires once and `every(seconds, fn,
owner)` repeats. Both return a `TimerHandle`, which `cancel()` takes, and
`timerPending()` and `timerCount()` read them. They run in `updateCanvas()` after the
posts and before `doThink()`, so before the animations, off `getTimeInSeconds()`,
which `setTimeSource()` drives:
- A timer fires on the first update at or past its deadline. Timers due in the same
  update fire by deadline, then in the order they were added. One that a callback
  adds or reschedules waits for the next update.
- A repeating timer's deadlines are `origin + k*period`, so it does not drift. After a
  gap of several periods it fires once and goes on from the next multiple past the
  update's time. A period of 0 or less fires once each update.
- `cancel()` is safe from inside any callback, its own or another timer's. A cancelled
  entry stays in the heap until it comes up (lazy removal), and its function is
  destroyed once nothing is running it.
- With an owner, `~Base` cancels the owner's timers on every live canvas
  (`Base::m_ownsTimers` keeps that walk off controls that own none), as it calls
  `anim::cancel(control)`.

They are a min-heap of (deadline, serial, id) over a map of the pending ones, and not
`anim::Animation`s: the registry runs and counts every animation every frame, while a
waiting timer costs an update one look at the heap's top and adds nothing to
`anims_run` (`tests/unit/timers.cpp`).

**`Canvas::nextWorkTime()`** is when the canvas next needs an update and a render, on
`getTimeInSeconds()`. It returns `Canvas::WorkNow` (-infinity), a time, or
`Canvas::NoWork` (+infinity).

It is WorkNow while any of these holds:
- posts are pending, or `needsRedraw()` is set;
- a control on this canvas's tree is queued for render (`queuedRenderCount(this)`, a
  scan of the process-global queue; a settled queue holds only entries off every
  canvas);
- layout or the z order is dirty, or a delayed delete is queued;
- the hover is stale on a shown canvas with no input capture set, or the renderer's
  `textLayoutSerial()` moved (a text-AA switch). `input::onCanvasThink` takes a stale
  hover only then, so under a capture (the depth view) or on a hidden canvas it waits,
  and is work again once the capture is cleared or the canvas shown;
- a hovered control's tooltip owner is new.

Otherwise it is the earliest of:
- the next timer;
- `anim::nextThinkTime(canvas)`, the earliest `anim::Animation::nextThinkTime()` of the
  canvas's animations. The default is now, today's every-frame behaviour. A
  `TimedAnimation` returns its start until it has started. The caret blink returns
  its next edge (`Base::nextCaretBlinkTime()`, `CaretBlink::nextEdge`). An
  indeterminate or cycling ProgressBar, and a spinning Spinner, keep the default
  while they show and have no animation registered while they are hidden
  (`Base::onVisibleChanged()` cancels it): the demo shell's hidden pages hold several,
  which kept an idle window drawing every frame. LogViewDemo's stream returns never
  from `nextThinkTime()` while it is hidden, and leaves out of its stream the time
  slept on its first run once shown (`window_idle_demo` runs the
  idle check on the whole shell, every page built by `--eager-pages`). The stats
  overlay's refresh and the Inspector's (`tools::RefreshAnimation`) keep the default
  while they are open;
- the tooltip's deadline;
- the next key repeat (`input::nextKeyRepeatTime(canvas)`, from the process-global key
  state).

The tooltip and key deadlines are nudged up with `nextafter` to the first time for
which the update's own comparisons hold, so a frame drawn at the deadline does the
work it waited for. A hidden canvas runs no layout, animation, tooltip or key repeat,
so it waits for its timers alone. `tests/unit/nextWorkTime.cpp` covers each case.

A change that touches pixels but no control has to mark the canvas, or an idle loop
shows it late. The depth view's camera calls `redraw()`, the theme editor's apply
marks the whole tree, and a text-AA switch moves `textLayoutSerial()`. The verify mode
(below) exists to find any others.

**The loop.** `platform::IdleLoop` (`include/gweni/platforms/idleLoop.h`) is the
scheduling with no window system in it, so `tests/unit/idleLoop.cpp` drives it with a
fake clock and a fake wait. Its hooks are `now`, `nextWorkTime`, `poll`, `wait`,
`drawFrame`, `canDraw`, `frameWasIdle` and `verifyFailed`.
- `iterate()` (native) polls, then draws a frame if the work is due (`nextWorkTime() <=
  now()`). Otherwise it blocks in `wait(due - now)`, +infinity when there is no work,
  and draws nothing. An event that changed nothing therefore makes the next
  `iterate()` wait again. `canDraw` false (a Vulkan window iconified, or a failed
  begin) waits for an event instead, in either mode.
- `tick()` (one browser animation frame) polls, and draws only if work is due or
  `wantFrame()` was called; otherwise it returns at once.
- `LoopMode::Continuous` polls and draws on every iteration it can draw.

Over a simulated idle minute the loop draws 0 frames, after a post exactly 1, and with
a focused TextBox 2 a second (its caret edges). A post from another thread ends a
blocked wait and is drawn in the next frame.

`input::GlfwLoop` (`include/gweni/platforms/input/glfwLoop.h`, header-only, beside
`input::GLFW3`; the core never links GLFW) is that loop on a GLFW window:
- Natively, `wait` is `glfwWaitEventsTimeout(seconds)`, or `glfwWaitEvents()` with no
  deadline. The wake handler is `glfwPostEmptyEvent()`, GLFW's one call that is safe
  from any thread. A window refresh callback (its contents lost) calls `redraw()`.
  A frame that is not drawn is not swapped or presented either. That is safe because
  every frame a `SlotRenderer` draws, it draws its whole mirror.
- In the browser, `run()` is `emscripten_set_main_loop_arg` at the browser's rate, each
  callback a `tick()`. The wake handler sets the frame-wanted flag. The main loop is
  never paused (`emscripten_pause_main_loop`): a missed wake there would leave the
  page frozen.

`app::runWindowLoop` and `Device::runWindowLoop(canvas, renderer, options, frame,
afterIteration)` put both apps' windows on it, GL and Vulkan, native and web.
`drawFrame` is the update, clear, render and swap on GL, and `beginWindowFrame`, the
frame and `presentWindowFrame` on Vulkan. A Vulkan frame that was not shown (an
out-of-date acquire) calls `canvas->redraw()`, so the next iteration draws it again.
The windows are idle by default: `--loop idle|continuous` in both apps
(`app::loopOptions`), and on the web too. Captures, `--window-test` and the bench
step their own frames and draw every one.

Measured under Xvfb (debug tree), the process's CPU time (`getrusage` of the child,
every thread) from start to a SIGINT:

| window | wall | idle | `--loop continuous` |
|---|---|---|---|
| ControlTest ButtonDemo, GL | 4 s | 0.43 s | 10.4 s |
| OpenGLCore demo, GL | 6 s | 1.17 s (1.14 s over 14 s) | 68.9 s |
| OpenGLCore demo, Vulkan | 6 s | 1.70 s | 64.3 s |

The idle figures are start-up and the first frames; they do not grow with the time
left open. Settled, `--idle-test` measures 0.2 to 0.5 ms of CPU over 2 s.

**Verify mode.** With `LoopOptions::verify` (`GWENI_IDLE_VERIFY=1`, ControlTest
`--verify-idle`), whenever the loop would skip a frame it draws one anyway. That frame
fails, naming its number on stderr, if the renderer's `frameStats()` show a slot
written or an upload (`GlfwLoop::frameWrites`). ControlTest's `--verify-idle` does the
same around every scripted and scenario frame whose `nextWorkTime()` is past the clock
before its update. It also compares the pixels with the frame before, which catches a
change that writes no slot (the depth view's camera). It found one miss: the
interaction scenario hid a primitive directly, and it now calls `redraw()`.
`controltest_verify_idle_<scenario>` runs it over the interaction, tooltip,
context-menu, depth-view and stats-overlay scenarios.

**The window, measured.** `window_idle` and `window_idle_vulkan`
(`tests/windowIdle.cmake`) run `ControlTest --idle-test` on ButtonDemo under
`xvfb-run -a`:
1. A worker thread waits for the canvas to settle, then lets the window idle 2 s.
2. It posts. The posted function checks that no frame was drawn and nothing was swapped
   or presented meanwhile, and that the process took under 0.1 s of CPU. Then it sets
   a Button's text.
3. The frame the post ran in must write glyph slots (the new text). A canvas timer 1 s
   later checks that no frame was drawn between that one and its own, and that one
   swap or present was made from the post's frame on (on GL a swap is a drawn frame;
   on Vulkan the device counts its presents), and closes the window.

On the web, `pre.js` publishes `gweniRun.ticks` (callbacks) beside `gweniRun.frames`
(frames drawn), and ControlTest exports `gweni_web_post()`, a `post()` of a `redraw()`.
`web_input`'s idle check requires a settled ButtonDemo to draw no frame over 30 ticks,
exactly one for a post, and none after it. The page scripts wait for a page to settle
(`tests/web/frames.mjs`: the frames asked for drawn, or a tick passed with none),
never for "some more frames", which a settled page never draws.

Not done here: an O(1) skip of the animations that are not due, a coalescing
`post(key, fn)` and `emscripten_pause_main_loop`. `WindowCanvas`, which never runs
`Canvas::updateCanvas()`, has no posts or timers.

## The renderer abstraction

A renderer implements `gweni::renderer::Base` (`include/gweni/platforms/baseRender.h`).
The core never makes API calls directly — it only calls this interface. Key methods:

| Concern | Methods |
| --- | --- |
| Frame | `begin()`, `end()`, `setViewRect()` |
| Primitive lifetime | `generatePrimitive(id)`, `releasePrimitive(id)` |
| Geometry | `drawFilledRect(id, rect, z)`, `drawTexturedRect(tex, id, rect, z, uv…)`, `drawRoundedRect(…)`, `drawBilinearRect(…)`, `drawCheckerRect(…)`, `drawIcon(…)` |
| Visibility | `showPrimitive(style, id)`, `hidePrimitive(id)` |
| Text | `generateTextPrimitive(id)`, `renderText(id, font, pos, z, text)`, `showText/hideText`, `measureText()`, `lineHeight(font)` |
| Color / clip | `setDrawColor()`, `startClip()/endClip()`, `setClipRegion()` |

The unit of retained state is the **primitive id**: the core asks the renderer to
allocate ids (one control owns N of them, declared by `skin::Control::requiredPrimitives()`),
then references those ids when emitting/updating/hiding geometry. How a primitive id
maps to actual GPU resources is entirely the renderer's business.

A backend can be **immediate** (just draw in each `drawFilledRect` call; ignore the
retained-update benefit) or **retained** (the primitive id indexes into a persistent
GPU buffer). The same control/skin code drives both.

## The shared core: `SlotRenderer` and its backend hooks

A retained renderer is mostly API-independent, so that part is one class,
`renderer::SlotRenderer` (`include/gweni/platforms/renderers/slotRenderer.h`,
`source/platforms/renderers/SlotRenderer/slotRenderer.cpp`), deriving from
`renderer::Base`, and a backend derives from it and implements a narrow set of
pure-virtual hooks. `OpenGLCore` is the GL backend and `renderer::Vulkan` the Vulkan
one (#368, "renderer::Vulkan (headless)" below); a WebGL one (#338) is meant to be
another. The core holds, with no API call and no GL header of its
own:

- the CPU mirrors: the primitive `Vertex` slots and their clip `Box`es, the glyph
  slots (`ftgl::glyph_vertex_t`) and theirs, and the per-slot byte diff that marks only
  a slot whose bytes changed (`markPrimitiveChanges`, the `DirtySlots` sets,
  `snapshotMirror`);
- the vertex packing of every style: `setVertex`, `writeRoundedQuad`, `drawIcon`,
  `drawLine`'s stroke placement, `drawTexturedRect`'s page, layer and size and
  `cullOutOfRangeQuad`;
- the image pages' layers: which class an image takes, its layer from the page's
  free list, a full page doubled (`allocateImageLayer`, `placeImage`);
- the text runs and their slot allocator (`allocateTextRun`), and each atlas's draw list
  (`buildTextDrawList`, `setTextRunFont`), as `ChunkDraw`s of index ranges;
- font resolution and layout: `resolveFont` (coverage, LCD or SDF by size and
  `TextAA`), `loadFont`/`freeFont`/`ensureFont` with their owners, `layoutSdfText`,
  `measuredPenShifts`, `measureText`, over freetype-gl's CPU-side atlases and their
  dirty row band;
- the loaded images (`SlotTextureData`, their pixels while readable);
- the upload policy: which ranges are sent (coalesced dirty runs, the slots the mirror
  gained), when a buffer or clip-box table regrows (1.5 times, a power of two of rows),
  how a run of clip boxes is cut into row pieces;
- `FrameStats`, every count of it made here from what it asks the hooks to do, so two
  backends count alike by construction.

The hooks (`SlotRenderer`'s protected section, in the order `flush()` calls them) take
sizes, ranges and the core's own data, never an API object:

| Hook | What the backend does |
| --- | --- |
| `beginFrame()` | the frame's state: blending, the depth test `LESS` (from `begin()`) |
| `allocateVertexBuffer(path, bytes)`, `uploadVertexRange(path, offset, bytes, data)` | (re)allocate a path's vertex buffer, copy a byte range of its mirror to it |
| `maxClipBoxRows()`, `allocateClipBoxes(path, rows)`, `uploadClipBoxRows(path, x, y, w, h, boxes)` | the device's row limit; (re)allocate a path's clip-box table, `kClipColumns` boxes a row; copy a block of boxes to it |
| `createAtlasTexture(atlas)`, `uploadAtlasRows(texture, atlas, firstRow, rows)`, `destroyAtlasTexture(texture)` | a font atlas's texture (R8, or RGB8 for depth 3), its dirty rows, its end |
| `createImageTexture(image, rgba)`, `destroyImageTexture(texture)`, `readTextureRgba(...)` | an image's texture with its mip levels, each uploaded from `imageMipChain`, its end, a read back (`pixelColor`, `readFontAtlas`) |
| `beginPrimitiveDraws()`, `drawPrimitiveChunk(draw)`, `endPrimitiveDraws()` | one draw per chunk with a slot that can show, in slot order, of the chunk's `ChunkDraw`: its runs of such slots ("Only the slots that can show are drawn"); begun again for each slot group of the sorted pass, whose `ChunkDraw`s hold their ranges back to front, not in slot order ("Translucent slots: the sorted pass") |
| `beginTextDraws()`, `beginTextAtlas(font)`, `drawTextChunk(draw)`, `endTextDraws()` | per atlas with runs to draw: its texture and `TextMode` (an LCD one blended per channel), then one draw per `ChunkDraw`; begun again for each text group of the sorted pass, interleaved with its slot groups, each group's atlases drawing only the group's runs |
| `submitFrame()` | the end of `flush()`: the frame's commands go to the device |
| `indexChunkSlotsChanged()` | `setIndexChunkSlots()` changed the chunk size |

Both paths' uploads come before the first draw, so a backend may begin the primitive and
the text draws as many times a frame as the sorted pass has groups, in any order, and
must not write a descriptor or binding a draw recorded before still reads
(`renderer::Vulkan` writes its primitive descriptor set once a frame, at its first
`beginPrimitiveDraws`).

`path` is `SlotPath::Primitives` or `SlotPath::Text`. A `TextureHandle` is the
backend's name for a texture (OpenGLCore's GL texture name; 0 is none): an atlas's is
kept in freetype-gl's `texture_atlas_t::id`, an image's in `SlotTextureData::m_handle`.
A `ChunkDraw` is the ranges of one chunk's draw, a primitive chunk's or an atlas's
text in a chunk: an index count and the first index's byte offset, from the chunk's
first slot, per range (the form `glMultiDrawElements` takes; a first index is the
offset over `sizeof(uint16_t)`). `OpenGLCore` draws one as a `glMultiDrawElements`
where the context has it (`useMultiDraw()`) and as a loop of `glDrawElements`
otherwise, `renderer::Vulkan` as one `vkCmdDrawIndexed` per range; either way it is
one of `FrameStats::drawCalls`.
Five public pure-virtual methods serve the tests and the apps on any backend:
`clearTarget(color)` and `readPixels(width, height, pixels)` (top row first),
`textureExists`, `textureChannelSizes` and `deviceError`.

`init()` and `setViewRect()` are the core's too (it forgets what the device holds and
keeps the view); a backend's own call the core's and then make or resize its objects.
A backend's destructor calls `releaseResources()` first, while its device is still
there: it destroys every atlas and image texture through the hooks and frees the CPU
side (`eraseFont`, `deleteTextureData`). The core's `end()` is `flush()`, so a
wrapper such as `gweni_bench`'s `TimedFlush<Renderer>` times the flush of any backend
by overriding `end()`.

The vendored freetype-gl is GL-free (a gweni patch): the core lays coverage text
out with `text_buffer_add_text` into a CPU vector, and `vertex_buffer_t` is that
accumulator alone, with no GL buffer, VAO, upload or render, its `opengl.h` naming
its own types (`ftgl_uint`, `FTGL_FLOAT`, ...) and including no GL header. So
nothing GL is on the core's include path or that of anything including
`slotRenderer.h` (`gweni_gl_free_header_check` compiles it, `depthView.h` and
`vulkan.h` with every GL-family header an `#error`), and OpenGLCore links GL and
GLEW (or GLES and EGL) itself.

The GPU unit tests (`tests/`) take the shared renderer as a `SlotRenderer`
(`test::gpuRenderer()`, `test::newRenderer()`, `test::clearView()`,
`test::readView()`), so they are written once for every backend; `tests/main.cpp` is
the one place that picks it. What checks GL itself (`glslDialects.cpp`,
`textDrawLoop.cpp` and `fontRelease.cpp`'s GL-object case) is the doctest test suite
`gl_only` (`tests/glRenderer.h`), which a run on another backend leaves out
(`-tse=gl_only`); each file's header says why.
`GWENI_RENDERER=vulkan` makes `main.cpp` create a Vulkan device and a
`renderer::Vulkan` instead, with no GL or EGL context, and `unittests_vulkan` is that
run ("renderer::Vulkan" below).

## Translucent slots: the sorted pass

Every primitive slot writes depth (`GL_LESS`, Vulkan's `depthWriteEnable`), and the
glyphs are drawn after every slot. So, before #685, a translucent slot hid the text
behind it instead of dimming it (its depth rejected the glyphs), and a slot behind a
translucent one showed through it only if its id was lower. `flush()` now draws in
two passes when a translucent slot or run can show (`SlotRenderer`, #685, #713):

1. **The opaque pass**: the chunk draws above ("Only the slots that can show are
   drawn"), less the slots the sorted pass draws.
2. **The sorted pass**, after it and before the text, back to front by z, ties by
   slot id, a run sorted after the slots at its z (its glyphs lie between `z` and
   `z+1`): the **translucent slots**; the **opaque slots in front of one** whose
   footprint overlaps its own (or at its z with a higher id, which slot order drew
   after it), so an opaque Button's anti-aliased corners on a translucent panel
   blend over the panel and not over what is behind it, and then, the set closed
   under the same rule, the opaque slots in front of one of those that overlap it
   (else the opaque pass would draw them first and their edges would blend over
   what is behind the slot they are in front of: a NodeGraph node's title-bar
   corners and pin rims, outside the marquee that sorts its frame); and the **text
   runs behind a translucent one** that overlap it, so they show through it, a
   translucent slot or a **translucent run** (a text level below 1, "Control
   opacity"; the run itself stays in the text pass unless something translucent in
   front of it takes it, so it is drawn after the runs it took). Consecutive slots are a *slot
   group*, a draw per chunk they cross in order, its ranges in that order (a
   multi-draw draws its ranges in order; a run of consecutive ids is one range);
   consecutive runs a *text group*, a draw per atlas and chunk of its runs, in glyph-slot
   order, so a translucent run is a group of its own. Then the
   text pass draws every other run, as before.

**Translucent** (`slotTranslucent()`): the alphas the slot's style outputs (a
rounded rect's and a bilinear fill's gradient, whose alpha `roundedRect()` draws over
the border too, the border colour's own alpha unused; a grid's lines; an image's tint;
a checker's composite alpha, 255 but at a control opacity below 1, "Control opacity") neither all 255 nor all 0, or an image (style 2) whose
layer holds an image with a texel neither transparent nor opaque, flagged when it is
loaded (`finishTextureLoad`; a transparent texel is discarded, so it does not count;
a layer loaded again with other texels reclassifies its slots, in the index too, though
their bytes stay). All 255 or all 0 draw in the opaque pass. An icon image with
anti-aliased (partly transparent) edge texels counts, and so does a disabled tint of
0x7f: ShowcaseButtonsDemo, NavigationRailDemo, SegmentedButtonsDemo, SplitButtonDemo,
TabControlDemo and ImageGridDemo build the index for them, their pixels unchanged. A bit
per slot (`m_translucentSlots`, with a list of them) is kept from the dirty slots with
the visibility bits (`updateSlotVisibility`), so it costs O(slots changed), and is
allocated only when the first translucent slot shows. A slot or run the clip cull
leaves out (#570, "What lies wholly outside its clip box is not drawn") is in neither
pass: the translucent bit is set only while the slot can show, which a culled one
cannot, and a culled slot's or run's footprint (below) is empty, so it is in no cell
and no query finds it.

**The overlap index** (`SlotRenderer::OverlapIndex`): a grid of 64-device-px cells
over the view, each listing the slots and runs that can show whose **footprint**
reaches it (a slot's quad's bounds, a run's glyph quads' bounds, each cut to its clip
box and the view) and how many of them are translucent, the slots and the runs counted
apart. It is built the first time a
translucent slot can show, or a run at a text level below 1 is laid out
(`m_translucentRunCount`; so a UI that never has one allocates none of it) and then
kept from the slots whose vertexes or clip box changed and the runs noted changed
(`noteRunChanged`: `renderText`, a show, a hide, a release, a new font; an inline
check that costs nothing while the index is not built), each moved from its old
cells to its new ones; a new view rect (its size or its origin) builds it again. Each cell also counts the
sorted set's slots in it. The **sorted set and its schedule** are built again only
when stale: a translucent slot dirty, a sorted slot moved or given another z, a slot
that changed reaching a cell that holds a translucent or a sorted one, a run that
changed reaching one holding a translucent slot or run, a translucent run changed (moved,
another z, made translucent or opaque), a run in the set laid out in other
glyph slots or another font (one relaid in its slots leaves it), a new chunk size or
switch. The build queries the cells each slot of the set covers, so it costs what the
set overlaps, not the tree; a slot whose footprint is inside that of the slot whose
query added it (a control's parts on a translucent panel) is not queried, since what
is in front of it and overlaps it was found already. A dragged translucent Window
over 10 000 Labels visits the same 269 index items a frame as over 1 000
(`gweni_bench --scene translucent-drag`), the NodeGraph marquee 173, the stats
overlay's refresh about 465. The modal scrim overlaps every cell, so while it is up a
slot moved, shown or hidden anywhere on screen (a caret blink, a label behind the
dialog given a wider text, each frame of a dialog drag) builds the schedule again,
visiting about every item on screen (887 for 640 Labels behind a dialog); a settled
frame builds nothing. The index's grid covers the view rect from its origin
(`setViewRect`, any change of it building the index again), and a run re-emitted
where it was, with its box, cull and drawn glyphs unchanged, is not looked at again. A sorted text group's runs are drawn by font in the order
the fonts were loaded (`FontData::serial`), the same in every build. The chunks whose slots enter or leave the set build their ranges again and never
merge a gap across a sorted slot (so a chunk can then exceed the ranges cap by one
per island of sorted slots); the fonts whose runs do, their draw lists (while
the set holds runs, a font's list gives each chunk room for one range per run of the
font that draws, sorted ones included, since the runs taken out split its ranges and
how many a chunk holds moves with what is under the slot). With no
translucent slot it is exactly the old order and draws, and the samples are the same
bytes (ChartLinesDemo's and ChartAreasDemo's translucent areas and spans included).

**Depth stays on** in the sorted pass: drawn back to front, no slot of it is behind
one drawn before it, and `tests/lines.cpp`'s polyline rule (a pixel the first segment
covers fully is blended once) and the equal-z ties rely on the depth writes, so no
kind of slot turns them off. The z-only split the task allowed as a fallback was not
needed.

`setTranslucentSort(false)` (or `GWENI_TRANSLUCENT_SORT=0` at construction), and
`setDrawEveryPrimitiveSlot`, draw in the old order; the tests use it to show each case
fails without the pass. `FrameStats` counts the pass: `sortedSlots`, `sortedRuns`,
`sortedGroups` (each one or more draws, in `drawCalls`), `sortedScheduleBuilds` and
`overlapVisited` (the index items the build's queries visited), printed by `ControlTest
--stats` and `gweni_bench` as `sorted_slots`, `sorted_runs`, `sorted_groups`,
`sorted_builds` and `overlap_visited`, which `bench_scaling` checks like every work
counter. `tests/translucency.cpp` (every backend) pins the cases; `--scenario
translucency` (TranslucencyDemo) the whole app's.

What is still not done: the anti-aliased edges of an opaque slot over an opaque one
taken later (the #553 class, unchanged), and the depth view, whose overlaps are still
the front view's footprints: under a turned or perspective camera a run that only the
projection puts behind a translucent slot is hidden by it as before #685, and seen from
behind the pass blends back to front in the canvas's z, not the camera's (occlusion
still comes from opaque depth).

## gweni over an app's scene

An app that draws its own 3D scene (a game, a viewer, an editor's viewport) can draw
gweni over it as a HUD, into the same target, in the same frame (#687).
`examples/hud/hud.cpp` (`HudExample`) is the whole of it with a GL scene.

**The frame order.** Each frame:

1. `canvas->updateCanvas()`, as always (it draws nothing; the one GL or Vulkan call it
   can make is a new font's atlas texture, made where the font is first measured, which
   `setPreserveAppState` keeps from the app's bindings, below);
2. the app's scene: its own clear (colour and depth) and draws, with its own depth;
3. `renderer->clearDepth()` (`SlotRenderer::clearDepth()`), the target's depth alone
   cleared to the far plane (1.0), its colour kept;
4. `canvas->renderCanvas()`.

Without step 3 the scene's depth is in front of gweni's (a control's depth comes from
its z, every one of them farther than a near scene object), so every control over the
scene's geometry is hidden there. On GL, GLES and WebGL `clearDepth()` is a
`glClear(GL_DEPTH_BUFFER_BIT)` at a clear depth of 1.0 with depth writes on and the
scissor test off for the clear, the app's clear depth, depth mask and scissor test put
back after it; on Vulkan it is `clearTarget()`'s clear with no colour attachment (in
the queue's order, not waited for), so the colour is the scene's. `clearTarget()`
clears both, for an app with no scene of its own. `tests/hudComposite.cpp` (every
backend: `unittests`, `unittests_vulkan`, `web_unittests`) writes a scene colour and a
near depth through the backend's own API, then `clearDepth()` and a frame of an opaque
Button and a translucent panel: the scene where no control is, the Button as drawn over
a plain clear, the panel blended over the scene; without `clearDepth()` the frame is
the scene alone.

**The background.** A canvas draws no background unless
`Canvas::setDrawBackground(true)` asks for one, so the scene shows wherever no control
draws. On, the textured skin's Canvas renderer fills the canvas with the theme's
`Canvas` surface (a theme's `"Canvas"`), in a slot the canvas takes the first time it
is turned on and hides when it is turned off again; a change marks the canvas. Off is
the default because no canvas ever drew one before (`Canvas::render` was empty, and the
apps cleared the target to the `Canvas` colour, which is what still shows in them), so
every existing app, sample and counter is as it was. The old `setBackgroundColor` and
`getBackgroundColor` coloured nothing and are gone: the colour is the theme's.
`tests/unit/canvasBackground.cpp` pins the slot. A translucent control over the scene
(a panel in a surface given alpha) blends over it as over any other slot, and the
sorted pass ("Translucent slots: the sorted pass") blends it over gweni's own controls
and text under it.

**Input pass-through.** Every `Canvas::input*` call, and `input::GLFW3`'s `process*`
over them, returns whether the UI took the event; the app hands every event that got
`false` to its scene. A pointer event is taken when a control of the canvas gets it:
the pointer over one (not the bare canvas), a press held by one, a live drag, an input
capture (the depth view), or any modal on the stack, which blocks what is under it, the
scene included. A wheel is taken only when a control scrolled or zoomed with it
(`Canvas::pointerOverControl()` says whether the pointer is over the UI at all, for an
app that wants a wheel over a Label kept from its scene). A key or a typed character is
taken while the UI has the keyboard (`Canvas::holdsKeyboard()`: a visible control of
the canvas has the keyboard focus, a modal is up or an input capture but a finger's
touch gesture is set), whether the focus used it or not, and otherwise only when
something took it (an accelerator, Escape closing a popup); a key's OS repeats are
taken exactly when its press was. A
press on the bare canvas drops the keyboard focus (but under a modal), so the keys go
back to the scene; one that closes an open menu, context menu or popup is taken all the
same (the click dismissed it, as on a desktop), so only the next press reaches the
scene. A hidden canvas takes nothing (`pointerOverControl()` and `holdsKeyboard()` are
false whatever its stale hover or modals), but for what an input capture gets. Any of the first five mouse buttons over a control is taken, the
middle one included (the press has focused and touched it). **A release gets its
press's answer**, wherever it lands: a mouse button pressed on the scene is released to
the scene alone (no control hears that release, so a Button under it is not clicked),
one the UI took is released as `true`, and a key's release through `input::GLFW3` gets
its press's answer whichever control has the focus by then. While a press the scene got
is held, and none the UI took, every move returns `false` (it still hovers the UI), and
while one the UI took is held, `true`: so a drag begun on the scene orbits on over the
panel and ends where it is let go, and a scroll bar's drag never reaches the scene. An
input capture set during a scene press takes its moves (`true`; the scene's drag stops
there), and the press's release is still the scene's, so nothing stays held in it. A
modal opened during a scene press does not take it: the press began before the modal,
so its moves and release stay `false` until it is let go, and only new input is
blocked. The cursor leaving, the window losing focus and quitting are the scene's too (`false`).
`tests/unit/inputPassThrough.cpp` pins them.

**In an `app::Window`.** HudExample's window is gweni_app's `app::Window`
(`include/gweni/app/window.h`), which gives every GLFW event to the canvas and then to
its hooks with that answer: `key`, `mouseMove`, `mouseButton` and `scroll` get the
event and `taken`, `focus` the focus, and `keyFirst` sees a key before the canvas does
(the F10 the app keeps for the stats overlay). Its frame is the four steps above with
`WindowOptions::clear` off (the scene clears the target itself): `beforeUpdate` turns
the cube and places its tag, `updateCanvas()`, `beforeRender` draws the scene and calls
`clearDepth()`, `renderCanvas()`. A capture draws the same frame on an `app::Shell`
of its own (`shell.h`, the parts a Window holds, with no window), on the stepped clock.

**The GL state.** `OpenGLCore::setPreserveAppState(true)` (off by default, so a frame
makes no GL call beyond its own) has `begin()` save what the frame and its uploads
change or depend on and set gweni's own, and `end()`, after `flush()`, put it all back:
the program, the vertex array, the array buffer, the active unit and units 0..7's 2D
and 2D-array textures and samplers, blend enable, function (separate) and equation,
depth test, function, mask and range, cull face, scissor test and box, stencil test,
colour mask, the viewport, the pixel pack and unpack state and the pixel unpack buffer
(the atlas and clip-box uploads would read from one the app left bound), and on desktop
GL the polygon mode, `GL_FRAMEBUFFER_SRGB` and `GL_PRIMITIVE_RESTART` (an app's restart
index would cut gweni's quads; GLES and WebGL restart at 0xFFFF only, past every index
gweni draws) (the sorted pass sets nothing more than the opaque one: it draws through
the same programs, blend and depth state). gweni's own state for the frame is the
viewport at the view rect, unit 0 active, no sampler objects on its units, the scissor,
stencil and cull tests off, depth and colour writes on, `GL_FUNC_ADD`, the depth range
0..1, unpack alignment 4 with no row length, image height or skips (rows, pixels and
images: an image layer's `glTexSubImage3D` reads the last two), no pixel unpack buffer,
and on desktop GL `GL_FILL`, no `GL_FRAMEBUFFER_SRGB` and no primitive restart. It all stays
inside the GL 3.3 / GLES 3.0 subset. Outside a frame, the GL calls a font's first
measure makes (its atlas texture, in the update phase's layout or a `measureText`) and
an image's load (its page made or written) run on unit 0 with no pixel buffer, gweni's
unpack state and the scissor test off (it would clip the blit that copies a regrown
image page's old layers), and the app's active unit, unit 0's 2D and 2D-array bindings,
its pixel buffer, unpack state and scissor test are put back after them (`OpenGLCore::OutsideFrame`), so
an app's binding is never replaced by an atlas, saved as the app's and later deleted;
`readPixels` still sets the pack alignment, and a font or image freed deletes its
texture. `setViewRect()` (`glViewport`) and `setIndexChunkSlots()` (which binds vertex
array 0) are the app's own calls and save nothing. `tests/glAppState.cpp` (`gl_only`)
sets a non-default value of each, draws a frame and compares every one through `glGet*`,
does the same round an update phase whose layout loads a font, and loads images under
the app's scissor (a page regrown) and `GL_UNPACK_SKIP_IMAGES`.

**HudExample** (`examples/hud/`, with `GWENI_BUILD_EXAMPLES` and the GL renderer, not
in the web tree): a spinning, depth-tested cube with its own shader (GLSL 3.30 core, or
ES 3.00 in the GLES tree), a translucent panel (the theme's `Panel` surface given
alpha 0xb0) with a label and buttons, a `Cube` tag (a Button the app places over the
cube's centre each frame, drawn over the cube only because of `clearDepth()`) and the
stats overlay (F10, `--stats-overlay`), with preserve on. In the window (always
continuous: the scene moves every frame) a left drag that starts on the bare canvas
orbits the cube until its release, over the panel too (the drag's moves and release
are `false`, its press's answer), the wheel zooms only where `pointerOverControl()` is
false (not over a Label or the panel's bare part), and Space and R are the scene's while
no control has the keyboard. `--headless --screenshot <png>` captures on the stepped
clock and prints the probe points it drew at; `--renderer vulkan` prints one line and
exits 1 (a Vulkan HUD example is later). `hud_example` (`tests/hudExample.mjs`, label
`gpu`) captures it twice, byte for byte the same, and over another scene colour
(`--clear`), and holds the probes: the scene colour where no control is, the Spin
button the same pixel over both scenes, the tag the Faster button's look over the
cube, and the panel its colour blended over each scene's.

## Control opacity

Any control can be made see-through, with its text at a level of its own
(`controls::Base::setOpacity(level)`, `setOpacity(surface, text)`, `clearOpacity()`,
#686). It is **per-element alpha**: each fill, line and glyph of the subtree is
drawn with its alpha times the level and blends on its own, through the sorted pass
above, so a translucent panel's fill shows through its translucent button, and a
child may be more opaque than its parent. Group opacity (the subtree drawn into a
texture and faded as one) is not done: it could not give text its own level or let a
child be more opaque.

**Inheritance.** A control's effective levels (`effectiveSurfaceOpacity()`,
`effectiveTextOpacity()`) are its own if it set them (`hasOwnOpacity()`,
`ownSurfaceOpacity()`, `ownTextOpacity()`), else its nearest ancestor's on the
`m_actualParent` chain that did, else 1: a descendant's own setting **replaces** the
inherited levels, it does not multiply them. They are cached on each control (two
floats in `Base`'s padding, so `sizeof(Base)` is what it was; an own setting is a flag,
the effective levels then being the own ones) and kept by `Base::applyOpacity()`, a
walk of the subtree modelled on `setAncestorHidden()` that stops at a descendant with
its own setting. `addChild()` and `addChildOfLayout()` give an attached child its new
parent's levels (unless it set its own), and `removeChild()` gives a detached one 1.
Levels are clamped to [0, 1], NaN read as 1. The canvas's children (Popups, Menus, a
ComboBox's list, the ToolTip box) are not the opener's children, so they keep their
own levels.

**What a change costs.** A change marks `StateChange_Background|StateChange_Text`
(the pair `ThemeEditor::applyToCanvas` marks) on exactly the controls whose effective
levels changed and that are `visible()`, and nothing else: no `invalidate()`, no layout
pass, no z renumber. A hidden control (a TabControl's other pages, the shell's hidden
pages, a closed list) gets its new levels cached all the same but is not marked, since
it is not drawn: it keeps a flag (`m_opacityPending`, in `Base`'s padding) and is
marked as it is shown (`showOpacityChange()`, from `setHidden()` and
`setAncestorHidden()`). So a fade over the demo shell's host draws again what shows:
its frame changes 565 controls and writes 1617 glyph slots, where marking the hidden
pages too changed 6324 and wrote 20 940 (3.7 MB uploaded against 0.3 MB). The textured
renderers draw a control in full on a show anyway, so the flag is for a skin whose
show does not.
The render drain draws them again: `Base::drainRenderQueue`'s `renderQueued` sets each
control's levels on the renderer (`renderer::Base::setOpacity(surface, text)`) beside
its offset and clip, only when they differ from the renderer's, so a UI with no level
set makes no such call there; `Canvas::renderCanvas` and `WindowCanvas` set 1 for the
root, and the drain puts the root's levels back when it ends. `renderer::Base` stores
them (`surfaceOpacity()`, `textOpacity()`) and its default draws ignore them;
`StubRenderer` records the levels each write is made at (`tests/unit/opacity.cpp`).

**In `SlotRenderer`.** Every draw packs its colours' alpha times a level, chosen by
style, so no skin renderer changes for it (`SlotRenderer::atLevel`): glyphs (colour
spans included), icons and arcs (style 5: ticks, chevrons, window glyphs, the
spinner's arc) and images (style 2, its tint, and the missing image drawn in an
image's place) take the **text** level; fills, rounded, bilinear and checker rects,
borders, lines, grids and trapezoids (so selections and the caret) take the
**surface** level, and so does a rule, though it is an icon (kind 6: a Separator or
MenuDivider, a DataTable's or PropertyTree's lines, a StepperConnector, a Markdown
rule and table grid, a RichText's underline and strikethrough), since it is a line
of the panel's chrome (`SlotRenderer::styleLevel`, read in the draws and in
`showPrimitive()`). At 1 the bytes are those written before #686, but for a
checker's cell alphas.
A checker (style 7) keeps its fill's alpha over its cells and outputs the level as
its alpha (packed in the cells' alphas, which its shader did not read: 255 at 1,
whatever alpha the theme gives the cells), so `slotTranslucent()` reads it there. A glyph's alpha was always 1; it is now the run's
text level, kept as `TextRun::color`'s alpha, and a plain run whose colour or level
alone changed has its glyph colours rewritten (`colorTextRun`) instead of being laid
out again, as a run with colour spans already was.

**Level 0 draws nothing and writes no depth.** A style-1 fill or a style-8 grid at
alpha 0 would still write depth (the fragment shader's discard spares those two
styles), so a slot drawn at a level of 0 is written hidden (style 0, which the vertex
shader collapses; `hideAtLevelZero`), and `showPrimitive()` keeps it hidden while its
control's level is 0. A level above 0 can round every alpha to 0 too (255 below
1/510, a fainter colour sooner), so below 1 a fill or a grid whose every alpha the
level made 0 is hidden as well (`SlotRenderer::clearAtLevel`, read in both places; at
1 nothing is hidden, so the bytes are as before #686). `hideAtLevelZero` runs before
`cullClippedQuad`, which reads the style. A run at text level 0 is in no draw list
(`drawnRange`). A level-0 control still lays out, hit-tests and
takes the focus: `hide()` removes a control.

**A look drawn over itself shows its seam.** Per-element alpha blends every slot on
its own, so where a control's look is one slot drawn over another's edge, the edge
shows through it below level 1: a selected notebook tab reaches over its page
frame's border ("Notebook tabs"), and at 0.5 that border is a faint line across the
tab's base, where at 1 the tab and the frame are one outline. Group opacity, ruled
out above, would hide it; under per-element alpha the skin would have to draw such a
join without the overlap.

**Text over text at a text level is sorted too** (#713). A run at a text level below 1
is translucent with no translucent slot under it (a Label at a text level over another
Label, a panel with no fill at `setOpacity(0, x)`), and in the text pass it would be
drawn in glyph-slot order with depth writes on: a front run taken first would hide the
run behind it under its ink (a run at 0.5 over an opaque one taken after it: 232 px of
`HHHH` gone, against the two drawn back to front). So a translucent run seeds the
sorted set as a translucent slot does ("Translucent slots: the sorted pass"): it takes
the runs behind it that it overlaps, and is itself a text group of its own. At every
level 1 there is no such run, so nothing changes. An opaque glyph's anti-aliased
fringe over a run taken later (the #553 class) still loses that pixel.

**Skin Controls that keep what they drew.** A level change marks
`Background|Text`, which a Control that draws again only what its own look says
changed would pass over. Those hold a `skin::textured::DrawnOpacity`, the levels they
last drew at, and draw every slot again when the drain's levels are others:
PlotHistogram, PlotLines, Chart, Timeline, NodeGraph's Link, RichText (Markdown's
text too), MarkdownTable and NavigationRail. `controltest_opacity_each`
(`--scenario opacity-round-trip`, every control in `--list`) finds one that does not:
a demo set to 0.5 once settled must be the demo built at 0.5 (listing, pixels, the
renderer mirror slot by owner, a hidden control's slots left out: they keep the
levels they were drawn at until shown), set back to 1 its first frame, byte for byte,
and set to 0.5 while hidden it must change and write nothing until shown, and then
be the one set to 0.5 shown.
OpacityDemo (ControlTest's `--list`) has a panel with sliders for both levels, a
child at its own 1 and a fade (`--scenario opacity`); `gweni_bench --scene
opacity-step` steps a 40-control panel's levels over N Labels, the same work at any N.

## Opacity by state

A panel drawn over a scene can follow its state rather than a fixed level
(`Base::setStateOpacity(OpacityStates)`, `clearStateOpacity()`,
`setOpacityInactive()`, `opacityState()`): **focused** while the hovered control
(`gweni::HoveredControl`) or the keyboard focus is the control or inside it,
**inactive** while the app has set `setOpacityInactive(true)` and it is not
focused, **idle** otherwise. Each canvas update (`Canvas::updateStateOpacity`, in
`doThink` before the layout) works the state out for every such control on that
canvas and, when it changed, calls `setOpacity(level, text)` with the state's
surface level and text level (`text`, or `inactiveText` when inactive), so the
rest is "Control opacity" above: the levels are the control's own and its subtree
inherits them. The controls are kept in one process-wide list
(`controls::stateOpacityControls()`), left by `clearStateOpacity()` and by the
destructor. Tests: `tests/unit/opacity.cpp` ("Opacity by state").

## The cinematic theme

`skins/textured/cinematic.h` is a token set beside Tokyo Night for a UI over a
rendered scene: the colours (panel `#101720`, control `#293440`, text `#E4E8ED`
and `#9AA8B5`, accent `#C7A47E`), radius 6, control height 28, header 32, font
13.5, tooltip delay 0.4 s and the panel opacity states (82 % idle, 94 % focused,
65 % inactive, `panelOpacity()`). `cinematic::theme(skin.captureTheme())` makes
a whole `ThemeValues` from the compiled Tokyo Night one, which
`TexturedSkin::applyTheme` sets: every surface flat (its fills averaged) with each
colour through `cinematic::remap` (a neutral by its HSL lightness onto the ramp
from the darkest panel colour to the primary text, a blue or violet onto the
accent, the red / green / yellow / orange of states and every alpha as they
are), radii over 6 at 6, the window, panel, menu, tooltip and button surfaces
from the tokens, every text colour remapped, and the metrics `ControlHeight` /
`HeaderHeight` (`skin::Base::Metrics`, which gweni's own controls do not read:
an app sizes its rows and headers by them). A surface added to `tokyoNight.h`
gets its cinematic look through the remap. The font and the tooltip delay are
the app's (`setDefaultFont`, `Canvas::setToolTipDelay`). Tests:
`tests/unit/cinematicTheme.cpp`. Icon glyphs for such a UI are `drawIcon` kinds
10-15 (eye, eye-off, pin, reset, skip, loop; `tests/iconGlyphs.cpp`).

## renderer::Vulkan (headless)

`renderer::Vulkan` (`include/gweni/platforms/renderers/vulkan.h`,
`source/platforms/renderers/Vulkan/`) is the Vulkan 1.3 backend of `SlotRenderer`,
built with `GWENI_RENDER_VULKAN`, with or without `GWENI_RENDER_OPENGL_CORE`: the
slot core it derives from (`SlotRenderer`, freetype-gl, glm, FreeType, the
fallback font and `DepthView`) is built with either renderer and holds nothing
GL. freetype-gl is GL-free in every tree (a gweni patch: its vertex buffers are
CPU accumulators, its `opengl.h` includes no GL header), so `slotRenderer.h`,
`depthView.h` and `vulkan.h` include no GL header anywhere, which
`gweni_gl_free_header_check` holds them to; the shader bodies reach Vulkan as
SPIR-V through `gweni_add_spirv`, and only OpenGLCore embeds them as text. A
Vulkan-only build (`./generate.sh linux vulkan`, or an app taking gweni as a
subproject, `docs/building.md` -> "gweni in a Vulkan app") needs the Vulkan
headers, volk and `glslangValidator`, and the validation layer only for its
tests. It draws every
primitive style, with the clip boxes and the image pages, and text in every mode
(coverage, LCD with dual-source blending, SDF) from the core's atlases and glyph
slots, so `unittests_vulkan` runs every GPU unit case but the `gl_only` ones.

The application owns the Vulkan objects, as it owns a GL context:

- **`VulkanDevice`**: the instance, physical device, device and one graphics queue.
  `createVulkanDevice(device, options, error)` makes one (volk loads
  `libvulkan.so.1`, nothing links it): Vulkan 1.3, the first device with
  `dynamicRendering`, `shaderDemoteToHelperInvocation` (glslang compiles a Vulkan 1.3
  shader's `discard` to a demote) and a graphics queue, and `dualSrcBlend` where the
  device has it (`VulkanDevice::dualSourceBlend`; without it `lcdTextUnavailable()`
  says so and LCD text is grayscale, as on a GLES context without
  `GL_EXT_blend_func_extended`). With `VulkanDeviceOptions::validation` it enables
  `VK_LAYER_KHRONOS_validation` and a debug-utils messenger that prints every
  validation warning and error on stderr (`gweni: Vulkan validation error: ...`) and
  aborts, and fails, saying so, without the layer. The options also take the
  instance and device extensions a window adds (#375). No GLFW in the library.
- **`VulkanTarget`**: a colour image (`R8G8B8A8_UNORM`, sampled as well as rendered
  to, so an application composites it in a shader) and its depth buffer
  (`X8_D24_UNORM_PACK32` where the device renders to it, as GL's
  `GL_DEPTH_COMPONENT24`, else `D24_UNORM_S8_UINT` or `D32_SFLOAT`), of one size,
  what an EGL context's framebuffer is to `OpenGLCore`. Any renderer on the device
  draws into it and reads it back; between frames its images are in
  `COLOR_ATTACHMENT_OPTIMAL` and `DEPTH_STENCIL_ATTACHMENT_OPTIMAL`, as every
  renderer leaves them. `renderer::Vulkan(paths, viewRect, device, target)` draws
  into one, `setTarget()` into another of the same formats (another format makes its
  pipeline again).

How each GL feature maps:

| OpenGLCore | renderer::Vulkan |
| --- | --- |
| GL context, offscreen framebuffer | `VulkanDevice`, `VulkanTarget` |
| `glBufferData` (a regrow) | a new device-local buffer, after `vkQueueWaitIdle` (a frame in flight may draw from the old one) |
| `glBufferSubData` per dirty range | the range copied into the frame's host-visible staging memory, one `vkCmdCopyBuffer` per range |
| per-chunk vertex array, `glMultiDrawElements` of the chunk's ranges | `vkCmdBindVertexBuffers` at the chunk's first slot, `slotBase` pushed, one `vkCmdDrawIndexed` per range (`offsets/2` the first index); `draw_calls` counts the chunk once, as on GL |
| the static 16-bit quad index buffers | the same patterns, device-local, uploaded once by `init()` |
| clip boxes: 2D `GL_RGBA16UI` texture, `glTexSubImage2D` per row piece | 2D `R16G16B16A16_UINT` image, `kClipColumns` texels a row, one `vkCmdCopyBufferToImage` per row piece, sampled `NEAREST` |
| 5 image pages, `uniform sampler2DArray imagePages[5]` | one array of 5 combined image samplers in set 0, each a `2D_ARRAY` view (a class with no page samples a 1x1 one-layer array of opaque black, as GL samples texture 0) |
| `projection`, `slotBase` uniforms | push constants (`PrimitivePush`) |
| image page: a `GL_TEXTURE_2D_ARRAY` of `GL_RGBA8` layers, every level a `glTexImage3D`; an image's levels (`imageMipChain`'s bytes, RGB with alpha 255) one `glTexSubImage3D` each at its layer's origin, filtered nearest | `R8G8B8A8_UNORM` array image, the image's levels in one staging buffer, one `vkCmdCopyBufferToImage` of a region per level into its layer, sampled `NEAREST` |
| a full page grown: a new array of twice the layers, each kept layer's every level copied by a `glBlitFramebuffer` (`glFramebufferTextureLayer`, `NEAREST` at the same size: no `glCopyImageSubData` in the subset), the old one deleted | the same new image, one `vkCmdCopyImage` of a region per level over the kept layers, the old image retired until the frames in flight that may sample it are done |
| atlas: `GL_R8`, `GL_RGB8` for LCD, `GL_LINEAR`, clamped | `R8_UNORM` for coverage and SDF; `R8G8B8A8_UNORM` for LCD (no RGB8 format is guaranteed to be sampled), each texel expanded with alpha 255 on upload (the shader reads `.rgb`), `textureChannelSizes` still 8,8,8,0; sampled `LINEAR`, clamped |
| an atlas's dirty row band: one `glTexSubImage2D` | the band's rows staged (expanded for LCD), one `vkCmdCopyBufferToImage` into them, the image `TRANSFER_DST_OPTIMAL` for the frame's uploads; `atlas_upload_*` count the same, being the core's |
| text: per-chunk vertex array, `glMultiDrawElements` of an atlas's ranges | `vkCmdBindVertexBuffers` at the chunk's first glyph slot, one `vkCmdDrawIndexed` per range (`offsets/2` the first index) through the glyph quad order (`0, 1, 2, 0, 2, 3`); `text_draws` counts the chunk once, as on GL |
| `texture1` bound per atlas, `textMode`, `textContrast` uniforms | a descriptor set per atlas drawn in the frame (the atlas, the glyph clip-box table), from the frame's pools, reset as it begins; `textMode`, `textContrast` with `projection`, `slotBase` in one push-constant block for both stages (`TextPush`, `Vulkan/textPush.glsl`) |
| `glBlendFuncSeparate(SRC1_COLOR, ONE_MINUS_SRC1_COLOR, ONE, ONE_MINUS_SRC1_ALPHA)` for an LCD atlas | a second text pipeline with those factors, made only with `dualSrcBlend` |
| `glDeleteTextures` of a freed atlas or image | retired: destroyed once the newest frame that may sample it has signalled its fence, its handle naming nothing from then on |
| `glBlendFuncSeparate(SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ONE, ONE_MINUS_SRC_ALPHA)`, `GL_LESS` with depth writes | the pipeline's blend and depth state |
| `glClear` | a dynamic rendering with `LOAD_OP_CLEAR`, submitted at once with a fence of its own and not waited for: its command buffer and fence are reused by a later clear once the fence has signalled (`clearCommandBufferCount()`); every `vkQueueWaitIdle` the renderer makes is counted in `renderer::Vulkan::queueWaitIdleCount()`, Vulkan-only (not in `FrameStats`), and a frame loop over a settled canvas makes none (`tests/vulkanClear.cpp`) |
| `glReadPixels`, rows turned over | `vkCmdCopyImageToBuffer` into a host-visible buffer, rows turned over |
| `glFlush` | the frame's two command buffers submitted with its fence |

**One frame.** A frame records two command buffers, submitted together: the uploads
(staging copies, the atlas and clip-box images' layout changes) and then the draws
(one `vkCmdBeginRendering` with `LOAD_OP_LOAD`). `flush()` uploads the glyph slots
after drawing the primitives, and a copy cannot go inside a rendering, so every upload
goes into the first buffer, which runs before every draw. Each frame in flight
(`FramesInFlight`, 2) has its own command buffers, staging memory, descriptor set and
fence, and a frame waits for the one that last used them. The uploads buffer starts
with a barrier after every earlier submission's vertex, index and shader reads, so
a copy never overwrites a slot a frame still in flight draws from, and ends with one
before this frame's reads; the draws buffer starts with a barrier after every earlier
use of the target, another renderer's frame or a clear included. A texture written in
the frame is `TRANSFER_DST_OPTIMAL` from its first upload and `SHADER_READ_ONLY_OPTIMAL`
again at the end of the uploads. Replacing something the frames in flight might use
(a regrown vertex buffer or clip-box table) waits for the queue first; a freed atlas
or image is **retired** instead (`Vulkan::retireHandle`): the queue runs the frames in
order, so it is destroyed when the newest frame that may sample it is done (the one
being recorded, else the one submitted last), as that frame's slot is begun again
after its fence, or at once if no frame is in flight. A font freed and loaded again,
or one Label of many changing size, then costs no wait. `clearTarget`, `readPixels` and `readTextureRgba` submit what the frame
recorded, then run their own command buffer and wait for it. The counts are the
core's: one upload per range it hands over, one draw per chunk, and a settled frame
uploads nothing, on Vulkan as on GL.

**The shaders** are GL's bodies: `source/platforms/renderers/Vulkan/primitive.vert`
and `primitive.frag` are `#version 450` prologues that `#include` them
(`GL_GOOGLE_include_directive`), compiled to SPIR-V at build time by
`gweni_add_spirv` with `--auto-map-locations` (the bodies' `in`/`out` variables have
no locations: GL links them by name, and both stages declare them in the same order).
The prologue makes `projection` and `slotBase` the push constants, declares the
samplers in set 0, and makes `VERTEX_ID` `gl_VertexIndex`, which counts from the
chunk's first vertex as `gl_VertexID` does because each chunk binds its vertex buffer
at its first slot (with a `vertexOffset` it would count from the buffer's start).
`primitive.frag` hard-codes `CLIP_COLUMNS` (2048), which `vulkan.cpp` asserts.
The text shaders are the same: `Vulkan/text.vert` before `shaders/text.vert.glsl`
(whose `CLIP_SPACE_TO_API` GL defines as nothing), and `Vulkan/textFragment.glsl`,
which declares the atlas and the clip-box table in set 0 and hard-codes `SDF_SPREAD`
(6, asserted too), before `shaders/text.frag.glsl`, in two variants: `text.frag` with
the second output dual-source blending reads (`GWENI_DUAL_SOURCE`, `index = 1`), which
both text pipelines use on a device with `dualSrcBlend`, as OpenGLCore compiles its
one text program with it on a context that has it, and `textSingle.frag` without, for
a device that has not (whose LCD modes fall back to grayscale, as on GLES without
`GL_EXT_blend_func_extended`: `tests/noDualSource.cpp` checks that fallback on Vulkan
too, with a renderer on the device claiming no `dualSrcBlend`).

**GL's pixels.** The projection is OpenGLCore's matrix, into GL's clip space, and
`CLIP_SPACE_TO_API` maps its z from [-w, w] to [0, w] in the vertex shader as GL's
viewport transform does (`z*0.5 + w*0.5`; w is 1 in the front view, anything under
a view transform's camera, `SlotRenderer::setViewTransform`), so every depth is
computed as on GL. y is not flipped: the target holds its rows bottom-up, as a GL framebuffer does,
and `readPixels` turns them over as `OpenGLCore::readPixels` does. Every triangle then
lands on GL's window coordinates, so its coverage, its interpolated values and its
2x2 derivatives are GL's. A window will show the target through a flipping blit
(#375), not by drawing it the other way up. Flipping y in the projection (the first
way this was written) gave 405 of the 422 frames the primitive cases read back
byte-identical to GL's; not flipping gave 415. Of the 7 that differed, 4 differed by
1 in 1 or 2 pixels (a 50 % blend rounding to 127 or 128), and 3 were the polyline
frames of `lines.cpp`: a cap or joint pixel's coverage 1.0 on GL and 254/255 on
Vulkan, and so (the line style's half-layer depth deciding which segment of a
polyline blends over a joint) 1 or 2 joint pixels blended twice on one and once on
the other, up to 64 per channel. That was the float code GL's GLSL compiler and the
SPIR-V path made of `mix()` (#427). With the shared bodies on `lerp()` (#374) it is
gone: measured before #483 changed anything, all 18 polyline frames of `lines.cpp`
(scales 1, 1.5 and 2, thicknesses 1, 2 and 3, opaque and at 50 %) read back byte for
byte the same on both backends, joint pixels included. Since #483 a polyline drawn
with its neighbours no longer leaves a joint to the depth test at all: the segment
nearest a pixel draws it and its neighbour leaves it ("Line segments (style 3)"), so
neither the depth format (Vulkan's D24 or D32F) nor its rounding reaches a joint, and
`lines.cpp` checks that model on both backends, on a 24-bit and a 32-bit float depth
buffer, every frame of it byte-identical between the backends and between the two
depth buffers. The pixel test of the apps,
`backend_pixels`, has its own bound, measured on the ControlTest shots ("Vulkan's
counters and pixels against GL's" below).

Text is as near. Three runs of 12 to 40 px OpenSans (white, blue and black, on
Tokyo Night's dark ground) and a skinned canvas (a Label, a Button and a TextBox in
the skin's 11 px font, a 26 px Label) at scales 1 and 1.5, 448x160 each, read back
from both backends: grayscale 12 px, LCD rgb 12 px, LCD bgr 14 px and the canvas at
1.5 are byte-identical to GL's; SDF at 28 and 40 px differ in 2 and 1 pixels, by 1;
the canvas at scale 1 in 62 of 71 680 pixels (0.09 %), by 1, at the Button's and the
SDF Label's edges. The coverage and LCD paths do nothing but sample, multiply and
blend, which both rasterisers do alike; the SDF path's `smoothstep` over a filtered
field and its screen-space gradient is where the two shader compilers' float code can
round a value the other way.

**The apps on either backend.** ControlTest, the OpenGLCore example and `gweni_bench`
take `--renderer gl|vulkan` (or `GWENI_RENDERER`). What a run draws with is a
`app::Device` (`include/gweni/app/device.h`, the app shell `gweni_app`), made by `app::openDevice`:
for GL the context the examples always made (a window, a hidden one for a capture,
or surfaceless EGL) with the offscreen `Framebuffer` a capture draws into; for Vulkan
a `VulkanDevice` from `createVulkanDevice` (validated with
`GWENI_VULKAN_VALIDATION=1`) and a `VulkanTarget`, with no GL or EGL context and no
window for a capture, so every capture is headless. The apps see only the `SlotRenderer` it makes
(`Device::newRenderer`): a frame starts with `clearTarget` (on GL the `glClear` it
replaces), a capture reads back with `readPixels` (`glReadPixels`), a resize remakes
the target (`Device::resizeTarget`) and the bench waits for the device with
`Device::finish()` (`glFinish`, `vkQueueWaitIdle`). So the whole-app checks run
unchanged on Vulkan: each is registered again as `<name>_vulkan`
(`gweni_whole_app_test` in `tests/CMakeLists.txt`), with `GWENI_RENDERER=vulkan`
in its environment, which the exes and every child a script starts take as their
`--renderer`. A run on Vulkan without a capture is the window, below.

**The app shell, gweni_app.** The device layer is the bottom of `gweni_app`
(`cmake/App.cmake`, `include/gweni/app/`, `source/app/`, `gweni::app` in the
installed package), a static library over `gweni` that alone links GLFW and EGL.
Over it `app::Shell` (`shell.h`) opens, in this order, the resource paths, the
device, its renderer `init()`ed, the textured skin and the canvas, and gives them
back in the reverse one; `app::Window` (`window.h`) shows a Shell in its window,
wiring every GLFW callback through `input::GLFW3` (keys, characters, focus, the
cursor and its entering, buttons, the wheel, and the framebuffer size and content
scale through `fitCanvasToWindow`), the system clipboard and, in a page, the
browser's input, and runs `Device::runWindowLoop`; its hooks are what the apps
add: `keyFirst` before the canvas (the F9-F12 tools), `key`, `mouseMove`,
`mouseButton` and `scroll` after it with whether the UI took the input
(HudExample's orbit and zoom), and `beforeUpdate`, `afterUpdate`, `beforeRender`,
`afterRender` and `afterIteration` around the frame. `app::Headless`
(`headless.h`) is a Shell offscreen on the library's clock stepped from 0 for
each instance, driven as ControlTest's flags drive a capture (the key names and
chords of `keys.h`, the counters of `frameStats.h`, which ControlTest's `--stats`
line is made of). Both open with `input::resetPointerState()`, so a fresh canvas
inherits no click, mouse position or held key of an earlier one, and only one of
either is alive in a process at a time (the clock, the input handler and GLFW
are process-wide): a second is refused with an error, not a crash. In a page
`run()` never returns and main's stack is gone, so a Window is held on the heap
there. What the exes' command lines take (`--scale`, `--loop`, `--renderer`, the
degraded exit status, the fixed profile clock, `--depth-view`, the tool keys)
stays in the examples' `gweni_capture` (`examples/openglcore/capture.h`), over
`gweni_app`. ControlTest's `--window-test` and `--idle-test` drive the `Device`
themselves: they take no input and step their own loop, which `app::Window`'s
run does not; `--clipboard-test` runs its script as any script runs, through
synthesised events on the shown window's device, with no callbacks. `docs/building.md` → "A window with gweni_app" has the hello
window and what it links.

### gweni on an application's Vulkan device

An application that draws with Vulkan itself (an engine, #690) makes its own device and
has gweni draw into a `VulkanTarget` it then composites over its scene. What it and
gweni each hold to (`VulkanDevice` and `VulkanTarget` in `vulkan.h` say the same):

- **The device.** The instance and device are Vulkan 1.3, the device created with
  `dynamicRendering` and `shaderDemoteToHelperInvocation` enabled, and `dualSrcBlend`
  where the physical device has it (then `VulkanDevice::dualSourceBlend` is set;
  without it LCD text is grayscale). No extension is needed. The application fills a
  `VulkanDevice`: instance, physical device, device, one graphics queue and its
  family, `dualSourceBlend`, and `messenger` null.
- **volk.** The application loads volk itself (`volkInitialize`, `volkLoadInstance`,
  `volkLoadDevice` for its device), and there is one volk in the program (`gweni`
  links the static `volk::volk`, the application the same port): gweni calls
  `volkInitialize` only in `createVulkanDevice`, which an application with its own
  device does not call.
- **The device is checked** (`unusableVulkanDevice()`) by `VulkanTarget::create()`
  and `Vulkan::init()`, each before its first Vulkan call (the application makes
  the target first, and `init()` builds pipelines for its formats), in this order:
  volk loaded for its instance (`volkGetLoadedInstance()`) and its device
  (`volkGetLoadedDevice()`), which reads volk's own state and calls nothing, so a
  second volk in the program, whose pointers are null, is never called through;
  then Vulkan 1.3's entry points loaded (`vkCmdBeginRendering`, `vkCmdEndRendering`).
  That last one is what catches an instance made below 1.3 (vk-bootstrap's default
  is 1.0) on a 1.3 driver: the device's Vulkan is the instance's `apiVersion`, the
  loader gives volk no 1.3 function, and below 1.1 the instance's
  `vkGetPhysicalDeviceFeatures2` is a trampoline into a null dispatch entry, so it
  comes before any query of the physical device. Then the physical device at Vulkan
  1.3, `dynamicRendering` and `shaderDemoteToHelperInvocation` supported, and
  `dualSourceBlend` only where `dualSrcBlend` is supported. A refused target prints
  one line (`gweni: VulkanTarget: cannot use the device: ...`), keeps the images it
  had and returns false; a refused `init()` one line (`gweni: renderer::Vulkan:
  cannot use the device: the device is not Vulkan 1.3 (...)`), `deviceError()` is
  true from then on, and every hook returns without a Vulkan call, so nothing is
  drawn, cleared or read. Which features the application *enabled* neither can see;
  the validation layer reports a missing one. `tests/vulkanDevice.cpp` has each
  refusal on lavapipe: volk loaded for another device (a second one made, which
  loads volk for itself), a target made then, and an instance at `apiVersion` 1.2
  and 1.0, volk loaded for the suite's device again after each.
- **The queue.** Every renderer submits to `VulkanDevice::queue` from the thread
  that calls it, so all of that queue's submissions are made from one thread (the
  application's and gweni's). A frame's `end()` submits its uploads and draws with
  the frame's fence; `clearTarget()` submits at once, in queue order, and does not
  wait: its command buffer and fence are reused by a later clear once the fence has
  signalled (`clearCommandBufferCount()`). What still waits for the queue
  (`vkQueueWaitIdle`) is occasional: a new font atlas, an image page or layer, a
  buffer or clip-box regrow, `readPixels()`, `setTarget()` to other formats and the
  destructor; `Vulkan::queueWaitIdleCount()` counts them (Vulkan-only, not in
  `FrameStats`), and a frame loop of `clearTarget`, `updateCanvas` and
  `renderCanvas` over a settled canvas makes none (`tests/vulkanClear.cpp`).
- **The target.** `R8G8B8A8_UNORM`, rows bottom-up (sample at `(u, 1-v)`), in
  `COLOR_ATTACHMENT_OPTIMAL` between gweni's frames, sampled
  (`VK_IMAGE_USAGE_SAMPLED_BIT`). After gweni's submit the application's barrier,
  on the same queue, takes it from `COLOR_ATTACHMENT_OUTPUT`/`COLOR_ATTACHMENT_WRITE`
  to `FRAGMENT_SHADER`/`SHADER_READ` and to `SHADER_READ_ONLY_OPTIMAL`, and another
  takes it back to `COLOR_ATTACHMENT_OPTIMAL` before gweni's next `clearTarget()` or
  frame (`tests/vulkanDevice.cpp` writes its view into a combined-image-sampler
  descriptor and makes both barriers, validated).
- **Its values are premultiplied and sRGB-encoded.** Every blend is
  `(SRC_ALPHA, ONE_MINUS_SRC_ALPHA)` for the colour and `(ONE, ONE_MINUS_SRC_ALPHA)`
  for the alpha, on both backends, so a pixel holds `(c·a, a)` over a transparent
  clear and two layers their premultiplied "over"; the colour channels are what the
  old `SRC_ALPHA` alpha factor gave, byte for byte, since no factor reads the
  destination's alpha. The blending is on the encoded values, as GL blends them, so
  the application composites the target with `(ONE, ONE_MINUS_SRC_ALPHA)` on encoded
  values, e.g. after its tonemap, over its swapchain image. Over an opaque clear
  every pixel's alpha is 255. `tests/premultipliedAlpha.cpp` holds both backends to
  this: a frame of fills, rounded corners, lines and grayscale text over a
  transparent clear (`clearTarget()` stores its colour as given, so that is
  `(0,0,0,0)`, or a colour already premultiplied: `(30,30,30,0)` would add 30 to
  the scene under it), composited on the CPU over a colour `S` (`rgb + S·(1-A)`), is
  the frame drawn over `S` within 1 level per channel (measured: 1 on llvmpipe and
  lavapipe, 0 over black).
- **LCD text cannot be composited over a transparent clear**: each channel has its
  own coverage (`SRC1_COLOR`) and the alpha their mean (`ONE, ONE_MINUS_SRC1_ALPHA`),
  so no single alpha composites it. Draw it over an opaque clear, or keep grayscale
  text (the default).

### The Vulkan window

An interactive run on Vulkan (`OpenGLCore --renderer vulkan`, ControlTest without a
capture) gets its `app::Device` from `openVulkanWindowDevice`
(`source/app/vulkanWindow.cpp`): a GLFW window with no client API
(`GLFW_NO_API`, `GLFW_SCALE_TO_MONITOR` as a GL window), a `VulkanDevice` made with
the instance extensions `glfwGetRequiredInstanceExtensions` names and
`VK_KHR_swapchain`, the window's surface (`glfwCreateWindowSurface`; GLFW opens the
same `libvulkan.so.1` volk does), and a FIFO swapchain of `B8G8R8A8_UNORM` (or
`R8G8B8A8_UNORM`) images, UNORM as a GL window's default framebuffer is, with
`TRANSFER_DST` and `TRANSFER_SRC` usage. The library has no swapchain in it:
renderer::Vulkan draws into the device's `VulkanTarget` as in a capture, the target
kept at the framebuffer's size, and showing a frame is the application's.

**One loop, three steps.** `Device::runWindowLoop(canvas, renderer, options, frame)` is
the loop both apps run on either backend (GL: `app::runWindowLoop`, the browser's
included), on `input::GlfwLoop`, idle by default ("Threads, posts and the idle loop").
On Vulkan a frame is `beginWindowFrame()`, then `frame()` (update, clear, render,
which submits the renderer's frame) and `presentWindowFrame()`; when
`beginWindowFrame()` says the window is minimised the loop draws nothing and waits in
`glfwWaitEvents()`, and a frame not shown (an out-of-date acquire) marks the canvas
(`redraw()`), so the next iteration draws it.
`presentWindowFrame` waits for the frame in flight two frames back (its command
buffer, fence and acquire semaphore), acquires an image, and records: the target to
`TRANSFER_SRC` after the renderer's draws, the image to `TRANSFER_DST`, one
`vkCmdBlitImage` of the target turned over (the target's rows are bottom-up, GL's;
the image's top-down, as the window shows it), `NEAREST` and one to one, so every
pixel is copied as it is (RGBA8 into the 8-bit image, swizzled), the image to
`PRESENT_SRC` and the target back to `COLOR_ATTACHMENT_OPTIMAL` for the next frame's
draws. The submit waits for the acquire's semaphore at the transfer and signals the
image's own semaphore, which the present waits for; one per swapchain image, so it is
free again by the time the image is acquired again. On one queue every barrier is
ordered after the renderer's submits, so the blit reads the finished frame and the
next frame draws after the blit. With a `pixels` argument the presented image is
also copied into a host-visible buffer after the blit, which is how ControlTest's
`--window-test` reads back what was presented.

**Recreate.** The swapchain is made again in `beginWindowFrame`, after
`vkDeviceWaitIdle` (nothing in flight uses an old image, view or semaphore), when the
framebuffer is another size than the target (GLFW's framebuffer-size callback has
already run `fitCanvasToWindow`: the renderer's view and the canvas are the new size,
the content scale applied), and when an acquire or a present returned
`VK_ERROR_OUT_OF_DATE_KHR` (nothing acquired: the frame is not shown) or
`VK_SUBOPTIMAL_KHR` (shown, then made again). The target is made again first if the
size changed; the new swapchain is made with the old one as `oldSwapchain`, at the
surface's `currentExtent`. A frame between the surface changing and the recreate
blits the part of the target both share and clears the rest of the image to black.
Under Xvfb, lavapipe's X11 WSI answers each resize with one `VK_SUBOPTIMAL_KHR`.

**Minimise.** While the window is iconified (`GLFW_ICONIFIED`: on X11 the framebuffer
keeps its size) or its framebuffer is 0x0 (Windows), `beginWindowFrame` returns false:
no frame is drawn, nothing is acquired or presented, no swapchain is made at 0x0, and
the loop sleeps in `glfwWaitEvents` until the restore's events come. A frame begun
just before the window was iconified is dropped by `presentWindowFrame`
(`WindowStats::dropped`) rather than presented to the unmapped window.

**`window_vulkan`.** ControlTest's `--window-test <dir>` drives that loop one iteration
at a time (with `glfwWaitEventsTimeout` while minimised, so the script goes on), on the
stepped clock and with no input callbacks, so what it shows depends on the window's
sizes alone: it presents at `--size`, resizes itself (`glfwSetWindowSize`) to 5/4 and
4/5 of it and back, iconifies and restores (`glfwIconifyWindow`, `glfwRestoreWindow`),
reads back the image presented at each size and after the restore, and prints the
swapchain's counts (`Device::WindowStats`). `tests/windowVulkan.cmake` runs it under
`xvfb-run -a` and `gweni_test_wm` (`tests/vulkan/testWindowManager.cpp`): Xvfb has no
window manager, and without one an iconify (an ICCCM `WM_CHANGE_STATE` message to the
root) does nothing, so the test window manager unmaps the window and sets its
`WM_STATE` to iconic, which GLFW reads as iconified. The five images must be byte for
byte `--headless` captures at their sizes, every resize must have recreated the
swapchain, and the iconified half second must draw and present nothing. Under Xvfb the
content scale is 1; the scale path in a window is `fitCanvasToWindow`'s, the same as
GL's, and a real HiDPI display is not tested.

### Vulkan's counters and pixels against GL's

Two tests hold a Vulkan run of the apps to the GL run of the same tree
(`tests/backends.mjs`, run on node, labels `gpu` and `vulkan`):

- **`backend_counters`**: every `gweni_bench` scene at N=50 for 3 frames, every
  `ControlTest --list` control with `--headless --stats` (one process each, Demo
  included) and `OpenGLCore --headless --frames 3 --stats`, on both backends: every
  counter of every frame and summary line must be the same, slots written, uploads
  and their bytes, atlas uploads, draws, text draws, regrows, the change, render,
  layout, measure, z and hit-test counts and the live ids. They are counted by the
  core, so a difference is the core taking another path on one backend (a hook
  reporting another limit, a frame the backend made the core redo). Left out, with
  the reason in the script's `EXCLUDED`: the times, the bench's `allocs*`/`alloc_bytes*`
  (C++ allocations in a frame, which count the backend's own: Vulkan's command
  recording and the validation layer's in the flush, its target resized in the input
  phase of `resize` and `scale`, the atlas textures it makes for text laid out at a
  new scale in their render phase) and the summary's `renderer=`/`device=`. It also
  checks, on Vulkan, that every settled frame (a ControlTest frame after the first
  that changed and rendered no control, every measured frame of the `idle` scene)
  writes and uploads nothing.
- **`backend_pixels`** and **`backend_pixels_scale200`**: `ControlTest --headless
  --shot-all` and the hero (`OpenGLCore --headless --demo ShowcaseContainersDemo
  --screenshot`, as `tools/capture_samples.sh` takes it), at scale 1 and 2, on both
  backends, every PNG compared by `tests/web/pngdiff.mjs` (the browser's own bound
  is that script's too): no channel of any pixel more than 1 from GL's, and at most
  0.01 % of a PNG's pixels differing at all. On a failure it keeps its `mktemp -d`
  directory, with `diff/<name>.diff.png` (GL, Vulkan and the difference side by side)
  for each PNG over the bound.

**The bound is measured.** The feature's ceiling is 2 and 0.5 %; the bound is the
measurement rounded up (2026-11-09, lavapipe against llvmpipe, Mesa 23.2.1, the 51
`--shot-all` PNGs and the hero): at scale 1 two PNGs differ, in 9 pixels (the worst
TextSizesDemo, 0.003 %), at 1.5 five, at most 0.002 %, at 2 36 of the 52 in 1 to 82
pixels, at most 0.007 % (LabelMultilineDemo); every one by 1. They are edge pixels
of SDF glyphs (at scale 2 up to 8 pixels of a glyph's horizontal stroke on one row),
where a value lands on an 8-bit tie and the two drivers round it apart; no gradient
row differs. Some
are the blend's: one pixel is `109,114,142` on GL and `109,115,141` on Vulkan, half
coverage of `192,202,245` over `26,27,38`, so G and B are exactly 114.5 and 141.5 and
come out rounded in opposite directions, which no alpha a level off would give.
Others move every channel by 1, as a coverage a level apart would. Spelling
`smoothstep` out, as `mix()` is below, changes none of them, so no shader change
removes them. There are more at scale 2, where the skin's 11 px text is in the SDF
range.

The first measurement was not within the ceiling: up to 0.875 % of a page differed
(ShowcaseContainersDemo, TreeControlDemo 0.732 %, ShowcaseButtonsDemo 0.572 %), all
by 1, on two rows of every vertical gradient (style 4, a TreeControl node's, a
Button's) and the text over them. Reading the operands back as bits showed the
gradient's `t` the same on both and `mix(VertexColor, vColor1, t)` not: Mesa's GLSL
compiler and lavapipe (from glslang's `FMix`) lower `mix()` to different arithmetic.
Of ButtonDemo's 1 510 gradient pixels where the result differed, GL's was
`a + (b - a)*t` in 1 315 and Vulkan's `a*(1 - t) + b*t` in 1 268, and on a row where
the value falls on an 8-bit tie the two round apart. Written out in either form, each
was bit-identical on both backends. The shared fragment bodies now spell it out as
`a + (b - a)*t` (`lerp()` in `shaders/primitive.frag.glsl` and `text.frag.glsl`), so
every backend computes the same, and GL's own pixels did not change (every
`--shot-all` PNG and the hero, and `docs_samples`, byte for byte). A `mix()` in a
shader body is a tie waiting to happen; use `lerp()`.

**Style 4's gradient is an exact integer level per row.** `lerp()` made both backends
compute the same expression, not the same operands. Row r of an H-device-px rect
(counted from the top colour's edge) has its centre at `t = (2r+1)/(2H)`, so its exact
value is a tie, x.5 of a level, wherever `(bottom-top)*(2r+1)/(2H)` is a half-integer:
an odd difference over an odd height on the middle row, a difference of 3 at H 3 or
16 at H 16 on every row. A float gradient handed to the framebuffer's UNORM conversion
lands exactly on such a tie, and there one ulp decides the level. #289's first
ThemeEditorDemo showed it: ButtonNormal `#3D59A1 -> #2C3D6B` over 15-unit headers puts
their middle row's red on 52.5, and 1 950 pixels of it (0.635 %, `backend_pixels`
failed) were 53 on GL and 52 on Vulkan, not even whole rows, since the error moved
along x. The ulp was the interpolated `vLocal`'s, which llvmpipe and lavapipe
interpolate a little differently: the top colour made exact changed nothing, `t`
made exact from the row took the difference to 1 pixel. So `primitive.frag.glsl`
(`gradientRow()`, `gradientLevel()`) works the level out in ints: the row is
`floor(vLocal.y + vHalf.y)` (r + 0.5 at a pixel centre, so an interpolation error
under half a pixel cannot move it), H is `int(2*vHalf.y + 0.5)`, the colours' bytes
are `ivec4(c*255 + 0.5)` (exact: the vertex shader unpacks byte/255), and each channel,
alpha included, is

    (top*2H + (bottom-top)*(2r+1) + H) / (2H)

the row centre's value rounded half up, the dividend non-negative and under 2^24. The
division is a float quotient of the two exact operands, at most a level off, put right
with two integer compares: an integer division of each channel took llvmpipe 6.4 %
more instructions in a frame of `gweni_bench`'s `idle` scene, this takes 2.9 %. The
level then goes through `roundedRect()` (border, edge coverage) and the blend as
before, so every backend, GL, GLES, Vulkan and WebGL, writes the same level on every
interior pixel of a gradient whatever its float arithmetic (`tests/gradientRows.cpp`
holds every row of heights 1 to 100 to the formula, at scales 1 and 1.5). GL's own
pixels moved by 1 where its float had rounded a tie down (about half of them), where
it had left a row uneven along x, and where a pixel blends the fill (a corner arc, a
translucent surface), whose fill is now its exact level rather than a fraction off
it; `docs/images/` was regenerated with it. Style 6 (`drawBilinearRect`) takes the
row's exact `t` (`gradientT()`) for its y direction; its x direction is still
interpolated, since an exact one needs all four corner colours passed flat.

## OpenGLCore renderer (retained model)

`source/platforms/renderers/OpenGLCore/openglCore.cpp` implements the retained model
on an OpenGL 3.3 core profile, as `SlotRenderer`'s GL backend: the core above packs
and diffs the slots, and OpenGLCore holds the buffers, textures, vertex arrays, the
two programs and the draws. What follows describes both together:

- **One GL subset.** Every GL call and every line of GLSL keeps to what GL 3.3 core,
  GLES 3.0 and WebGL 2 all have, so one code path serves a desktop context, a GLES
  one and the browser. That rules out what llvmpipe's 4.5 used to let through behind
  the 3.3 request: no direct state access (`glCreate*`, `glProgramUniform*`,
  `glVertexArray*`; objects are `glGen*`'d and bound to be edited, and a uniform is set
  with `glUniform*` in the program in use), no buffer textures, no `gl_PrimitiveID`,
  no `texture2D`, no `glGetTexImage` or `glGetTexLevelParameteriv` (a texture is read
  back through a framebuffer it is attached to, `OpenGLCore::readTexture`, and its
  format seen there, `textureChannelBits`), no `glClearDepth` (the tests leave the
  clear depth at its default 1), `glReadPixels` only as `GL_RGBA`/`GL_UNSIGNED_BYTE`,
  textures with a sized internal format that matches their data (`GL_RGB8` for RGB
  images), and a buffer is only ever bound to one target (the vertex buffers to
  `GL_ARRAY_BUFFER`, the quad index buffers to `GL_ELEMENT_ARRAY_BUFFER`), as WebGL
  requires. Two things beyond it are used where the context has them, found by
  `init()` (`OpenGLCore::glCapabilities()`, from `GL_VERSION` and the extension list):
  `glMultiDrawElements` for a chunk's ranges, the text's and the primitives' (core in GL 3.3; on GLES the
  `GL_EXT_multi_draw_arrays` one, `glMultiDrawElementsEXT`, whose entry point the GLES
  tree gets from `eglGetProcAddress`, since `libGLESv2` exports only the core ones;
  without it, each range of a draw is a `glDrawElements` of its own, which draws the
  same pixels and counts the same `FrameStats`; `GWENI_NO_MULTI_DRAW=1` at
  construction, or `setUseMultiDraw(false)`, takes the loop where the context has it
  too, `tests/textDrawLoop.cpp` and `tests/primitiveDrawLoop.cpp`), and dual-source blending for LCD text (core in GL
  3.3, `GL_EXT_blend_func_extended` on GLES). Without dual-source blending the text
  program has no second output and the LCD modes are grayscale: `OpenGLCore` answers
  `SlotRenderer::lcdTextUnavailable()` with why, `setTextAA(LcdRGB/LcdBGR)` (and a
  `GWENI_TEXT_AA=rgb|bgr` read at construction, which `init()` re-applies through
  `applyLcdTextSupport()`) leaves the mode `Grayscale`, and the renderer logs one
  warning the first time an LCD mode is asked for (`LCD text needs dual-source
  blending (GL_EXT_blend_func_extended), which this context does not have, using
  grayscale`), never again from that renderer. `GWENI_GL_NO_DUAL_SOURCE=1` at
  construction makes `init()` take any context to have none, so the fallback is
  checked in every tree (`tests/noDualSource.cpp`).
- **The GLES tree.** `./generate.sh linux gles` (`GWENI_GL_ES=ON`) builds `OpenGLCore`,
  the examples, the tests and the bench against `<GLES3/gl3.h>` (with
  `<GLES2/gl2ext.h>` for the extensions' enums) and `libGLESv2`, with no glew, so a
  call newer than GLES 3.0 does not compile. The choice is made in one header,
  `include/gweni/platforms/renderers/glApi.h`, which every file calling GL includes
  (`GWENI_GL_ES` is a public compile definition of `gweni`, and Emscripten defines it
  by itself there); freetype-gl includes no GL header at all (a gweni patch), and
  `GLFW_INCLUDE_NONE` keeps `<GLFW/glfw3.h>` from bringing the desktop `<GL/gl.h>`
  back. The examples' context (`source/app/device.cpp`) is GLES 3.0 there: the
  surfaceless EGL one binds `EGL_OPENGL_ES_API` with an `EGL_OPENGL_ES3_BIT` config,
  and a window asks GLFW for `GLFW_OPENGL_ES_API` 3.0; `app::initGL` loads
  nothing (glewInit on desktop). In every tree `initGL` checks a window's framebuffer,
  and `createFramebuffer` the offscreen one, for a 24-bit depth buffer, failing with one
  line if it has less: `OpenGLCore` spreads its 65536 z values over the depth range. On
  Mesa's llvmpipe the GLES 3.0 context has both `GL_EXT_multi_draw_arrays` and
  `GL_EXT_blend_func_extended`, so it draws through the same calls as the desktop
  trees and its tests, `docs_samples` byte for byte, pass as theirs do;
  `tests/glslDialects.cpp` compiles the ES bodies there natively and skips the
  `#version 330 core` ones a GLES context cannot compile.
- **In the browser.** The web tree (`./generate.sh web`) compiles the same `OpenGLCore`
  against Emscripten's `<GLES3/gl3.h>` (`glApi.h` defines `GWENI_GL_ES` under
  `__EMSCRIPTEN__`) and links Emscripten's WebGL 2 library. A context there is WebGL 2
  on the page's `#canvas`, made by `emscripten_webgl_create_context`
  (`app::initEglContext`, `GWENI_APP_WEBGL`). Its `GL_VERSION` reads `OpenGL ES
  3.0 (WebGL 2.0 ...)`, so `init()` takes the ES dialect as on the GLES tree. There is no
  multi-draw (`OpenGLCore` resolves `glMultiDrawElementsEXT` only through EGL, in the GLES
  tree) and no `GL_EXT_blend_func_extended` (WebGL's is `WEBGL_blend_func_extended`, which
  `OpenGLCore` does not use yet), so the primitive and text draws loop and LCD text is grayscale. In the
  build container the context is ANGLE on Chromium's SwiftShader, a CPU rasteriser
  like llvmpipe but another one, so its pixels are close to the native GLES tree's, not
  the same (see "The browser against native" below).
  A capture is one blocking `main`: it renders into the offscreen framebuffer and
  reads it back with `glReadPixels`, which WebGL does synchronously, so it needs no
  main loop. The interactive window is emscripten-glfw's (Emscripten's
  `contrib.glfw3` port) on the same `#canvas`, with a WebGL 2 context of its own
  (`app::initGlfwContext`: `GLFW_CONTEXT_VERSION_MAJOR` is the WebGL version there;
  24 depth bits, no alpha, so nothing behind the page shows through a translucent
  blend, no stencil, no multisampling). A browser cannot run a blocking loop and still
  draw or deliver input, so `app::runWindowLoop`, the one loop both apps' windows
  run, is `emscripten_set_main_loop_arg` there: one callback per animation frame, each a
  `glfwPollEvents()` (where emscripten-glfw applies a resize; input arrives between
  callbacks) and, when the canvas has work or a post asked for a frame, the frame
  (`updateCanvas`, `glClear`, `renderCanvas`, as natively, where the loop adds the swap
  and the poll); a callback with nothing to do returns at once (`input::GlfwLoop`,
  "Threads, posts and the idle loop"). It never returns, and simulating the
  infinite loop unwinds `main`'s stack before the first frame, so the frame holds only
  heap objects (the canvas) and statics (the GLFW translator). The browser presents
  the canvas after each callback; emscripten-glfw's `glfwSwapBuffers` only logs that it
  is not implemented, so the web frame does not call it.
- **What the browser lacks, and what it maps to.** Each is said once on stderr (the
  page's output panel), never silently, or maps to the browser's own equivalent
  (`source/platforms/crossPlatform.cpp`):
  - the cursor: `platform::setCursor` sets the CSS `cursor` of the page's canvas
    (`Module.canvas`), `default`, `text`, `ns-resize`, `ew-resize`, `nwse-resize`,
    `nesw-resize`, `move`, `not-allowed`, `wait` or `pointer` for each `cursor::` kind;
  - the file dialogs: one line saying the web build has none, and `fileOpen`,
    `fileSave` and `folderOpen` return cancelled;
  - the clipboard: the browser's in the interactive page (see "The clipboard" below);
    in a headless page capture an in-process buffer, said once when it is first used;
  - LCD text: no dual-source blending, so grayscale, with the one warning of "GLES
    tree" above.

  Touch and an input method are the page's own listeners' (see "Touch and the input
  method" below), not emscripten-glfw's one-finger mouse. Building for wasm32 also showed two struct layouts that only agreed on
  x86-64 by luck, both fixed: freetype-gl's `vertex_buffer_t` with and without
  `FREETYPE_GL_USE_VAO` (now gone: freetype-gl has no VAO and one `vertex_buffer_t`
  in every tree), and
  `json.h`'s `returnValue<uint64_t>`, which on x86-64 was the `size_t` specialisation.
- **The browser against native.** The web tree's `web_*_native` tests
  (`tests/web/native.cmake`, run by `tests/web/native.mjs`) hold the browser to the
  native GLES tree of the same build type, `GWENI_NATIVE_REFERENCE_DIR` (which
  `./generate.sh web` sets): they run the native exes themselves, each under the
  `render` lock through `mm` when it is on `PATH`, and fail, naming the path and the
  commands, when the tree is not built. Layout and change tracking are the same code on
  every backend, so they are held to identity: every `--dump-bounds` listing at scales
  1, 1.5 and 2 (`web_bounds_native*`), and every `--stats` counter of every control and
  of OpenGLCore, times left out (`web_stats_native`), the draws' loops included,
  since a loop of `glDrawElements` counts as the one multi-draw it replaces (and both
  paths build the same ranges, with one gap and cap). Inside the
  browser two page loads give the same bytes (`web_controltest_determinism`, through
  `tests/determinism.cmake`). Pixels are held to a tolerance (`web_pixels_native` at
  scales 1 and 2, `tests/web/pngdiff.mjs`): per PNG, no channel more than 2 off and at
  most 0.1 % of the pixels more than 1 off. Pixels 1 off are not counted: two
  rasterisers round a blend or a float-to-8-bit conversion differently, on a text or
  gradient pixel near a rounding boundary, up to 10.5 % of a text-heavy page
  (LabelMultilineDemo), and no shader can remove that. What is counted measured 0.021 %
  at worst (`native.cmake` has the table), against a ceiling of 2 and 0.5 %: a PNG
  over it is a bug to find, not a bound to widen. Leaving the 1-off pixels out of the
  count (and ImagePanelDemo at scale 1 out until #418) was the user's decision on
  #382, since no shader can meet the first bar, which counted every differing pixel.
  Getting there took five shader
  changes, each something GL leaves to the implementation, which had put 14 demos up
  to 82/255 apart at icon edges and 78/255 at SDF-text ones:
  - the checkmark and chevron (icon kinds 0 and 1) take their anti-aliasing width as
    one device pixel in the stroke's units, not `fwidth(d)`: a derivative of a value
    that is not linear is computed fine or coarse, per 2x2 block, as the GL likes. Their
    `vLocal` is rounded to the multiple of 0.5 it is at every pixel centre (the quad's
    corners are whole px), so its interpolation error, which depends on the rasteriser
    and on where the quad is, does not move a level at the stroke's edge either;
  - SDF text's edge width is the field's change per texel (`1/(2*kSdfSpread)`) times
    `texCoord`'s screen gradient in texels, not the sampled field's own gradient, for
    the same reason; `texCoord` is linear over the quad;
  - the SDF field is filtered in the shader, bilinearly in float from four
    `texelFetch`es, not by the texture unit, whose weights keep a few bits of the
    implementation's choosing, which the narrow edge multiplied by up to ten;
  - text quads are put on a 1/16 px grid in the vertex shader, the coarsest sub-pixel
    grid GL guarantees (`GL_SUBPIXEL_BITS` is at least 4), so no rasteriser snaps them
    further: an SDF glyph's pen is fractional, and each rasteriser's own grid moved the
    field by up to 1/32 px, 10/255 at an edge.

  - an image (style 2) is filtered in the shader, from mip levels made on the CPU
    ("Images: mip levels on the CPU, filtered in the shader" below), not through
    `glGenerateMipmap`'s levels and `textureGrad`, whose downsampling filter, LOD and
    trilinear weights are the implementation's: ImagePanelDemo, minified 8.96 times,
    was 4 off on one pixel at scale 1 and left out of the comparison until #418; it is
    now byte-identical at scales 1, 1.5 and 2.

  No PNG is left out. The comparator is `pngdiff.mjs`, which
  needs node alone, so another backend held to the first within a tolerance (the Vulkan
  feature) can share it; a PNG over the bound gets an expected | actual | difference
  image beside it.
- **The shaders' dialect is chosen at run time.** Each stage is one body shared by
  every dialect, and by the Vulkan backend ("renderer::Vulkan" below): a file of its
  own in `source/platforms/renderers/shaders/` (`primitive.vert.glsl`,
  `primitive.frag.glsl`, `text.vert.glsl`, `text.frag.glsl`), embedded in the library
  at build time (`cmake/embedFile.cmake`). `OpenGLCore::shaderSource` puts a header in
  front: `#version 330 core`, or for an ES context `#version 300 es` with `precision highp`
  for `float`, `int`, `sampler2D` and `usampler2D` (ES's fragment defaults, mediump
  int and lowp samplers, would not give the desktop bytes), plus the clip-box
  texture's width (`CLIP_COLUMNS`) and, for the text program with dual-source
  blending, `GWENI_DUAL_SOURCE` (and on ES `#extension GL_EXT_blend_func_extended`),
  then GL's prologue: what a body leaves to its backend, each file's header listing
  it. That is the uniforms (`projection`, `slotBase`, the samplers, `textMode`,
  `textContrast`, found by name), `VERTEX_ID` (`gl_VertexID`) and
  `CLIP_SPACE_TO_API(p)` (nothing on GL).
  The bodies use no implicit conversion and nothing else GLSL ES 3.00 lacks:
  `tests/glslDialects.cpp` compiles and links every program as ES 3.00 in the desktop
  context (`GL_ARB_ES3_compatibility`), and without its dual-source output.

- One vertex buffer (`m_vertexBuffer` / CPU mirror `m_vertexes`), drawn over one
  **static 16-bit quad index buffer** (`m_quadIndexBuffer`): `kSlotsPerChunk` (16383)
  quads of `v, v+1, v+2, v+1, v+3, v+2` with `v = i*4`, filled once by `init()`. A
  slot's indices never change, so there is no index mirror and no index upload. Text
  has its own freetype-gl-backed vertex buffer (`m_textVertexes`), drawn the same way
  over a second static buffer (`m_textQuadIndexBuffer`) of freetype-gl's glyph quads,
  `v, v+1, v+2, v, v+2, v+3`: its quads go round their corners, so each path keeps
  the diagonal its quads were always split along.
- **A primitive id is a fixed slot in the vertex buffer**: its vertices live at `id*4`
  (a quad). `generatePrimitive()` pulls a free id from a bank
  (`getPrimitiveId`, `include/gweni/primitiveIds.h`) and grows the CPU buffers.
- **Chunked draws.** A 16-bit index of `id*4` cannot reach past slot 16383, so the
  slots are drawn in chunks of at most `kSlotsPerChunk`: chunk `c` has a vertex array
  of its own (`primitiveVertexArray(c)`, made on first use) whose attributes start at
  slot `c*kSlotsPerChunk`'s first vertex, and is one `glDrawElements` of its slots'
  `count*6` indices from the start of the static buffer, in ascending slot order, so
  blending and depth are those of one draw over the whole buffer. Today's scenes are
  one chunk, one draw. The glyph slots are chunked alike (`textVertexArray(c)`; see
  "One text draw per font atlas" below). 16383 rather than 16384 keeps the largest index at 65531:
  WebGL 2 always restarts the primitive at `0xFFFF`. No `glDrawElementsBaseVertex` and
  no 32-bit indices, so this holds on GLES and WebGL. `GWENI_INDEX_CHUNK_SLOTS=<n>`
  (read at construction; `setIndexChunkSlots()` in tests) makes the chunks `n` slots,
  which must draw the same pixels; `controltest_index_chunks` checks every
  `--shot-all` PNG and the hero `--screenshot` byte for byte at 64, and
  `tests/indexChunks.cpp` slots past 16383, chunks of 1 to 5 slots, and text runs
  split between chunks, hidden and shrunk.
- **Only the slots that can show are drawn** (#431, #508). A slot can show when its
  style is not 0; `hidePrimitive` and `releasePrimitive` set it to 0, and a slot the
  mirror grew by is 0 until drawn. The mirror never shrinks, so before, every frame
  drew every slot up to its peak: a hidden page's slots and the ids a deleted tree gave
  back each went through the vertex shader as 4 vertexes that made nothing.
  `SlotRenderer` keeps a bit per slot (`m_visibleSlots`) and, per chunk
  (`m_primitiveChunks`, a `PrimitiveChunkSlots`), how many of its slots can show and
  the `ChunkDraw` it is drawn with: its **runs** of slots that can show, a gap of
  fewer than `primitiveRangeGap()` (`kPrimitiveRangeGap`, 2) hidden slots drawn with
  the runs around it, and at most `maxPrimitiveRanges()` (`kMaxPrimitiveRanges`, 16)
  ranges, the smallest gaps (the leftmost of equal ones) merged past that.
  `flush()` skips a chunk with none, and the pixels are those of the whole chunk (a
  style-0 slot makes no fragment, the ranges are in slot order, and each index is
  still `slot*4+k` from the chunk's first slot, so `gl_VertexID >> 2` and `slotBase`
  are unchanged). The bits are brought up to date from the dirty slots alone, before
  the upload clears them (`updateSlotVisibility`): every write that changes a slot's
  bytes (a `draw*`, a hide, a show, a release, a quad collapsed out of range, a scale
  or font change redrawing it) marks it for the upload anyway, so this costs O(slots
  changed), with no scan of the mirror. A bit that changes marks its chunk's ranges
  stale, and a stale chunk's are built again (`buildPrimitiveRanges`, a word at a
  time over its at most 256 words) only when it is drawn; `setIndexChunkSlots()`
  recounts the chunks from the bits and `setPrimitiveRangeLimits()` (or
  `GWENI_PRIMITIVE_RANGES=<gap>,<cap>` at construction: two unsigned decimal counts
  that fit a `size_t`, the cap at least 1, anything else reported on stderr and left
  out; `gweni_bench --range-gap/--range-cap` override it one limit at a time) marks
  them all stale. So a
  frame that shows or hides nothing builds no range list
  (`FrameStats::primitiveRangeBuilds`), whatever else it writes.
  `FrameStats::primitiveSlotsDrawn` is the slots the ranges cover,
  `primitiveRanges` the ranges, `drawCalls` the chunks drawn (one each, multi-draw or
  loop), and `GWENI_UPLOAD_STATS=1` prints `N of M primitive slots drawn in R ranges
  (B chunks' ranges built)`; `gweni_bench` reports them as `primitive_slots_drawn`
  and `primitive_ranges`. The slots the sorted pass draws are left out of these ranges
  ("Translucent slots: the sorted pass"), and a gap holding one is never merged, so
  while the pass is active a chunk can hold more than the cap's ranges: one more per
  island of sorted slots in it (one more draw each on Vulkan and without multi-draw). Slots are not moved (see "free-slot compaction" under "Not
  yet done") and ids are handed out lowest first, so before the runs, when a chunk's
  draw ended at its last shown slot, a control that took a slot after the rest (a
  hover surface, a newly shown page) held every hidden slot below it in the draw.
  At 1024x768 (`GWENI_UPLOAD_STATS=1`; the slots that can show counted with
  `GWENI_PRIMITIVE_RANGES=1,100000`, which merges and caps nothing):

  | | up to the last shown slot (#431) | the runs (#508) | slots that can show |
  | --- | --- | --- | --- |
  | `ControlTest --control TabControlDemo` | 46 of 52 | 30 of 52, 5 ranges | 23, in 12 runs |
  | `--control Demo` | 3726 of 4158 | 311 of 4158, 16 ranges | 240, in 67 runs |
  | `Demo`, after `--click 72,85` (Buttons & toggles) and `--click 70,66` (back to Containers & data) | 4174 of 4174 | 337 of 4174, 16 ranges | 260, in 71 runs |

  The limits were measured, not guessed, in the release tree under `render` and
  `quiet` with `gweni_bench --scene hidden-gaps` (N Buttons, all hidden but every
  (K+1)-th, so its slots are runs of 1 between gaps of K), N=16000, each gap left a
  range of its own (`--range-gap 0`) or every gap merged into one range, with
  multi-draw and with the loop (`GWENI_NO_MULTI_DRAW=1`); `flush_us` medians of the
  quietest paired run:

  | gap K | ranges kept: loop / multi-draw | gaps merged, one range: loop / multi-draw |
  | --- | --- | --- |
  | 1 (8000 ranges) | 7035 / 4714 | 6519 / 4730 |
  | 2 (5334 ranges) | 4674 / 3566 | 5951 / 5093 |
  | 3 (4000 ranges) | 2913 / 1776 | 3780 / 3369 |

  A hidden slot drawn costs about 0.15 µs on llvmpipe, a range about 0.02-0.07 µs
  with multi-draw and 0.1-0.3 µs more in the loop, so merging pays only for a gap of
  1, and only in the loop: `kPrimitiveRangeGap` is 2. The cap of 16 bounds a chunk's
  loop of `glDrawElements` (the web's draw, which has no multi-draw: one G and R for
  every path, so `web_stats_native`'s counters match the GLES tree's) and costs
  little where it bites: Demo draws 337 slots in 16 ranges against 300 in 31
  uncapped. With K=15 the cap of 16 drew 15760 of 16000 slots in about 2670 µs,
  against 1000 slots in 1000 ranges in about 490 µs uncapped (multi-draw), a case no
  UI makes. `gweni_bench --scene hidden-pages --n 10000` (K=10 hidden pages of N
  Buttons between a header and a footer row built before and after them, 40 shown)
  is the case the runs are for: in the release tree, 6 runs each (pooled medians,
  `render` and `quiet`), the whole mirror (`--draw-slots every`) drew 10050 slots in
  `flush_us` 593 + `gpu_us` 242, the runs 40 slots in 2 ranges in 104 + 244, 57 %
  less; the draw up to the last shown slot drew the same 10050 as the whole mirror
  and, in #508's go/no-go measurement on a busier host, took about as long (`flush_us`
  + `gpu_us` 1833 µs, the whole mirror 2042, the runs 1030). The saving is all in `flush`: llvmpipe runs the vertex work of
  the draw on the calling thread. `bench_scaling` pins both counters for
  `hidden-pages`, whose shown part is fixed (they follow the shown slots, so in the
  other scenes they grow with N). `tests/indexChunks.cpp` checks the counts against a
  model of its own and that every frame draws the pixels of the whole mirror
  (`setDrawEveryPrimitiveSlot`): a hidden middle chunk, a hidden tail, a hidden run
  inside a chunk whose last slot shows (800 of 1000 slots in 2 ranges), a 1-slot gap
  merged, 22 runs capped to 16, released top ids, a regrow, a new chunk size, and no
  range list built by a settled frame or one that only recolours a slot;
  `tests/primitiveDrawLoop.cpp` (`gl_only`) that the loop draws what multi-draw draws.
- **What lies wholly outside its clip box is not drawn** (#570). The clip box is a
  test in the fragment shaders, not a scissor, so a quad on the framebuffer but
  outside its box (a row scrolled out of a ScrollControl's viewport that still lies on
  the window, a Window dragged part out of its parent, an overflowing tab strip) was
  rasterised in full every frame, settled ones included, the whole shader body run for
  each of its fragments before the clip test discarded it. `SlotRenderer` now leaves
  such slots and runs out of the draws, decided when they are written, with nothing
  done per frame:
  - **A primitive slot.** Every primitive draw (`drawFilledRect`, `drawRoundedRect`,
    `drawIcon`, `drawArc`, `drawLine`, `drawGrid`, `drawTrapezoid`, `drawBilinearRect`, `drawCheckerRect`, the
    image draws) writes its 4 vertexes and its clip box, then calls
    `cullOutOfRangeQuad` and `cullClippedQuad`: the slot is culled when the bbox of
    the 4 written corners is wholly outside the box (`x1 <= box.x0 || x0 >= box.x1
    || y1 <= box.y0 || y0 >= box.y1`, the shader's half-open test at pixel centres,
    so nothing the shader would keep is dropped) or the box is empty. A line's
    corners are its quad's, so its caps and anti-aliased rim are in the test, not
    only the segment. The decision is a bit per slot (`m_clipCulledSlots`, set and
    cleared as the slot is drawn, cleared by its release), and a slot can show when
    its style is not 0, its quad has area (`quadBounds(...).hasArea()`, the bounds
    `cullClippedQuad` takes once: one collapsed by `cullOutOfRangeQuad` has none) **and** its bit is clear, so a culled slot leaves
    its chunk's runs through the same `updateSlotVisibility` the dirty slots go
    through. **The vertexes are not touched**: the vertex buffer holds byte for byte
    what it holds with the cull off, so a decision that flips uploads nothing (a
    resize moves a viewport past rows whose quads stay put: an earlier version that
    collapsed the culled quad's corners to 0,0, as `cullOutOfRangeQuad` does, sent
    their 128 bytes each time, `resize` 35 more upload calls and 5760 more bytes a
    frame). Since a flip can change no byte of the slot, which the flush's pass over
    the dirty slots would not see, `cullClippedQuad` brings the slot's visibility up
    to date as it flips, its vertexes already written. A hide sets the style to 0
    and a show gives it back with the bit still set, so a slot shown while culled
    stays out, and the next draw (a clip box changes only with an ancestor's bounds,
    and `onBoundsChanged` marks the subtree under it, so the slot is drawn again)
    decides afresh. A culled slot that falls in a merged gap of its chunk's ranges
    (a 1-slot gap, or one merged by the range cap) is drawn there and discarded by
    the shader, as before the cull; `setDrawEveryPrimitiveSlot` draws every one.
  - **A text run, whole.** `renderText`'s layout keeps the span of the glyph corners
    it writes, in whole px from the run's position (`m_textRunBounds`: the floor of
    the lowest corner, the ceiling of the highest, which against a box's whole-px
    edges decide what the corners do; beside `m_textRuns`, so `TextRun` keeps its
    size), and a move adds the same delta to the corners and the position, so the
    span holds until the next layout. `cullTextRun` sets `TextRun::culled` from it and
    the box written into the glyphs' clip slots (`writeTextClipBoxes`) by the same
    rule, in four compares on every `renderText`, the unchanged path included (an
    earlier version scanned the run's vertexes there, `render` +17 to +31 % in
    `resize`, `scroll` and `tree-toggle`). A culled run is out of its font's draw
    list as a hidden one is (`drawnRange` is (0, 0)), so the list is rebuilt only when
    the flag flips (`markTextDrawList`); its glyph vertexes are not rewritten either,
    so `text_slots_written` is what it was. `verifyTextDrawList` and `GWENI_TEXT_DEBUG`'s
    drawn / not drawn (`culled=` on its `[mirror]` line) follow the flag. Glyphs of a
    run that is only partly clipped are all drawn, and a partly clipped quad is drawn
    whole: clamping one would move its UV, colour and SDF interpolation, which is why
    `cullOutOfRangeQuad` collapses too.
  - **Counters.** `FrameStats::primitiveSlotsCulled` (the shown slots culled now,
    `m_culledSlots`, kept from the dirty slots and as the cull's decisions flip; a
    new chunk size, `setIndexChunkSlots()`, recounts the chunks from `m_visibleSlots`,
    which leaves the culled slots out already, and needs no recount of them; a quad
    collapsed by `cullOutOfRangeQuad` has no area either but is not counted) and
    `textRunsCulled` (the shown runs with glyphs culled now). They are
    **sizes**, not work: `primitive_slots_culled=` and `text_runs_culled=` in
    `gweni_bench` (in `bench/scaling.cmake`'s `UNCHECKED` and `tools/bench_report.py`'s
    `SIZE_COUNTERS`), `ControlTest --stats` and `GWENI_UPLOAD_STATS=1`'s line (`..., C
    culled, T text runs culled`). `backend_counters` compares them: GL and Vulkan
    cull the same slots.
  - **The switch.** `SlotRenderer::setClipCulling(bool)` (on by default;
    `GWENI_CLIP_CULL=0` at construction turns it off; `gweni_bench --clip-cull
    on|off`) decides each slot and run as it is drawn, so it holds for what is drawn
    from then on: set it before the first frame for a whole frame either way. Both
    ways draw the same pixels (`controltest_clip_cull`). `GWENI_CLIP_DEBUG`'s inset is
    applied in `makeClipBox()`, so the cull follows the inset boxes, and the depth view
    (`setViewTransform`) draws a culled quad as it drew it before, as nothing: the clip
    test is in canvas space, before the camera. (Under a turned camera a fragment just
    inside a projected edge can interpolate its canvas position an ulp past the
    corner, which the shader would keep where the corner touches the box's edge: a
    float-rounding sliver of one sample, which the cull leaves out.)
  - **Measured** with `gweni_bench --scene clipped-scroll --n 1000` (six fixed 400x200
    ScrollControls tiled 3x2 in the middle of the canvas, 1000 30-unit Button rows
    between them, each scrolled to its middle; settled frames), the same binary off
    and on. `flush` instructions (`tools/profile.sh ... -- --clip-cull off|on`, the
    profile tree; llvmpipe rasterises inside it) went from 2994.11 M to 1794.53 M with
    the primitive cull (-40.1 %) and to 904.57 M with the text cull too (-69.8 %),
    every other phase unchanged. With the primitive cull alone, in the release tree, 7
    timed runs a side under `render` and `quiet`: `flush_us` 775.3 +- 12.7 -> 655.9 +-
    10.7 and `gpu_us` 806.1 +- 9.7 -> 483.6 +- 10.7 (median +- MAD). Those were
    measured with the culled quads collapsed; leaving their vertexes as drawn, the
    `flush` is 904.58 M instructions with both culls on, as with the collapse
    (904.57 M), and in `tools/bench.sh compare` against the base no scene writes or
    uploads more (`resize`'s uploads, which the collapse grew, are the base's). The scene draws 76
    primitive slots of 1036 (960 culled), and 960 text runs are culled; Demo at
    640x480 (`controltest_clip_cull`'s run) culls 120 slots and 123 runs.
    **`primitive_ranges` grows**, 6 -> 12 there:
    without the cull each ScrollControl's slots (its background, its rows, its bar)
    are one run, and the culled rows above and below the shown ones become two gaps
    in it. They are left open, as a hidden slot's gap of 2 or more is (merging them
    measured a loss, above); the ranges stay under the cap of 16, and the instruction
    count above includes them.
  - **The bench primes its index chunks.** llvmpipe compiles code on the first draw
    through a chunk's vertex array, so a chunk whose runs were all culled until a
    measured frame (in `type` at N=10000, a line grown into chunk 4) counted LLVM's
    allocations in that frame's `allocs_flush` (106), which `bench_scaling` failed on.
    `primeChunks` (`bench/main.cpp`) draws a scene's first frame with the cull off,
    every chunk drawn once, then marks the tree changed and draws it again with the
    cull as the run has it (so `--clip-cull off` is primed by the same two frames),
    before the warm-up. Not for a scene measured from its first frame (`build`), nor
    for one whose `Scene::primesChunks()` says false: the two frames lay the tree
    out before the first step, and a LogView would bind its prefilled end rows
    before the first appends move them on (`log-append` and `log-append-capped`
    then uploaded in 40 calls where main's most is 38, with the cull on or off), so
    the log scenes, whose few rows stay in the first chunk, are not primed. Where
    llvmpipe compiles is not the first draw of a chunk alone: priming inside the
    warm-up instead (the first warm-up frame with the cull off) left `type` at
    N=10000 compiling 18 165 allocations' worth in its second measured frame, so
    the two frames stay before the warm-up for the other scenes.
  - **Tests.** `tests/clipCulling.cpp` (GL and Vulkan, `primitiveCulled()` /
    `textRunCulled()`, and `textRunInDrawList()`, whether the run is in its font's
    draw list as the last flush built it): a slot in, out and back in its box; hidden while culled, shown
    while still culled, shown after a draw in a box that covers it; a line whose cap
    reaches into the box past the segment's end not culled; a box touching an edge
    culling and one a pixel over it not, on each side; a slot culled and drawn again
    uploading what it uploads with the cull off; a settled frame building no ranges; a text run through the same transitions; a Button row scrolled out of a
    ScrollControl culled and drawn again when scrolled back, the frame the one before;
    every frame the pixels of the same frame with the cull off.
    `controltest_clip_cull` (`tests/clipCulling.cmake`, and `_vulkan`) holds every
    `--shot-all` PNG and the hero to byte identity with the cull on and with
    `GWENI_CLIP_CULL=0`, and requires Demo's `--stats` to cull slots and runs with it on
    and none with it off.
- Each `Vertex` is 16 16-bit fields, 32 bytes:
  `{ style, x, y, z, tx, ty, lx, ly, radius, border, cx, cy, bx, by, dx, dy }`.
  `x, y` are the corner's device-pixel position, **signed** (`int16_t`, read as an
  `ivec3` with `z`), so a rect that straddles the view's left or top edge keeps its
  negative corner and draws exactly its on-view part; `z` is `uint16_t`, 0..65535
  (`SlotRenderer::kMaxZIndex`, what `maxZIndex()` reports; the shader takes its low 16
  bits, `inPosition.z & 0xffff`, since `GL_SHORT` sign-extends it), the projection's
  depth range: z=0 is depth 1.0, the clear value, and 65535 is depth 0. In a 24-bit
  depth buffer (the capture framebuffer's `GL_DEPTH_COMPONENT24`, and the window's
  through an explicit `GLFW_DEPTH_BITS` hint) that is 256 depth steps per z, so the
  glyphs of a run longer than about 254 glyphs (glyph i at `z+(i+1)/(glyphs+1)`)
  share depths: the text shader discards every pixel a glyph does not draw, in every
  mode, so a glyph's box writes no depth over the next glyph's ink. A quad is drawn only if it fits in ±32 K device px:
  `cullOutOfRangeQuad`, called by every quad writer (`drawFilledRect`,
  `writeRoundedQuad`, `drawIcon`, `drawTexturedRect`), puts all four corners of a
  quad with a corner outside `[-32768, 32767]` at 0,0, a zero-area quad that draws
  nothing and keeps its `style` and other fields (so `hide/showPrimitive` work and an
  unchanged one writes the same bytes). It never clamps a corner: that would move it,
  and the interpolated UV, colour and `vLocal` with it, and the flat `vHalf` (the SDF
  half-size, taken from the provoking corner). The limit matches the SDF's `lx/ly`,
  which already hold no more than 32767. With unsigned positions a corner at -1 was
  stored as 65535, and a rect straddling the edge drew as a bar out to the clip box's
  edge (#170, #252); a long list's rows past 32 K device px are now culled instead of
  wrapping.
  `tx/ty` is color0 (or the UV of style 2), `cx/cy` color1, `bx/by` the border color
  and `dx/dy` color3, each an RGBA color packed into two halves (`Color::rg()/ba()`).
  The shader reads color0 and color3 as smooth (interpolated) varyings and color1 and
  the border color as flat ones. `lx/ly` (the local position from the rect's centre,
  in half-pixel units: `±w`/`±h` at the corners, halved by the vertex shader, so an
  odd size's half is exact and the quad is exactly the rect), `radius`, `border`, color1, the border color and color3 are 0 except for the styles
  that use them. `style` selects the shader path: `0` = hidden (degenerate), `1` = solid
  color (color0), `2` = image (`drawTexturedRect`, below), `3` = line segment (`drawLine`, below; it
  was a text glyph once, and text has its own program), `4` = SDF rounded rect
  (`drawRoundedRect`: vertical gradient color0 → color1, border), `5` = SDF icon glyph
  (`drawIcon`; `radius` = kind, `border` = direction: kinds 0 checkmark and 1 chevron
  in coords normalized to the rect, with a `smoothstep` edge; kinds 2 cross, 3 dash,
  4 square outline and 5 restore, the window buttons' glyphs, in device px over the
  square centred in the quad, with the stroke `max(1, snap(1))` packed in the high
  byte of `bx` and the box-filter coverage below at a constant `aa`, so the cross is
  mirror-symmetric pixel for pixel and every edge of 3-5 is a whole px from the
  quad's corner: their strokes are whole rows and columns, fully covered; kind 6 is
  a separator's rule, the stroke the quad's whole length through the floor of its
  middle, horizontal for direction 0 and vertical for 1, so a rule is
  `max(1, snap(1))` px thick wherever it lands, where a 1-unit rect snapped by
  `translate()` is 1 or 2 px by position at 1.25 and 1.5; a style 5 pixel with less
  than half an 8-bit step of coverage is discarded, writing no depth, since the
  textured Separator's quad reaches one unit past it over its neighbours; kinds 7 and 8
  are a filled triangle and its outline, the stroke thick, in the chevron's normalized
  frame and pointing its way, a node graph's pin markers, the largest of the three sides'
  distances; kind 9 is `drawArc`'s arc, below), `6` = SDF bilinear fill (`drawBilinearRect`: each vertex carries its
  own top-edge color in color0 and bottom-edge color in color3; both are linear in x,
  so the blend along y is exact, with no crease on the quad's diagonal), `7` = SDF
  checker composite (`drawCheckerRect`: color0 with its alpha over 4 px cells of
  color1 (light) and color3 (dark), output opaque, so it does not depend on draw
  order), `8` = grid lines (`drawGrid`: a line every spacing px from a phase on each
  axis, a whole-px stroke where `drawLine` would put one across that coordinate, every
  `majorEvery`-th in color3 and the rest in color1, a pixel on no line discarded; the
  spacing a float's bits in tx/ty and the phases 1/16 px in bx/by, unpacked by the
  vertex shader into the line style's `vSegment`/`vJoints`; one slot for a NodeGraph's
  whole grid, `tests/grid.cpp`), `9` = trapezoid (`drawTrapezoid`, a chart area's
  segment: "Trapezoids (style 9)" below). Styles 4, 6 and 7 share the rounded mask, anti-aliasing and border
  (`roundedRect()` in the fragment shader). The edge and the border are a 1 px box
  filter: coverage `clamp(0.5 - d/aa, 0, 1)` and border mix
  `clamp(0.5 + (border + d)/aa, 0, 1)`, with `aa` the pixel's size from `vLocal`'s
  derivatives (not `fwidth(d)`, which is √2 too wide on a corner diagonal and at a
  square corner's kink). A pixel-aligned straight edge is therefore 1 inside and 0
  outside: the outermost pixel is fully covered, two rects that abut meet with no
  seam, and an N px border is exactly N rows; only a corner arc is partly covered.
  A pixel the shape leaves uncovered (outside a corner arc, less than half an 8-bit
  step of alpha) is discarded and writes no depth, so a slot behind it drawn after
  it still shows there (a node graph's link made after the pin whose circle it ends
  in, `tests/uncoveredDepth.cpp`); a partly covered arc pixel still writes it, so
  there the result depends on slot order, as for an image's partly transparent texel.
  **The edge mask**: `drawRoundedRect`'s overload with an `edges` argument (a
  combination of `renderer::RoundedEdge`) makes each corner it names square and keeps
  the border off each side it names, as a tab joined to its page is square and
  unbordered on the page's side. `writeRoundedQuad` packs it in `Vertex::radius`'s high
  byte, so the vertex stays 32 bytes and the radius is its low byte, at most 255 device
  px (the shader cuts a radius to the rect's half-size anyway, so a larger one draws the
  same unless the rect is over 510 px on its shorter side); the vertex shader splits
  the field for styles 4, 6 and 7 only (`vEdges`, 0 for every other style, which keep
  the whole field). Bits 0-3 are the top-left, top-right, bottom-left and bottom-right
  corners square, bits 4-7 the top, right, bottom and left sides without a border.
  `roundedRect()` takes the radius of the pixel's quadrant (`cornerRadius()`, by the
  signs of `vLocal`, 0 where the corner is square), and in a quadrant bounded by a
  borderless side measures the border to the nearer of the shape and the straight box
  with that side pushed out by `border + aa`, so no pixel inside is within the border
  of that side and the borders of the sides next to it run straight to its edge; a
  quadrant with no such side keeps the shape's distance, its arc included (so a
  borderless side next to a corner that stays rounded loses the border along that arc
  too, a combination nothing draws). That is
  selects, not a branch: a branch around a second `sdRoundBox()` cost llvmpipe 4.6 % of
  `gweni_bench idle`'s flush instructions with no rect masked, and the selects 2.6 %
  fewer than before the mask (5,180 M before the mask, 5,417 M with the branch,
  5,046 M with the selects, at N=1000). With no bit set every step gives the value it
  gave before the mask, so an unmasked rect draws the same bytes. **The reach**: the
  masked overload's `reach` (0 by default) widens the quad, after `translate()`, by
  `max(1, snap(reach))` device px on each borderless side, the width a border of
  `reach` is drawn, so a rect drawn up to a neighbour's outer edge covers exactly that
  neighbour's border rows at any scale: a logical unit of overlap snaps to 1 or 2 px by
  its position at 1.25, 1.5 or 1.75, while a border is the same whole px everywhere.
  `renderer::Base`'s default drops it with the mask.
  `renderer::Base`'s default for the masked call draws the unmasked rect, the mask
  dropped, so a backend without it still draws a rounded rect in the right place;
  `drawBilinearRect`/`drawCheckerRect` take no mask (yet). `tests/roundedEdges.cpp`
  checks the pixels on every backend, `tests/unit/roundedEdges.cpp` the packing.
  `renderer::Base`'s defaults for `drawBilinearRect`/`drawCheckerRect` approximate
  them with `drawRoundedRect`. `hidePrimitive()`/`showPrimitive()` just set `style`,
  leaving geometry in place.
- **Line segments (style 3).** `drawLine(id, p0, p1, thickness, z, prev, next)` draws a segment
  with round caps (a capsule) in the draw colour, its endpoints in canvas units as
  `PointF`s, so a plot's samples can fall between whole units. The thickness is
  snapped like a border, `max(1, snap(thickness))` whole device px, and each endpoint
  coordinate is placed where its stroke across starts on a whole px,
  `floor(v*scale - T/2 + 0.5)` (for an even `T` that is `snap(v) - T/2`), so a
  horizontal or vertical segment is `T` whole fully covered rows (columns), like a
  rule. The quad is both endpoints' stroke squares and 1 px around them. `lx/ly` run
  over it in half-pixel units as for style 4, the first endpoint is stored the same way
  relative to the quad's centre in color1 (`cx/cy`) as `int16_t` bits (the vertex
  shader sign-extends it into the flat `vSegment`, whose second endpoint is its
  negation: the quad is centred on the segment), and `border` is `T`. The neighbour
  points a caller gives (`drawLine`'s `prev` and `next`, the polyline's points before
  `p0` and after `p1`) are placed as endpoints are, at this segment's `T`, and stored
  the same way in `bx/by` (previous) and `dx/dy` (next; without one, `dx/dy` holds the
  second endpoint, as before neighbours existed), with `radius` saying which it holds
  (`LineHasPrev`, `LineHasNext`); a neighbour 16383.5 px or more from the quad's centre
  on either axis, which `int16_t` half px cannot hold, is left out, and that joint is
  left to the depth rule below, as one without neighbours is. The fragment shader
  covers a pixel by the part of it between the stroke's two edges, each a straight edge across the pixel normal to the direction from the
  segment's nearest point (`pixelArea()`: the exact area of a unit square on one side
  of a line, linear in the middle of its `|nx|+|ny|` wide projection and quadratic at
  its corners). That is the pixel's exact area along the body of the stroke, so a thin
  slanted line is equally bright on every row (a 1 px box filter of the distance, style
  4's, is up to 12 % off per row at 45°), and for an axis-aligned edge it is style 4's
  box filter. A pixel with less than half an 8-bit step of coverage is discarded, as
  for style 5. **Depth at a joint:** the segments of a polyline share a z, and under
  `GL_LESS` the first segment's anti-aliased cap rim would keep the next one off
  pixels it covers fully, a lighter arc inside the stroke at every joint. So a partly
  covered style 3 pixel writes its depth up to half a layer behind its z,
  `mix(depth(z - 0.5), depth(z), coverage)` (`vBehindDepth`, the shader writing
  `gl_FragDepth`, which for every other style is the fixed function's
  `gl_FragCoord.z`): a later segment at the same z draws over the pixels an earlier
  one covers less, and nothing at a lower z does. A fully covered pixel keeps its z,
  so a translucent polyline is blended once there however many of its segments cover
  it, and only the rim of a cap's disc can be blended twice: where the first segment's
  coverage is just under full, by an amount the depth buffer's format and rounding
  decide (about 0.996 with D24). **Joints drawn with neighbours:** a segment given its neighbours decides
  each pixel they reach with them, so it is blended once whatever the depth buffer,
  compiler or backend. The segment nearest the pixel's centre draws it, ties (the disc
  both segments end at) going to the earlier one, and the others discard it. Every slot
  must agree on that to the bit, so the centre is `vLocal` rounded to its half-px grid
  (exact at a pixel centre) and each squared distance is a function of the centre less
  a segment's start and its end less its start, whole half px whichever slot's centre
  they are taken from, all three through the one `lineOffset()` call in a loop (GLSL
  3.30 and ES 3.00 have no `precise`). The owner draws its stroke and its nearer
  neighbour's together: where both nearest points are the joint, the larger of the
  two coverages (the same disc); elsewhere `a + ak - overlap`, the overlap mixed by
  the cosine `c` between the two edge normals from the product `a*ak` (edges crossing
  at right angles) to the smaller (parallel, covering the same side) or to
  `max(a + ak - 1, 0)` (parallel, opposite sides, a sharp bend's tip). That is the
  union of the two strips over the pixel within a few levels (against a 16x16
  supersampled union at joint pixels: rms 0.6 to 2.2, max 3.5 to 10.5 levels, the
  single segment's own model error; the plain product `1 - (1-a)(1-ak)` was rms
  about 3 with a max of 22 to 31 on a joint's outer rim, where one segment's disc lies
  inside the other's capsule), and it is continuous where one nearest point leaves
  the joint, the two normals being one there. A pixel no neighbour reaches takes its
  coverage at `vLocal` as interpolated, so a segment without neighbours draws byte for
  byte as before. Ownership is by distance rather than by coverage because llvmpipe
  runs every branch of the shader for every pixel, masked: the three distances and
  the neighbour's coverage add about 10 % to its rasterising of every frame (an idle
  scene's `flush`), where three coverages and a clipped strip union added 250 %. The
  rule covers adjacent segments only: segments two or more apart along a polyline (one
  shorter than the stroke between them, or a zigzag crossing itself) both draw a pixel
  they reach and keep the depth rule above, and a caller that hides a segment draws
  its neighbours again without it (`PlotLines` does, at a NaN). A quad wider or higher
  than `lx/ly` hold (32767 half px) is collapsed like one past the vertex range.
  `renderer::Base`'s default draws a filled rect along the segment's longer axis, its
  extent there and `round(thickness)` across, centred on its middle: exact only for an
  axis-aligned segment without its caps, and ignores the neighbours. `tests/lines.cpp`
  checks style 3 pixel by pixel against a model of the placement, the coverage and a
  joint's owner and union.
- **Arcs (style 5, kind 9).** `drawArc(id, rect, startTurns, sweepTurns, thickness,
  color, z)` draws a stroked circular arc with round caps in one slot: on the largest
  circle centred in `rect` (its diameter the shorter side, in device px after
  `translate()`), the stroke `max(1, snap(thickness))` whole px wide (at most the
  circle's radius) inside the circle, its outer edge on it. The angles are in turns
  from the top (12 o'clock) clockwise, y being down: `startTurns` any value, only its
  fraction counting, `sweepTurns` clamped to 0..1 (a negative one is the same arc from
  its other end, the start moved back by it). It is an icon kind rather than a style
  of its own because style 5 already has all it needs: the device-px box filter and
  constant `aa` of kinds 2-6, the stroke in `bx`'s high byte, the half-step discard
  that writes no depth for an uncovered pixel, and a vertex shader that unpacks
  color1 into a flat varying, so the arc took no new attribute, varying or vertex
  code. **The `Vertex` fields:** `style` 5, `radius` 9 (the kind), `lx/ly` the quad's
  half-pixel local position as for every SDF style, `tx/ty` the colour, `bx`'s high
  byte the stroke px, `cx` the start in 1/65536 of a turn and `cy` the sweep in 1/65535
  (`renderer::arcStartBits`, the fraction rounded, and `arcSweepBits`, rounded with
  65535 the whole ring), and the unit directions from the centre to the start
  (`border`, `by`) and to the end (`dx`, `dy`), worked out from those bits on the CPU
  and stored as `int16_t` in 1/32767, which the fragment shader reads back exactly
  from the flat `vBorder`, the border colour's and color3's bytes. Two calls with the
  same bits draw the same bytes, so a caller animating an arc compares the bits to tell
  a step that draws nothing new (the Spinner does). The shader takes the pixel centre
  rounded to the half px it is at (`vLocal`, as kinds 0 and 1) and its distance to the
  stroke's middle circle less half the stroke (the ring); a pixel outside the sweep
  (by the signs of its cross products with the two directions, and for a sweep under
  half a turn its side of either direction: not of their sum, which just under half a
  turn nearly cancels after the `int16` rounding and points anywhere, cutting a gap
  into the start cap) takes the distance to the nearer cap's centre less
  half the stroke instead, which is the arc's exact distance; the coverage is the box
  filter `clamp(0.5 - d/aa, 0, 1)`. A sweep of 65535 skips the caps, so the whole ring
  has no seam. The shader computes no `sin`, `cos` or `atan`: with them (the first
  version), SwiftShader's precision put a few cap pixels of SpinnerDemo at 2x 3 levels
  from llvmpipe's, past `web_pixels_native_scale200`'s bound; with the directions from
  the CPU every backend does the same arithmetic. `renderer::Base`'s default draws
  nothing, as `drawIcon`'s does;
  `StubRenderer` records each call in `arcs`. `tests/arc.cpp` reads back every pixel of
  arcs at sweeps of 0.25 to 1 turn from a start in each quadrant, and of 32756 to
  32767/65535 from 16 starts, against the same
  distance worked out on the CPU (within 2 levels), the start's direction, the stroke
  at scales 1 and 2 and the depth of an uncovered pixel, on every backend.
- **Trapezoids (style 9).** `drawTrapezoid(id, x0, x1, top0, top1, bottom0, bottom1,
  colour, z)` draws a region with vertical sides at `x0` and `x1` and straight top and
  bottom edges between them, in canvas units (a `Chart` area's segment, from its line
  down to its base). The sides are snapped with `RenderTransform::deviceX`'s rounding,
  `translate()`'s, so a whole-unit side lands where a rect's edge does and two trapezoids
  sharing a side share its device px: the left one covers the columns before it, the
  right one those after, with no seam and no column in both. The edges are at `y*scale`
  unsnapped (the centre a `drawLine` stroke along them has). The quad is the sides'
  columns over every row an edge crosses; the four heights, device px from the quad's
  top, are floats' bits in `cx/cy` (top at `x0`), `bx/by` (top at `x1`), `dx/dy` (bottom
  at `x0`) and `radius/border` (bottom at `x1`), the colour in `tx/ty`. The vertex shader
  turns each edge, once a vertex, into what the fragment's coverage needs
  (`trapezoidEdge()`: the line's distance terms and `pixelArea()`'s `h1`, `b`, `1/a` and
  `1/(2ab)`), in the flat varyings the other styles' fragments read (`vSegment`,
  `vJoints`, `vColor1`, `vBorderColor`). The fragment finds its pixel as the one `vLocal`
  is in (half a px from its edges at the centre, farther than an interpolation error
  moves it), so its coverage is a function of the flat terms and its column and row
  alone, and takes each edge's part of the pixel by `pixelArea()` of the centre's
  distance to it, written without a branch or a division (its linear part `e/a` with
  `|e|` held to `h1`, plus the quadratic end `t(2b - t)/(2ab)`, `t = clamp(|e| - h1, 0,
  b)`): the pixel's exact area on that side of a straight edge crossing its column. The
  coverage is the two parts less the 1 their union is (above the bottom and below the
  top every point is inside one of them), and where the edges have crossed (an area
  segment whose line crosses its base) the same sum negated, so it is the sum's
  magnitude: exact on either side of the crossing, and in the column it is in a pixel
  holding both sides is covered by their difference. So a flat trapezoid on whole device
  px is `drawFilledRect`'s rect byte for byte, and a nearly flat edge is computed from
  the same flat floats and integer pixel by every backend (GL and Vulkan draw
  `tests/trapezoids.cpp`'s frames byte for byte alike). An uncovered pixel (alpha under
  half an 8-bit step) is discarded and writes no depth, as for styles 3-7. Cost: llvmpipe
  runs the branch, masked, for every primitive's pixels; the first version (the slope,
  normal and `pixelArea()`'s branches in the fragment, and a coverage flag for the
  discard) cost `gweni_bench idle`'s flush +3.0 % instructions, this +1.7 % (4,623.8 M
  without the style, 4,762.7 M first, 4,703.3 M now at N=1000; the branch with a constant
  coverage 4,627.1 M). A quad wider or higher than `lx/ly` hold is collapsed like one
  past the vertex range. `renderer::Base`'s default draws one `drawFilledRect` from `x0`
  to `x1` between the middles of the two edges, in the colour. `tests/trapezoids.cpp`
  checks a row of trapezoids (each at a z of its own, so a column drawn twice would be
  blended twice), opaque and at 50 %, against a CPU model at scales 1, 1.5 and 2, the
  outer sides' whole columns, a flat one against `drawFilledRect`, a crossed one, the
  uncovered pixels' depth and the slot's writes.
- `drawFilledRect()`/`drawTexturedRect()` write the 4 vertices + 6 indices for a quad
  into that id's slot in the CPU mirror.
- **Images (style 2) in the one draw.** `drawTexturedRect` takes a texture loaded on its
  own (`loadTexture`, e.g. an `ImagePanel`'s `gwen.png`), not a region of the skin atlas.
  Its UVs are 0..1 and stored in `tx/ty` as 0..65535; the draw colour is its tint (color1,
  alpha included). The image is in a layer of an **image page**: one 2D texture array per
  size class, `SlotRenderer::ImageClasses` (5) of them, 128, 256, 512, 1024 and 2048
  texels square (`imageClassSide`), RGBA8 with every mip level, all bound for the
  primitive draw (`GL_TEXTURE2` on), which the fragment shader picks with a
  constant-indexed switch over `imagePages[5]`. `radius` holds the class, `border` the
  layer and `bx/by` the image's size in texels. An image takes, as it is loaded, a layer
  of the smallest class that holds it, at the layer's origin with its own mip chain, and
  keeps it until `freeTexture`, which puts it on its page's free list for the next load.
  A page is made when its class is first needed, with 8 layers for the smallest class
  down to 1 for the two largest, and a page with no layer free is made again with twice
  as many, its layers copied (`FrameStats::imagePageRegrows`, `image_regrows=` in
  `ControlTest --stats` and `gweni_bench`), up to the device's most array layers (256 at
  least on GLES 3.0 and WebGL 2), past which a load fails. So any number of images draw in
  the one draw, in slot order (the 8 image units it replaced drew the missing image for a
  ninth). An image larger than the largest page loads only with a max size, as the first
  level of its mip chain that fits it and the page (a 4000 px side as 2000 at a max size
  of 2048 or more); with none, as every file load, it fails. The 5 pages and the clip
  boxes take 6 of the program's 16 texture units. A fully transparent texel is discarded,
  so it writes no depth; a partly transparent one still depends on slot order, which is
  why `ImagePanel` takes its primitive id on its first render, after its parent's skin
  took its own.
- **Images: mip levels on the CPU, filtered in the shader.** An image's levels are
  made by `imageMipChain` (`slotRenderer.h`) when it is loaded, the same bytes for
  every backend: level n is `max(1, size >> n)` on each axis down to 1x1, GL's and
  Vulkan's sizes, and each texel the 2x2 box of the level above, every channel
  `(a+b+c+d+2)/4`, rounded to nearest. Alpha is averaged straight, not premultiplied,
  as `glGenerateMipmap` averaged the stored texels and as the image is blended
  (`SRC_ALPHA, ONE_MINUS_SRC_ALPHA` for the colour). Where the level above is 1 texel wide (high) the
  box takes that column (row) twice, and an odd side's last column (row) is in no box.
  `OpenGLCore` uploads each level with a `glTexSubImage3D` into the image's layer of its
  page, `renderer::Vulkan` copies them all from one staging buffer. The image is at the
  origin of each level of its layer, the rest of the layer unused, and the taps are
  clamped to the image's own size at that level (`bx/by` shifted down by the level), so
  nothing of the layer outside it is read.
  The primitive shader's `imageTexel` (`shaders/primitive.frag.glsl`) filters them as
  `GL_LINEAR_MIPMAP_LINEAR` with `GL_CLAMP_TO_EDGE` would, with the GL spec's LOD
  and weights computed in float, so that llvmpipe and the browser's SwiftShader draw
  the same pixels (they did not: "The browser against native" above):
  - the LOD is `log2` of the longer of `uv`'s two screen gradients (`dFdx`, `dFdy` of
    the UV, linear over the quad, so the same anywhere and on any GL up to a float
    error) in level 0's texels, rounded to 1/256;
  - at or below 0 (magnification) it is level 0 bilinear, the 4 texels around the UV
    clamped to the level's edge, weighted by the UV's place between their centres to
    1/256 (as a texture unit keeps its filter's weights, so that the float error of
    the UV, which a moved quad or another GL interpolates differently, moves no level:
    `tests/clipBoxes.cpp` draws an image straddling the view's edge and the same one
    moved inside it, and wants the same pixels); above 0 the 4 of each of the two
    levels around the LOD, mixed by its fraction; past the last level (1x1), its 4.
  Each tap reads one texel exactly, a `textureLod` at its centre and its level's whole
  LOD with the image's filter nearest. Not a `texelFetch`, which reads the same texel:
  llvmpipe runs every branch of a shader for every pixel, masked, and skips a sample
  whose pixels are all masked off but not a `texelFetch`. The 5 image pages need a
  switch around each sample (GLSL 3.30 and ES 3.00 index a sampler array only with a
  constant), so the taps are one loop whose count (4 or 8) is not a constant, around
  one switch of 5 samples, which no compiler unrolls into 8 switches. A tap's centre
  is in the page's level, a power of two texels square, so it is exact, and it reads
  the texel it read in a texture of the image's own size: the pages draw the 8 units'
  pixels byte for byte.

  **What it costs.** Per image pixel, the shader went from one `textureGrad` to one
  `textureSize` and 8 `textureLod`s minified (4 magnified), about 375 SPIR-V
  instructions minified (glslang, unoptimised; 205 magnified). Under llvmpipe
  (callgrind, `LP_NUM_THREADS=0`, Mesa 23.2.1) a frame of ImagePanelDemo, whose image
  is 100x100 px, went from 14.29 M to 21.63 M instructions, about 700 more a pixel of
  the image, and a frame of ButtonDemo, which has none, from 15.17 M to 15.53 M
  (2.4 %: every pixel runs the image branch masked; with `texelFetch`es it was
  5.7 %, and with the taps unrolled, 52 %). The primitive program compiles in fewer
  instructions than with the 8 `textureGrad`s (ButtonDemo's whole run 2.74 G against
  3.06 G). `gweni_bench`'s counters are unchanged in every scene; no scene draws an
  image. The image pages (#606) took the `textureSize` out (the image's size is in the
  vertex) and the switches down to 5 cases: `gweni_bench`'s flush, which every pixel's
  masked image branch is part of, went down 2.0 % in `idle` (4,702.2 M to 4,607.1 M
  instructions), 2.4 % in `hover-sweep` and 2.0 % in `build` at N=1000, `set-text`
  unchanged, and no other counter moved but the new `image_regrows`, 0 in every scene.
- Because the CPU mirror is persistent, a control that didn't change leaves its slot
  untouched between frames; its geometry is still in the buffer.
- A single shader pair (vertex + fragment) draws all non-text primitives; an ortho
  projection (`setViewRect()`) maps UI pixel coords to clip space; `z`/depth gives
  draw order.
- **Depth.** A larger z is in front (`GL_LESS`). The canvas numbers the controls
  depth-first (`Base::renumberZRecursive`): a control takes its skin Control's
  `depthLayers()` z values from `getZIndex()` on, then its children are numbered, then
  it takes `overlayLayers()` more (0 by default) from `getOverlayZIndex()` on, for what
  it draws in front of its whole subtree. The ranges are increasing in tree order but
  not packed: gaps between them let an insert relabel only its neighbours ("Gapped z
  labels"). A text run's glyph i is at
  `z+(i+1)/(glyphs+1)` (`SlotRenderer::renderText`, the move branch included), strictly
  between the Text control's z and the next one, so a rect drawn at the Text's z is
  behind every glyph and in front of everything numbered before it.
- **The TextBox caret and selection.** The textured skin's `TextBox` renderer (shared by
  `TextBoxNumeric`, `TextBoxMultiline` and `PasswordTextBox`) keeps three slots: the box
  at its z, the selection at the text's z (`TextBox::getTextZIndex()`) and the caret, 1
  unit wide and line-high in the theme's `LabelDefault` colour, at its one overlay z, in
  front of a multiline box's line children too. Both are drawn only while the box has
  the focus. `TextBox::updateCursorRects` takes them in box coordinates from where the
  text is after layout (`postLayout`) or after an edit or cursor move scrolled it
  (`makeCaretVisible`), and marks `StateChange_Background` only when one changed; the
  renderer adds the box's render position and cuts them to the box. The blink is an
  animation (`TextBox::updateCaretBlink`, 0.5 s, lit for 1.5 s after an edit, a move or
  the focus arriving; registered only while the box has the focus) that raises `StateChange_Caret` alone, which shows or hides the
  caret slot and rewrites nothing else: one 128-byte upload per edge
  (`GWENI_UPLOAD_STATS=1`), nothing in between, and nothing at all while unfocused. The
  selection colour is the `TextSelection` surface (`tokyoNight.h`, overridable in
  `DefaultSkin.json`'s `"theme"`). A wrapped (multiline) box draws no selection yet: it
  needs one rect per line.
- **The TextBox placeholder.** `TextBox::setPlaceholder` adds a second `internal::Text`
  child, made on the first non-empty hint, with `m_text`'s font, text padding and text
  alignment (kept in step by `setFont`, `setTextPadding`, `setTextAlignment` and
  `setWrap`), so its first glyph is where the first typed one goes; a multiline box's
  hint is one unwrapped line at its first line. It is drawn in the skin's
  `Colors.PlaceholderText` (the theme's `Muted`, `"PlaceholderText"` in `"textColors"`),
  is `doNotIncludeInSize()`, so it never widens the box, and a hint wider than the box
  is clipped by it like the text. `TextBox::updatePlaceholder` shows it while the box is
  visible and empty and does not have the focus, and hides it otherwise, through
  `setHidden` only: its text id is hidden, not freed, and nothing is laid out again. It
  runs from `setText` (`PasswordTextBox`'s too, which shows the hint unmasked) and
  `updateColors()`, which the box's own `setHidden` (through `redraw()`) and every focus
  change reaches through `redraw()` once `KeyboardFocus` has moved; `onLostKeyboardFocus`
  runs before it has (`Base::focus`), and after it has in `Base::unfocus`, which is how the
  canvas drops the focus of a hidden or input-disabled box (`input::dropLostKeyboardFocus`).
- **The field validation state.** A `TextBox` (and so `PasswordTextBox`, `TextBoxNumeric`
  and `NumericUpDown`) has an error (`setError`, `clearError`, `hasError`, `getError`,
  `onErrorChanged` once per change of the text), a helper text (`setHelperText`) and a
  validator (`setValidator(fn, ValidateOn)`, `validate()`), all shown on one message line
  under the field. Its state is a `TextBox::MessageLine` on the heap, made by the first
  use, so a box with none holds a null pointer and lays out, draws and counts exactly as
  before.
  - *The line.* An `internal::Text` child, `Placement::Owner` and `doNotIncludeInSize()`,
    in the box's font one size smaller (a font of its own, replaced on every change, as a
    Text tells a new font by its pointer), placed by `TextBox::arrange` in each axis before
    the children are: x at the field padding's left, as wide as the box from there, so a
    longer message is cut by the box's clip (a Label clips its children to its bounds),
    and y at the field part's bottom plus a 2-unit gap. It is not content: not
    `getText()`, never masked (a `PasswordTextBox` masks `m_text` alone), and a press or
    double-click on it (`TextBox::onMessageLine`) moves no caret and takes no selection.
    Its colour follows the skin (`internal::SkinTextColor::ErrorText`, else `HelperText`),
    so a theme edit reaches it.
  - *Its room.* `getMessageRoom()`, the line's font's line height plus the gap, measured in
    the box's Y measure (`TextBox::updateMessageRoom`, one counted measure), goes into two
    places: the bottom padding (`m_padding`, which every docked or aligned child is laid
    out in, so the text, the caret and a NumericUpDown's Right-docked buttons stay in the
    field part; `getPadding()` and `setPadding()` are the app's field padding), and the
    request, through `Base::requestedSizeExtra(dim)` (0 by default): every rule that reads
    the request (`preferredFromContent`, `dockNoneSize`, `layoutCellSize`, the Fixed
    minimum and maximum) reads `Base::requestedSize(dim)`, the request plus it, so a box
    asked to be 200x20 is 20 plus the room high, its field part (`getFieldHeight()`) 20.
    The room is reserved from the first `setHelperText`, `setValidator`,
    `setReserveMessageLine(true)` or `setError`, and kept: the first one lays out the box's
    parent's path (its size changed), and from then on a message set, changed or cleared is
    the Text's new string and a `redraw()` of the box, one layout pass entering the way
    down to the box and its subtree, its frame's slot and the message's glyphs written.
    `setReserveMessageLine(false)` gives the room back only while nothing is shown and no
    validator is set.
  - *The validator* returns the error text (empty for valid), and its result goes through
    `setError`, the app's path. `ValidateOn::Change` runs it in `onTextChanged` (after a
    `TextBoxNumeric`'s `isTextAllowed` filtering, before `onTextChangedCaller`),
    `ValidateOn::FocusLoss` (the default) in `onLostKeyboardFocus` (before
    `onLostFocusCaller`), both with `Change|FocusLoss`; Return in a single-line box runs it
    in either mode, in `TextBox::onEnter` (after a NumericUpDown's clamp, before
    `onReturnPressedCaller`). Setting one runs nothing; `setValidator(nullptr)` removes it
    and keeps the error.
  - *The look.* The textured `TextBox` renderer draws the frame over the field part alone
    and, while `hasError()`, picks `TextBoxError` (the theme's `Red` border),
    `TextBoxErrorFocus` (the same red, 2 units thick) and `TextBoxErrorDisabled` (the red
    mixed halfway with the disabled fill in `tokyoNight.h`: a border's alpha does not blend
    with the fill under it); the message colours are `Colors.ErrorText` (`Red`) and
    `Colors.HelperText` (`FgDark`), `"ErrorText"`/`"HelperText"` in `"textColors"`.
  `tests/unit/fieldValidation.cpp` holds it over the four field types, and
  `controltest_field_validation` (FieldValidationDemo) holds the costs on the real
  renderer.
- **The document and undo model.** `text::Document` (`include/gweni/text/document.h`) is
  a text as a `std::vector<String>` of lines, split on `'\n'` (`"\r\n"` is read as
  `"\n"`, always at least one line). A position is `(line, byte)`, and line i is O(1)
  to reach. Every change is a `text::Edit`: the `range` it replaced (in the positions
  before it) and the `text` put in, plus `removed` and `textEnd` (where the text ends,
  in the positions after it), which whoever applies the edit fills in.
  `Document::apply()` rewrites only the lines the range and the text touch. One that
  adds or removes lines inserts or erases vector entries, which moves the later
  strings' handles but none of their bytes. It then tells every observer
  (`addObserver`) the `LineChange{first, removed, inserted}` it made, which is what a
  view's rows and a tokenizer cache need. Because a record carries `removed` and
  `textEnd`, `Edit::inverse()` (`{range.begin, textEnd}` replaced by `removed`, ending
  at `range.end`) needs no knowledge of how positions are counted. `text::UndoStack`
  (`undoStack.h`) therefore stores records without a document, and `TextBox` keeps its
  own `String`, counting positions as `(0, byte offset)`.

  A step (`UndoStep`) is the records it applied, plus the `Selection` (anchor, caret)
  before the first and after the last. `record()` joins an Insert, DeleteBackward or
  DeleteForward edit to the step on top unless one of these holds:
  - the step was sealed (`seal()`, or an undo or redo since);
  - the kind changed (Paste, Cut and Other never join);
  - the selection before the edit is not the one the step left (the caret moved);
  - the edit inserts a `'\n'` (each typed line is a step);
  - more than `interval()` (1 s) of `platform::getTimeInSeconds()` passed since the
    step's last edit, so a capture's stepped clock gives the same steps every run.

  A new step drops the steps that could be redone, and `setLimit()` drops the oldest
  past the cap. A group (`UndoGroup`) puts several records into one step: its first
  record joins or starts a step by the rules above, as an edit of the group's kind,
  and the rest join that step. `TextBox::insertText` groups the selection's erase with
  the insert, so a letter typed over a selection starts a step that the next letters
  join, and a paste over one is a single Paste step. `undo()` and `redo()` hand the
  step back; the caller applies the inverses from the last edit to the first, or the
  edits in order, and restores the selection.

  `TextBox` records every edit of its text: typing (`onChar`, a multiline box's Return),
  Backspace, Delete, Ctrl+V, Ctrl+X, and the app's `insertText`/`deleteText`. Each
  handler sets the kind with an `EditKindScope`, and an app's call records as Other.
  Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z call `TextBox::undo()` and `redo()`. They apply the
  step to one copy of the string and set it once through `setText`, so there is one
  `onTextChanged` per step, and `m_text` re-wraps only the paragraphs that differ, as
  after any edit. Then the step's caret and selection are restored.
  `setText()` from the app (and `PasswordTextBox`'s) is not an edit: one that changes
  the text clears the history (the text the box already has keeps it, as
  `ColorEdit` re-sets a field when it loses the focus). The box's own edits set the
  text through `setEditedText`, which keeps the history: it raises `m_applyingEdit`,
  and that `setText` takes it down before its `onTextChanged` fires, so a `setText`
  from a handler (`HSVColorPicker` clamping what is typed into its number boxes) is
  someone else's and clears the history. `setText` counts the changes it makes
  (`m_textSets`), so an edit whose own set had another nested in it (a handler's
  `setText` or edit) leaves a text the edit did not make: the history is cleared and
  the edit is not recorded. An undo or redo first checks that each edit's text is
  where the step says (`replaceEdited`), and a step that does not fit clears the
  history instead of being applied; it copies the step's selection before setting
  the text, since a handler's edit drops the steps that could be redone, that step
  among them. Losing the focus seals the step, so typing after the focus comes back
  is a step of its own. `TextBoxNumeric`, `PasswordTextBox` and DragNumber's edit box
  inherit all of this; the edit box is given its text when it opens and its history
  cleared, so each edit starts with none.

  Accelerators are looked up by `Base::acceleratorKey()`: upper case, no spaces, and
  Ctrl before Shift, the order `input::handleAccelerator` builds them in, so
  `"Shift + Ctrl + Z"` is `"CTRL+SHIFT+Z"`.

  What it costs: an empty stack allocates nothing (its steps are a `std::vector`;
  libstdc++'s empty `std::deque` allocates a map and a 512-byte block), so a box
  costs only its three new accelerators at construction. That is about 15
  allocations and 780 bytes per box, measured in `gweni_bench`'s `build` tree, which
  holds 3 TextBoxes in every 20 items (+2 250 allocations at N=1000). Typing adds about one allocation a frame (`type`: median 35 to
  36), for the records and for a new step's edit vector.

  One trap: the `gweni::text` namespace comes with every `textBox.h`. A file that
  says `using namespace gweni;` and defines a function named `text` gets ambiguous
  calls, as three unit tests' `text(Rect)` helpers did; they are `rectText` now.

  `tests/unit/textDocument.cpp`, `textUndoStack.cpp` and `textBoxUndo.cpp` pin this
  model, and `controltest_textbox_undo` checks it through ControlTest's keys.
- **Toggle buttons.** The textured `Button` renderer (`ButtonTemplate<>`, which also
  draws `LabelClickable` and the input buttons) paints one slot and picks its surface
  in this order: disabled (`ButtonOnDisabled` for a toggle that is on, else
  `ButtonDisabled`), pressed (`ButtonDown`, whatever the toggle state, so a press reads
  as a press), on (`ButtonOnHover` while hovered, else `ButtonOn`), hovered
  (`ButtonHover`), `ButtonNormal`. "On" is `isToggle() && getToggleState()`, so a
  Button that is no toggle never shows a toggle state. The on surfaces are an
  accent-tinted fill with a `Blue` border, unlike `ButtonDown`'s grey, and the disabled
  one stays a dim blue, unlike `ButtonDisabled`. A flip (`setToggleState`, or the
  release of a click) goes through `redraw()`, so it marks that button alone and
  rewrites its slot; the text keeps `Colors.Button.Down`, which an on toggle already
  had. `tests/unit/buttonToggle.cpp` pins the choice and the marks, and
  `--scenario interaction` the pixels of ButtonDemo's "Toggle Me".
- **Selectable rows.** `controls::Selectable` (`include/gweni/controls/selectable.h`) is a
  `Button` (for its press handling: the click lands on release over the row, Space
  presses it, Return too) that draws through its own textured renderer, docked Top with
  `{Expand, Shrink}`, so it is its parent's (or its layout cell's) width and its text's
  height. Its one slot is **hidden** while the row is idle, or disabled and unselected:
  a transparent rect would still write depth over what lies behind it. Otherwise it
  paints `SelectableHover`, `SelectableDown`, `SelectableSelected`,
  `SelectableSelectedHover` or `SelectableSelectedDisabled` (`tokyoNight.h`, the list
  row's looks), and the text takes `Colors.Selectable` (`"SelectableNormal"`,
  `"SelectableHover"`, `"SelectableSelected"`, `"SelectableDisabled"` in
  `"textColors"`; the hover colour is the normal one, so a hover rewrites no glyph).
  `setSelected` changes the state through `redraw()`, so only that row is marked.
  `SelectableGroup` is a plain object, not a container control, so its rows can sit in
  any parents (a layout, later a table's cells): selecting a member deselects the
  previous one through its own `setSelected`, members are untoggleable, and a member
  that is deleted, or the group itself, lets the other go without an event. A selection
  change in a group therefore marks the two rows (and their labels) alone.
- **Tree labels.** A `TreeNode`'s label (`TreeNodeText`, a private `Button` subclass in
  `source/controls/treeNode.cpp`) draws as a flat list row, not a button: the textured
  `TreeNodeText` renderer, found by its type name before `Button`'s, has one slot,
  **hidden** at rest and while disabled (selected or not), painting ListBox's
  `ListItemHover` while hovered and `ListItemSel` while selected (the title's toggle
  state, which `TreeNode::setSelected` sets), hovered or not. A press selects at once
  (`onDownCaller`), so there is no pressed look. The fill is the label's bounds, from
  its 16-unit margin past the toggle to the tree's right edge; the connector lines and
  the chevron are the `TreeNode`'s and the toggle's, and the text colours are
  `TreeNodeText::updateColors`' (`Colors.Tree`). An application RGBA or skin role
  on `TreeNode::GetButton()` survives hover and selection; `clearTextColor()` restores
  those state colours. Disabled text temporarily uses `Colors.Button.Disabled` and
  resolves the latest application source again when enabled. Hover and selection go
  through `redraw()`, so moving the selection marks the two labels and the newly selected
  `TreeNode` (its own `redraw()` in `setSelected`, whose lines are rewritten with the
  same bytes), and writes the two labels' slots alone. (A `PropertyTree`'s categories
  are `PropertyGroup`s now, "The property grid"; the `PropertyTreeNode` that took this
  renderer is gone.)
- **Menu rows.** A `Menu` is one rounded backdrop (the textured `Menu` renderer, the
  `Menu` surface) with flat rows on it; a `MenuStrip` has its own renderer, found
  before `Menu`'s by the type walk, painting the flat, square `MenuStrip` surface. A
  `MenuItem` has its own renderer too, found before `Button`'s: like a `Selectable` row
  its first slot is **hidden** while idle or disabled, and paints `MenuHover` over the
  item while it is hovered, pressed or has its submenu open (`isMenuOpen()`). Its
  second slot is the check of a checkable, checked item (`isCheckable()`,
  `isChecked()`; a click toggles only a checkable item): a checkmark (style 5, kind
  0) at the item's z+1 (`depthLayers()` 2), in its text colour, so it follows the
  hover and dims when disabled, centred in the icon column (the item's left text
  padding), where it hides the item's image; otherwise that slot is hidden.
  `setChecked` and `setCheckable` redraw the item on a real change. An item on a
  `MenuStrip` itself or in a menu with `setDisableIconMargin(true)` has no column and
  draws no check. The
  submenu opening and closing marks the item: `Menu::setHidden` fires
  `onVisibilityChanged` on a real change, and the item's handler calls `redraw()`, so
  the highlight follows the submenu however it closes (`Menu::closeAll`, the canvas
  closing every menu, a hover on another item). The menu's 2-unit padding is its
  inner panel's, with no inner margin and none of its own: `ScrollControl::placeContents`
  places the inner panel at the viewport (`getViewport()`: the control less its padding,
  the bars that show and the inner panel's margin, 5 by default), which for a menu is
  the whole control, so the rows are 2 units in from the backdrop's border on every
  side. A `MenuStrip` has no padding, no inner margin and no bars (`setScroll(false,
  false)`); its items' `StripItemInset` (7) above and below their caption makes it 29
  high, and the inner panel's 5-unit left padding puts the first one 5 in. Labels are
  `Left|CenterV` after the 24-unit icon column (their left text padding), clear of the
  accelerator docked on the right; a `MenuDivider` has 3 units of backdrop above and
  below its 1-unit rule.
- **The indeterminate ProgressBar.** `ProgressBar::setIndeterminate(true)` draws a
  segment (`setSegmentLength`, 0.3 of the track) in the fill's slot instead of the fill,
  moving start to end (bottom to top when vertical) at `setIndeterminateSpeed` track
  lengths a second (0.75), sliding out past the end and in again at the start; it starts
  wholly on the track at its start. The bar's animation (`ProgressBarThink`,
  `platform::getTimeInSeconds()`, so the stepped clock in captures; registered only
  while the bar moves, its first step the time since it started) advances its phase,
  and `ProgressBar::indeterminateSegment` turns the phase into the segment's rect in
  whole units, cut to the track (the bar's own `render()` is clipped by its parent's
  region, not its own). The control and the renderer both use that function, and the
  control marks `StateChange_Background` only on a frame the rect changes, so a running
  bar writes its one fill slot per frame at most and a frame it moves less than a unit
  writes nothing. Its auto label is empty while it runs; `setProgress` still stores the
  value, and `setIndeterminate(false)` brings back that fill and its label. The auto
  label is set only when the whole percentage changes. An `Elastic` bar is as high as
  its label, so a bar whose label comes and goes is given a `Fixed` height if that must
  not move its neighbours (ProgressBarDemo does).
  The animation is registered only while the bar moves **and** is `visible()`: a
  cycling or indeterminate bar on a page switched away from, under a hidden ancestor
  or hidden itself has none, so it costs its canvas's update phase nothing
  (`anims_run=0`), and shown again it gets a new one. That is
  `Base::onVisibleChanged()`, which `ProgressBar` overrides to call
  `updateAnimation()` (below, "The visibility hook"). A bar built into a page hidden
  already (every shell page from index 1 on with `--eager-pages`) registers nothing
  until the page shows; its first step after the show is the time since it was shown, and its pixels and
  counters while shown are as they were (ProgressBarDemo's, byte for byte, in
  ControlTest and in the shell).
- **The visibility hook.** `Base::onVisibleChanged()` (virtual, empty) is called on
  each control whose `visible()` changed, wherever `StateChange_Visibility` is marked
  for that reason: from its own `setHidden()` (unless under a hidden ancestor, where
  nothing changes), from `setAncestorHidden()` as an ancestor's hide or show reaches
  it (stopping at a descendant that hid itself, whose subtree does not change), and
  so from being attached to or detached from a hidden parent. It is called once its
  whole subtree has its new flags, so `visible()` is the new value on it and below it.
  A control that does not override it pays one empty virtual call per change, nothing
  more. `setParent()` moving a control straight from one parent to another leaves its
  ancestor flag for `addChild()` to set (`g_movingChild` in `source/controls/base.cpp`;
  `removeChild()` would otherwise set it shown on its own in between), so a move
  between two hidden parents marks nothing and calls nothing. Work kept only while a
  control shows (a ProgressBar's or a Spinner's animation) is registered and
  cancelled from it. The Switch does not use it: its slide ends at once when it finds
  itself hidden. `tests/unit/visibleChanged.cpp` pins the calls.
- **The scroll position: a whole-unit offset per axis.** A `ScrollControl` keeps how
  far its content is scrolled as an offset in units per axis (`m_scrollOffset`,
  `get/setHorizontalScrollOffset`, `get/setVerticalScrollOffset`, 0 to
  `getMax*ScrollOffset()`, the content less the viewport), not as its bars' fraction:
  `placeContents` places the inner panel at the viewport's origin less the offset, clamps
  it to the content and viewport that pass gives and sets each bar to show it as a
  fraction (inside its `PlacementScope`, so that does not re-dirty the pass). So content
  that grows keeps the offset, the inner panel stays where it is and the bar's amount and
  thumb follow the new size; content that shrinks keeps it while it fits and clamps it to
  the new end otherwise; a bar no longer required takes it back to 0. There is no
  sticking to the end: scrolled to the bottom, a grown content leaves the new end below
  the viewport. A bar not where the control last put it (`m_shownAmount`) was moved by
  the user (its thumb, its buttons, the wheel, a ListBox's arrow keys), and its amount is
  converted at the range of the last pass (`m_scrollRange`), the content it was moved
  against, rounded to a whole unit; a bar moved to between two units keeps its amount
  while it rounds to that offset at the same content, so moves of under half a unit (a
  thumb dragged a little over content overflowing by a few units) add up instead of
  being put back. A nudge (an arrow button, `setNudgeAmount`'s units) and a wheel notch
  (`ScrollControl::wheelStep()`, 60 units) are converted at the range, not the content's
  length, so each moves the content the same distance however long it is, and content
  that overflows by less than one reaches its end with it. `scrollToTop/Bottom/Left/Right` are a pending edge per axis, resolved to 0 or
  the range by the next pass, so an `addItem` then `scrollToBottom` before any layout
  (`Demo::printText`) ends on the new last row; any `set*ScrollOffset` on the axis
  cancels it, even one that keeps the offset, while a new virtual content height
  (`VirtualList::setItemCount`) clamps the offset without the setter and keeps it. Before this (issue #512) the panel was placed at `-(content -
  viewport)*amount`, so a DataTable column drag while scrolled sideways slid the body
  under the cursor and a ListBox append moved, and re-stamped, every row
  (`tests/unit/scrollOffset.cpp`, `dataTableScrolledResize.cpp`).
- **Width-dependent content in a ScrollControl.** A ScrollControl leaves its subtree out
  of the X pass and lays it out in its Y arrange (`docs/layout.md` -> "Children whose X
  layout needs the parent's height"), so content whose height follows its width (wrapped
  text, a `layout::Flow` of cards) is measured in the pass's Y measure at the width it had
  before: the bars and the inner panel are decided (`placeContents`) from that height. Once
  the content is laid out at its new width it is measured again, and when that gives
  another height `ScrollControl::arrange` decides the bars again for it (`decideBars`, the
  arithmetic `placeContents` uses):
  - **They show as placed:** always with a *stable gutter* (vertical scrolling with
    `setAutoHideBars(false)`, the vertical bar shown, disabled while the content fits, so
    the viewport's width does not depend on the content; or no vertical scrolling at
    all), and with auto-hide when the new height overflows the viewport exactly when the
    old one did. Every width the content was laid out at is then final, and
    `placeContents` runs again for the new height before the Y arrange, inside its
    `PlacementScope`: the bars' ranges, the offset kept or clamped, the inner panel's
    height, and a `scrollTo*()` of the frame resolved at the new content (the pending
    edges are put back before it). One pass.
  - **They would show otherwise** (auto-hide, the bar to come or go): the content was laid
    out at the wrong width. The inner panel takes the new height and the ScrollControl
    re-dirties itself (`noteRedirty`), so the canvas's next pass decides the bars from the
    height measured here: two passes, and a narrower viewport never makes the content
    shorter, so that second pass keeps its bars. Before #611 this path resized the inner
    panel before its Y arrange, which re-dirtied nothing: the pass converged with the
    bars ranged over the height at the old width (in a first frame, the inner panel's
    default 10-unit width), for good.

  So a Flow in a scroll view needs a stable gutter to lay out in one pass. Its
  ScrollControl's own preferred height is still its content's as the Y measure saw it,
  at the old width (the ancestors above it are measured from it before its arrange), so
  one that fills its parent is given a requested height its dock does not read
  (`setHeight`), which it then asks for instead (`sizedByRequest`): otherwise
  `--verify-layout` and a resize round trip show the ancestors' preferred heights from an
  earlier frame. FlowDemo does both. The Flow's own Y measure before its X arrange in a
  pass (this stale one) keeps its last height and enters no card
  (`layout::Flow::calculateSize`), so a card's wrapped text is never measured at the
  width it had before the Flow placed it. `tests/unit/scrollWidthDependent.cpp`,
  `tests/unit/flow.cpp` and `ControlTest --scenario flow` pin it.
- **The horizontal wheel.** The wheel has two axes from the input translator to the
  control. `IInputEvent::inputMouseWheelH(int)` is a non-pure hook beside
  `inputMouseWheel` (60 a notch, the same sign convention: a negative delta scrolls the
  content towards its end), returning `false` by default, so a translator or a test
  implementer written before it still compiles and reports the event unused.
  `input::GLFW3::processScroll` passes GLFW's x offset to it (times 60, rounded, as the y
  offset), each non-zero axis on its own call; in a page emscripten-glfw gives the wheel
  event's `deltaX` as that offset (`web_input`'s `board` check). `Canvas` routes both to
  the hovered control, `Base::onMouseWheeledH` for the horizontal one, which bubbles to
  `m_actualParent` as `onMouseWheeled` does, and turns a vertical wheel with Shift held
  into a horizontal one, there and not in GLFW3, so every translator gets Shift+wheel.
  `ScrollControl::onMouseWheeledH` moves its horizontal bar when it scrolls horizontally,
  the bar is shown and enabled and the notch moves it (not at an end), else bubbles: the
  nearest ScrollControl that can move sideways takes it. An `InputCapture` gets the axis
  as `captureMouseWheel(delta, Dim)`, as it arrived, before the Shift mapping (the
  DepthView takes either axis as its one wheel; the ZoomPanel and NodeGraph captures drop
  `Dim::X`, so a sideways swipe zooms nothing mid-gesture as outside one)
  (`tests/unit/horizontalWheel.cpp`, `inputCapture.cpp`).
- **The board: columns that scroll on their own.** `controls::Board` is a ScrollControl
  scrolling horizontally only, whose inner panel is the viewport's height because its
  `contentSize()` is 0 high, so no column's content asks the board for height. Its `BoardColumn`s are Owner-placed
  (`addChild` sets it, `removeChild` gives `Placement::Parent` back): `contentSize()` is
  the shown columns' `getColumnWidth()` (240) each with `getGap()` (12) between them, and
  `contentsPlaced()` puts each at its x, `columnWidth` wide and the viewport's height,
  whatever its cards. A `BoardColumn` is a header Label docked Top (`setHeaderHeight`, 36)
  and a body, a vertical ScrollControl docked Center that its `newChild()` children go
  into (dock cards Top, or put a `layout::Flow` there), with a requested height of 0 so
  it never asks the column for its cards' height. The body's bar is a **stable gutter**
  (`setScroll(false, true)`, `setAutoHideBars(false)`): shown, disabled while the cards
  fit, so a card added to a fitting column changes no card's width and the wrapped cards
  lay out in one pass ("Width-dependent content in a ScrollControl"). The wheel, as
  decided for master-mind's board: the body's `onMouseWheeled` tries its bar and returns
  `true` whatever happened, scrolled, at an end or fitting, so a vertical wheel over a
  column never moves the board; the header, the gaps (the board's inner panel) and the
  board's inset are outside every body, so a vertical wheel there bubbles to the Board,
  which as a horizontal-only ScrollControl scrolls sideways; and the body does not take
  the horizontal wheel, so a horizontal wheel or Shift+wheel anywhere on the board, over
  a body too, scrolls the board. Each keeps the offsets of the others: content that
  grows keeps every offset ("The scroll position"), so a card added or a card's text
  grown moves no scroll position. Both draw nothing themselves (`GWENI_DRAWS_NOTHING`:
  the header, the cards and the bars draw). BoardDemo has five columns of wrapped cards,
  an overflowing Backlog and a fitting Ready; `tests/unit/board.cpp` and
  `ControlTest --scenario board` pin it (`docs/layout.md` -> "Board").
- **The split container: two panes and a bar.** `controls::SplitContainer`
  (`include/gweni/controls/splitContainer.h`) holds two panes, `getFirst()` and
  `getSecond()` (plain containers it makes) or an app's controls (`setPane(i, control)`,
  the made pane `delayedDelete()`d, an app's one taken out given back to the generic
  arrange). Deleting or reparenting a pane clears its slot in `onChildRemoved`, so
  later layouts skip it and `getPane()` returns null until replaced. The panes lie
  side by side (`Horizontal`) or one above the other (`Vertical`), with an
  `internal::SplitContainerBar` between them, a `SplitterBar` whose press, moves, Escape,
  double-click and arrows are the container's. All three are Owner-placed by its
  `layout()` from its size and a `SplitState` (headless, `tests/unit/splitContainer.cpp`):
  the bar at `round(room*fraction)` of the room it has (the extent less `getBarSize()`, 5),
  or where a fixed pane's size puts it (`setFixedSize(pane, units)`: the other pane takes
  the rest), kept inside `[minimum[0], room-minimum[1]]` (`setMinimumSize`) while both fit
  and, when they do not, at the room shared in the minimums' proportion, so the bar never
  leaves the container; a pane's maximum (`setMaximumSize`, 0 for none) is applied before
  the minimums, held while the other pane can take the rest. Nothing the layout clamps is written back, so a fraction or a
  fixed size comes back as the container grows again. `setCollapsed(pane, true)` hides
  the pane and puts the bar at its edge, the fraction and fixed size kept, so restoring
  gives the split back; collapsing one pane restores the other. A press on the bar takes
  the keyboard focus (it is a Tab stop, between the panes' controls: the children go
  first pane, bar, second pane) and starts a drag; each move goes through
  `SplitState::setPosition` (into the fixed size when a pane is fixed, else the fraction,
  clamped to the minimums, a collapsed pane given back when moved away from its edge),
  only when it puts the bar somewhere else (a fraction the room cannot hold exactly is
  left as it is), and back at
  the press's place the press's state comes back exactly; `onSplitChanged` fires once on
  the release of a drag that changed the split, never on its frames. Escape during a drag
  gives back the state the press found and ends the press at once (the release then
  reaches whatever is under the mouse and does nothing), re-hit-testing hover after
  layout even without another mouse move; with no drag it is not taken.
  A double-click on the bar collapses `setCollapseOnDoubleClick(pane)`'s pane and a second
  restores it, each firing `onSplitChanged`; the arrows along the split move the focused
  bar `KeyStep` (10) units, `CoarseKeyStep` (100) with Shift, each firing it too, and the
  two across it are not taken. None of the setters fires it. A drag frame invalidates the
  container alone, so its one layout pass enters the container's subtree and its way up,
  and a pane can hold another SplitContainer. The textured `SplitContainerBar` renderer is
  one slot in the `SplitContainerBar`, `-Hover`, `-Down` (dragged), `-Focus` (focused,
  neither hovered nor dragged) or `-Disabled` surface. SplitContainerDemo (the shell's
  "Split container") is a fixed sidebar beside a vertical split of a nested horizontal one
  over an output pane a double-click folds; `tests/unit/splitContainerInput.cpp` and
  `ControlTest --scenario split-container` pin it (`docs/layout.md` -> "SplitContainer").
- **The dock space: a layout as data, its controls built from it.** `controls::DockSpace`
  (`include/gweni/controls/dockSpace.h`, #990, replacing GWEN's DockBase,
  DockedTabControl and TabTitleBar) is a docking workspace whose source of truth is a
  headless `controls::DockLayout` (`include/gweni/controls/dockLayout.h`,
  `tests/unit/dockLayout.cpp`): a binary tree of splits (`Horizontal` or `Vertical`, a
  fraction or one child's fixed size) over tab groups (an ordered list of panel ids,
  an active one and a collapsed flag), the floating windows, each a tree of its own
  with a rect (`FloatId`), and the hidden panels, which stay in their group so `show`
  puts them back where they were. Node ids are handed out once and never reused (they
  are not saved); a tree never holds an empty group or a one-child split; every
  operation returns whether it changed something and refuses what it cannot do (an
  unknown id, a move onto itself, a window's only panel floated again) with nothing
  changed. `DockLayout::Root` (-2) names the main tree as a target: an edge area docks
  beside the whole tree. `toJson()`/`fromJson()` are the saved form (`"version": 1`).

  The app makes its `DockPanel`s with `newPanel(id, title)` (its content its own
  children; `setIcon`, `setMinimumSize`/`setMaximumSize`, `setClosable`,
  `setFloatable`, the group and edge areas it may go to, `dockAreaBit()` masks and a
  `DockFilter`, `setShowTitleBar`, `setFramed`) and places them with `dock(panel,
  target, area, share)`: Center into the target's group as a tab, Left/Right/Top/Bottom
  beside the target's group, or with no target at the space's edge; `hide`/`show`,
  `collapse` (the group folded to its header), `activate`, `setPanelSize` (the split's
  fixed size: a sidebar keeping its width), `close` (a closable panel undocked, still
  the space's) and `floatPanel(panel, rect)`. Every one changes the layout and then
  `sync()`s the controls to it: an `internal::DockSplit` (a SplitContainer, its
  `SplitState` the node's split and the pane limits from its subtree's panels,
  `limitsOf`) per split and an `internal::DockGroup` (a TabControl of the panels as
  pages, its tabs `internal::DockTab`s) per group, each kept by its node id, so a
  change rebuilds nothing that stays; a node gone hides its control and
  `delayedDelete()`s it; a panel out of the layout is parked in the space, hidden and
  Owner-placed, its tab no group's (so a tab drawn after its group went reads nothing
  of it). A group showing one panel shows that panel's `internal::DockTitleBar` (its
  title, a close button for a closable one, a double-click folding the group) in its
  frame, two or more its strip; a lone panel that is not framed has no header, no
  padding and no frame, the whole pane (the demo shell's page area). A group whose
  panels are all hidden takes no room and its split no bar. The setters fire nothing:
  `onLayoutChanged` fires once per user change (a tab chosen, a split dragged, a group
  folded, a tab closed, a drop), `onPanelClosed` for the user's close.

  **The drag.** A press on a tab, a one-panel group's title or the strip around the
  tabs (the strip takes no mouse input: the group does) moved `DragThreshold` (5) units
  drags the panel or the whole group: the space takes the canvas's input
  (`Canvas::setInputCapture`, so nothing is hit-tested and the hover and focus stay),
  the tab's press look given back. Each move finds the target from the groups' rects:
  the compass of the group under the mouse (Center, Left, Right, Top, Bottom,
  `TargetSize` 32 with `TargetGap` 4, `compassTargetRect`) and the four edge targets
  `EdgeInset` (8) in from the space's edges (`edgeTargetRect`), those the panel's masks,
  its filter or the layout refuse (a group into or beside itself) not shown. The
  `internal::DockDragOverlay` is one canvas overlay of ten slots, the preview
  (`previewRect`: the group's `LeafShare` 0.5 beside it, the space's `EdgeShare` 0.25 at
  an edge, the whole group into it) and the nine targets, the one under the mouse lit,
  in the `DockPreview`, `DockTarget` and `DockTargetHot` surfaces, and it is marked
  only when a slot changes, so a move that keeps the target writes nothing and one
  that changes it writes the overlay's ids alone, laying nothing out. A release on a
  target docks there (one `onLayoutChanged`); on nothing it floats a floatable panel
  (every panel of a dragged group) at the mouse, at least `FloatMinWidth` x
  `FloatMinHeight`, kept inside the canvas, and cancels otherwise; Escape cancels with
  the layout, the tab and the next release as they were. A panel or the space deleted
  mid-drag ends it with the input given back.

  **Floating windows.** Each floating tree is an `internal::DockFloatWindow` (a
  WindowControl on the canvas, made by the space and deleted with it) holding the
  tree's root control, titled by its root group's shown panel (that group then shows
  no title bar), closable with it. A press on its title bar drags the window
  (`beginWindowDrag`): a pure move kept inside the canvas, the layout's rect written
  on the release, or over a target of the space its root group docked there and the
  window gone; no target shows or is dropped on until the mouse has moved
  `DragThreshold` from the press, so a click on the title docks nothing; Escape puts
  it back. A window's group takes a dragged tab and a tab
  dragged out of it docks in the main tree; its resize writes its rect, its close
  button closes its panel; a window the app deletes deletes its panels with it. A window made
  before the space has a skin (in a parent's constructor) is skinned as it is synced.

  **Saving and workspaces.** `saveLayout()` is the layout's JSON (the tree, the splits,
  the panels' ids, the active tabs, the floating rects, the hidden and collapsed
  panels); `restoreLayout(json, factory)` moves the panels the space holds there, asks
  the `PanelFactory` (else `setPanelFactory`'s) once for each id it does not hold,
  leaves out one the factory does not know, undocks a held panel the layout does not
  name, fires nothing, and refuses text that is no layout. Named workspaces keep a
  layout each: `saveWorkspace(name)` keeps the current layout and makes it current,
  `switchWorkspace(name)` keeps the current one's first and restores the other (so a
  switch and back gives the first arrangement), `removeWorkspace`, `workspaceNames`;
  the app keeps them (`workspacesJson()`, `loadWorkspaces()`), or
  `setWorkspaceStorageKey(key)` keeps them in `platform::storageSet`, rewritten on
  every save, switch and removal, a fresh space reading them back and restoring the
  one that was current.

  The demo shell (`Demo`) is a DockSpace, `DemoDockSpace` (`Demo::dockSpace()`): the
  page area an unframed, untitled panel that does not float, the demo list docked Left at a fixed
  153 units and the Output pane Bottom at 198. DockSpaceDemo (ControlTest's `--list`,
  not the shell) is an editor's five panels (Scene, Game, Hierarchy, Inspector 160 to
  320 units wide, a closable Console) with an Editing and a Debugging workspace (the
  Debugging one with the Console floating) and a factory that makes any of them again.
  `tests/unit/dockSpace.cpp`, `dockSpaceDrag.cpp`, `dockSpaceFloat.cpp` and
  `dockSpaceLayout.cpp` pin it, with `ControlTest --scenario dock` (`controltest_dock`,
  `_vulkan`, `controltest_verify_layout_dock`), whose comment lists its checks.
  `gweni_bench`'s `dock-preview` (a tab dragged across the targets of four leaves holding
  N Labels between them) is `scaling=local`: a frame writes the overlay's slots alone,
  hit-tests nothing and lays nothing out at any N; its `allocs_flush` is in
  `bench_scaling`'s EXCLUDED with #671's draw-list rebuild (the translucent preview
  moving over the Labels' runs). `docs/layout.md` -> "DockSpace" has its layout.
- **The virtual list: a pool of the rows on screen.** `controls::VirtualList`
  (`include/gweni/controls/virtualList.h`) shows `setItemCount(n)` fixed-height rows
  (`setRowHeight`, 20 by default) through a pool of row controls: `ceil(viewport/rowHeight)+1`,
  made by the row factory (`setRowFactory`; by default `internal::VirtualListRow`, a
  `Selectable` that never stays selected, since the row shows another item once the list
  scrolls, and fires `onItemPressed` with its item) and filled for an item by the row
  binder (`setRowBinder(row, index)`). The pool is created or deleted only when the
  viewport's height changes, so 100 000 items have the controls, primitive ids and text
  ids of the dozen or so rows on screen, and a frame costs what those rows cost.
  **A resized pool gets fresh rows:** in the frame its size changes, `contentsPlaced`
  first works out which rows keep their item, then deletes the rows the items in view
  do not reach, wherever they are (each giving up its press and focus first), and
  appends fresh rows up to the new size; it does not keep the back ones. So a list
  grown and shrunk back with no scroll between holds the pool a list built at that
  size does: the same rows in the same child order, and a spare that was never bound,
  measured, placed or drawn, not one shown at the larger size with its bounds, text,
  slots and run (issue #479). A released primitive slot's vertexes are zeroed
  (`SlotRenderer::releasePrimitive`), so a fresh row given a deleted row's ids reads as
  a never-written slot too, and `ControlTest --scenario resize` holds on
  VirtualListDemo, whose list fills the canvas's height. The cost, only in a frame whose
  pool size changes (one that already makes or deletes rows and renumbers z), is one
  row made and one deleted more than needed while the items fill the viewport; when
  they end inside it (a short list, an empty one), every hidden row past the last item
  is deleted and made again, on a grow as on a shrink.
  **Positions stay small:** nothing is `n*rowHeight` high. The list is a `ScrollControl`
  with *virtual content* (`ScrollControl::setVirtualContentHeight`): the vertical bar is
  decided and ranged from that height, but the inner panel is the viewport, not scrolled
  vertically, and the scroll position is the control's vertical offset
  (`getVerticalScrollOffset`, 0 to `getMaxVerticalScrollOffset()`, see "The scroll
  position" above), which the bar shows as a fraction and which a bar the user moves
  (thumb, buttons, wheel) sets. Each row is placed in the viewport at `index*rowHeight-offset`, so every
  rect drawn is on screen: a list of millions of rows never comes near the int16 device
  range (`cullOutOfRangeQuad`) or the slot ceiling. The content height is capped at
  `INT_MAX` units. **Binding** happens in the Y arrange, in `contentsPlaced` (called by
  `ScrollControl::arrange` right after `placeContents`, under a `PlacementScope`): the
  rows still showing an item in view keep it and are not bound again; the others take
  the items that came into view and are bound, then measured in X, since the X
  measuring of the pass is over; a row showing nothing (the spare one while the offset
  is a whole number of rows, the rows past the last item) is hidden. So a one-row scroll
  moves the rows on screen (their glyph slots; an idle row's slot is hidden and costs
  nothing) and binds one, a jump binds the rows whose item changed, and a count that
  changes binds only the rows that came into view, keeping the offset inside the new
  content. Rows made during the pass are made under a `Base::PartScope`, so their
  constructors' defaults are not counted as layout requests. The binder must only set a
  row's content. It must assign or clear every per-item text source it owns on
  **every bind**, since the physical row retains its previous sources. Selection is
  applied before the binder; hover and selection changes never rebind. For example:

  ```cpp
  list->setRowBinder([&items](controls::Base *control, size_t index) {
      auto *row=gweni_cast<controls::Selectable>(control); // default row factory
      const auto &item=items[index];
      row->clearTextColor(); // this item inherits unless it supplies a source below
      row->setText(item.title);
      if(item.failed)
          row->setTextColor(Color(230, 90, 100));
      else if(item.highlight)
          row->setSkinTextColor(controls::internal::SkinTextColor::LabelHighlight);
  });
  ```

  A style deliberately shared by all physical rows can instead be set in the
  factory and left alone by the binder. **A row's interaction state is its item's:**
  a row given another item gives up the mouse it holds (a press on its old item is
  cancelled, its depressed look dropped) and the keyboard focus, so neither acts on
  the item it shows now; and when a
  shown row moved, was bound again or was shown or hidden, the list calls
  `Canvas::hoverMayHaveMoved()`, and `input::onCanvasThink`, which runs after the
  frame's layout, hit-tests the hover again at the resting mouse (on the canvas the
  mouse last moved on, unless a capture pins it). So after a wheel the highlight is on
  the row under the mouse, and a click with no move in between presses that item.
  `scrollToItem` is resolved by the next layout, with the viewport it gives, so it works
  before the first one and in the frame of a resize. The latest scroll request in a
  frame decides the view: a `scrollByRows`, a `setVerticalScrollOffset` (virtual on
  `ScrollControl` for it), a wheel notch the list takes and a move of its bar by the
  user each drop a `scrollToItem` still pending (#661). The bar's arrows and track tell
  the list nothing, so every request first takes a bar moved since the last layout
  (`takeBarScroll()`, below), as does the list's own Y arrange: a move found there came
  after every request made so far. `scrollRequestSerial()` counts the requests (an
  offset only when it moves the offset or drops a pending item; not an edit's keeping
  of the rows on screen, nor a layout). `scrollByRows`,
  `firstVisibleItem`, `rowForItem`/`itemForRow` and `refresh`/`refreshItem` are the
  rest; a wheel notch scrolls `setWheelRows` rows (3). VirtualListDemo holds 100 000
  items.
- **The virtual list's variable mode: a height index and an anchor.** A list given an
  item measurer (`VirtualList::setItemMeasurer((index, width) -> height)`) gives each
  item its own height, the measurer's at the rows' width, and a null one gives fixed
  mode back, which is the code path above unchanged (`bench.sh compare` flags nothing
  in its scenes, and `controltest_virtual_list` and `controltest_data_table_virtual`
  hold). **Heights come from a measurer, not from laying a row out:** rows are bound in
  the Y arrange, and a row's height must be known before the rows below it are placed,
  in the same pass. For wrapped text the measurer is the wrap `internal::Text` does:
  its line breaking is `text::wrapLines`/`text::splitWords` (`include/gweni/text/wrap.h`),
  a pure function of the string, the width and a width measure, which a wrapped `Text`
  calls with `measureText()` in its font and `Base::wrappedTextLines()`/
  `wrappedTextHeight(font, string, width)` call for anyone else, so a row measured with
  them is laid out at that height (VirtualListVariableDemo's rows: a wrapped
  `VirtualListRow`, its height the wrap at its width less its padding, plus the
  padding). **The height index** is `controls::HeightIndex`
  (`include/gweni/controls/heightIndex.h`), a B+-tree of sums: leaves of up to 256
  items, each a height and the generation it was measured at, inner nodes of up to 64
  children holding their subtree's count, height sum and lowest generation. Append,
  insert, erase (a pop from the front included) and set cost O(log N) plus the items
  added or removed, `offsetOf` (item to offset), `itemAt` (offset to item) and
  `firstStale` (the next item measured before a generation) O(log N), the size, the
  total and the lowest generation O(1); a Fenwick tree has no middle insert or erase
  and no pop from the front, which a capped log and an editor's line edits need
  (`tests/unit/heightIndex.cpp` holds it to a vector under random edits). The content
  height is the index's total, capped at `INT_MAX`; an item not measured counts at the
  estimator's height (`setItemEstimator`, for items added after it is set), else the
  last measured height, else the row height. **The scroll position is an anchor:** the
  item at the viewport's top and how far it is scrolled out (`getAnchorItem`,
  `getAnchorOffset`). Each layout measures the items on screen from the anchor down
  until they fill the viewport (and up from the last one when the end shows, or after a
  scroll to the bottom), places them one below the other from it at the index's
  heights, and only then sets the content height, the bar and the offset from the
  anchor through the index. `m_scrollOffset[1]` stays the bar's view of it: the list
  keeps the offset the anchor last gave, and any other at the next layout (the bar, the
  wheel, `setVerticalScrollOffset`, `scrollToBottom`) was a scroll, anchored at its
  offset; `scrollToItem` and `scrollByRows` (by whole items) move the anchor itself.
  An edit between two layouts anchors such a scroll first, a bar the user moved (its
  amount no longer the one the list last showed) included, so the edit keeps it. A bar
  moved to between two units keeps its amount while it rounds to the offset at the same
  range, as a ScrollControl's does (#512), so moves of the bar of under half a unit add up.
  `scrollToItem` measures the items from the anchor down to its item, or down to the
  viewport's bottom when it is further, before it decides whether the item is in view:
  estimates would say an item shows that does not. An item at least as tall as the
  viewport (a long wrapped line) goes to its top, never its bottom, so a second call
  on it changes nothing; `scrollToItem(index, partTop, partHeight)` asks for a part of
  it instead (a wrapped line's visual row), and such an item scrolls only as far as
  puts that part in view. So an item above the top changing height, items inserted or removed above it, and an
  estimate refined into a measure move the offset and the thumb, never a row on
  screen. **Edits** (`insertItems(at, n)`, `removeItems(at, n)`, `setItemCount`,
  `itemChanged(i)`, which measures that item again at once) cost O(log N) in the
  item count: the pooled rows' items are shifted by index arithmetic, so a row of a
  moved item keeps it and is not bound again, and one of a removed item gives up its
  press and focus and is free for the next layout (which tests the hover again); the
  item at the top stays there, or, removed, the one after the removed ones takes its
  place (a `setItemCount` cutting it off leaves the anchor past the end, which an
  insert above it keeps there, so the next layout shows the end). Fixed mode gets the same edits by whole rows. In both modes the top is where the bar is when the edit is made: a bar the user moved since the last layout is taken first, at the content it was moved against, as `placeContents` would take it. **Stuck to the end**
  (`setStickToEnd(true)`), every layout puts the last item's bottom at the viewport's
  bottom, through appends, removals and new heights, in their frame; only the app
  sticks or unsticks it, a scroll does not. **The pool** is the viewport at the
  smallest height measured, `ceil(viewport/minHeight)+1`, the same at 1 000 and 100 000
  items. **The vertical bar always shows** in variable mode (disabled while everything
  fits, `setAutoHideBars(false)`, given back on leaving it): otherwise a height measured
  in the pass could show or hide the bar, narrow the rows' width and call for a second
  pass. **A new width is one counter:** the measure generation goes up by one, so every
  item is stale without a walk (`refresh()`, the items changed, is one too, and so is a new
  text layout, the renderer's `textLayoutSerial()` moving as a runtime `setTextAA` moves it,
  which `placeVariable` reads with the width, as `Text` keys its measures; a canvas scale
  is none, since `measureText` gives the same units at every scale); the layout of the resize measures the items on screen
  at once and keeps the anchor, and the rest are measured by the **idle re-measure**,
  an animation registered only while some item is not measured at the generation (a
  new width, items added or never shown), up to `setRemeasureBudget` items a frame (64;
  0 measures only what shows), from the item at the top down and then from the first,
  through `firstStale`. Its new heights move the offset and the thumb through the
  anchor; once every item is measured it finishes, so a settled frame runs, measures
  and lays out nothing. Meanwhile the thumb creeps; nothing on screen moves. A shown
  row whose bounds or preferred height is not its item's measure (a measurer that
  disagrees with the row) is reported by layout verification, through
  `Base::verifyOwnLayout` (`docs/layout.md`). `ControlTest --scenario
  virtual-list-variable` holds all of it on VirtualListVariableDemo at 1 000 and 100 000
  items, `tests/unit/virtualListVariable.cpp` on the headless fixture, and the
  `vlist-variable-scroll` bench scene is local. Wrapped rows given an item with another
  line count gain or lose line `Text`s, so a scroll may renumber z inside the list.
- **The code editor: the lines on screen, in cells.** `controls::CodeEditor`
  (`include/gweni/controls/codeEditor.h`) is a `VirtualList` in fixed mode (in its
  variable mode once wrapped, below) over a `text::Document` it owns (`getDocument()`; "The document and undo model"): one
  `CodeLine` row per line in view plus one, each holding its line as **one text run**
  (an `internal::CodeLineText` in the editor's font, coloured by its line's tokens
  with `setLanguage`: "Syntax highlighting") and two primitives of its own, a line
  background (`CodeCurrentLine` on the caret's line) at the row's z and the selection
  rect at the Text's z, behind every glyph (`CodeSelection`). The row height is the
  font's `lineHeight()`, so a document of 100 000 lines has the controls, ids and slots
  of the forty or so on screen, and a frame costs what they cost
  (`tests/unit/codeEditor.cpp`: the pool and the live ids the same at 1 000 and
  100 000 lines). The document's observer maps each `LineChange` onto the list: lines
  replaced in place are `refreshItem`ed (their rows bound again), lines added or
  removed are `insertItems`/`removeItems` (the rows below shift to their new lines by
  index arithmetic, unbound, and a line that came into view gets a row in the next
  layout), so a keystroke rewrites its line's run and a line break mid-screen moves
  the rows below it, nothing past the screen. The content's width is the longest
  line's, in cells, kept as a count of lines per width (`m_widthLines`), the new
  lines' widths added before the old ones are taken away, so an edit never scans every
  line; its vector of per-line widths grows to powers of two, as the document's own
  vector of lines does, so the first line break after a new text copies nothing. The
  `code-edit` and `code-scroll` bench scenes hold every per-frame counter at
  N=10 000 to N=1 000 (`bench_scaling`).

  **Cells.** The font is the skin's mono face (`getDefaultMonoFont()`, DejaVu Sans
  Mono), a fixed-width face whose runs lay every codepoint in whole terminal cells
  ("Font fallback"), so every column is `text::cellCount()` cells: 2 for a wide
  glyph, 0 for a combining mark, 1 otherwise (`text::stringCells`). The cell is the
  advance of `'0'`, read as `measureText` of 32 zeros over 32 (an SDF run's
  fractional advance reads as its average), with the line height, in the editor's X
  `calculateSize` under a `PlacementScope`, once per font, renderer, text layout
  (`textLayoutSerial()`) and canvas scale; a column's x is
  `TextInset + floor(column*cellWidth)` on every line, so a line of CJK keeps the
  lines below on the same columns. The caret, a click (`text::byteNearestCell`), the
  selection, Up and Down's goal column (`text::byteAtCell`: before a wide glyph the
  column falls inside) and the tab stops are all in cells. A caret stop is a
  codepoint boundary not followed by a combining mark (`text::nextCaretStop`,
  `prevCaretStop`; `caretStopAt` snaps a position inside a codepoint or before a
  mark), so a mark moves with its base. Malformed UTF-8 (a Latin-1 file, a cut
  sequence) is read as `utf8CodepointAt` reads it, each stray byte one U+FFFD and
  one stop, walking forward and back alike (`text::utf8PrevCodepoint`), so the
  caret crosses it a byte at a time and Backspace removes it a byte at a time. A cell width that changes after the first read (a font of another
  advance) marks the rows holding the selection and the caret again, since their
  rects are in cells even where the rows keep their bounds.

  **Caret and keys.** The caret and the selection's other end are document positions
  (`getCaret()`, `getAnchor()`), so a selection whose ends are off screen survives
  scrolling and edits of other lines. The caret is drawn by the editor's own renderer
  at `getOverlayZIndex()` (`overlayLayers()` 1), in front of every row, one unit wide
  and a line high, cut to the viewport (`getCaretBounds()`); it blinks through
  `internal::CaretBlink` (`include/gweni/controls/caretBlink.h`), the animation
  `TextBox`'s caret uses too, registered while the editor has the focus, each edge a
  `StateChange_Caret` that rewrites the caret's slot alone (the animation calls the
  control's `Base::updateCaretBlink()`, so it has no member and costs a TextBox no
  more than its own did). Arrows, Home (the first non-blank, and from there column
  0), End, Ctrl+Home/End, PageUp/PageDown (the view and the caret by the viewport's
  whole lines; `keys::PageUp`/`PageDown` reach a control as
  `Base::onKeyPageUp`/`onKeyPageDown`), Ctrl+Left/Right (blanks, then a word of
  letters, digits, `'_'` and non-ASCII, or a run of punctuation, and line ends),
  typing (UTF-8), Backspace, Delete, Return (keeping the line's leading blanks up to
  the caret) and Ctrl+C/X/V through `platform::setClipboardText` and
  `requestClipboardText` (see "The clipboard").
  A move puts the caret in view: its line through `scrollToItem` when the last
  layout left it out of view (a move inside the view lays nothing out), its column at
  once with a cell to spare.

  **Selection.** Each row holds the cells of its line the selection covers (its end
  one cell past the last glyph when the line's break is selected too), set by the
  editor over the pool when the selection changes, a row is bound or lines shift, and
  draws it as one rect, `columnX(begin)` to `columnX(end)`, a line high, at any scale
  (`tests/unit/codeEditorSelection.cpp`). Shift with the keys extends it from the
  anchor; a press and a drag select to the mouse, and with the mouse past the
  viewport's edge an animation scrolls the view on the canvas clock (`AutoScrollBase`
  plus `AutoScrollRate` units a second per unit past the edge, the fraction carried),
  the caret with it; Shift+press extends; a double-click selects the word, the
  punctuation run or the blanks under the mouse; Ctrl+A selects everything;
  `getSelectedText()` is the document's `textIn(getSelection())`.

  **Undo, Tab, read-only.** Every edit the editor makes goes through one path, which
  records it on a `text::UndoStack` with `TextBox`'s coalescing (typing, the two
  deletes, Return, paste and cut each their kind); Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z
  apply a step's inverses or records and give back its selection, the caret in view.
  An edit the app applies to the document (or `setText`) clears the history. Tab
  inserts spaces to the next multiple of `setTabWidth` (4) cells, in place of a
  selection inside one line; over several lines it indents each by the tab width,
  and Shift+Tab outdents the caret's line or the selected lines to the stop before
  their indent (a leading tab character is one stop), one undo step. Tab never moves
  the focus out of the editor; Escape arms the next Tab or Shift+Tab to (any other key
  disarms it), and `setTabInsertsSpaces(false)` gives Tab back to the focus.
  `setReadOnly(true)` draws no caret and no current line and makes no edit, the
  moves, the selection, Ctrl+A and Ctrl+C left working, and Tab moving the focus
  (`tests/unit/codeEditorUndo.cpp`). In a page emscripten-glfw prevents the default
  of the keys it hands the canvas, so Tab moves no browser focus and Ctrl+Z runs no
  page undo (`web_input`'s `codeeditor` check).

  **Line numbers.** `setLineNumbers(true)` adds `internal::CodeGutter`, the editor's
  own child (made with the inner panel set aside, so it is not in the scrolled
  content), in a left padding the editor keeps for it: `2*GutterInset` plus the line
  count's digits in cells. One right-aligned `internal::CodeLineNumber` per pooled
  row, paired with its row by control id (a deleted row's address can come back as a
  fresh row's, which would hand the fresh row a used number), so a row the pool
  drops takes its number along and a resized gutter holds what a fresh one does; the
  numbers are bound with the rows in `contentsPlaced`. The gutter does not scroll
  sideways, takes no mouse (a press on it, or anywhere left of the viewport, is at
  column 0 of the line beside it, however far the view is scrolled), and a new digit count (999 to 1000 lines) is a new padding of the
  editor's, set in its X `calculateSize` under a `PlacementScope`, which lays out the
  editor alone (`tests/unit/codeEditorGutter.cpp`: the same layout entries with and
  without a panel of Labels beside it). The theme's `CodeEditor`, `CodeEditorFocus`,
  `CodeGutter`, `CodeCurrentLine` and `CodeSelection` surfaces and the
  `CodeLineNumber` and `CodeLineNumberCurrent` text colours
  (`Colors.CodeEditor.LineNumber`, `LineNumberCurrent`, read again by the numbers'
  `updateColors()`) are in the ThemeEditor and strict mode. CodeEditorDemo (the
  shell's "Code editor", and in the README gallery) holds 5000 generated lines of YAML,
  highlighted; `controltest_code_editor` holds a typed character, an undone burst, a
  block scalar opened and undone, Return and a scroll to the part of the editor each may
  touch.

  **Wrap.** `setWrap(true)` wraps every line at the rows' width, counted in cells
  with no measuring: `text::wrapCells` (`include/gweni/text/cellWrap.h`) gives a
  row the caret stops that fit in `wrapCellsFor(width)` cells (the width less
  `TextInset` on both sides), a word that does not fit going to the next row whole
  and one wider than the row cut between stops; blanks (`' '`, `'\t'`) always fit,
  so a run of them past the edge hangs on the row it ends, as a textarea's spaces
  do, and a row never starts with the blanks that ended a word; a stop wider than
  the row (a wide glyph at 1 cell) is a row of its own (`tests/unit/codeEditorWrap.cpp`).
  The horizontal bar goes, and the list goes to its variable mode ("The virtual
  list's variable mode"): a line is one item, its height its visual rows times the
  line height. The measurer is `wrapRowCount` at the rows' width (O(line)); the
  estimator a line's cells over the wrap cells (O(1), from the widths the editor
  keeps anyway), and every line is estimated again whenever the wrap width or the
  line height changes (`applyWrapMeasurer`, from `contentsPlaced` before the list
  places its rows): O(N) arithmetic once per width, the lines on screen measured by
  that layout, the rest by the idle re-measure. An edit measures again only the
  lines it replaced (`itemChanged`), so a keystroke costs its line's wrap whatever
  the document's length (the `code-edit-wrap` bench scene, local: it has no line
  numbers, since a gutter as wide as the line count's digits makes the wrap width
  depend on the count). A `CodeLine` shows each visual row as a `Text` of its own,
  a line height below the one before, made as its line needs them and deleted as it
  needs fewer (a spare row keeps none), so a row holds what a row bound to its line
  at that width holds; highlighted, each takes the line's colour spans over its own
  bytes, counted from its start. Toggling wrap, and a new size that wraps again or a new
  viewport height, keep the caret's line on screen (`scrollToItem` of it when it was
  shown), and of a line taller than the viewport (one paragraph in a short field) the
  caret's visual row: `revealCaretRow()` asks the next layout for it, and that
  layout's `contentsPlaced`, once it knows the wrap width, gives the row's place in
  the line to `scrollToItem(line, partTop, partHeight)`, while the caret's request is
  still the list's last.

  **The latest scroll request in a frame decides the view** (#661), wrapped or not,
  as it does in the list ("The virtual list"). The editor records
  `VirtualList::scrollRequestSerial()` after the caret's own request (a
  `scrollToItem()`, or wrapped an offset), so it knows whether the last request is
  the caret's rather than guessing from the pending item's index. A move judges the
  caret in the view a bar the user moved before it gives (`takeBarScroll()` first). A
  caret move that needs no scroll re-targets a `scrollToItem()` still pending (an
  earlier move's in the frame, the app's) at its own line, which the layout finds in
  view, so of two moves in one frame (Ctrl+End, Ctrl+Home: a scripted `--key` run, a
  browser's input between frames) the later decides; a `scrollToItem()`,
  `scrollByRows()`, offset, wheel notch or bar move after the move is where the view
  ends (the list drops the caret's pending item), and so is one in a resize frame,
  over the resize's keeping of the caret's line; a caret request of the frame, by
  offset too, puts its row in view at the new width even when no row showed its
  line; an app's edit that merges the caret's line into the one above (the list's
  request moved to the line after it) moves the caret's request to the caret's new
  line (`tests/unit/codeEditorScrollRequests.cpp`).

  **Visual rows.** Wrapped, Up and Down move a visual row at a time, inside a line
  and across lines, the goal column a column in cells on the row; Home and End go
  to the visual row's start and end first, then to the line's (Home's first
  non-blank and column 0, End its end); a click lands on the visual row under it
  (`HeightIndex::itemAt` of the point's offset in the content, the row the line
  height's step into the line); PageUp and PageDown move the view and the caret by
  the viewport's rows. A byte at a wrap point is both the end of the upper row and
  the start of the lower one: the caret is drawn at the upper row's end after End,
  a click past a row's end or Up/Down landing past it (`isCaretAtRowEnd()`), at the
  lower row's start after any other move or an edit of its line (an edit of another
  line keeps the look), and `getCaretRow()`/`getCaretBounds()` follow. A move puts the caret's visual row in view through the scroll offset (the
  row's top is the line's `offsetOf` plus its rows above), or through
  `revealCaretRow()` for a line not measured at this width or a row past the last
  layout's content (an auto-height field grown past its max by the keystroke)
  (`tests/unit/codeEditorWrapEditing.cpp`). Wrapped, the selection draws one rect
  per visual row it covers (`CodeLine::getSelectionRects`), between its cells on
  that row from the row's start: a row it goes on past is covered to its last cell,
  at most the wrap cells (hanging blanks are cut at the edge), the line's last row
  one cell past its last glyph when the break is selected, and a selection reaching
  a wrap point covers nothing of the row beyond it; the rects are in units, the
  same at any scale, and the selection stays in document positions. The textured
  `CodeLine` renderer takes a slot per rect after the line background, two at least,
  and gives the rest back, so an unwrapped row keeps its two
  (`tests/unit/codeEditorWrapSelection.cpp`).

  **Auto-height.** `setAutoHeight(minLines, maxLines)` (`maxLines` 0 turns it off)
  makes the editor's preferred height its visual rows (its lines, unwrapped)
  clamped to `[minLines, maxLines]`, times the line height, plus its padding. They
  are counted in the editor's Y `calculateSize`, which runs once every width is
  final (`docs/layout.md`), at the width with no vertical bar, and the count stops
  past `maxLines`, so a layout of the editor costs the wrap of the lines up to that
  many rows whatever the document's length. Vertical scrolling turns on only past
  `maxLines` (`setScroll`'s vertical, under a `PlacementScope`), so a form field
  shows no bar until it needs one; since a narrower width only adds rows, the bar
  past the most rows changes nothing of that answer. A row more or fewer is a new
  preferred height of the editor's, which its parent lays out in the same pass: the
  editor's subtree and its ancestors are entered, and each field a dock moves is
  entered once (its own arrange), none of their subtrees
  (`tests/unit/codeEditorAutoHeight.cpp`: a form of 20 fields below the editor
  costs the growth 18 entries more than one of 2).

  **Plain mode.** `setPlain(true)` is the form-field preset, a textarea: wrapped, no
  gutter, no current-line background, the theme's text-field look (the `TextBox`,
  `TextBoxFocus` and `TextBoxDisabled` surfaces) and Tab moving the focus
  (`setTabInsertsSpaces(false)`), as in a browser; code mode keeps capturing Tab.
  It is still monospace, every column a cell of the mono face, as everywhere in the
  editor; a form field sets no language (`setLanguage`, "Syntax highlighting").
  `setPlain(false)` gives back the code look, the current line and Tab's editing,
  and leaves the wrap and the gutter as they are. CodeEditorDemo's "Wrap lines"
  toggle wraps its document (each agent's prompt line wraps); CodeEditorFormDemo
  (ControlTest's `--list`) is a form of plain auto-height fields, a description of
  3 to 8 rows and a comment of 2 to 6. `controltest_code_editor` goes on wrapped
  through the toggle (a typed character keeping its line's rows writes its row, the
  gutter and the caret alone, one adding a row moves the rows below inside the
  editor, the toggle and a smaller canvas keep the caret's line on screen, a wrapped
  line's selection draws its fill on each visual row) and ends on the form's
  comment field growing a row in one pass.
- **The code view: a read-only CodeEditor that sizes to its content.**
  `controls::CodeView` (`include/gweni/controls/codeView.h`) is a `CodeEditor` in its
  read-only mode, for what a dashboard shows and nobody edits there: a diff between two
  versions of a prompt, a config file, a one-line install command. It keeps the
  editor's rows, highlighting, optional gutter (off by default) and selection (a drag,
  Shift+click, a double-click, Ctrl+A; Ctrl+C copies) and draws no caret and no current
  line; typing, the editing keys, cut, paste and undo change nothing, and Tab moves the
  focus. Read-only, `CodeEditor::caretChanged()` marks nothing (the caret is hidden
  once, by `setReadOnly`), so a scroll or a click writes no slot of the view's own, and
  `isCaretVisible()` is false.

  **Its size.** It is `{Shrink, Shrink}`, and its constructor forgets the 200-wide size
  `VirtualList`'s constructor asks for (that request would otherwise be the app's: "Sizing
  a dock-None control" in `docs/layout.md`), so placed by a Base parent it is as tall as
  its lines and as wide as its longest line (`contentSize()`: the cells, the one after
  them and `TextInset` on both sides) inside its padding, with no bar; in a layout cell
  it is that cut to the cell, docked what the dock gives it, and a `setSize` is its size.
  Wherever that is smaller than the content it scrolls as the editor does. In the Y
  measuring, its width final, a view whose longest line is wider than its viewport adds
  the horizontal bar's height to its preferred height, as auto-height does, so a long
  one-line command docked in a narrow column still shows its line above the bar. In the
  X measuring, a height the app asked for (`setHeight`, `setSize`) too short for its
  lines adds the vertical bar's width (`BaseScrollBar::getButtonSize()` and its
  margins), so the longest line fits beside the bar. A height a dock or a layout cell
  gives it comes only after its width is measured, so there it is sized from its lines
  alone and its longest line goes under the bar; give it a width as well.

  **Diff rows.** `CodeLine::DiffKind` (`None`, `Added`, `Removed`, `Hunk`) is the bound
  line's kind, read from its first token where that starts the line
  (`CodeEditor::diffKind`): the diff tokenizer's `Added` and `Removed` for a `+` or `-`
  line inside a hunk (it counts the hunk's lines, so a `---` header is not one) and
  `Hunk` for the `@@` header. It is set in `CodeLine::updateColorSpans()`, where the
  row's spans are, so as a row is bound, its line is re-coloured or the language
  changes, and marks `StateChange_Background` only when it changes. Only a view asks
  (`CodeEditor::showsDiffRows()`, a protected virtual: `CodeView`'s is true with the
  registry's diff tokenizer, so `setLanguage("diff")` or `setFileName("x.patch")`); an
  editor in the diff language keeps its plain rows. The textured `CodeLine` renderer
  draws the kind in the row's line-background slot (slot 0) from the `DiffAdded`,
  `DiffRemoved` and `DiffHunk` surfaces, the current line still first, and hides it for
  `None`; the text keeps the token colours (`CodeAdded`, `CodeRemoved`, `CodeHunk`). A
  scroll binds the rows that came into view, so it writes the rows' and the bars' slots
  and nothing else.

  **The copy button.** `setCopyButton(true)` makes an `internal::CodeViewCopyButton` (a
  Button, Tab-able, so Space presses it with the focus), the view's own child beside the
  inner panel as the gutter is, so it is numbered after every row and does not scroll.
  `contentsPlaced()` measures and places it `CopyInset` (4) in from the viewport's
  top-right corner, and no further left than the view's left edge; where the viewport is
  too short for it (a one-line view) it is centred on the view's height above the
  horizontal bar, if that shows (a one-line command in a column narrower than its line).
  It is shown while `HoveredControl` is the view or anything in it (the button, a bar:
  `hoverInside()` walks up its parents) or while the button has the keyboard focus,
  which only Tab gives it: a forward Tab from the focused view (`CodeView::onKeyTab`)
  shows the button if no hover has, and focuses it, so it is reached with the mouse
  anywhere; Shift+Tab from it is the view again (`Base::nextTabable`), and a Shift+Tab
  from the control after the view lands on the view, skipping the hidden button, as the
  button is a part of the view entered from it. The input handler focuses a pressed
  control before its `onMouseClickLeft`, and the button's hands that focus on to the
  view, as a press anywhere else in it would, so after a click the button hides once the
  mouse has left.
  That is checked again from the view's `onMouseEnter`/`onMouseLeave` and
  `onDescendantInteraction`; those two no longer `redraw()` the view, whose look does
  not follow the hover, which saves rendering it (a redraw would re-emit its slots'
  bytes unchanged, writing none), and showing or hiding the button writes its slots
  alone. Turned off while it has the focus, it gives the focus back to the view. Each
  time it shows, hides or changes size (`Copy` and `Copied` differ in width) it calls
  `Canvas::hoverMayHaveMoved()`, so the hover is hit-tested again after the next layout:
  GLFW and the browser send no move for a mouse at rest, and without it one move
  straight onto where the button shows left the row under it hovered, so the press
  went to the row (clearing a selection) and only a second click copied. A click
  is `copy()`: `copyText()`, the selection or else the whole text, to
  `platform::setClipboardText()` (on the web a click's handler, so the browser takes the
  write), and the button reads `CopiedLabel` for `CopiedSeconds` (1.5) on the canvas
  clock, a `Canvas::after` the view owns, restarted by a copy meanwhile.
  `controltest_code_view` (and `_vulkan`, and `controltest_verify_layout_code_view`) runs
  `--scenario code-view` on CodeViewDemo (a prompt template's diff filling the left
  column, an agent's YAML config with line numbers and a one-line command, each with a
  copy button); `web_input`'s `codeview` check moves straight onto the command's button
  in a page, presses it with no move after and reads Chromium's clipboard.
- **The log view: an append-only log the view owns.** `controls::LogView`
  (`include/gweni/controls/logView.h`) is a variable-mode `VirtualList` (see "The
  virtual list's variable mode") over a row store it owns: a `std::deque` of
  `{RowId, LogRow}`, a `LogRow` being a kind, a text (a block's title), a block's lines,
  an optional colour and a block's `collapsed`. `append()` numbers rows up from 0,
  `prepend()` (older rows before the first, a dashboard's "Show all") down from below
  the lowest id ever given, so no id is given twice, not even one the cap dropped. Ids
  rise with the rows' positions, so `rowPosition(id)` is the id's distance from the
  last row (any appended id) or the first one, O(1), and a binary search only for an
  id in a prepended run whose oldest rows were dropped before a later prepend.
  `replace(id, row)` is by id, since positions move, and re-measures that row alone
  (`itemChanged`); an id the view no longer holds returns false. `setMaxRows(n)` is
  applied by the next append, `removeItems(0, k)` on the list, O(log N); the anchor
  keeps what is on screen (`tests/unit/logViewRows.cpp`).

  **Rows.** The pool's rows are `internal::LogViewRow`s, wrapped `Label`s in the view's
  font (held by pointer, so `setFont` changes it in place and tells the rows), padded
  `RowPadX`/`RowPadY`, measured as `Base::wrappedTextHeight` of their text at the row
  width less the padding, the wrap the row's Text does. A block row is the same row
  with a left padding `ChevronColumn` wider and a `LogViewChevron` in it (icon kind 1,
  right or down, in the row's text colour), made the first time the row shows a
  block; its text is `blockText()`: `"title (4 of 120 lines)"` and the first
  `getBlockPreviewLines()` lines while collapsed, `"title (120 lines)"` and every line
  expanded. A press on the title line toggles it (`setBlockExpanded`), one
  `itemChanged`, so only that row's height changes and the rows above it stay where
  they are. A new `setBlockPreviewLines()` is one measure generation (`refresh()`),
  as a new width: the next layout measures the rows on screen, the idle re-measure
  the rest. An app's kind (`setRowKind(kind, {factory, binder, measurer})`, from
  `LogRow::FirstAppKind`) hides the row's text and shows the kind's content, made by
  its factory once per pooled row the first time the row shows the kind, placed inside
  the padding at the kind's measure (the row's preferred height is the list's height
  for its item, the kind's contract being that the content lays out at it); a kind
  registered again deletes the pooled rows' content of the old factory, so the new
  binder only fills what the new factory made. The binder
  sets content only, padding and which children show included, as `VirtualList`
  requires (`tests/unit/logViewBlocks.cpp`). An expanded block is one row, so it makes
  a line `Text` per wrapped line of all its lines while on screen.

  **Following.** Following is the list stuck to its end (`setStickToEnd`), so an append
  puts the last row's bottom at the viewport's bottom in its own frame. It is on by
  default and every scroll up detaches it: a wheel notch up (before the list scrolls,
  which stuck would put back), Up, PageUp and Home (the view takes the keyboard),
  `scrollToRow()` of a row above the last, the thumb dragged (`onVeritcalBarMoved`) and
  the bar's arrows or track, which tell nobody. A bar the user moved since the last
  layout (its amount against `m_shownAmount`) is taken as the offset by whatever needs
  the offset first, `VirtualList::takeBarScroll()`: an edit (`append`, `replace`,
  `prepend`, the cap, a block toggled), a scroll request, the idle re-measure in the
  update phase, or the list's own Y arrange, which takes it under a `PlacementScope`
  before `placeContents()` would. Each tells the one hook `barScrollTaken(amount)`,
  which the view overrides: at the end it follows, above it it detaches, so a press
  on the arrows during a re-measure after a resize detaches as any other does. Detached,
  appends leave every row on screen where it is, and an `internal::LogViewJumpButton`
  (the view's own child, made with the inner panel set aside the first time the view
  detaches, never taking the keyboard focus) shows centred `JumpGap` above the
  viewport's bottom with the count appended since (`jumpText()`), relabelled once a
  frame by the layout after the appends. Its press, End, `scrollToRow()` of the last
  row and a scroll down (wheel, Down, the bar) to the end follow again. A log whose
  rows all fit (`fitsInView()`, the last layout's maximum offset 0) has nothing to jump
  to: a scroll up there detaches nothing, `clear()` follows again, and a detached view
  whose rows come to fit (capped, replaced shorter, made taller) follows again in the
  layout that finds it (`contentsPlaced`, under a `PlacementScope`).
  `onFollowingChanged` fires on every change, possibly from the layout (the arrows'
  path), so a handler only reads (`tests/unit/logViewFollow.cpp`).

  **Selection.** The selection is ranges of `Position{row id, character}` ends, the
  character a byte of the row's `rowText()` (a block's title and every line, collapsed
  or not), a whole row from 0 to its length. A click selects the row whole, as a
  row-based log does (#594). A press-drag selects characters once the mouse leaves the
  pressed one, from it to the character under the mouse (`positionAt()`: the row under
  the point, then `Text::getClosestCharacter` on whichever wrapped line of the row's
  Text is under it), across wrapped lines and rows; back on the pressed character the
  row is whole again. Past the viewport's top or bottom the drag scrolls on the canvas
  clock (CodeEditor's speeds), the focus the edge row's start or end (the rows there
  are placed only by the next layout), a scroll up detaching the view, and a
  selection alone never does. Shift+click (and a Shift+press drag) moves the last
  range's focus to the character clicked, its **anchor unit** kept whole: what the
  range started from, the row a click selected, the character a drag was pressed on
  or the word a double-click selected (`m_anchorLow`/`m_anchorHigh`), the range
  running from the unit's far end when the focus is before it, so a Shift+click above
  a clicked row still takes that row. A double-click selects the word under it
  (`selectWordAt`: a run of letters, digits, `_` and non-ASCII codepoints, of blanks or
  of punctuation, by caret stops, a `'\n'` part of none, the run before it at a line's
  end) and a drag from it extends with the word kept; with Shift or Ctrl, on a
  block's title line or on a row of an app's kind (whose content has no characters
  to pick a word of), it is a press. Ctrl+click toggles a row whole (splitting a range
  round it), Ctrl+A selects every row and Escape clears. A block row shows
  `blockText()`, its rows' text being `rowText()`: `shownToRowCharacter()` maps a byte
  of the shown text to it (the count after the title is the title's end, the lines
  after it their own bytes) and `rowToShownCharacter()` back (a collapsed block's
  hidden lines at its shown text's end), so a range starting or ending inside a
  collapsed block copies the characters it covers, one running past its end the
  hidden lines too, and one over all of it the block's whole text. Ranges keep their
  ids, so scrolling, binding, appends and prepends change nothing; the cap drops a
  range with no row left and moves a dropped low end to the first row held; `replace`
  clamps the characters on its row (and the anchor unit's), an end at the row's end
  staying at its end. Ctrl+C and the context menu's Copy (the view's, made on its
  first right press, a right press on an unselected row selecting it; its items carry
  no accelerator, which the canvas-wide accelerator search would find) put
  `getSelectedText()` on the clipboard: each row's covered bytes, the union of the
  ranges' parts of it, joined by `'\n'` (`tests/unit/logViewSelection.cpp`,
  `tests/unit/logViewCharSelection.cpp`).

  **The highlight.** Only the pooled rows draw it, so its cost is the rows on screen
  however many rows the selection holds. Each is told what of its row is selected
  (`LogViewRow::Selection`: whether a range touches it, its covered bytes in the shown
  text, whether a range runs on from the row above or past its end) when bound and
  when the selection changes, and marks `StateChange_Background` only when that
  changes (or, bound while selected in part, always: its rects follow the text the
  bind set). `getSelectionRects()` gives the rects in the row's coordinates: a row
  selected whole, alone or with the selection running on past its end (from the row
  above or from its own first character), is one rect over its bounds, #594's band,
  so its left edge is the rows' below it; a row of an app's kind is that rect while
  the selection covers any of it, and nothing otherwise; any other a rect per wrapped
  line the selection covers, from
  the caret at its first covered byte to the caret at its last (`getCharacterPosition`
  of the row's wrapped Text), the row's left edge where the selection comes from the
  line before, its right edge where it runs on past the line's last caret (its wrap
  point, its `'\n'`, or into the next row), each line's row the view's line height,
  the row's top and bottom padding included where the selection runs into the row
  above or below, so a selection over several rows is one shape. The textured
  `LogViewRow` draws `LogViewSelection` in a slot per rect at its Text's z, behind
  every glyph (the slots past the rects given back, the first hidden when there are
  none), so a drag inside one row writes that row's slots alone and a settled frame
  nothing.

  **Cost.** A frame costs the rows on screen. Following, an append frame moves every
  row on screen, and a moved run is a fresh layout ("A moved run is a fresh layout"),
  so it rewrites a screen of glyph slots: in the `log-append` bench scene (600x300, 17
  rows a frame) 39 controls changed, 655 glyph slots and 1 341 text measures a frame
  at N=1 000 and at N=100 000 alike. Detached (`log-append-detached`), a frame writes
  the thumb's slot and the jump button's glyphs alone; capped (`log-append-capped`),
  each append drops one row through the height index. A small excerpt is a `LogView`
  `heightForRows(5)` high with a small cap: its own pool, nothing per row of its log.
  The theme's `LogView`, `LogViewFocus` and `LogViewSelection` surfaces are the field
  and the highlight. LogViewDemo (the shell's "Log view", the README gallery) streams
  600 events from an animation on the canvas clock (paused while the demo is hidden)
  beside three five-line excerpts; `controltest_log_view` holds appends, a detach, the
  jump button, a replace above the viewport, a resize, an expand, a copied selection,
  a character drag (a frame inside one row writing that row's highlight slots alone),
  its copy, scrolled off and back, a double-clicked word, a Shift+click and the cap to
  what each may touch at 1 000 and 100 000 rows.
- **The slider's mapping and limits.** `Slider::setScale(Slider::Scale::Linear|Log)`
  selects its track mapping (`internal::SliderMapping`, `controls/sliderMapping.h`).
  `positionForValue()` pins values to the track's ends; `valueForPosition()` maps
  positions back to the soft range, linearly or geometrically. Both orientations'
  drags and track presses, key steps, notch snapping and value text use this mapping.
  Log requires positive soft endpoints; a refused scale change returns false and
  leaves the scale alone. Ranges have finite, ordered endpoints (a reversed pair is
  swapped); an equal pair is a constant track, never a division by zero. A new
  invalid range is refused without changing the existing mapping.
  `setRange()` is the soft track range. With no explicit hard limits (the default),
  it also limits values, and changing it keeps the thumb's fraction as before.
  `setHardRange()` opts into hard limits containing the soft range: setters and
  parsed values can reach those limits, while mouse and keyboard edits stay inside
  the soft range. A value beyond the track keeps its real value text and pins its
  thumb to an end; even a nonpositive hard value can sit below a positive log track.
  With explicit hard limits, changing the soft range keeps the value.
  `clearHardRange()` restores the implicit limits and clamps the value.
  A vertical value-text column reserves the wider formatted hard endpoint,
  so a typed value beyond the track does not resize the slider.
  Notches are equally spaced positions (geometric values on Log); keys step one
  notch or a hundredth of the track, with the usual Shift and Alt factors.
  `tests/unit/sliderMapping.cpp` covers the headless mapping, extreme and constant
  ranges, both orientations' paths, hard values and cancelling back to them.
- **The slider's typed entry and default.** Ctrl+click or double-click on the
  thumb or track opens an owner-placed `internal::DragNumberTextBox`, through
  `TypedEntryOwner`. Its selected text is the full-precision number without
  display units. Return or lost focus commits a valid changed number through
  the hard limits; Escape cancels. Invalid or untouched text keeps the value.
  Opening begins one `ValueEditor` edit, a changed commit updates it once, then
  commits; cancelling fires Cancel. Opening mid-drag first commits the drag.
  Disabling cancels typed entry; hiding commits through focus loss.
  The box is created once and reused, above the slider's existing children.
  Opening and closing lay out inside the slider in one pass, keeping its size.
  `setDefaultValue()` adds one skin slot, a tick opposite the notch ticks at
  the mapped, rounded thumb position; `clearDefaultValue()` returns that slot.
  Finite defaults outside the soft range pin to an end. A drag writes neither
  the track nor the marker: only the thumb and changed value glyphs.
  `tests/unit/sliderEntry.cpp` covers both orientations, gestures, lifecycle,
  owner layout, marker geometry, slot reuse, local drag writes and teardown.
- **The slider's value text.** `Slider::setValueFormat("%.2f")` shows the value as text
  (imgui's SliderFloat), formatted with `snprintf` from `getFloatValue()`. The format is
  checked first (`Slider::validValueFormat`): exactly one conversion of a double (`f F e
  E g G a A`, with the flags `-+ #0`, a width and a precision of at most 2 digits each,
  no `*`, no length modifier), plus any text and `%%`; anything else is refused with one
  stderr line and the old format kept, so an app string is never passed to `snprintf`
  unchecked. The text is an `internal::Text` child, created by the first non-empty
  format and deleted by an empty one, so a slider with no format takes no text id. It is
  owner-placed (`placeValueText()`, from the subclasses' `layout()`) and added after the
  thumb, so it is numbered, and drawn, above it. **Horizontal:** the textured `Slider`
  renderer draws the track as a field the thumb's height (`ThumbThickness`, at most the
  slider's) and the slider's length, in `SliderTrack`, with the thumb moving inside it and
  the text centred over both in `Colors.Label.Default` (`Colors.Button.Disabled` while
  disabled); the notch ticks go below the field, which shrinks to leave them room, so a
  notched slider with a value text wants about 10 units more height than the field. The
  slider asks for at least the text's line plus 2 high. **Vertical:** the text sits in a
  column right of the track, `ValueTextGap` (4) from it and vertically centred; the column
  is the wider of the formatted hard min and max (`getValueTextColumn()`, measured in the X
  pass from the range, never the value), and the slider asks for its request plus the gap
  and the column, so it keeps its width while it is dragged. `getTrackBounds()` is the
  part of the slider the track, thumb and ticks are drawn in: all of it but that column.
  **Only a new string costs anything:** `setValueInternal` sets the text when the value
  changes, and `Text::setText` returns at once for the same string, so a drag, a key step
  or a `setFloatValue` that keeps the shown string marks nothing text-related and writes
  no glyph slot (the thumb's one slot moves); a new string rewrites that run, at most its
  glyphs, and lays the slider out again to re-centre it. `setRange` re-formats the text
  and re-measures the column. With no format every path is as before: the same track,
  thumb and ticks, byte for byte. SliderTextDemo shows `%.0f`, `%.2f`, a percentage, a
  notched and a disabled slider and a vertical one; ShowcaseInputDemo has one.
- **The property slider.** `controls::PropertySlider` owns a horizontal Slider and
  a DragNumber beside it. Its setters are silent; its `onValueChanged` reports a
  changed user value, and `ValueEditor::forward()` reports one lifecycle with the
  Slider or field as `info.control`. Both parts share soft/hard limits and Linear
  or Log scale. The value is a float; synchronization narrows the field's double
  once, then gives both parts the same stored number. The track shows no duplicate
  value text. `setFormat()` controls the numeric display, and `setUnits()` appends
  literal text (percent signs escaped before passing the format to DragNumber).
  Typed entry excludes units. `setDefaultValue()` delegates to the track marker.
  Its owner-placed parts use one fixed field column, at least MinFieldWidth and
  wide enough for the formatted hard endpoints, so a drag cannot resize the row.
  Slider synchronization shares `applyFloatValue()` with its legacy setter but
  omits the legacy track redraw; a scrub of either part writes only the thumb
  and changed field glyphs. Both typed boxes open/close in one pass inside their
  owner. `tests/unit/propertySlider.cpp` checks configuration, limits, lifecycle,
  local writes, layout and teardown.
  `PropertySliderDemo` is in the shell and ControlTest's `--list`: linear percent,
  logarithmic frequency, signed and millisecond rows show default ticks and
  typing beyond the soft track. `--scenario property-slider` (GL/Vulkan and
  verify-layout twins, `--require-one-pass`) drives thumb and field scrubs,
  Ctrl/double-click typed entry, hard clamping and Escape through the input
  adapter. It checks the geometric log mapping, lifecycle parts, the marker's
  one slot, exact thumb/field writes, local layout/pixels, idle frames and ids
  returned on deletion. `property-slider-drag` and `property-slider-entry` in
  `gweni_bench` edit the first of N real rows: both are `scaling=local`, held by
  `bench_scaling`, for a drag and repeated typed-entry open/cancel respectively.
  The edited row is topmost so release does not measure a sibling hit scan;
  the entry scene allocates its reusable textbox during warm-up.
- **The range slider.** `controls::RangeSlider` (`include/gweni/controls/rangeSlider.h`)
  picks a range (MUI's range Slider, imgui's DragFloatRange2): `getLow()` to `getHigh()`
  in `getMin()` to `getMax()`, doubles, never closer than `setMinimumGap()` (kept as asked and clamped to each `setRange`, so one set before the
  range is not lost to the default 0..1), on the grid
  of `setStep()` or of the notches while clamped to them (`setNotchCount`,
  `setClampToNotches`, as a Slider's). `setValues` clamps, orders, snaps and spreads the
  two to the gap (the high one up, the low one down at the maximum) and fires and marks
  nothing for the values it has; a drag, a track press or a key fires `onValueChanged`
  once per real change with the thumb in `integer` (0 low, 1 high), then `onLowChanged`
  or `onHighChanged`. **The thumbs are not moved as controls.** Its two
  `internal::RangeSliderThumb`s (SliderBars, so their hover, press and focus are a
  control's) are owner-placed over the whole track column once per layout and draw, and
  are hit, at `getThumbRect(i)`: `RangeSlider::getControlAt` returns the front thumb where
  its rect is, else the other's, else the slider. Any `setBounds` of a child marks the
  way down to it for the next layout pass (a Slider's thumb drag costs a pass of 16
  entries a frame), so a value change here only `redraw()`s the thumb and the slider,
  and a drag frame lays nothing out. A thumb's position is `Slider::thumbOffset(travel,
  fraction)`, the rounded rule a Slider's has had since #466, shared with
  Horizontal/VerticalSlider: the drag reads the value from the position the mouse gives
  the thumb (the mouse less the hold into it) and places it from that value, so a
  continuous drag moves it by exactly the mouse's step, and a dragged thumb stops at the
  other's value less (plus) the gap or the range's end without pushing it. A press on the
  track moves the nearer thumb there, centred on the mouse, and drags it on (on a tie the
  one on that side, halfway between them the low one if it can get there); two thumbs at
  one value wait for the drag's first move, toward the minimum the low one, and the
  capture (`MouseFocus`) moves to the one picked. Each thumb takes the focus, Tab low then
  high; Left/Down and Right/Up step it by the grid (a hundredth of the range on a
  continuous slider), PageUp/PageDown by ten, Home/End to its limits
  (`getLowerLimit`/`getUpperLimit`); disabled, the thumbs take no mouse, keys or focus.
  **Value text:** `setValueFormat` takes `Slider::validValueFormat`'s formats and makes a
  `controls::internal::Text` per thumb (`PerThumb`, horizontal: centred in the field's left
  and right halves; vertical: the high value at the top of a column right of the track and
  the low one at its bottom) or one `"lo – hi"` (`Joined`), set only when its string
  changes and with `setSameSizeKeepsLayout`, so a frame keeping the string writes no glyph
  and a new string of the same width lays nothing out; one of another width ("-10" to
  "-9") lays out the way down to the slider in one pass, still marking only the moved
  thumb, the slider and that text. `placeThumb` keeps the last drawn/hit rect and marks
  the thumb only when that rect changes, so text placement never redraws the other
  thumb. Text sizing, column measurement, track bounds, centred placement and text
  colours share `Slider`'s value-text helpers. The vertical column is measured
  from the range (the wider of the formatted min and max, or the joined string of the
  wider one twice), so it never changes in a drag. **Renderer:** the textured
  `RangeSlider` draws a Slider's track and ticks (`Slider::trackRect`, `paintTicks`,
  shared with the Slider's renderer, which draws the same bytes) in `SliderTrack` and
  `SliderNotch`, the fill between the thumbs' centres at z+1 (`RangeSliderFill`,
  `RangeSliderFillDisabled`; in a field, the field's whole height with the track's own
  border on its top and bottom and none at its ends, square, so its border rows are the
  track's `max(1, snap(width))` device rows at any scale: an inset of the border's
  logical width would cover one of the 2 rows at 1.5, or leave a field row at 1.25, and
  `controltest_range_slider_scale150` scans them), and reserves z+2 and z+3 for the thumbs (`depthLayers()`
  4): `RangeSliderThumb` draws in its slider's z+2, or z+3 while it is the front thumb
  (`getFrontThumb()`, the one dragged or focused last), in the SliderThumb surfaces, the
  focused one with `RangeSliderThumbFocus`'s border colour and width; the texts, children
  after the thumbs, draw over them. `Base::onZIndexChanged` runs when numbering moves a
  control's own depth range; the range slider marks both thumbs there because they
  draw in its reserved layers even when their own depth labels stay. The skin shares
  `SliderBar::thumbSurface` and `thumbRect`, and `tokyonight::paintSurface` takes a depth
  offset for those reserved layers. So a hover writes the hovered thumb's slot, a drag
  frame that thumb's slot, the fill's and its text's glyphs, and a change of the front
  thumb both thumbs' slots. Slots draw in id order, so where the thumbs overlap with the
  low one in front (its slot is the lower), its anti-aliased corners, drawn first at the
  nearer depth, keep the high thumb's border off those pixels (1 px a corner): gweni's
  general slot-order limit, not worth swapping the thumbs' slots for. **Dragging the range itself** (both thumbs at once, by a press
  on the fill) is not done: it would be a third drag target picked in
  `RangeSlider::onMouseClickLeft` for a press between the thumbs, moving both values by
  the drag in `thumbMoved` within `[min, max]`. RangeSliderDemo shows a price band with a
  gap, a notched one, a joined one, a disabled one and a vertical one;
  `controltest_range_slider` (`--scenario range-slider`) holds the drags and keys to these
  counts (`tests/unit/rangeSlider.cpp` the behaviour).
- **Notebook tabs.** In the textured skin a TabControl's tabs show which page is open by
  their shape (#540). The page frame is the `TabControlInner` panel, the `TabControl`
  surface in one flat fill; the `TabControl` itself has no primitive and draws nothing, so
  the strip and the row past its last tab show the parent's background. The strip reaches
  `TabStrip::PageOverlap` (1) unit into the page on the side facing it (a negative margin
  there, set by `setTabPosition`), so each tab's last row (a Left or Right strip: column)
  is the frame's border row, and its row starts `TabStrip::LeadingPadding` (6, the frame's
  compiled corner radius) units in, so a first tab meets the frame's straight border and
  not its corner arc (at 1.25, where `snap(6)` is 8 px against 7.5, its corner is on the
  arc's last px, a twentieth of a px off the straight edge; a theme with a larger
  `TabControl` radius puts it on the arc). Every tab is drawn with the edge mask (`paintSurface`'s overload taking a
  rect and a `RoundedEdge` mask): square on the two corners facing the page, no border on
  that side, and drawn `PageOverlap` short of the page, up to the frame's outer edge.
  The selected tab is the rest of its bounds in `TabActive`, the frame's fill and border,
  drawn over the frame (the frame is sent to the back) and reaching over the frame's
  border from there by that border's width (`drawRoundedRect`'s reach, the `TabControl`
  surface's `borderWidth`), so it covers exactly the frame's border rows and tab and page
  are one outline with no accent at any scale: its bounds alone would cover 1 or 2 device
  px of a 2 px border at 1.5 by their position, leaving a border line across its opening
  or its side borders a px into the page (`tests/tabJoin.cpp` checks the pixels at 1,
  1.25, 1.5, 1.75 and 2 on the four sides). An unselected one is `TabInactive` (darker
  than the page), `TabHover` while hovered, with no reach, so the frame's border runs on
  under it, drawn `TabButton::UnselectedOuterInset` (2) shorter on the outer side and
  `UnselectedEndInset` (1) in at each end along the row. That last inset is what keeps
  a selection to the two tabs: tabs overlap their neighbours by a unit and a later tab is
  in front, so one drawn whole would cover the selected tab's end border, and drawing it
  to suit its neighbour would make a selection rewrite the neighbours too. What a tab draws
  follows only its own state (selected, hovered, disabled, which looks unselected and does
  not hover) and its strip's side, so a selection writes the old and new tabs' slots and
  their glyphs, never the frame's, and a hover one slot; `setTabPosition` marks the tabs
  `StateChange_Background` when the side changes, since a tab's bounds can stay as they
  were (Top and Bottom place it alike). The text and the bounds are the same in every
  state. `tests/unit/tabStripPlacement.cpp` checks the placement on the four sides,
  `tests/unit/tabLook.cpp` the rects, masks, surfaces and slots.
- **Closable tabs.** `TabButton::setClosable(true)` gives a tab a `TabCloseButton` child
  (imgui's `BeginTabItem(..., &open)`), a `WindowCloseButton` subclass, so it draws with
  the window close button's renderer, found up its parent types: the cross (icon kind 2)
  in `FgDark`, a red `WindowCloseHover`/`WindowCloseDown` surface on hover and press,
  nothing at rest. It is owner-placed in a `TabButton::CloseButtonSize` (14) square at
  the start of the tab's right padding: `calculateSize(X)` adds the square to the padding
  it sets for the strip's side, so the text is laid out clear of it on every side (on a
  Left/Right strip, where a tab fills the strip, the square is at the tab's right end),
  and the padding is set once, final, so a measure that keeps it changes nothing.
  `arrange` sizes and places it, one axis at a time, centred between the top and bottom
  padding, once that axis's size is final and before the tab's children are arranged
  (placed in `postLayout`, after the tab's own arrange, its first placement left the way
  down to it dirty after the pass, for whatever next pass to enter and count; the canvas
  now lays such a leftover out in a second pass of the same frame, `docs/layout.md`). The square is reserved whether or not the button shows, so a hover never
  changes a tab's width or moves its neighbours. **Shown like imgui's:** on the selected
  tab and on the hovered one, the tab or the button itself under the mouse
  (`isTabHovered()`, which the tab's text colour follows too), and on no disabled tab.
  `updateColors()` decides it, so every `redraw()` (hover, press, a selection change;
  `TabControl::onTabPressed` redraws the tab it selects, also from a key or a close) and
  the button's own enter and leave (`onDescendantInteraction`) settle it with a
  `setHidden`: a hover writes the button's glyph slot and nothing outside that tab. The
  mouse moving from the tab onto its button leaves the tab before it enters the button,
  so for that one frame the button is hidden and shown again, which writes nothing.
  **Closing:** the press goes to the button, which has no drag package, so it neither
  selects the tab nor starts a tab drag; its click is `TabControl::requestClose(tab)`,
  which fires `onClose` (`controlCaller` the TabControl, `control` the TabButton). A
  handler that calls `vetoClose()` keeps the tab (an "unsaved changes" prompt); otherwise
  `closeTab(tab)` runs: if the tab was selected, the next tab is selected, or the previous
  one when it was the last; it leaves through `removePage` (so `onLoseTabCaller` fires),
  and the tab and its page are hidden and `delayedDelete()`d, so a close from the
  button's own click handler is safe and their ids are given back at the start of the
  next frame. `closeTab` closes without asking. A closed tab is off the strip until its
  delete (`TabControl::holdsTab()` false): a press, `requestClose` and `closeTab` on it do
  nothing, so it is never selected again (it would be the current tab once freed) and a
  second close fires `onLoseTabCaller` no second time. TabCloseDemo has a pinned tab among
  closable ones and a Left strip; ShowcaseContainersDemo's TabControl has two closable
  tabs.
- **Tab overflow and the tab list.** A Top or Bottom strip whose tabs are wider than the
  `TabControl` **overflows**. Like any control a TabControl is as wide as its content, the
  whole row of tabs, so it overflows only where something makes it narrower: its size
  flags (Fixed, Shrink), a dock or a layout cell. `TabControl::arrange(X)` decides it,
  before the children are placed, from the control's width (final then) and the strip's
  preferred width: the left and right `internal::ScrollBarButton`s (`TabControl::ButtonSize`,
  14, square, chevrons of icon kind 1) show in a column at the strip's trailing end,
  `ColumnInset` (2) in from the right edge and `ButtonSpacing` (2) apart, and the visible
  tabs end `ColumnGap` (4) before it (`getTabsRight()`). The strip, whose tabs do not clip
  themselves, is clipped there and to its left padding through `getChildClipRect`, so no
  tab draws or takes the mouse under the column, and a clip that changes without the
  strip's bounds marks the strip's subtree `StateChange_Geometry`. `arrange(Y)` centres the
  buttons on the row once its height is final. The buttons are owner-placed, measured even
  while hidden (`calculateSize`), since the X arrange may show one. **Scrolling:** the
  offset is `TabStrip::setScrollOffset`, which moves the row's origin in the strip's own
  `arrangeHorizontal` and nothing else: the strip's preferred size, and so the
  TabControl's, is the whole row's at any offset, so the offset can be clamped in the X
  arrange without making any preferred size depend on it. A press on the right button
  scrolls by one tab, to the next tab's start along the row (from the tabs' preferred
  sizes and margins), so that tab sits where the first one starts; the last step stops at
  `getMaxScrollOffset()`, where the last tab's right edge is at the column, and the left
  button goes back a tab at a time to 0. A press only invalidates the TabControl and the
  strip: the tabs move (their slots and glyphs are rewritten), the page is not entered.
  Selecting a tab (a click, a key, a close, the list, code) asks for it to be scrolled
  fully into view by the least offset (`scrollToTab`), resolved in the next X arrange. A
  control that grows until the tabs fit, or closes tabs until they do, hides the buttons
  and the offset goes back to 0; one that only changes width keeps the offset clamped, so
  scrolled to the end it keeps the last tab at the column. A Left or Right strip never
  overflows. **The tab list:** `setTabListButton(true)` (off by default) puts a down
  chevron, a third `ScrollBarButton`, at the column's right end on a Top or Bottom strip,
  shown whether or not the tabs overflow (the tabs overflow when they run past the column
  of that button alone). Its press opens the canvas's `Popup` below it (`toggleTabList`,
  so a second press closes it) with one `Selectable` row per shown tab in strip order,
  captioned as the tab, the selected tab's row selected; the rows are made the first time
  and reused, the surplus deleted, each time it opens, never per frame. A row's click
  selects its tab, if it is still in the strip, scrolls it into view and closes the
  popup; Escape, a press outside and the button hidden close it as they close any popup.
  The popup is the TabControl's (`createPopup()`), so it is deleted with it, with no
  cleanup in `TabControl` (see "The popup"). TabOverflowDemo has twelve tabs in a Top
  strip with the list and in a Bottom one opened on its eighth tab;
  ShowcaseContainersDemo's TabControl has six tabs in a strip too short for them, with
  the list.
- **The colour field: ColorButton and ColorEdit.** `controls::ColorButton`
  (`colorButton.h`, imgui's ColorButton) is a Button with an empty caption drawn as a
  swatch: the textured `ColorButton` renderer paints its colour in one slot, through the
  same `ColorDisplay::paint` as the HSV picker's swatches (style 4 while opaque, style 7
  over `ColorChecker` cells while translucent), in `ColorSwatch`'s radius and border at
  rest and in `ColorButtonHover`, `ColorButtonDown` or `ColorButtonDisabled`'s border
  otherwise, so a hover, a press or a new colour rewrites that one slot and nothing is
  drawn at `z+1`. `setColor` marks `StateChange_Background` and sets the tooltip to the
  hex value (`toHex`: `#RRGGBB`, `#RRGGBBAA` while translucent) only for a new colour.
  It replaced `internal::ColorButton`, which had the same type name and drew as a plain
  button (its swatch draw was commented out), so `property::ColorSelector`'s swatch is
  drawn now, from its "r g b" or "r,g,b" value. `controls::ColorEdit` (`colorEdit.h`,
  imgui's ColorEdit4) is a row docked Left: the swatch, then four `TextBoxNumeric` fields
  R, G, B, A with a label each (`ColorEditMode::Rgba`), or one hex `TextBox` (`Hex`); the
  fields are Fixed (a TextBox is), 34 and 84 units wide. **Applied as typed:** a field
  that holds a whole value (a number 0-255, six hex digits or eight with alpha, the '#'
  optional, `ColorButton::fromHex`) applies it on its `onTextChangedCaller`; when it
  loses the focus (`TextBox::onLostFocusCaller`, so Return, Tab or a click elsewhere) a
  number is clamped into 0-255 and applied, and the field is written as the colour it
  holds, so text that is no value is reverted. Applying sets the swatch's colour and the
  other fields' text (`Label::setText` returns for the same string), so an RGBA field
  edit marks the swatch's Background and that field alone, and `onColorChanged` fires
  once per change of the colour, never for the same colour or number again.
  `setAlphaEnabled(false)` hides the A field, takes the hex field to six digits and makes
  the colour opaque. **The picker:** a click on the swatch makes (the first time) a
  `Popup` on the canvas holding an `HSVColorPicker`, gives it the colour and opens it
  below the swatch; a picker change applies its red, green and blue, keeping the alpha,
  and a colour applied from a field is given to the open picker under a guard
  (`m_settingPicker`) that drops the change events `HSVColorPicker::setColor` raises, so
  there is no picker, fields, picker loop. A second click, Escape or a click outside
  closes it, as for any popup. The popup is the ColorEdit's (`createPopup()`): deleting
  the ColorEdit deletes it, and a canvas tearing down deletes it once, whichever of the
  two comes first among its children (an open makes the popup a later child than the
  ColorEdit's window, and a `bringToFront` of the window can put it earlier again, #436),
  with no cleanup in `ColorEdit` (see "The popup", #490).
  **Swatches and recent colours (#1001):** under the picker the popup holds two
  `internal::ColorSwatchRow`s (owner-placed grids of 16-unit `ColorButton`s, 12 a row,
  each hidden while empty): the app's `setSwatches()` and the process-wide
  `ColorEdit::recentColors()`, the last `RecentCount` (8) colours a user's edit of any
  ColorEdit committed after a change (its own `onEdit` listener: a Commit that came after
  an Update, so a field focused and left, or "-" typed and reverted, adds nothing; an
  app's `setColor()` never), newest first, each once. A click on a row's button is one
  discrete edit (`ValueEditor::discrete`, the button its part) to its colour, the popup
  staying open, and nothing for the colour shown. The recent row is filled as the popup
  opens and not after a pick, so it never reorders under the mouse; a pick moves its
  colour to the front at the next open. `setColors` of a row keeps its buttons (the same
  list marks nothing, a new colour only that button) and lays out only when the count
  changes. The picker is docked Top in the popup (inside its padding), the rows Top under
  it. **HDR:** `setHdr(true)` adds an "EV" `DragNumber` after the colour's fields
  (-`MaxStops`..`MaxStops`, 10, at 0.05 a unit, `%.2f`), made again at the end of the
  fields whenever a mode change makes them: the value is the 8-bit colour and its
  intensity in stops (`getIntensity`, `setIntensity`, clamped, 0 without HDR, and
  `setHdr(false)` sets it to 0), its text `#RRGGBBAA <stops>` (a hex alone keeps the
  intensity), `onColorChanged` once per change of either (`applyValue`). The field's
  edits are forwarded as any field's, so a drag of it is one lifecycle on the ColorEdit
  with the field its part. The swatch marks HDR through `ColorButton::setHdr()`: an
  `internal::ColorHdrMark` child made on the first `setHdr(true)` (so other swatches have
  no more slots), owner-placed in the top-right corner one unit inside the border, 8
  units square, taking no mouse, drawn at its own z (after its button's) as one
  trapezoid (style 9) that is a right triangle, the left side no height, the right side
  the whole, in the `ColorSwatchHdr` surface's top colour. Recent colours keep no
  intensity. **The eyedropper:** `setSampleHandler(handler)` shows a "Pick" button after
  the fields (kept the last child as the fields are made again, `bringToFront`), hidden
  with a null handler; a click (`requestSample()`) calls `handler(edit, reply)` and
  changes nothing; `reply(color)`, at once or later, is one discrete edit to it (the
  button its part, the intensity kept). The reply holds the ColorEdit's control id and
  a request serial, so a reply for a ColorEdit deleted meanwhile finds none
  (`Base::getControlById`), and a second reply, one superseded by a later click and one
  pending when the handler changes all do nothing. **No built-in eyedropper**, decided
  for #1001: the library does not own the frame's target (the app clears, renders and
  presents it; after a swap a window's back buffer is undefined, and a HUD over an app's
  scene draws only part of what is on screen), so only the app knows which pixels a click
  lands on and when they can be read; an app samples its own window by taking the next
  click with `Canvas::setInputCapture()` (and the next tap: the capture's `captureTouch`,
  whose default drops every finger, and a phone has no Escape) and reading its target
  after the frame with `SlotRenderer::readPixels()`, and the screen outside it with its
  platform's API. ColorEditDemo's handler does the first with the controls' colours: it
  takes the next click or tap and replies with the colour of the `ColorButton` or
  `ColorDisplay` under it, Escape, a cancelled finger or a click elsewhere replying
  nothing. **The editor states (#998)** reach these parts: mixed, the EV field is mixed
  too, and a pick (a swatch, a recent colour, a sample, `pickColor()`) shows its colour
  and unmixes the ColorEdit as one discrete edit, even for the colour beneath; read-only
  or disabled, the EV field is too, the Pick button is disabled and a pick, a reply
  meanwhile included, changes nothing (the popup is closed then). A GradientEditor's
  preset buttons are disabled while it is disabled or read-only.
  `tests/unit/colorEdit.cpp` pins all of it; `--scenario color-edit` holds a
  swatch's and a recent colour's click to one discrete edit writing within the
  ColorEdit, the picker and the button, the intensity drag to one edit writing within
  its ColorEdit and no pixel outside it, the demo's eyedropper, by a click and by two
  taps through `Canvas::inputTouch` (the capture ended), to one discrete edit, settled
  frames to nothing with the popup open and closed, and the demo to giving its ids back
  (`controltest_color_edit`, `_vulkan`, `controltest_verify_layout_color_edit`).
  ColorEditDemo has the two buttons, both modes, an RGBA field with 15 swatches, an
  HDR field and the eyedropper on both; ShowcaseInputDemo has a translucent RGBA field
  and a hex one.
- **The data table: a frozen header over scrolled rows.** `controls::DataTable`
  (`include/gweni/controls/dataTable.h`, imgui's BeginTable) is a header
  (`internal::DataTableHeader`) above a body (`internal::DataTableBody`, a
  `ScrollControl` with no inset) of `DataTableRow`s, both owner-placed. It is not called
  `Table`: `controls::layout::Table` has that type name, and renderers are looked up by
  bare type name. **Columns** are table state: a caption, a width (`setColumnWidth`, at
  least `setColumnMinWidth`, 40 by default, room for a short caption and the chevron) and,
  with `setLastColumnStretch` (on by default), the last column grown to fill the body's
  width (never shrunk below its own). The stretch is the last column's so that a column's
  new width moves only it and the columns after it, while the columns fit the body: once
  they overflow it, every row is as wide as the columns, so a new width changes every
  row's width (and the body's inner panel's), but, the body keeping its horizontal
  scroll offset wherever it is scrolled (so the dragged grip moves by exactly the width
  change, issue #512), at the same origin and with the same region within the viewport, so `Base::onBoundsChanged` marks the row alone and the cells
  before the column are not marked (the header's cells are placed one by one and stay
  bounded; issue #511, `tests/unit/dataTable.cpp`, `dataTableVirtual.cpp`). **The display
  order** is a mapping over the model columns (`setColumnOrder`, a permutation, `moveColumn`,
  `getColumnAt(position)`, `getColumnPosition(column)`; no setter fires an event): every
  other column API, a row's cells, the binder's `setCellText(column)`, the sort column and
  a TreeTable's tree column take the model column, so a new order only places the cells
  elsewhere, the last displayed column stretching, and binds nothing; a move is one pass
  in which only the moved columns' cells change bounds, and the column rules are drawn at
  the displayed columns' edges (`tests/unit/dataTableColumnOrder.cpp`). `columnSpans(width)` gives every
  column's x and width across a width, indexed by model column, and the header and every row place their cells
  (owner-placed) with it across the same width, the body's content width (its inner
  panel's), so a row's cells sit exactly under the header's. A row's preferred width is
  the columns' sum (`contentWidth()`), so the body scrolls sideways when they do not fit;
  a width change invalidates the header and every row, and a cell whose bounds do not
  change is not marked. **Layout:** the header's cells follow the body's scrolled
  content, which the body only knows once laid out, and a `ScrollControl` lays its subtree
  out in its Y arrange. So the table does as a `ScrollControl` does: it leaves its subtree
  alone in X, and in its Y arrange places the header and the body, lays the body out,
  then hands the header the content's origin and width (`setTrack`, as placement) and
  lays it out X then Y. The header clips its cells to the body's viewport
  (`getChildClipRect`), so they never draw over the vertical bar. **Resize and sort:**
  each header cell (a `Button`) has a `DataTableColumnGrip` along its right edge, 5 units
  wide with the resize cursor: a drag there sets the column's width from the width it was
  laid out at when pressed and the mouse's travel, and does not reach the cell, so it
  never sorts. Starting from the laid-out width is what makes the stretched last
  column's edge follow the mouse from the first unit (its asked width is less); dragged
  left, it asks for less and still fills the body. A click
  elsewhere on the cell sorts by its column, ascending first, then alternating
  (`setSortColumn(-1, SortDirection::None)` clears it), fires `onSortChanged` once per
  change (`point` is the column and 1, -1 or 0) and marks only the two cells whose
  chevron changed (`StateChange_Background`); the chevron's column is always kept in the cell's right text padding,
  so sorting changes no size. The table never sorts: the app orders its records and
  either sets the rows' cells again or puts the rows in the new order (`setRowOrder`,
  each row brought to the inner panel's end in turn; a `bringToFront` re-lays the
  control holding the row, here the inner panel, #486). Either is
  laid out in one pass. **Rows** are `Selectable`s in the table's `SelectableGroup`: one
  selected at a time (`getSelectedRow`, `onSelectionChange`), hover and selection drawn
  as a Selectable's. `setStriped` (on by default) fills every odd row of the row order
  (`DataTableStripe`); the stripes are set again on `addRow`, `removeRow` and
  `setRowOrder`, and a row whose stripe does not change is not marked. `setBorders`
  draws a kind-6 rule along each row's bottom (`Rows`), at each column's right edge but
  the last (`Columns`) or both, at the row's z+1; the header always has its rule along
  the bottom and its column rules (the grips), lit while hovered or dragged. The row's
  renderer resizes its slot list to its rules, and a row whose cells moved marks itself
  for its column rules. `removeRow` takes a row out of the group (firing the change if
  it was selected), hides it and deletes it with the canvas; a row deleted outright
  leaves the table too. `setCellContents` puts a control in a cell; the cell takes no
  mouse, the control as its own flag says, so a Button there takes its click and
  selects nothing, while a click on a Label or elsewhere on the cell selects the row.
  **Text colour sources:** for enabled cells, an explicit cell RGBA or skin role
  wins over the row's explicit source; remaining cells inherit the row's source,
  or the current Selectable Normal/Hover/Selected colour when the row has none.
  Newly created cells use the same precedence. Hover and selection still draw
  their existing backgrounds. `row->setTextColor()` and `setSkinTextColor()`
  immediately update inheriting cells without changing cell sources.
  `cell->clearTextColor()` reveals the row's latest source; `row->clearTextColor()`
  restores state colours underneath without removing cell overrides.
  Disabled rows temporarily use the disabled text colour and retain both sources.
  Explicit RGBA survives a theme change, even when it originally equalled a theme
  colour; an explicit skin role follows that role during interaction.
  **Source mode** is the virtualised body, for tables of any length: `setItemCount(n)`
  and `setRowBinder((row, item))` (the first of either turns it on for good) drop the
  row-mode body and the rows `addRow` made (their selection with its event), and the
  body becomes a `DataTableVirtualBody`, a `VirtualList` (see "The virtual list") of
  pooled `DataTableRow`s of the table's columns, `setRowHeight` high (21, a row-mode
  row's at the default skin's text). So 100 000 items cost the controls, ids and slots of
  the rows on screen plus one, and a frame's counters are the same at any count. The
  binder fills a row for an item (its cells' text or contents) as the list binds it; a
  row still showing its item is not bound again. **Binder ownership:** sources stay
  on the physical pooled controls. A binder that owns per-item colours must assign
  or clear every source it owns on every bind, including an uncoloured item.
  Clearing the row alone leaves explicit cell colours intact. For example:

  ```cpp
  table->setRowBinder([&records](controls::DataTableRow *row, size_t item) {
      const auto &record=records[item];
      row->clearTextColor();
      for(int c=0; c<row->getCellCount(); ++c)
          row->getCell(c)->clearTextColor();
      row->setCellText(0, record.name);
      row->setCellText(1, record.status);
      if(record.failed)
          row->setTextColor(Color(230, 90, 100));
      if(record.needsAttention)
          row->getCell(1)->setSkinTextColor(controls::internal::SkinTextColor::LabelHighlight);
  });
  ```

  A shared row style installed by an application outside the binder may deliberately
  persist across items; reset only the sources the binder owns. `setSkinTextColor(None)`
  freezes a colour, so it is not an inheritance reset. Hover and selection never call
  the binder, and colour resolution does no layout work.
  The body scrolls sideways too: its rows
  are owner-placed, which do not count in the inner panel's preferred size, so it gives
  the columns' width as its content through `ScrollControl::contentSize()`, the hook the
  bars and the inner panel are sized from, and the header follows it exactly as in row
  mode. Everything else goes by **item index**: a bound row is striped when its item is
  odd and selected when its item is the selection (`bindRow`, before the app's binder),
  so a stripe never moves with a pooled row; the selection is an item
  (`getSelectedItem`, `setSelectedItem`; `onSelectionChange`'s `integer` is the item, its
  `control` the row showing it or null), a press on a row selects the item it shows, and
  it is drawn on whichever row holds the item, none while it is scrolled out. A sort
  still only fires `onSortChanged`: the app reorders its own data and calls `rebind()`,
  which binds the rows on screen again in the next layout and only those
  (`rebindItem(i)` one), in one pass. The column API, resize included, reaches every
  pooled row (`bodyRows()`) and moves only the changed column's cells and the following
  columns'; a new item count keeps the rows still showing their item, the view inside
  the count, and drops a selection past its end. The row API (`addRow`, `removeRow`,
  `setRowOrder`) does nothing in source mode. **Row keys** (source mode only): the table
  takes the keyboard focus and is one Tab stop, and its pooled rows take neither (a
  pooled row gives the focus up when it is bound to another item), so a press on a row
  focuses the table, its first ancestor taking keys. Up and Down move the selection a
  row, Home and End to the first and the last item, PageUp and PageDown by `pageRows()`
  (the rows the viewport shows whole), clamped at the ends; each fires
  `onSelectionChange` and scrolls the item fully into view (`moveSelectionTo`, through
  `scrollToItem`), and with nothing selected every one selects the first item, End the
  last. A row-mode or empty table leaves them to its parents, and so does the table while
  another control has the focus: a key from a TextBox in a cell (`setCellContents`)
  bubbles up through the table and goes on past it, as a `Selectable` row passes on a
  Return that is not its own, so a dialog's default button gets it. Nothing draws the focus,
  so a table at rest looks as it did. The selection's change goes through a protected
  hook, `selectedItemChanged(row, item, doEvents)`, which fires the event by default.
  **Column moves** (`setColumnsReorderable(true)`, #1006) go through the drag-and-drop
  core: the header is the drag's source (`dragAndDrop_takesDescendantDrag` of a header
  cell, not of its grip, whose press holds the mouse to resize), its package's
  `sourceList` the header itself, so the core takes the press from the cell (no sort
  click follows) and finds the target as for an item drag; the target is the table,
  over its header and its rows (a row Reorderable refuses the package and the walk goes
  on up). An `internal::DropIndicator` child of the header, numbered after its cells,
  marks the gap nearest the cursor (before the first displayed cell whose middle is
  right of it), placed only when the gap changes, so a move keeping the gap writes
  nothing; the drop `moveColumn(from, columnDropPosition(from, gap))`s and fires
  `onColumnMoved`, a drop in place nothing. Escape, a release off the table and
  `setColumnsReorderable(false)` mid-drag cancel through the core.
  **Cell editing:** `setColumnEditor(column, factory)` names how a column's cells are
  edited; the factory is called on the column's first edit with the table as the parent,
  its control (refused unless `asValueEditor()`) kept hidden between edits and reused.
  An editor that picks in a popup or menu of its own (a ComboBox's list, a DateEdit's
  calendar, a ColorEdit's picker) is not supported yet: the edit is alive only while the
  keyboard focus is within the editor's own subtree, so the focus leaving it for its popup
  (or a press there) commits the edit, with the value it had, before the pick (#1033).
  The open editor is an owner-placed child of the table, measured in its
  `calculateSize` and placed in its Y arrange, after the body is laid out, at the cell's
  rect, clipped to the body's viewport (`getChildClipRect`), so opening and closing are
  one pass inside the table and a scroll moves it with its row. Showing and hiding it hit-test
  the hover again (`Canvas::hoverMayHaveMoved`, as DragNumber's box does), so a click
  under a resting mouse after a double-click's open is the editor's, and after Return
  the row's. `setCellValueText` gives
  it its text through `ValueEditor::setValueText` (a TextBox's caret put at the end),
  else the cell's. With a column editor the table keeps a cell focus: a model column
  (`getFocusedColumn`, the first editable displayed to start) on the focus item, which
  the row showing it draws as a ring of four kind-6 rules in `ButtonFocus`'s border
  (four more slots in each row's list while the table has editors: opaque, so nothing
  goes to the sorted pass; each one unit inside the cell, off the row's and the columns'
  rules) and Left and Right move while the table or a row holds the keyboard and no
  editor is open. The row is marked when its cells move (a column move or resize) while
  it draws the ring, and in row mode the ring follows the keyboard focus from row to row
  (the selected row's when no row has it); only the old and the new ringed rows are
  touched. F2 (`keys::F2`, new beside F4), Return on the focused
  table (a row's `onKeyReturn` in row mode) and a double-click on a cell open the
  column's editor (`editCell`), which takes the keyboard, its cell scrolled into view
  (vertically in row mode, sideways in both; in source mode without `setCellValueText`
  an item no row shows yet opens once the next layout has bound its row, so its text is
  the cell's). `onCellEdit` is the table's
  own lifecycle of the edit, Begin as it opens, an Update for each of the editor's
  Updates, then Commit or Cancel as it closes; the editor's own Commit and Cancel are not
  passed on, and the table applies nothing: the app sets its data on Commit and shows it
  (`rebindItem`, a row's cell text). A single-line TextBox passes the Return press up
  (commit) and Escape too unless it cancels itself (cancel); Tab is the editor's
  (`Base::onKeyTab` moves the focus), so the table hears of it, and of the keyboard
  going anywhere else, from `onDescendantInteraction` and posts the follow-up to the
  next update (`Canvas::post`; a serial drops a stale one): a Tab (held then, Shift for
  back) commits and opens the next editable cell in display order, then the next
  item's, made the focus item; a click elsewhere commits with the focus left where it
  went, and one on the table's own rows with the keyboard on the table (the input
  handler gives a keyboard-enabled parent no focus while its child has it, so the commit
  takes it back), a header sort click included, whose sort commits before the posted
  commit runs (`endCellEdit` gives the focus then). A row scrolled out of view (no row shows the item, or its rect is outside the
  viewport) empties the editor's clip in that arrange and posts the commit, the keyboard
  given back to the table. The edit names its item by index, so a reorder of the table's
  own commits it first, at the index it was opened on (`DataTable::itemsReordering()`:
  a sort column set, `setRowOrder`, `rebind()`, a row removed above it); its row removed
  or its item past a new count cancels it. A TreeTable's edit follows its node instead:
  a splice, a re-sort or rows built again move it to the node's new index
  (`TreeTable::EditFollowScope`, `DataTable::editItemMoved()`; one scope round a move's
  two splices, as `keepSorted`'s for the app's `nodeChanged()` of the node or an ancestor,
  since the first takes the node out) and run no app code, since
  a commit handler that applies a rename with `nodeChanged()` re-sorts and would leave
  the outer splice's indexes stale; a public edit that hides the node (a collapse above
  it, `collapseAll`, a filter, `resetChildren` of an ancestor, a move of it) commits it
  first, before it reads any index, and its node's removal cancels it
  (`TreeTable::endEditUnder`). A Tab's next cell is named by its item's key (`itemKey`,
  a TreeTable's node, or the app's `setItemKeys` key; the index without them, in row
  mode too) before the commit and found again after it, so a commit handler that
  re-sorts keyed items opens the cell the Tab named, not the index it had. A TreeTable keeps Left, Right and Return for its tree keys, so F2 and a double-click open
  its editors; Return on an open editor commits it there (`TreeTable::onKeyReturn` passes
  it to the table), a double-click that opened one toggles and activates nothing
  (`DataTableRow::doubleClickEdited()`), and an item that is no record (a placeholder
  row, `itemSelectable()` false) is neither edited nor a Tab stop
  (`tests/unit/dataTableColumnOrder.cpp`,
  `dataTableColumnDrag.cpp`, `dataTableCellEdit.cpp`, `--scenario data-table-edit`).
  DataTableDemo has the first 40 elements, sortable by any column, and
  DataTableVirtualDemo 100 000 generated records in source mode, made into text only as
  a row binds them, sorted by any column on a vector of record numbers; both have
  reorderable columns and edit Name (Element) and Number (Score) in place;
  ShowcaseContainersDemo has a two-column file table.
- **The tree table: a tree over DataTable's source mode.** `controls::TreeTable`
  (`include/gweni/controls/treeTable.h`; QTreeView with columns, GTK's TreeView) derives
  from `DataTable` and is always in source mode, so its columns, header, grips, sort
  chevrons and `onSortChanged`, stripes and borders are DataTable's, unchanged. **The
  hierarchy is data:** a node store of `Node`s (the app's id, which is also the handle,
  its parent or `Root`, its children in order, its depth, whether it is expanded and
  whether it has children, which `addNode(parent, id, hasChildren)` may say before any is
  given, for lazy loading), a `std::vector<Node>` with a hash map from id to index.
  `addNode` builds it; `setExpanded`, `isExpanded`, `expandAll`, `collapseAll` and
  `expandSubtree` change it, firing `onExpanded`/`onCollapsed` once per node that
  changed (`integer` the id, a hidden node's too); live edits, lazy children and sorting
  are below. **The visible rows** are a
  flattened index, `std::vector<VisibleNode>` of (id, depth) in display order, the
  expanded tree in preorder (built iteratively, so any depth works): it is the
  source-mode item index, `setItemCount(visible.size())` and the row binder mapping a
  pooled row's item to its node and calling the app's node binder `(row, id, depth)`.
  Expanding a shown node inserts its visible subtree (its descendants under expanded
  nodes) after it and collapsing erases them, so each is a `memmove` of the entries
  after it; the bulk operations build the index once and compare it with the old one for
  the first entry that changed. Either way the pooled rows still showing an index at or
  past the first changed one are bound again (`rebindItem`), and only those: rows above
  keep their content, and no control or id is made or freed. Finding a node's index
  (`itemForNode`) is a scan of the index. **What that costs at 100 000:**
  `gweni_bench --scene tree-table-toggle` (a 50-row node collapsed and expanded under
  about N shown roots) counts under callgrind, over 20 frames, 0.62 M instructions in
  its input phase (the toggle: the scan and the memmove) at N=1000 and 3.45 M at
  100 000, about 0.17 M a frame, against 10.6 M in update and 32.6 M in render at both
  (the rows bound again and drawn). Timed (the profile tree, one run each under `render`
  and `quiet`), the input phase's median frame is 4.9 µs at 1000 and 54.7 µs at 100 000
  (about 1.6 MB moved and scanned), in a frame of about 2.5 ms, most of it llvmpipe's
  flush and finish. So the vector is not the cost and stays; at a million shown nodes an
  index that inserts in O(log N) (and finds a node's row without the scan) would be. **The
  selection is a node:** `getSelectedNode`, `setSelectedNode` (no event; a hidden or
  unknown node is refused), kept on DataTable's selected item through its
  `selectedItemChanged` hook. An expand or collapse shifts that item by the rows it
  added or removed above it, in O(1), with no event; a collapse that hides the selected
  node moves the selection to the collapsed node (`collapseAll`: to the topmost collapsed
  ancestor) and fires `onSelectionChange` once, its `integer` the id. The index's new
  count and the selection's new item are set in an order that never lets
  `setItemCount` find the item past the end (which would drop it with an event).
  **The tree column** (`setTreeColumn`, 0 by default): every pooled row is a
  `TreeTableRow` (`DataTable::newSourceRow`, a protected factory hook), made with its
  `internal::TreeTableExpander`, a Button owner-placed in the tree cell and clipped to it
  (`getChildClipRect`; the other children keep Label's rects, and the row marks the
  expander itself when its rect changes rather than reporting `hasChildClipRects()`, so
  a new row width, an overflowing column drag's, marks no cell left of the column), so
  binding a parent to a row later makes nothing. A row bound again in place by an
  expand or collapse can show or hide its expander under a resting mouse, so the table
  then calls `Canvas::hoverMayHaveMoved()`, as `TreeNode` does. The cell's left
  padding is `CellPaddingX + depth*Indent + Indent` (Indent 16, the expander 15 square),
  a leaf's too, so siblings line up and a child's expander sits under its parent's text;
  a row bound to a node at another depth changes that padding and moves the expander,
  laying out that row alone. The expander is hidden for a node with no children and
  shows the node's expansion: a change marks the expander alone (`StateChange_Background`;
  the toggled row is above the changed rows and is not bound again, `syncExpanders`). A
  click on it toggles the node without selecting the row or taking the focus; a
  double-click on a row toggles a parent and activates a leaf (`onNodeActivated`,
  `integer` the id). Its renderer draws `TreeTableExpanderHover`/`Down` while hovered or
  pressed (a hidden slot at rest) and a kind-1 chevron at z+1, right collapsed and down
  expanded, in the `TreeTableExpander`, `-Hover` and `-Disabled` text colours. **The
  keys** add the tree's to DataTable's row keys: Right expands a collapsed parent or else
  moves to its first child, Left collapses an expanded node or else moves to its parent
  (the nearest row above at a lesser depth), `*` (a character) expands the selected
  node's whole subtree, Return activates it; with nothing selected, or while a control
  in a cell has the focus, none of them is taken. **Live edits** (#638):
  `insertNode(parent, index, id)`, `insertNodes(parent, index, ids)` (checked whole
  first: a duplicate or reserved id changes nothing), `removeNode(id)` (its subtree,
  the store records dropped by swap and pop), `moveNode(id, parent, index)` (the index
  after detaching; a move into its own subtree refused) and `nodeChanged(id)` each change
  the store and then splice the flattened index in place, `spliceVisible(at, removed,
  added)`: the vector's erase and insert, and the body's `VirtualList::removeItems` /
  `insertItems`, which shift the pooled rows' item associations and the scroll offset by
  index arithmetic, so a row that keeps its node is not bound again and only the rows
  that now show a new node are; a parent whose child count or expander changed is bound
  again through `nodeChanged`, and `nodeChanged` binds a shown node's row alone (an
  off-screen or hidden node costs nothing). Indexes are in the app's order and clamp to
  the end. A parent whose last child is removed or moved away is a collapsed leaf
  (`onCollapsed` if it was expanded), so Left and the expander see a leaf. **The anchor** is the first shown row's node and the offset into its row (a placeholder on top is its loading node, the row above it, and a row more):
  `VirtualList`'s shifts keep it for an edit above the viewport (the thumb alone moves),
  and a move whose subtree holds the anchor puts the offset back on its node at its new
  place, as `expandSubtree` does when the first shown row is inside the subtree it
  shows again. A range replaced with the top row inside it (a placeholder answered)
  shows its first new row at the top: `spliceVisible` inserts after the range, below the
  top, and then removes it. Putting the anchor back leaves a `scrollToItem()` not yet laid
  out alone (the app asked for that view), and every edit of more than one step keeps one anchor over all of them (a one-step edit is anchored by VirtualList's own arithmetic, and `expandAll`/`collapseAll` keep none; `TreeTable::AnchorScope` is depth-counted: the outermost scope captures the first shown node and puts it back as it ends, the scopes of the steps inside it, a re-sort or a parent placed again for its new key, doing nothing), so no step anchors on a top an earlier one clamped at the list's end (`addNode` with an expander, `removeNode` and `resetChildren` under a child-count sort, an empty lazy answer, a request handler's own edits); a step taken once the anchored node itself is gone anchors on the top it finds. The stripes are by item parity, so an odd run added or removed above the view
  would flip every row on screen: `m_stripePhase` is flipped with the first shown item's
  parity, so the rows on screen keep their stripes (`DataTable::syncSourceRows`). **The
  selection** stays on its node through every edit, also under a collapsed parent (shown
  as no item until it shows again); a removed selection (itself or an ancestor) goes to
  the removed subtree's next sibling as shown, else the previous one, else the parent
  (QTreeView), with one `onSelectionChange`. A hidden selection takes no row key that
  moves from its row (Right onto a first child, Left up to a parent), and a collapse
  moves to its shown ancestor only a selection that was shown, with an event only when
  it moved. **Lazy children:** `setHasChildren(id,
  true)` (or `addNode(..., true)`) gives a node with no children an expander; its first
  expand fires `onChildrenRequested` (`integer` the id) once (`Node::childrenRequested`)
  until `resetChildren(id)`, which drops the children, collapses the node and arms the
  request again. From `setExpanded` the request comes before the node expands, so an
  answer in the handler expands it straight onto its children and an empty one leaves a
  collapsed leaf; from `expandAll`/`expandSubtree` the placeholders show first and the
  requests come after. While the answer is pending (`Node::loading`) an expanded node
  shows one placeholder row, a `VisibleNode` of id `NoNode` at its children's depth: the
  row binder gives it `TreeTable::PlaceholderText` ("Loading…") in the tree cell, the
  other cells empty, in the skin's `TreeTable.Placeholder` colour (the theme's
  `TreeTablePlaceholderText`) and never calls the app's binder; a press on it selects
  nothing and the row keys pass over it (down to the row after it, else up to its node).
  The tree cell's dimming is temporary: row and cell application sources survive
  placeholder/node reuse and theme changes underneath it. Each cell receives only
  its final resolved colour, so a placeholder whose colour stays the same marks no
  text change. The node binder has the same source-reset contract as DataTable's:
  assign or clear its per-node styles on every node bind. Placeholders retain
  sources until that binder resumes, without acquiring an application colour.
  The answer is the first `insertNodes`/`insertNode`/`addNode` under it, in this frame or
  any later one: its children take the placeholder's place in one splice; an empty
  `insertNodes` or `setHasChildren(id, false)` takes the placeholder and the expander away
  and collapses the node (`onCollapsed` if it had expanded). A `moveNode` under a loading
  node is its answer too: the moved subtree takes the placeholder's place. **Sorting across the
  hierarchy:** `setSortComparator(column, less)` gives a column a strict weak order over
  app ids; while that column is DataTable's sort column (its own cycle, ascending then
  descending, through the protected `DataTable::sortOrderChanged()` hook, which
  `setSortColumn` calls before `onSortChanged`, so the app's handler sees the new order;
  `setSortColumn(-1, None)` gives the app's order back) every sibling group is shown in
  that order, stably (ties in the app's order), descending reversing the comparator,
  and `setFoldersFirst(true)` puts nodes with children (advertised ones included) first
  in both directions. `Node::children` stays the app's order; each group keeps its shown
  order in a side map, `m_sortedGroups` (only the groups sorted, so an unsorted table's
  nodes carry nothing for it, and dropped when the sort ends), each valid while its
  generation is the table's sort generation,
  which every change of the order (a sort, a comparator or folders-first change) raises.
  A new sort rebuilds the projection from the roots, sorting only the groups it walks,
  the shown expanded ones (`getShownChildren`, a `std::stable_sort` of the app's order),
  so a collapsed or hidden group stays stale and is sorted when it is next shown (its
  expand calls the same); the rows from the first changed item are bound again, the
  anchor's node goes back to the top at its offset, and the selection and the expansion
  are untouched. While sorted, an insert or a move binary-searches its node's place in
  the current group (`sortedPlace`: the comparator's equal run, then the app's order) and
  splices it there; a batch into an empty group (a lazy answer) is sorted whole and shown
  as one run; `nodeChanged` re-places its node among its siblings, its visible subtree
  with it, so a rename re-sorts it; the app's `nodeChanged` first checks that the rest of
  the group is still in order (`std::is_sorted`, linear in the group), since siblings
  renamed before their own `nodeChanged` (a live dashboard's batch) would mislead the
  binary search, and otherwise sorts the group again whole and rewrites its visible run
  in place (`resortGroup`: the same entries, so no row shifts and only the rows whose
  node changed are bound again); folders first, a leaf that became a folder (the
  insert under it calls `nodeChanged` on its parent) moves before the leaves. The
  comparator is called during an insert, so the app's data for a new id exists before it
  is inserted. Without a comparator for the sort column the order is the app's and a
  header click only fires `onSortChanged`. TreeTableDemo has a generated
  file-system-like tree of 100 000 nodes, 8 folders with 10 files and folders each,
  numbered breadth first so the rows near the top are the same at any node count, a
  first root "remote" whose 12 files load lazily (`LazyDelay` 0.4 s on the canvas clock,
  `answerPending()`), Name, Size and Modified columns sorting with folders first, Add
  file, Remove and Rename buttons and a label following the selection;
  `controltest_tree_table` holds its counts to the same at 1 000 and 100 000 nodes, and
  `controltest_tree_table_live` its edits, lazy folder and sort. `gweni_bench --scene
  tree-table-insert` (a leaf inserted under and removed from an expanded node near the
  top, among about N shown roots) is `scaling=local`: every per-frame counter is the same
  at 1 000 and 10 000 nodes.

  **The filter** (#1005). `setFilter(query)` keeps the nodes whose text
  (`setFilterText(id → String)`, the app's) holds the query as a substring, ASCII
  letters folded (`FilteredList::lowerAscii`, SearchComboBox's), and
  `setFilter(predicate)` those the app's test takes; an empty query, a null predicate
  or `clearFilter()` clears it. The shown rows are the kept nodes and their
  ancestors. The state lives beside the store only while a filter is set
  (`FilterState`: per node its match, whether it is kept and how many of its children
  are, and the expansion every node had when the filter was set), so an unfiltered
  table carries nothing for it. `applyFilter` is the one pass over the data, by
  design: the nodes in reverse preorder, so a node's kept count is complete when it
  is reached, each ancestor of a kept node expanded and every other node collapsed
  in the filtered view; then `rebuildProjection()` builds the visible preorder again
  (`appendVisible` skips a node that is not kept) and splices in only the middle
  where it differs from the shown one (their common start and end kept), so a
  keystroke binds only the pooled rows that show another node, and the first shown
  node stays at the top when it is still shown. setFilter fires no
  `onExpanded`/`onCollapsed`. A kept folder with no kept descendant shows nothing
  when expanded (the shown nodes are the matches and their ancestors). Only loaded
  nodes are searched: a lazy node's children are the app's to supply and are
  filtered as they come. Clearing writes back the saved expansion (a node added
  meanwhile keeps its own), so expansions and collapses made while filtered are
  forgotten; the selection, Single or Multiple, stays on its nodes throughout,
  shown or not, as across a collapse.

  **Live edits while filtered.** The step-by-step splices of an edit assume every
  child of a shown, expanded node is shown, which a filter breaks, so each public
  edit (`insertNodes`, `addNode`, `removeNode`, `moveNode`, `nodeChanged`,
  `setHasChildren`, `resetChildren`) holds a `FilterEditScope` (a leaf turning a
  folder is a sorted move whose next shown sibling may be hidden): while one is open and a filter is set `spliceVisible`
  does nothing, and the outermost scope's end calls `rebuildProjection()` once. The
  keep state follows the edit by counts up the ancestors (`filterRecheck`: a node's
  keep is its match or a kept child; a change moves its parent's count and goes on
  up, stopping at the first node whose keep stays): an insert adds its node's match
  (`filterAdd`), a removal or a move takes the subtree's keep from the old parent's
  count (`filterDetach`) and a move gives it to the new one's (`filterAttach`),
  `nodeChanged` reads the node's match again, and a parent whose count goes from 0 to
  1 expands, so a new match shows with its path open; an ancestor left with nothing
  kept goes. The rebuild visits the shown nodes and the children of every expanded
  node, so an edit costs the filtered view, not N.
- **The plot histogram: one slot per bar, redrawn where a bar changed.**
  `controls::PlotHistogram` (`include/gweni/controls/plotHistogram.h`, imgui's
  PlotHistogram) draws a series (`setValues`, `setValue(i, v)`) as bars from the bottom of
  a frame. The plot is the control less its padding (2 units all round) and, with a
  caption (`setCaption`, imgui's overlay_text), less the caption's line: the caption is an
  owner-placed `internal::Text` at the top centre, created by the first non-empty caption,
  and its line height, measured in the pass, is taken off the plot's top in `layout()`, so
  no bar runs under its text (a new height marks `StateChange_Background`). **Bars:** bar
  i takes the columns `[i*W/N, (i+1)*W/N)` of the plot's W units, rounded down, so the
  remainder is spread a unit at a time and no bar is more than a unit wider than another
  (a resize moves each edge by at most the change, never re-deals the widths); a column 2
  units wide or more leaves its last unit as the gap to the next bar. A bar's height is
  its value's share of the range times the plot's height, rounded and clamped: at or
  below the minimum (or NaN) it draws nothing, past the maximum it fills the column.
  `setScaleRange` fixes the range; the automatic one (`setAutoScale`, the default) is
  `min(0, lowest)` to the highest value, worked out again on every change, so a value
  past it, or the highest lowered, rescales every bar. **Change tracking:** `setValue`
  marks `StateChange_Background` only when its bar's height or the automatic range
  changes, so a sample that keeps its bar's height costs nothing. The textured
  `PlotHistogram` renderer draws the frame (`PlotFrame`) at the control's z and one slot
  per bar (`PlotBar`, `PlotBarHover` for the hovered one) at z+1 (`depthLayers()` 2),
  resizes its slot list to the bar count in `update()` (as the Slider's notches do) and
  keeps what it last drew in each slot: a frame marking the control's geometry,
  visibility or creation (a move, a resize, a renumber, an ancestor's bounds, which also
  re-stamp the clip box) draws every slot, any other only the slots whose rect, surface
  or z is not the one drawn, and a bar with no rect is hidden. So a changed sample
  rewrites its bar's slot alone, and a rescale the bars that moved. **Hover:** the hovered
  bar is the one whose column holds the mouse inside the plot (`getBarAt`); moving to
  another bar redraws the two, and sets the plot's tooltip text to `"<index>: <value>"`
  (empty outside the plot), which the canvas's ToolTip box shows after its delay and
  changes at once while shown; a move inside the same column changes nothing.
  PlotHistogramDemo has a 32-bar series in the automatic range and frame times in a fixed
  range with a caption; ShowcaseDisplayDemo has one.
- **The plot lines: one slot per segment, redrawn where a segment's endpoints moved.**
  `controls::PlotLines` (`include/gweni/controls/plotLines.h`, imgui's PlotLines) draws a
  series as a polyline in the same frame. The series, its range (fixed, or the automatic
  `min(0, lowest)` to the highest value), its caption, the plot's bounds and the hovered
  sample's tooltip are `controls::PlotBase`'s (`plotBase.h`), which `PlotHistogram`
  derives from too; a subclass says what a value is drawn as (`drawnKey`: a bar's height,
  a point's y), which sample a point is over (`sampleAt`) and what a new hovered sample
  changes (`hoveredChanged`: the bars' looks, nothing for a line). **Points:** the N
  samples are joined by N-1 segments, each one `drawLine` (style 3) of the line's
  thickness T (`setLineThickness`, 1 unit by default); sample i is at
  `T/2 + i*(W-T)/(N-1)` across the plot and `T/2 + (1-share)*(H-T)` down it, fractional
  units, the share clamped to 0..1, so the stroke stays inside the plot and a value past
  the range lies on its edge. With T = 1 that is `i*(W-1)/(N-1)` plus the half unit that
  centres the stroke on its column, where `drawLine` puts it. A NaN value leaves a gap
  (the segments touching it are hidden); a single sample draws nothing. **Change
  tracking:** `setValue` marks `StateChange_Background` only when its point's y or the
  automatic range changes. The textured `PlotLines` renderer draws the frame
  (`PlotFrame`) at the control's z and one slot per segment at z+1 (`depthLayers()` 2)
  in `PlotLine`'s colour, resizes its slot list with the sample count, and, as
  `PlotHistogram`'s, keeps what it last drew in each slot: a frame marking geometry,
  visibility or creation draws every slot, any other only the segments whose endpoints,
  neighbours, thickness, colour or z changed. Each segment is drawn with its neighbours
  (`drawLine`'s `prev` and `next`: samples i-1 and i+2, none past the ends or across a
  gap), so its joints are blended once at any alpha ("Line segments (style 3)"). So a
  changed sample rewrites the four segments around it, i-2..i+1 (the two it ends and the
  two holding it as a neighbour; fewer at the ends and next to a gap), a sample set to
  NaN hides the two it ends and draws the two beyond them again without it, and a
  rescale or a new thickness rewrites every segment. `push(v)`, for
  a scrolling series such as a frame-time graph, drops the oldest value and appends `v`:
  every value moves one sample left, so a series of distinct values redraws every
  segment, with no layout. A hover has no look: it sets the tooltip to the nearest
  sample's `"<index>: <value>"` and writes nothing. PlotLinesDemo has a 64-sample sine
  in the automatic range and 40 frame times in a fixed range with a caption and a
  1.5-unit line; ShowcaseDisplayDemo has the frame times.
- **The hex view: address, hex and ASCII rows over a callback source.** `controls::HexView`
  (`include/gweni/controls/hexView.h`, imgui_memory_editor's view) is a `VirtualList` in
  fixed mode (see "The virtual list") over bytes the app owns: `setSource(size, read,
  write)`, `read(offset, buffer, count)` asked only for valid ranges of at most a row's
  bytes (a row's bind, the preview's 8 bytes, a copy a row at a time), a null `write` making
  it read-only; `setBaseAddress` offsets the address column, whose hex digits are as many as
  the largest address needs, and `dataChanged(begin, end)` rebinds the rows on screen that
  show those bytes, nothing else, however large the range. **Rows:** `setBytesPerRow`
  (8, 16 or 32), each pooled `HexViewRow` holding three Text runs in the skin's mono face
  (`getDefaultMonoFont()`): the address, the hex bytes (one space between bytes, two
  every 8) and the ASCII (0x20..0x7e, `.` otherwise), each set only when its string
  changes, so a one-row scroll binds (and reads) the one row that came into view. The
  hex and ASCII runs are `internal::HexViewText`s, a Text with colour spans (the zero bytes'
  digits in `HexViewZeroByte`, the non-printable bytes' dots in `HexViewNonPrintable`,
  `renderText`'s span overload). **Cells:** every column is whole mono cells, the cell the
  measured advance of 256 zeros over 256, so `byteX(byte, column)` is `floor(cell*width)`
  and the hit test (`hitTestByte`) its exact inverse at integer coordinates, in both
  columns, the gaps between bytes and groups, a partial last row's unused cells and the
  space below the data hitting nothing; the cell width and row height are read again with
  the font, the renderer or its `textLayoutSerial()`. **Cursor and selection:** a byte
  cursor and an anchor, the selection every byte from one to the other (never empty while
  there is a cursor); a click places it in the column clicked (the one typing goes to),
  Shift+click and a drag extend it (past the rows too, to the nearest byte, scrolling the
  cursor into view), and Left/Right, Up/Down, PageUp/PageDown (the viewport's whole rows),
  Home/End (the row's) and Ctrl+Home/End (the data's) move it, Shift extending; the cursor
  is scrolled into view both ways (a move that moves nothing, a drag inside one byte or a
  key at a limit, scrolls only a cursor out of view, so it lays nothing out). The keys and
  typing are the view's only while it has the keyboard focus: a single-line TextBox passes
  Up, Down, PageUp and PageDown on to its parents, and the goto box and the endian button
  are the view's children. Ctrl+C (`AccelOnlyFocus`: only while the view has the
  focus) copies the selection as spaced hex (`"41 42 43"`) through
  `platform::setClipboardText`. A goto `TextBox` in the view's top padding takes `0x1F`,
  `$1F` or text with a hex letter as hex and plain digits as decimal (`parseAddress`), an
  address of the data (base included) moving the cursor there on Return. The box is an
  `internal::HexViewGotoBox`, which takes Return itself (as `DragNumberTextBox` does): the
  press goes to no parent, so a Dialog's default button never sees it, and the release
  jumps and focuses the view, or, for an address it refuses, keeps the focus in the box
  with its text selected. **Editing**
  (with a write): a hex digit in the hex column is the cursor byte's high nibble, shown
  in place of its first digit while the box covers only the low digit's cell, the second
  writes the byte and moves on; a printable character in the ASCII column writes that
  byte; Escape, any move and the focus leaving drop a half-typed byte; each write reads the old byte, calls
  `write`, rebinds its row and fires `onEdited` (`info.integer` the offset, `info.point`
  (old, new), `getLastEdit()`). **Highlights:** `addHighlight(begin, end, surface)` and
  `clearHighlights()`, drawn in `HexViewHighlight<surface % 4>`; a row draws at most
  `HexRowMarks::MaxHighlights` (4), the earliest added, and its bind scans them all, so
  they are for a few structures. **The preview:** `internal::HexViewPreview` in the
  bottom padding, an endian toggle (a Button) and int8 to uint64, float (`%.9g`) and double
  (`%.17g`) at the cursor (`previewValue`), `n/a` where the data ends first, each value's
  Text set only when its string changes; hidden (`setPreviewVisible(false)`) it reads
  nothing. The goto box and the preview are the view's own children, made with the inner
  panel set aside as a CodeEditor's gutter is, so the viewport does not clip them.
  **Look:** each row keeps its `HexRowMarks` (the cursor's byte and column, a pending
  nibble, the hovered byte, its piece of the selection and its highlight pieces) and
  marks itself `StateChange_Background` only when they change (and every pooled row is
  marked when the columns move, a new address digit count, row size or cell width, since
  its bounds can stay), so a cursor move marks the
  row it leaves and the one it enters; a one-byte selection is the cursor's own box and
  draws no piece. The textured `HexViewRow` renderer has 14 fixed slots, per column a
  cursor, a hover, a selection and 4 highlights, the absent ones hidden, behind the row's
  Texts in four depth layers (`depthLayers()` 4: highlights at the row's z, the selection
  at z+1, the hover at z+2, the cursor's box at z+3), so where they meet the cursor shows
  over the hover over the selection over a highlight whatever the slots' ids. The hovered
  byte (`getHoveredByte()`) is hit-tested again after the rows move under a resting
  mouse. **Cost:** a settled frame writes nothing; a hover writes 2 slots, a cursor move
  inside a row 2 and across rows 4, plus the glyphs of the preview's values whose strings
  changed; a one-row scroll binds one row; a selection extended writes the rows whose
  pieces changed. A run laid out again writes every glyph slot of it (SlotRenderer
  compares no glyph bytes, idea #722), so an edit writes its row's whole hex and ASCII runs,
  not the byte's glyphs alone. The pool, the ids and every per-frame counter are the same
  at 4 KiB as at 16 MiB (`--scenario hex-view`, the `hex-scroll` bench scene).
  `tests/unit/hexView.cpp` and `hexViewLook.cpp` pin the model and the look; HexViewDemo
  (the shell's "Hex view", the README gallery) shows 16 MiB generated at base 0x10000000
  (8 address digits at any size the test runs) with its header's three structures
  highlighted, over an editable 256-byte view.
- **The chart: series of slots over time, value or category axes.** `controls::Chart`
  (`include/gweni/controls/chart.h`, with the axis helper `controls::axis` in
  `chartAxis.h`) draws line, step-line, bar, stacked-bar and (stacked, step) area series
  against a value axis on
  the left and one on the right, over a time (epoch seconds), value or category x axis. It
  does not derive from `PlotBase`: its points are `(x, y)` doubles, since a float resolves
  about 2 minutes at 1.7e9 s. **Axes:** `controls::axis` has no Chart in it, so the Timeline
  takes it as it is: value ticks at 1, 2 or 5 times a power of ten (`niceStep`,
  `niceRange` widening an automatic range to whole steps, ticks as `k*step` so none
  drifts, `formatValue` with the step's decimals or the app's `ValueFormatter`); time
  ticks at the smallest of 1 s, 5 s, 15 s, 1 min, 5 min, 15 min, 1 h, 6 h, 1 d, 1 week,
  1 month and 1 year whose labels leave a gap at the axis's width (`chooseTimeTicks`, Year
  with thinned labels when none does), the steps under a day on the zone's clock and the
  calendar ones at 00:00 in it (a month tick is the 1st, a week tick a Monday), through a
  UTC-offset hook `std::function<int(double)>` (seconds east of UTC at an instant,
  `localUtcOffset()`, `localtime_r`'s `tm_gmtoff`, by default; `fixedUtcOffset`). Across a
  DST change an hour the clock skips has no tick, one it passes twice one, and a calendar
  tick the clock skips (a midnight jumped over) is where its day begins. Labels are
  "HH:MM:SS", "HH:MM" or "Nov 14", the date at a midnight and the year on January 1st.
  Category ticks are one per category (none past the last, however far a point or the
  range reaches), and `thinLabels` gives the smallest stride at which
  every stride-th label leaves the gap. `tests/unit/chartAxis.cpp` pins them, DST and a
  leap year under a hook with DST included. **Data:** a series (`addSeries(name, type,
  side)`) keeps its points sorted (`setSeriesPoints`, `appendPoint` after every x not
  above its own, `setPointValue`, `removeFirstPoints`); what is drawn from them is worked
  out lazily (`computeData`): the bar groups side by side at one x (each unstacked bar
  series one, every stacked series one together, in the order of their first series),
  the bar interval (`setBarInterval`, or the smallest step between two x of a visible bar
  series), the stacks (by equal x in series order, positive values up from 0 and negative
  ones down, a series with no point at an x adding nothing there) and the extents. The x
  range is `setXRange`'s, or the visible series' extent widened by half a bar interval
  with bars; a value axis's is `setYRange`'s, or its series' extent (with 0, and always
  with a bar's 0) widened by `niceRange` for a tick every `YTickSpacing` units of the
  plot. A data change marks `StateChange_Background`, and invalidates only when the x
  range or that series' value axis is automatic, so with both fixed a new point lays
  nothing out. **Layout:** the plot's width needs the value labels' widths, which need
  the plot's height, so the chart lays its children out in its Y arrange, as a
  ScrollControl does ("Children whose X layout needs the parent's height"): the legend's
  column at the right (its ScrollControl's measured preferred size, a third of the
  chart's width and its inner height at most), the value labels' columns, the x labels'
  row and the titles' lines come off the control, the ticks are computed for what is
  left, and the tick labels, titles and marker captions are pooled owner-placed
  `internal::Text`s, set only when their string changes and measured once per string
  (a width cache keyed on the font, the renderer and its `textLayoutSerial()`).
  **Rendering:** the textured `Chart` renderer keeps a slot list per part, each slot
  holding what it last drew (a rect or a segment with its neighbours, its colour, z and
  clip box): the frame (`ChartFrame`, taken at generate), the grid (a `drawLine` per tick
  of each shown value axis with its grid on, and with `setXGrid` per x tick, then the
  line along the plot's bottom), the spans (`drawRoundedRect`, `ChartSpan`, translucent),
  one list per series (a bar or stacked segment per point, `getBarRect` cut to the plot,
  or a segment per vertex pair of a line or step line, drawn with its neighbours), the
  markers (a vertical `drawLine` each) and the crosshair's one slot; an area adds the
  list of its line (below). Their z values, back to front, are the frame's z, the grid's
  z+1, the spans' z+2, series i's z+3+i, the k-th area's line's z+3+S+k, the markers'
  z+3+S+A and the crosshair's z+4+S+A (S series, A of them areas), so the renderer's
  layer count follows the series: `skin::Control::depthLayersOf(control)` (`depthLayers()` by default) is what
  the canvas asks, and the chart calls `Base::zOrderChanged()` when a series comes or
  goes. The lists are taken back to front, and only once the chart is shown with a plot,
  so a translucent span is blended over the grid behind it and a line's anti-aliased rim
  over both whether the chart was built shown or hidden (a slot drawn earlier at a higher
  z writes depth a slot behind it, drawn later, cannot pass). Slots draw in id order, so
  that order has to hold after the first draw too: each list is taken with
  `Chart::capacity(n)` slots for the n it draws (half as many again, at least 4 more),
  the spare ones hidden, and when one needs more than it has (an appended point, a new
  series, more grid lines after a resize, a span or a marker added) or fewer than it
  was taken for (a series gone, a resize back), every list is given back and taken again
  back to front, the bank's lowest-first ids rising from list to list (any at or below
  the frame's put aside while taking), and that frame draws them all. So an append is
  amortised to its own slots, a sliding window is taken again once and then holds, a
  chart grown point by point draws what one built with those points draws
  (`tests/chartSlotOrder.cpp`), and a resize there and back gives the same slots back
  (`controltest_resize_each`). All but
  the frame are drawn in the plot's clip region (the control's region cut to
  `getPlotBounds()`), and each segment is first cut on the CPU, in doubles and from its
  end nearer the plot, to a box a few units wider than the plot, so a point far out of
  range is clipped, never clamped, and no quad reaches past what a vertex holds; marker
  captions are clipped to the plot through `getChildClipRect`. So a changed point
  rewrites its bar and the bars stacked on it at its x, or a line's four segments around
  it (a step line's five, around its two vertices); an appended point its own slot (and
  a line's joint before it); a moved marker its slot and its caption's glyphs. A rescale,
  a new x range, a sliding window or a series toggled redraws every slot of the series
  it moves. **Areas:** `Area`, `StepArea`, `StackedArea` and `StackedStepArea` are a line
  (a step line for the step kinds) with the region between it and its base filled. An
  unstacked area's base is 0 held to its value axis's range (`getAreaBaseValue`), its
  NaN a gap of the two segments beside it. The stacked areas form a stack of their own,
  apart from the bars' and drawn on the first stacked area's axis: it is taken at every x
  of a visible stacked area (`getAreaStackXs`), each one's value there its point's y, or
  0 where it has none or a NaN (the feature's "a missing x counts as 0"), positive values
  up from 0 and negative ones down, so every stacked area has a vertex at each of those x
  and its band's bottom edge is exactly the top edge of the band below it
  (`getAreaStackBase`, `getAreaStackTop`). `getAreaSegment` gives each segment's sides,
  line and base in the control's coordinates, unrounded (a step's flat at its first x's
  value), and `getVertex` an area's line. The renderer draws the fill in the series' own
  list and layer, one slot per segment: a `drawTrapezoid` in `ChartArea<i>`'s top colour
  (the series' colour, translucent, a theme surface of its own), cut on the CPU to a box
  a little wider than the plot along its edges (exact: they are straight) and its heights
  held `Chart::AreaReach` units past the plot so the quad fits the vertex's range; a step
  area a `drawRoundedRect` of the step's rect in whole units, cut to the plot. The line is
  drawn as a line series' is, with its neighbours, in a list and a layer of its own in
  front of every series' fill (a lower band's line is not covered by the band on it),
  that list taken after every series' list. So a changed point rewrites the two
  trapezoids beside it, those of every band stacked on it at its x, and the lines'
  segments around it; a hidden stacked area leaves the stack (its x and its band) to the
  others. `pointAt` picks an area's point near its line's vertex as a line's, else, in
  the area whose band holds the mouse (the last one, in front, first; a binary search of
  its segments' x), its point nearest in x. `tests/unit/chartArea.cpp` pins the stack,
  the fills, the layers, the writes and the click. **Legend:** a `ScrollControl` of `internal::ChartLegendRow`s, Selectables with
  their series' swatch (`ChartSeries<i>`, faded while hidden) in a column before the name;
  the rows follow the series outside the layout, a click toggles its series (the axes
  rescale and the stacks are worked out again) and fires `onSeriesToggled`, and the row
  is never selected. A row past the series, after one is removed (even by the
  `onSeriesToggled` handler of that row's own click), is hidden and `delayedDelete()`d,
  and a row keeps its index, so one that now shows another series is redrawn whenever its
  look (`ChartLegendRow::lookStale()`: shown or hidden, colour index) no longer matches
  its series. **Hover and click:** both are arithmetic. `hoverAt` is the visible
  point x in the x range nearest the mouse (a point past the range's edge never takes the
  hover from one inside it), a binary search of each series' points, with each series'
  index there (`ChartHover`); while the mouse is over the plot the crosshair is drawn at
  it and the tooltip set, the chart's own text (the x's label, on a time axis the point's date and time of day
  through `axis::formatDateTime`, never the tick's year alone, and each value), the app's
  (`setHoverText`) or an app control filled per hover (`setHoverControl`), refilled when
  the data under the mouse changes; a move within one x marks nothing. The canvas's one
  ToolTip box goes under `Base::getToolTipAnchor()`, the control's canvas bounds by
  default and the chart's beside the crosshair at the plot's top, so the box follows the
  hovered x. `pointAt` is a visible bar or stacked segment holding the point (the bars
  either side of its x, the front series first), else the line point nearest it within
  `PointHitRadius`; a press and release on the same one fire `onPointClicked`. Markers
  (`addMarker(x, caption)`) and spans (`addSpan(x0, x1)`) count in no range. Theme:
  `ChartFrame`, `ChartGrid`, `ChartAxis`, `ChartSpan`, `ChartMarker`, `ChartCrosshair`,
  `ChartSeries0`..`7` and the text colours `ChartAxisText` and `ChartMarkerText`.
  ChartTimeBarsDemo has four stacked bar series over two weeks of days with a legend,
  ChartLinesDemo a day's memory (line, left) and GPU use (step line, right) with two
  markers and a span, both pinned to UTC. `controltest_chart` (`--scenario chart`) holds
  the slot counts above on both demos, and `gweni_bench`'s `chart-append` appends a point
  a frame to a line of N in a fixed range at the same cost at any N.
- **The timeline: lanes of time-range bars, each a slot.** `controls::Timeline`
  (`include/gweni/controls/timeline.h`) is a Gantt-style view: lanes, one row each, with
  their captions in a fixed column at the left and a time axis above, and in each lane
  bars of a start and an end (epoch seconds, doubles), a theme surface or a colour of
  their own and an app id (`TimelineBar`), a thousand of them costing one control and a
  thousand slots. **Axis and range:** the x range is `setXRange`'s, or the bars' extent;
  the ticks and labels are the Chart's `controls::axis` as it is (`chooseTimeTicks` in the
  zone of `setUtcOffset`, then `thinLabels`), pooled `internal::Text`s in a row at the
  top. A bar changed inside an automatic range that did not hold one of its ends lays
  nothing out, and with a fixed range no bar change does. **Scroll and captions:** the
  lanes scroll in `internal::LaneBody`, a ScrollControl with virtual content as tall
  as the lanes and a vertical bar alone; neither it nor its inner panel takes the mouse,
  so the Timeline itself is hovered over its lanes and the wheel scrolls `WheelLanes` (3)
  a notch. Its viewport less the caption column is the bar area; the Timeline lays the
  body out first in its Y arrange and the axis after, from that viewport. The captions
  are a pool of Texts in `internal::LaneCaptionColumn`, which clips them, as many as
  the most lanes it can show any of (VirtualList's rule): a row whose lane stays in view
  keeps it, a lane coming into view takes a free row, and a new pool size deletes the
  free rows before topping the pool up, so a timeline resized back has the rows one built
  at that size has (without that, `controltest_resize_each` failed on the hidden captions'
  old bounds and glyphs). **Overlaps:** the app packs its bars, but where two of a lane
  overlap in time the later one is in front: each bar has an overlap level, 0 when no
  earlier bar of its lane overlaps it and otherwise one more than the highest of theirs,
  `MaxOverlapLevel` (3) at most, and the renderer draws a level in a depth layer of its
  own. A lane's bar slots follow the bars' indices, so a later bar's slot is drawn after
  the earlier one's, and at one z `GL_LESS` would keep the earlier one's pixels: the
  layer, not the slot order, puts it in front (`tests/timelineOverlap.cpp`, GL and
  Vulkan pixels). Past the cap (five bars overlapping at once) or where two packed bars'
  rounded rects both reach one column, two bars share a layer, and there the slot order
  decides: the earlier bar is drawn first and kept, so it is the one on top, drawn and
  hit (the same test pins both). The levels are worked out lane by lane on the first use
  after a change, each bar against the earlier bars whose ends reach its start: O(n log n)
  in a packed lane, O(n^2) at worst (every bar under one long one). **Hit test:** arithmetic. The lane from y (`laneAt`: the fixed lane
  height and the scroll offset), then the lane's bars sorted by start with a running
  maximum of their ends (`ensureLane`, worked out again only for a lane whose bars
  changed): a binary search for the bars starting before the time at x+1, walked back
  while that maximum reaches the time at x-1, each candidate held to its rect exactly
  (`getBarRect`: whole units, a unit wide at least, held `OffAreaMargin` outside the area
  but not cut to it), the highest level and then, in a shared layer, the earlier bar
  winning. In a packed lane that is O(log n) plus a bar or two; an earlier long bar under
  short later ones is still found between them, at the cost of walking back over every
  bar that starts before the point while it reaches it. `tests/unit/timeline.cpp` holds it to a brute force over random lanes. **Hover and
  click:** the bar under the mouse gets the hover look and the tooltip (the lane's
  caption and the bar's times, `axis::formatDateTime`; the app's `setHoverText` or a
  control it fills, `setHoverControl`), placed below the bar (`getToolTipAnchor`) and set
  only when the hovered bar changes (and set again under a resting mouse when the bar, its
  lane's caption or the zone changes); a press and release on the same bar with the same
  id fire `onBarClicked` with the lane, the index and the id. **Rendering:** the textured
  `Timeline` renderer keeps a slot list per part, each slot holding what it last drew:
  the frame (`TimelineFrame`, taken at generate), a stripe per odd lane across the
  caption column and the bars (`TimelineLane`) at z+1, a grid line per tick and the two
  axis lines (`TimelineGrid`, `TimelineAxis`) at z+2, a list per lane of its bars at z+3
  plus their level (`TimelineBar`, the surface a bar names, or its colour with
  `TimelineBar`'s border), and the hover look's one slot at z+4+`MaxOverlapLevel`, so
  `depthLayers()` is 8. The lists are taken back to front once the timeline is shown with
  a bar area, each with Chart's `capacity(n)` (spare slots hidden, so an added bar takes
  one of its lane's), and all again when a lane outgrows its list or drops below half of
  what it was taken for, and when the lane count changes: an `addLane` or `removeLane`
  rewrites every slot, since a list taken alone could get ids below the stripes' and the
  grid's, and a translucent bar drawn before them would hide them behind it (the depth
  test), while lanes come and go rarely. The lanes, grid and bars are drawn again only when
  `Timeline::getBarsSerial()` moved (every change of the bars, lanes, range, layout or
  scroll bumps it; the hover does not), the bar area's clip changed or the frame marks
  the timeline's text, which the timeline itself never does but a theme edit does
  (`ThemeEditor::applyToCanvas()`, which marks the background and text of every control
  and, for an editor row's edit, lays nothing out: without that, `controltest_theme`'s
  live TimelineDemo kept its old bar and lane colours in 135299 pixels), and then a slot
  only when its rect, surface, z or clip differs; a lane out of view hides its bars. The
  bars and the hover look are square (`TimelineBar`'s radius is 0) at whole units, so
  their device pixels are fully covered and no slot's order against another's changes a
  pixel of an opaque bar. The hover look is the hovered bar's own fill with
  `TimelineBarHover`'s translucent fill blended over it on the CPU, and that surface's
  border: a border over a transparent fill draws nothing, since style 4's alpha is the
  fill's times the shape's coverage (`roundedRect()`), so a look that leaves the bar's
  pixels showing through is not a style 4 slot. So a hover frame writes the look's one
  slot, a changed or added bar its own, a settled frame nothing. **A lane scroll moves
  the bars:** `controltest_timeline` measures a wheel notch over TimelineDemo (3 lanes at
  640x480) writing 268 primitive slots, 255 of them bars (`bars_moved=yes`), all of them
  stripes, bars and captions of the 20 lanes in view before or after it, the hover look,
  the scroll bar and the ToolTip box: the bars' vertices are in device pixels, so a bar
  that stays in view is drawn again where its lane moved, and one that leaves it is
  hidden; none is merely clipped. The cost is the lanes on screen, not the bars.
  TimelineDemo is a day's 1000 runs over 96 lanes (12 hosts of 8 agent slots) in UTC;
  `controltest_timeline` holds the counts above, a click and an overlap, and
  `gweni_bench`'s `timeline-hover` moves the mouse onto another bar a frame among N bars
  over 100 lanes at the same cost (one slot) at any N.
- **The sequencer: the Timeline's view, with a playhead, a time zoom and editing.**
  `controls::Sequencer` (`include/gweni/controls/sequencer.h`) is an animation sequencer
  or dope sheet (ImSequencer, a DCC tool's timeline): tracks of clips (time ranges in
  seconds) and keyframes (instants), at `setFrameRate()` frames a second. **What it
  shares with the Timeline**, and builds no second set of: the lanes, their pooled
  captions in the fixed column, the axis row above them and the vertically scrolled
  body are `controls::LaneView`'s, the base both derive from (it lays them out and gives
  the lane and x geometry; the subclass gives the x range, its ticks, and what to mark
  when the lanes' contents move); a track's clips and keys are searched as the Timeline's
  bars are, through an `internal::LaneBarIndex` each (sorted by start, the running
  maximum of the ends, an overlap level per clip, the later of two overlapping clips on
  top, drawn and picked; for keys at one instant the later is picked by the walk itself,
  and drawn in front: a track's keys share one layer, where the slot drawn first keeps
  its pixels, so their slots are taken in descending id order, a later key's drawn
  before an earlier one's, `tests/sequencerKeyOverlap.cpp`);
  and the renderer paints the stripes and grid through `skin::textured::lanes`'s
  `Painter::paintLanes()` in the `TimelineFrame`, `TimelineLane`, `TimelineGrid` and
  `TimelineAxis` surfaces, with the same slot lists taken back to front
  (`lanes::Taker`). The axis is relative time: the Chart's `axis::niceStep` and
  `valueAxisTicks`, in seconds or whole frames (`setTimeFormat`), a tick per 60 units at
  most. **The view and the playhead:** `setTimeRange` is the sequence's range (the
  playhead's limits, Home and End) and sets the view to it; `setViewRange`, Ctrl+wheel
  (`zoomAt` about the cursor's time, `WheelZoomStep`) and Shift+wheel or a middle drag
  (`panBy`, the drag an `InputCapture` from `pressGesture(2)`) move the view, x only, its
  span `MinViewFrames` frames to four times the range. A view change computes the ticks
  again outside any layout pass (`LaneView::computeTicks()`) and bumps
  `getItemsSerial()`: its tick labels are the renderer's own text runs, not controls
  (`tickLabelsAreControls()` false), so **a zoom or a pan lays nothing out**, and draws
  every clip, key and label again, the ruler and the playhead: linear in the items, by
  design, as a NodeGraph's pan is (the renderer walks every track's items, each slot
  compared with what it holds and written only if it differs, so what is written and
  uploaded is what shows). The playhead is `setPlayhead` (held to the range;
  `onPlayheadChanged` on every change, the app's too, so a readout can follow a
  playback), scrubbed on whole frames by a press or drag in the ruler, Left and Right a
  frame, Home and End; Space fires `onPlayToggled` and the app plays (SequencerDemo with
  an animation registered only while playing and shown). **Editing:** the app owns the
  model and the sequencer holds its view of it, each item with the app's id; the app's
  own edits fire nothing. A press selects (Shift adds, Ctrl toggles; a plain press on a
  selected item keeps the group and its release with no drag selects it alone), a drag
  `DragThreshold` units from the press moves the selection or, from a clip's
  `GripWidth` edge grip, resizes that clip keeping a frame; the pressed item's edges snap
  to another clip's edge, a key or the playhead within `SnapDistance` on-screen units
  (the nearest; searched in the tracks in view through their indexes, so its cost does
  not follow the item count), shown by the snap guide, else its start to a whole frame,
  and Alt or `setSnapping(false)` snaps to nothing; Escape puts every item back;
  `onItemsMoved` fires once on a release that moved something (`getMovedItems()`, a
  copy in index order, so a handler removing the moved items goes back to front). A
  removal while a drag lasts (a Delete, the app's `removeClip`, `removeKey`,
  `removeTrack`) that takes a dragged item or its track puts every dragged item back
  first, while their indices still hold, and reports nothing, so the app never holds a
  position it was not told of; any other removal leaves the drag going, the drag's, the
  marquee's, the selection's and the moved items' indices moved with it (`removing()`).
  A drag whose release never comes (the sequencer hidden mid-drag, `onVisibleChanged()`,
  or a release lost with the window's focus, which the next press finds) is put back as
  Escape puts it. A drag moves by the time under the mouse less the time under the press,
  so a pan or zoom mid-drag (which drags again from the mouse) keeps the item under the
  cursor. A press's `onSelectionChanged` handler may edit the model: the pressed item
  follows its removals, and the press drags nothing if it went. The app's edits do not
  hit-test the hover each: one post hit-tests it at the top of the next update, so a
  Delete of many items or a batch of `addClip`s under a resting mouse builds the track's
  search once.
  While a drag lasts the dragged tracks' searches are left as at the press (the dragged
  items in them passed over by the snap, keeping their overlap levels until the
  release, which builds each dragged track's search once; `hitTest()` searches a
  dragged item where it was and accepts it where it is, so mid-drag it is hit only
  where the two overlap). A press whose handler hides or disables the sequencer drags
  nothing, and disabled it takes nothing: `setDisabled(true)` puts a drag back, ends a
  pan, lets the mouse and the keyboard focus go (a click takes none while disabled) and
  hovers nothing, and its keys and wheel do nothing; enabled again it hovers what is
  under the mouse at once. Hidden mid-pan, the pan ends too, so its capture takes no
  more input. A middle-drag pan moves by the cursor in the sequencer's units and hit-tests the hover
  at the cursor. A left press on empty lane space is a marquee (Shift adding, Ctrl
  toggling, Escape restoring), each move setting only the items it touched before and
  touches now, and a zoom, pan or lane scroll under it taking the items its rect covers
  now; the selection is a set of items, so what reads or clears it costs the selection,
  not the items. Delete removes the selection through
  `onRemoveRequested`/`vetoRemove()`, then `onRemoved`, back to front from a list
  `removing()` remaps, so a handler that edits the same track (a linked clip removed)
  leaves the rest of the Delete on the items selected. Moving an item to another track
  is not supported. **The look and
  its cost:** a clip is a `drawRoundedRect` slot in a list per track, at z+3 plus its
  overlap level, in its surface (`SequencerClip` or the app's) with
  `SequencerClipSelected`'s and `SequencerClipHover`'s fill blended over it on the CPU
  and their border; a key a disc (radius half `KeySize`) in `SequencerKey` or
  `SequencerKeySelected`, a layer in front of every clip; the marquee
  (`SequencerMarquee`, fill and border in one translucent slot), the snap guide
  (`SequencerSnapGuide`) and the playhead's line and ruler head (kind 7, pointing down;
  `SequencerPlayhead`) in front of them, `depthLayers()` 11. Every item is drawn again
  only when `getItemsSerial()` moved (the view, the layout, the scroll, the tracks, a
  removal, whose indices move) or more than `Sequencer::MaxChangedItems` (1024) items
  changed in one frame; otherwise the frame draws what `Sequencer::takeChangedItems()`
  gives, the items moved, set, added or selected since the last frame and the clips a
  rebuilt search gave a new overlap level, and the item the hover left and the one it
  reached; each slot only when it differs. The playhead's two slots are drawn on
  every such frame, unchanged bytes writing nothing. The grid's slots are taken for as
  many ticks as the area's width can show (`area.w/60+4`), and the label runs given
  back with the ticks, so a zoom takes no slot
  and a width back has the slots and runs it had (`controltest_resize_each` found both).
  So a drag frame writes the dragged items' slots and the guide's, a scrub frame the
  playhead's, a settled frame nothing; `SlotRenderer` counts only slots whose bytes
  changed, so the headless renderer tests (`tests/unit/sequencerRenderer.cpp`, where
  every draw is a write) are what keep a redundant draw out. SequencerDemo is twelve
  tracks at 24 fps with a locked first track (its Delete vetoed); `controltest_sequencer`
  holds a clip's and a key's snapping drags, a scrub, a zoom and a pan, the deletes and
  the playback to the counts above, and `gweni_bench`'s `sequencer-drag` drags a clip
  along its gap among N clips over 20 tracks, a frame or more a step with nothing in
  snapping reach, at the same cost (one slot, and the same render-phase instructions
  under callgrind) at any N.
- **The drag number: scrubbed by the mouse, typed into in a box made once.**
  `controls::DragNumber` (`include/gweni/controls/dragNumber.h`, imgui's DragFloat and
  DragInt) is a `Label` whose text is its value, centred in a field of the size asked for
  (Fixed, as a TextBox; its text keeps its layout when a new value's string has the
  same size, `Text::setSameSizeKeepsLayout`, so a drag step that keeps the width lays
  nothing out). The value is a double, `setNumber`/`getNumber`: `Base` already
  has a virtual `getValue()` returning a String, which here is the edit text. It is
  clamped to its hard limits and, `setInteger(true)`, rounded to whole
  numbers; `onValueChanged` fires once per real change, never for a value that stays.
  `setRange()` is the soft drag/key range (none by default). Hard limits follow
  it unless `setHardRange()` supplies finite containing endpoints; typed/set
  values can then lie beyond the soft range. `clearHardRange()` restores the
  implicit limits. `clearRange()` removes the soft range, keeps explicit hard
  limits, and returns to Linear. Invalid ranges are refused atomically.
  `setScale(Log)` needs a positive soft range and uses the shared templated
  `SliderValueMapping<double>` (`NumberMapping`), preserving double precision;
  Slider keeps its float specialization and existing rounding. Log scrubs and
  keys move positions, at 0.01 per unit by default (`setSpeed` overrides it),
  with the same modifiers and endpoint reversal behavior as Linear.
  **Scrub:** a press takes the mouse (`MouseFocus`, so the capture keeps the field
  hovered and nothing the mouse crosses repaints) and a horizontal move changes the value
  by the motion times `getSpeed()` (`setSpeed`; 0.1, or 1 for an integer field),
  `ShiftFactor` (10) times as fast with Shift held and `AltFactor` (0.1) with Alt. The
  motion is summed from the press in units of the mouse times those factors and the
  value is `start + sum*speed`, so steps worth less than a whole unit of an integer field
  add up, a drag back to its start gives the value at the press, and the sum is held at
  the range's ends, so turning back moves the value at once. A press and release without
  motion changes nothing. The cursor is `SizeWE`. **Text:** the value is shown through
  `setFormat`, which takes one conversion of a double as the slider's value text does
  (`Slider::validValueFormat`; "%.3f", or "%.0f" for an integer field, by default), and
  `Label::setText` marks the Text, and lays it out again, only for a new string, so a drag
  frame that keeps the string writes no slot at all. **Edit:** a double-click, a
  Ctrl+click or Return on the focused field shows an `internal::DragNumberTextBox` (a
  `TextBoxNumeric`, drawn by the TextBox renderer up its parent types) owner-placed over
  the field, focused, holding the value at the format's precision with trailing zeros
  dropped, all selected; the field's Text is hidden and the field's slot too. The hidden
  Text would count for nothing in `sizeOfChildren`, and the owner-placed box neither, so a
  field with any flag but Fixed would shrink to its padding under the box (#521): while
  it is open, `DragNumber::calculateSize` measures the Text afresh (`doCalculateSize`, so a
  value set during the edit still resizes the field) and counts it as a shown Text, so
  opening or closing the edit changes no size and its layout stops at the field. Return
  commits it and gives the focus back to the field (a TextBox's Return would tab to the
  next control), a lost focus commits it and leaves the focus where it went, Escape
  cancels it; text that is no number (`parseNumber`: a whole finite `strtod`) leaves the
  value as it was. The box is created by the first edit and only shown or hidden after
  that, so it keeps its ids. While the field has the focus, Up and Right step the value
  up by the speed and Down and Left down (the modifiers as for a drag, a whole unit at
  least for an integer field); the box keeps Up and Down while editing. The textured
  `DragNumber` renderer draws the field in one slot, `DragNumber` at rest,
  `DragNumberHover`, `DragNumberFocus`, `DragNumberDown` while pressed and
  `DragNumberDisabled`, so a hover, a press or the focus rewrites that slot and nothing
  else. DragNumberDemo has an integer, a ranged float, a formatted one and a disabled
  one; ShowcaseInputDemo has two.
- **The vector field: a row of DragNumbers, a change marking one component.**
  `controls::VectorField` (`include/gweni/controls/vectorField.h`, imgui's DragFloat2/3/4
  and DragInt2/3/4) holds 2 to 4 `DragNumber`s (`setComponentCount`, 3 by default),
  `setValue(i, v)`/`getValue(i)` and `setValues`/`getValues` (a `std::array<double, 4>`).
  The range, speed, format and rounding are set for every component at once
  (`setRange`, `setSpeed`, `setFormat`, `setInteger`) and kept for components added
  later; `setRange(i, ...)` and `getField(i)` reach one. The components split the row's
  width in whole units with `Gap` (4) between them: each is `(width-Gap*(count-1))/count`
  wide and the last takes the remainder (`componentSpan`), so the others keep their width
  as the row grows by less than a unit per component. With `setAxisTags(true)` each
  component starts with a `TagWidth` (14) unit `internal::VectorFieldTag`, a Label
  showing X, Y, Z or W in the skin's `AxisTagText` colour on a block the textured
  `VectorFieldTag` renderer fills with `VectorTagX`..`VectorTagW` (red, green, blue,
  grey; `DragNumberDisabled` while disabled), its field taking the rest. The tag is a
  control of its own before the field, not an overlay drawn over it, so it reserves no
  depth layer and the field's text stays centred in its own rect. Tags and fields are
  owner-placed (`VectorField::layout`), the row the size it was asked for (300x20 by
  default, `sizedByRequest`), and they are its children in component order, tag before
  field (`setAxisTags` moves each field after its new tag), so Tab and Shift+Tab step
  through the components; the tags are not tabable. `onChanged` fires once per real
  change of a component, from a drag, a typed edit, a key step or `setValue`, with the
  component's index in `info.integer` and its field in `info.control` (an
  `event::Packet` is the handler's own, given when it was added, so the index travels in
  `event::Info` as a DataTable's column does). A change goes through that component's
  `DragNumber` alone, so it marks that field and nothing else in the row. Adding a
  component or the tags takes their ids and removing them gives them back.
  **Linked components.** `setLinked(true)` (fires nothing) makes a user's edit of one
  component set the others: the row's Begin (from the component's own lifecycle) keeps
  the values it found, and each Update sets every other component through its field
  (clamped and rounded as ever, `onChanged` firing for each) from
  `VectorField::linkedValues(start, count, edited, value)`: scaled by
  `value/start[edited]`, so a zero stays 0, or, when the edited one began at 0, every
  other taking its value (and its start back once it is at 0 again). Working from the
  Begin's values, a drag neither compounds the fields' rounding nor sticks at 0 after
  passing it. A key step's or a paste's Begin comes after its change, so the edited
  component's start is the value its field changed from (`DragNumber::discreteStart()`,
  kept by the step and the paste's parse), whatever the app set from `onChanged`
  meanwhile; one that changed no value (a mixed component unmixed at its limit) links
  nothing. A start, or a value, its field shows as 0 (`formatNumber`, e.g. `-0.000`) is
  taken as 0: steps and drags do not round, so a component brought to "0" holds a float
  residue (1 less ten steps of 0.1 is 1.39e-16), which as a divisor would send the
  others to 1e15. A cancelled edit puts the others
  back; the app's `setValue`/`setValues` link nothing, and mixed components are left as
  they are. It all happens inside the edited component's lifecycle, so the row reports
  one edit. `setShowLinkToggle(true)` adds an `internal::VectorFieldLinkToggle` (a
  toggle Button, no Tab stop, no keys) `LinkWidth` (16) units wide and a `Gap` before
  the components; its click is the user's link change, `onLinkedChanged` (`integer` 1 or
  0). Its textured renderer draws three slots, the `DragNumber` surfaces (`ToolButtonOn`
  while linked) and two chain links at z+1 and z+2, rings in the button's text colour
  overlapping while linked and apart while not (`depthLayers()` 3), so it adds no theme
  entry. **Reset.** `setDefault(values)` gives the row a context menu (its own, made on
  the first right press, `providesContextMenu()` only while a default is set, and so
  nearer than a PropertyRow's Copy/Paste): "Reset <axis>" for the component under the
  press (`componentAt`) and "Reset all", each `resetComponent(i)`/`resetAll()`, a
  discrete edit (the field, or the row for Reset all, its part) that clears a mixed
  component and links nothing; an item is disabled while what it resets is at its
  default (`isAtDefault`, the default rounded as the field would store it,
  `DragNumber::constrainedNumber`) and both while read-only; `clearDefault()` deletes
  the menu. VectorFieldDemo has a float2, a tagged float3, a tagged integer vector of
  four, a disabled one and a linked float3 with its toggle and defaults of 1;
  ShowcaseInputDemo has a tagged float3 (`tests/unit/vectorFieldLink.cpp`).
- **The transform editor: three VectorFields and the app's spaces.**
  `controls::TransformEditor` (`include/gweni/controls/transformEditor.h`, Unity's
  Transform inspector) is a Position, a Rotation and a Scale row, each a `Label`
  `LabelWidth` (60) wide and, `LabelGap` (4) after it, a VectorField with axis tags (its
  size flags Elastic in X, `RowHeight` (20) high), `RowGap` (4) between rows, under a
  `SegmentedButtons` of the app's coordinate spaces once it names them (`setSpaces`, a
  segment per name, the existing segments renamed and the rest added or removed, the
  selection kept by index; none deletes the row), all owner-placed by its `layout()`; it
  draws nothing. Rotation is three Euler angles in degrees or a quaternion (x, y, z, w),
  `setRotationMode`; the editor converts nothing: it keeps the last Euler angles and the
  last quaternion it was given apart (`setEuler`/`getEuler`, `setQuaternion`/
  `getQuaternion`, 0, 0, 0 and 0, 0, 0, 1 at first, the user's edits kept in the mode's
  own), a switch giving the Rotation row the mode's component count and values, so an
  app that converts sets the new mode's value with it (TransformEditorDemo's check box
  does). Its preferred width counts the Rotation row at four components in either mode,
  so a switch keeps the editor's size and lays out inside it alone, in one pass. The
  Scale row is linked, its toggle shown. The setters fire nothing (they set the rows with
  no events); a row's edit is the editor's `onEdit` with that row's VectorField as the
  part (`rowOf()` names the row of any control in it), `onChanged` carries the row in
  `integer` for each of the user's component changes, and `onSpaceChanged` (the
  segments' discrete Commit, so `setSpace` fires nothing) the chosen space's index. Its
  value as text is the rows' joined by `"; "`, set back only with each row's count of
  numbers (a paste fires `onChanged`). The read-only and inherited states reach the rows
  (read-only the spaces too), mixed every row, the editor mixed when every row is. It is
  the PropertyGrid's `transform` type, the row as tall as the editor
  (`tests/unit/transformEditor.cpp`). TransformEditorDemo (the shell's "Transform
  editor") has one with World, Local and Parent spaces and defaults on every row, a
  "Quaternion rotation" check box converting between the modes, a label naming the last
  edit and a PropertyGrid with a `transform` row. `--scenario transform-editor` holds a
  linked drag to the dragged field's slot and the fields' glyphs, each reset to the row
  and its menu as one discrete edit, a mode switch (the demo's editor's and the grid
  row's) to one pass inside the editor with the ids back on the way back, and the grid
  row's drag to the row as one edit of it.
- **The knob: a value on an arc, two `drawArc` slots.**
  `controls::Knob` (`include/gweni/controls/knob.h`, imgui-knobs, an audio plug-in's knob)
  is a dial of `setDiameter` units (48 by default) with an optional caption above it
  (`setCaption`) and the value's text under it (`setShowValue`, on by default), both
  `internal::Text`s it places itself; the control is as wide as the widest of the dial,
  the caption and the value text at the range's two ends, so a drag never changes its
  size. Making or deleting either moves the dial inside bounds that may stay (a fixed
  size, a layout cell), so it marks the knob's `StateChange_Background` as well as laying
  it out. Its API is DragNumber's: a double `setNumber`/`getNumber` clamped to `setRange`
  ([0, 1] by default) and rounded by `setInteger(true)`, `setSpeed` (the key step, a
  hundredth of the range by default), `setFormat` through `Slider::validValueFormat`
  ("%.2f", "%.0f" for an integer knob), the text set only for a new string, and
  `onValueChanged` once per real change. **The arc** runs from `setAngles(start, end)`,
  degrees counter-clockwise from the right, 225 to -45 by default (270 degrees clockwise,
  the gap at the bottom); `angleForValue` and `valueForAngle` map between them, an angle
  in the gap giving the nearer end. **Drags** sum the motion from the press and hold the
  sum at the range's ends, so a slow drag still moves, the value comes back when the
  mouse does and turning back at an end moves it at once: `DragMode::Vertical` (the
  default) by the vertical motion, up raising it, the whole range over `DragRange` (200)
  units at the default speed; `Angular` by the angle the mouse turns about the centre
  between two moves (each wrapped to under half a turn, the mouse within
  `MinCentreDistance` of the centre ignored), so the value follows the mouse round the
  arc and never jumps across the gap. Alt makes a drag or a key a tenth (`FineFactor`)
  and Shift ten times as far (`CoarseFactor`), the modifiers every editor takes (Shift
  was fine before the edit lifecycle, #991); a press without motion changes nothing. **Keys**, focused: Up/Right and
  Down/Left a step, PageUp/PageDown ten (`PageFactor`), Home/End the ends, an integer
  knob a whole number at least. **Typed entry** is DragNumber's: a double-click, a
  Ctrl+click or Return shows the same `internal::DragNumberTextBox` (made once, then
  shown and hidden), `EditHeight` high across the dial, the value selected; the box calls
  its owner through `internal::TypedEntryOwner` (`commitEdit`, `cancelEdit`, in
  `dragNumber.h`), which both controls implement, so Return or a lost focus commits,
  Escape cancels and text that is no number leaves the value. A move within
  `MinCentreDistance` forgets the angle, so the move out of it, on whichever side, takes
  the angle afresh rather than summing half a turn to an end. **The look:** the textured
  `Knob` renderer keeps one list of slots: the body disc (one `drawRoundedRect`, radius
  half its side, its left edge `lround(centre - radius)` and its side twice that edge's
  distance from the centre, so a body stays centred on the dial whichever way its edges
  round (at 72 units both would round up); `KnobBody`, `-Hover`, `-Pressed`,
  `-Focus`, `-Disabled`) at z, the track arc (`KnobTrack`) at z+1, the value arc
  (`KnobValue`, `KnobValueDisabled`) over it at z+2, the indicator across the body
  (`KnobIndicator`) at z+1 and the ticks (`setTickCount`, `KnobTick`) in an outer ring at
  z+1, their round caps inside the dial (`tickOuter` half the dial less half a tick's
  thickness), the tick slots at the list's tail (`depthLayers()` 3; the text colours
  `KnobValueText` and `KnobCaptionText`). Both arcs are one `renderer::Base::drawArc`
  each (style 5, kind 9; → "Arcs (style 5, kind 9)"), in `Knob::Geometry::arcRect`, the
  dial's square less the tick ring (a tick's length rounded to whole units, plus a
  unit's gap), whose inscribed circle is the arcs' outer edge, `max(2, side/12)` thick:
  the track the whole sweep, the value arc from its origin (the start, or the range's 0
  for `setBipolar(true)`) to the value, drawn clockwise from whichever end comes first
  (the knob's degrees run anticlockwise from the right, drawArc's turns clockwise from
  the top: `(90 - degrees)/360`), and hidden while the value is at its origin (a zero
  sweep would draw its two caps as a dot). The arc's coverage is the exact distance to
  the ring and its round caps, so the stroke has no joint to leave a hole in and ends
  round at every value. (It was first a polyline of 32 `drawLine` segments with
  neighbours, from before `drawArc`; the joint between the last whole segment and the
  partial one let the track show through, and a value on a 1/32 grid point ended flat.)
  Each arc slot keeps its last rect, angles as their slot bits (`arcStartBits`,
  `arcSweepBits`), thickness, colour and z, and each line slot its endpoints, thickness,
  colour and z, as PlotLines' segments are: a value change writes the value arc and the
  indicator (one or neither when the step keeps its bits or pixels) and the new
  string's glyphs; a hover, press or focus the body's slot alone; a settled frame
  nothing. KnobDemo (the shell's "Knob", the README gallery) has a vertical knob with
  value text, an angular one with ticks, a bipolar one (-1..1), an integer one (0..10)
  and a disabled one; `controltest_knob` and `controltest_knob_scale200` (`--scenario
  knob`) hold its drags, hover, typed entry and ids, and that every pixel along the
  value arc's stroke and in its round end is the value colour at values on, just past
  and between 1/32 grid points, on the 80- and 48-unit dials.
- **Attached children: a badge on its anchor's corner.** `Base::attachTo(anchor, corner,
  offset)` makes a control a child of the anchor's own list (never an inner panel's or a
  LayoutItem's), `Placement::Owner`, centred on that corner of the anchor's bounds and
  moved by the offset; `controls::Badge` (`include/gweni/controls/badge.h`) is one, and
  any control can be. Nothing in the anchor's type knows about it:
  - *Placement.* `Base::doArrange()`, the non-virtual wrapper every arrange goes through,
    places the anchor's attached children along the axis at their preferred size
    (`dockNoneSize`, so a request still counts) before calling the anchor's `arrange()`,
    and arranges any its `arrange()` did not enter (a LayoutItem's, an override that
    places its children itself) after it; `doCalculateSize()` measures one the anchor's
    own `calculateSize()` did not. Owner-placed, it is not in the anchor's preferred
    size, so 9 to 10 resizes no button, and its bounds are in the anchor's coordinates,
    so a pure move of the anchor enters neither it nor the anchor's other children.
  - *The clip.* An attached child renders in the region its anchor renders in, not in
    the anchor's bounds, whether or not the anchor clips and over any
    `getChildClipRect()` rect the anchor gives its other children: the overhang shows
    wherever the anchor could draw, and is cut wherever an ancestor cuts the anchor (a
    ScrollControl's viewport, or a plain container, which clips at its bounds, so a row
    of badged buttons keeps padding for the overhang). That region is the render
    drain's own state for the anchor: its tree walk has it at hand, and its ancestor
    stack keeps the region each level renders in (`RenderLevel::clip`, one more `Rect`
    a level), so no rect is cached or worked out per call, and none changes when the
    anchor resizes. `clipRectRegionChanged()` follows the same rule, and a Label does
    not mark an attached child when its own rects change. An anchor that
    `transformsChildren()` (a ZoomPanel) is the exception: its attached children
    render in its children's space.
  - *The depth.* z is the preorder, so a child of the anchor is numbered under the
    anchor's later siblings. The anchor's parent (its `m_actualParent`) reserves one z
    per attached child of its children in its overlay range, after its skin Control's
    `overlayLayers()`: `renumberZRecursive` counts them over the children it walks or
    passes (`countAttachedOverlay`) and hands them out in child order
    (`numberAttachedChildren`), marking a child whose z changed `StateChange_Geometry`.
    The parent's count is `attachedOverlayLayers()`, the child's z
    `getAttachedZIndex()`, which its skin Control draws at: in front of the anchor's
    later siblings, their glyphs included, and behind whatever comes later in the tree
    (a Popup, a Menu, the ToolTip box, the canvas's overlays). A draws-nothing row
    reserves them as well as any control: the count is `Base`'s, not a skin Control's.
    An anchor whose parent is the root (a canvas child) reserves its own, after its
    subtree, since its parent's range ends after the Popups and the ToolTip box.
    Attaching is an add, which marks the way to the parent for the renumber;
    detaching, or taking an anchor off its parent, marks the parent with
    `zOrderChanged()`; a new count renumbers nothing. Only what the attached control's
    own skin Control draws is lifted: its children keep their preorder z, so the
    textured `Badge` draws its number in a text run of its own at
    `getAttachedZIndex()` with its bubble, and has no `internal::Text` child.
  - *Input.* `getControlAt()` passes an attached child over: a point on its part
    inside the anchor finds the anchor (or the anchor's child there), and one on the
    overhang is outside the anchor's bounds, so the walk goes on to what is under it.
  - The corner, offset and z of an attached child, and a parent's reserved count, are
    kept in side tables, with three bools in `Base`'s padding saying which controls
    have one, so `Base` stays 752 bytes and a control that is no part of an attachment
    costs nothing. Deleting the anchor deletes its attached children with it.

  A `Badge` shows `setCount()`'s number, `"<cap>+"` past `setCap()` (99), a plain
  `DotSize` dot with `setDot()`, and hides itself (its own flag) at 0 unless
  `setShowZero()`. A digit is a circle of its line's height and a longer number a pill
  (`PaddingX` each side), drawn with the `Badge` surface, as round as its height allows,
  the number in `BadgeText`. A new count marks `StateChange_Text`; `refresh()` measures
  the new string and calls `invalidate()` only when the size it takes changes, so a
  count of the same width lays nothing out and a wider one the way down to the badge
  alone. On a VirtualList's or DataTable's pooled row a badge follows the row, not the
  item: the row binder sets its count. `tests/unit/attachedChild.cpp` pins the
  mechanism on plain controls, `tests/unit/badge.cpp` the Badge,
  `tests/badgeOverlap.cpp` its draw order over the next Button and its cut at a
  viewport on both backends, and ControlTest's `--scenario chip-badge` the counts,
  an anchor's move, a chip's hover and a removal on ChipBadgeDemo.
- **The chip: a toned label, clickable or removable.** `controls::Chip`
  (`include/gweni/controls/chip.h`) is a `Button` drawn as a pill: one primitive slot,
  its Label's Text and, with `setRemovable(true)`, a `ChipRemoveButton` (a
  `WindowCloseButton` subclass, drawn by that renderer's cross, as a closable tab's
  close button is) in a `RemoveButtonSize` square kept in its right padding and placed
  in its `arrange()`, so its width never follows the button. Its colour is a tone
  (`setTone`: Neutral, Accent, Success, Warning, Danger) or a palette entry
  (`setPaletteIndex(i)`, i mod `PaletteSize` (8), a negative i from the end), each a
  theme surface of its own (`ChipNeutral` .. `ChipDanger`, `ChipPalette0` ..
  `ChipPalette7`: the colour at about a fifth over the background as the fill, nearly
  half as the border) with its text colour (`ChipNeutralText` .. `ChipPalette7Text`
  in `textColorRegistry()`, the full colour; `Colors.Chip` in the skin), so the theme
  editor and a theme file set them by name. The hover and press looks are derived,
  not named: the textured `Chip` renderer moves the entry's fill 35 % (hover) or 60 %
  (press) toward its border, so a theme sets one surface per entry, and a disabled chip
  draws `ButtonDisabled`'s colours in its own radius (a pill, not a button's corners).
  A disabled chip hides its remove button (the square stays in the padding, so the
  width holds) and fires no `onRemove`, as a disabled closable tab shows no close
  button. A chip that is not clickable (the default) takes no press:
  its clicks, Space and accelerator do nothing and it draws no hover look, though it
  keeps the mouse for its tooltip; `setClickable(true)` gives it the looks and fires
  `onPressCaller`. The remove button fires `onRemove`; the chip never deletes itself,
  the app does (`delayedDelete()` from the handler, as ChipBadgeDemo does; a `delete`
  or a `setRemovable(false)` there would free the button inside its own click). A tone or
  palette change is a `redraw()` of the chip alone, and its text colour is set in
  `updateColors()`. A new text of the same size lays nothing out: the chip turns on
  `internal::Text::setSameSizeKeepsLayout(true)`, with which a Text measures a new
  unwrapped string in `setText()` (once its old one was measured, under the current
  measure key) and calls `invalidate()` only when the size changed, the glyphs alone
  redrawn otherwise. It is off for every other Text: a TextBox places its caret in the
  layout. A chip asks for no size of its own (a Button asks for 100x20, which a layout
  cell would take as its least), so in a row or a layout cell it is its text and
  padding wide. `tests/unit/chip.cpp` pins it; ChipBadgeDemo shows the tones, the
  palette, clickable and removable chips.
- **The switch.** `controls::Switch` (`include/gweni/controls/switch.h`) is an on/off
  toggle, a pill track with a round thumb (left while off, right while on), built on
  `Button`'s toggle: `setIsToggle(true)`, the state is `getToggleState()` (`setOn`,
  `isOn`, `toggle`), and a change fires Button's toggle callers, then `onToggled` and
  `onToggledOn` or `onToggledOff`, once per real change, from a click, a key or `setOn`
  alike; `setOn` with the value it has fires and marks nothing. If a handler turns
  it back from Button's callers or `onToggled`, the outer call fires none of the
  Switch's own notifications left, so it never announces a stale On or Off
  (Button's `onToggleOnCaller` or `onToggleOffCaller`, turned back from
  `onToggleCaller`, fires the state it ends in a second time, as for any toggle
  Button). Its label is the
  switch's own Text (`setText`), not a control beside it as a `CheckBoxWithLabel`'s
  is: the track sits in the switch's padding on the label's other side
  (`setLabelOnLeft`, `TrackWidth` and `Gap` units wide), so a hover or a click
  anywhere on it, label included, is the switch's, and a hover writes the track's
  slot alone, with no `setLabelHovered` relay between two controls. Its colour stays
  `Colors.Label.Default` (followed, so a theme edit reaches it) whatever the state,
  hover and press, `Colors.Button.Disabled` while disabled, so none of them writes a
  glyph. Its size is the track's (`TrackWidth` x `TrackHeight`, constants in the
  header) and the label's beside it, so a toggle lays nothing out. It takes the
  keyboard focus and Tab; Space and Return toggle it on their release, since a held
  key repeats its press. Disabled, it takes no press, no keys, no focus and no Tab,
  and gives up the focus it holds (`setDisabled`: a click would otherwise focus it,
  as it does any control taking keys). Its cursor is Normal while disabled and
  Finger while enabled.

  The textured `Switch` renderer has two slots: the track (style 4, its surface by
  state: `SwitchTrackOff`, `SwitchTrackOffHover`, `SwitchTrackOn`,
  `SwitchTrackOnHover`, `SwitchTrackDisabled`, `SwitchTrackOnDisabled`; focused, its
  border is `SwitchFocus`'s colour and width, as a focused TextBox shows
  `TextBoxFocus`'s border) and the thumb (style 4, `SwitchThumbOff`, `SwitchThumbOn`,
  `SwitchThumbDisabled`, at `getZIndex()+1`, `depthLayers()` 2), each as round as its
  height allows (the surfaces' radius is clamped to half of it). The thumb's look
  follows the state alone, so a hover rewrites the track's slot and the thumb's keeps
  its bytes.

  A toggle slides the thumb over `SlideSeconds` (0.15 s for the whole travel, a half
  cosine ease), on the canvas clock, by an animation registered with `anim::add` when
  the slide starts and cancelled by the step that arrives, as the indeterminate
  ProgressBar's is registered only while it moves. A toggle mid-slide starts again
  from where the thumb is, over the part of the travel it has left. Each step places
  the thumb (`getThumbPosition()`, 0..1; `getThumbRect()` rounds it to whole units)
  and marks `StateChange_Background` only when that rect changed, as the
  ProgressBar's `m_segmentMarked` does; the track's slot is redrawn with the same
  bytes, so a slide frame writes the thumb's slot alone. The thumb jumps to its end,
  with no animation, when the switch is not `visible()`, has not been rendered yet
  (`Switch::render` notes the first time: a switch set on as its demo is built would
  otherwise slide in its first frames; `StateChange_Created` is not a reliable sign of
  that there) or `GWENI_ANIMATE` is off; a step that finds the switch not `visible()`
  (a page hidden mid-slide) puts the thumb at its end and cancels itself, so the
  frame after the hide runs no animation. The step runs once for that (a slide lasts
  0.15 s, so it does not use the visibility hook, "The visibility hook").
  `tests/unit/switch.cpp` pins the control;
  `--scenario switch` (`controltest_switch`) its slots, pixels and animations on
  SwitchDemo.

- **The multi-state button.** `controls::MultiStateButton`
  (`include/gweni/controls/multiStateButton.h`) is a Button that cycles through
  several states where a toggle Button has two (an editor's visibility toggle:
  shown, hidden, locked; a snapping or pivot mode). `addState({text, icon, surface,
  tooltip})` adds one (`MultiState`; the first added is shown): its text, an image
  under the resources shown left of the text, the name of a theme surface (empty for
  the Button's look) and its tooltip. `setState(i)` is the app's and fires nothing, a
  newer control's convention; a click or Space (on its release, so a held key does not
  repeat it) goes to the next state and Shift+click or Shift+Space to the previous
  one, wrapping, each firing `onStateChanged` once and then one discrete `onEdit`
  ("The edit lifecycle"; none when a handler put the state back). Its `ValueEditor`'s
  value is the state's text, `setValueText()` of a state's text showing that state
  (and a paste firing `onStateChanged`, as the user's change); Ctrl+C and Ctrl+V while
  focused. Read-only, it takes the focus and Ctrl+C but no cycle or change events.
  It takes the focus and Tab; disabled it takes no press, key, focus or Tab.

  Its width is its widest state's, so a cycle lays nothing out. The Text holds every
  state's text as its size strings (`Text::setSizeStrings`: a Text's preferred width
  is the widest of the strings it may show and its own, measured under its measure
  key), and with `setSameSizeKeepsLayout` a new text that keeps that width calls no
  `invalidate()`; the glyphs start at the Text's left edge, so the text sits at the
  left of that width. While any state has an icon, an `ImagePanel` of `IconSize`
  (16) units is made once and kept, its room in the text padding, a state without
  one clearing its image (`ImagePanel::clearImage`, a hidden slot, no layout). Its
  text colour is `Colors.Button.Normal` whatever the hover and press, so neither
  writes a glyph. A cycle writes the button's slot, its image's and its new glyphs.

  The textured `MultiStateButton` renderer is one slot: while the state names no
  surface, or one `tokyonight::surfaceRegistry()` does not have, the Button's look by
  state (`buttonSurface()`); otherwise that surface, looked up as it draws (so a theme
  edit shows once the button is marked), with its looks derived as a Chip's: a hover
  and a press move its fill toward its border (0.35 and 0.6), focused its border is
  `ButtonFocus`'s (through a hover too), disabled `ButtonDisabled`'s colours in its
  own radius. The theme ships `MultiStateAccent`, `MultiStateWarning` and
  `MultiStateDanger`, any other registered surface (`skin::textured::addSurface` for
  an app's own) serving as well. `tests/unit/multiStateButton.cpp` and
  `multiStateLook.cpp` pin the control and its look, `editLifecycle.cpp` its edits;
  `--scenario multi-state-button` (`controltest_multi_state_button`) its slots,
  pixels, tooltip box and events on MultiStateButtonDemo, whose icons
  (`resources/MultiState{Shown,Hidden,Locked}.png`) `tools/gen_multi_state_icons.py`
  writes.

- **The collapsible panel and the accordion.** `controls::CollapsiblePanel`
  (`include/gweni/controls/collapsiblePanel.h`) is a headed section of any content
  that folds away behind its header (Qt's QToolBox page, imgui's CollapsingHeader).
  The header, `internal::CollapsiblePanelHeader`, is a `Button` docked Top whose own
  text is hidden: its left padding (`ChevronColumn`) holds the chevron its renderer
  draws, a title column docked Center (an `internal::CollapsiblePanelHeaderPart`,
  which takes no mouse, so a click on it is the header's) holds the title Label and,
  once `setDescription()` is given one, a second Label under it, and an action row
  docked Right (made by the first `addHeaderAction()`) holds the action Buttons,
  docked Left in it `Gap` apart. An action is a control of its own, found by the hit
  test before the header, so its click is its own (`onPressCaller`) and toggles
  nothing; a disabled panel disables its header and its actions. Each action
  is a `Button` subclass whose `isDisabled()` combines its own flag with the
  header's, as a `SegmentedButton` does with its row's. The header only redraws
  the actions when its disabled state changes, so an app's own action states
  survive the panel being re-enabled, including edits or new actions while
  disabled. The content,
  `internal::CollapsiblePanelContent`, is a `LazyPage` and the panel's inner panel
  (`panel->newChild<T>()` makes a T in it); `setBuilder(builder, LazyPage::Options)`
  hands the builder and its release options to it, so a collapsed panel builds on
  its first expand and, with `Release::WhenHidden`, releases once it has been
  collapsed or hidden for the delay ("Lazy pages").

  `setExpanded()` (expanded by default) hides or shows the content and fires
  nothing; the header's click, and Space or Return on their release while it has
  the keyboard focus (it is a Tab stop), are `toggleByUser()`, which fires
  `onExpandedChanged` once. Panels nest, an inner panel keeping its own state (a
  hide never writes the descendants' flags, "Hidden and visible").
  `setStateKey(key)` keeps the state in the platform's storage
  (`platform::storageGet`/`storageSet`, `"expanded"` or `"collapsed"`): it takes a
  stored state at once, firing nothing, or with none stored writes the current one,
  and every change after it is written, the app's or the user's.

  The panel places the content itself (`Placement::Owner`) under the header at its
  full preferred height, and counts in its own preferred height the header's and,
  while the content shows, the content's times the reveal, rounded to a unit. A
  collapse hides the content, so the pass enters the panel and its ancestors, not
  the header or the content, and the siblings below only move (a pure move, which
  lays out none of their subtrees); an expand lays the content out. With
  `setAnimated(true)` a change reveals or folds the content over `RevealSeconds`
  (0.2 s for the whole way, a half-cosine ease) on the canvas clock, by an
  animation registered only while it moves, as the Switch's slide is: the content
  shows for the whole move (hidden at the end of a fold) and the panel, which
  clips its children, cuts it; a step invalidates the panel alone, and only when its
  height in whole units changes, so a frame enters the panel's way down, the
  header's and the content's Y arrange (the panel's new height invalidates its
  children) and the siblings it moves, and nothing under any of them. A change
  mid-move turns round from where the reveal is; a panel not `visible()`, not laid
  out yet (`m_laidOut`, set in its Y arrange) or no longer animated jumps to its
  end, and a step that finds it not `visible()` ends the move and cancels itself.
  A toggle and each step that changes the height call
  `Canvas::hoverMayHaveMoved()`, so the hover follows the control under a resting
  mouse once the layout has moved the content and siblings.

  The textured `CollapsiblePanelHeader` renderer has two slots: the band (style 4,
  `CollapsiblePanelHeader`, `-Hover`, `-Down` or `-Disabled`, the border
  `CollapsiblePanelHeaderFocus`'s while focused) and the chevron (icon kind 1 at
  `getZIndex()+1`, `depthLayers()` 2, right while collapsed and down while expanded,
  in `getChevronRect()`, centred on the title's line, in `CollapsiblePanelChevron`
  or `CollapsiblePanelChevronDisabled`). The title and description Labels take
  `CollapsiblePanelTitle` and `CollapsiblePanelDescription`
  (`CollapsiblePanelTitleDisabled` while disabled) in the header's `updateColors()`,
  whatever the hover or press, so a hover writes the band's slot and no glyph.

  `controls::Accordion` (`include/gweni/controls/accordion.h`) is a column of
  panels (`addPanel(title)`, docked Top, `Gap` apart; it draws nothing). With
  `setSingleExpand(true)` at most one is expanded: `CollapsiblePanel::setExpanded`
  tells an Accordion parent as a panel expands (`panelExpanding(panel, byUser)`),
  which collapses the other expanded ones, firing each one's `onExpandedChanged`
  once (before the opened panel's own) when the user opened it and nothing when the
  app did. Turned on, it keeps the first expanded panel; a panel added while
  another is expanded starts collapsed; `setAnimated()` reaches every panel.
  `tests/unit/collapsiblePanel.cpp` pins both; `--scenario collapsible-panel`
  (`controltest_collapsible_panel`, `_vulkan`, `controltest_verify_layout_collapsible_panel`)
  holds each toggle, the action, the Accordion, the animated moves and the stored
  state read back on a second canvas on CollapsiblePanelDemo, whose persisted panel
  keeps its state only where the app has a storage file
  (`CollapsiblePanelDemo::setPersistence`, which OpenGLCore's window turns on), so a
  capture reads nothing an earlier run stored.

- **The spinner.** `controls::Spinner` (`include/gweni/controls/spinner.h`) is a busy
  indicator (Material's CircularProgressIndicator, WinUI's ProgressRing, GTK's
  Spinner): an arc turning round a ring while something runs, drawn by the textured
  `Spinner` renderer as one `drawArc` slot at `getZIndex()+1` in `SpinnerArc`'s top
  colour, with an optional track ring behind it (`setShowTrack`: a whole ring at
  `getZIndex()` in `SpinnerTrack`'s while it spins, a slot hidden otherwise: a
  stopped one's still ring on the same circle would show the track's edge round it;
  `depthLayers()` 2).
  **Its motion is Material's**, not a fixed sweep: the base turns at `setSpeed()` turns
  a second (1), and over each cycle of `CycleTurns` (1.5) base turns the head runs
  `MaxSweep - MinSweep` (0.64) turns ahead, eased, then the tail catches it up, so the
  sweep grows from 0.08 to 0.72 and back, each cycle starting where the last one's tail
  ended. `Spinner::arcAt(seconds, speed)` gives the arc as a function of the canvas
  clock alone (`platform::getTimeInSeconds()`), not of when the spinner started: two
  spinners at one speed are drawn alike, one shown again is where the clock says, and
  a capture's stepped clock gives the same frames in every run
  (`controltest_determinism`). **Its animation** is registered only while it spins at a
  speed other than 0 and is `visible()`: `start()`, `stop()`, `setSpeed()` and
  `onVisibleChanged()` ("The visibility hook") register or cancel it, so a stopped or
  hidden spinner, or one on a hidden page, runs nothing. A step works the arc out and
  keeps it as its slot keeps it (`renderer::arcStartBits`, `arcSweepBits`), marking
  `StateChange_Background` only when those bits change, so a step that would draw the
  same arc (a frozen clock, a speed too slow to move a bit) marks and writes nothing,
  and a spinning frame writes the arc's slot alone. **Stopped**, it hides itself
  (`setHideWhenStopped(true)`, the default), and `start()` shows it again only if
  `stop()` hid it, not if the app did (`setHidden` clears that); with
  `setHideWhenStopped(false)` it shows a whole still ring in `SpinnerStopped`'s colour,
  dimmed. **Its size** is its diameter, the preferred size both ways: `Small` (the
  default) is the skin font's line height (`measureLineHeight`), so it fits in a
  Button's row beside its text; `Medium` and `Large` are 32 and 48 units, for a card;
  `setDiameter()` sets one of its own. The stroke is a tenth of the shorter side of
  its bounds, at least 1.5 units (`drawArc` snaps it). It takes no keyboard input, no
  focus and no Tab, and no mouse input unless it has a tooltip (`setToolTipText`,
  `setToolTip`), which needs its hover; with one, the hover and a press over it are
  its own, doing nothing, as on any control taking the mouse, so a spinner inside a
  Button leaves the button a dead spot there (no hover look, a press that presses
  nothing). A spinner in a host that takes the mouse has no tooltip of its own: the
  host's goes on the host, as SpinnerDemo's "Saving…" button has it. The three surfaces read only their top
  colour, as a stroke has no fill or border. `tests/unit/spinner.cpp` pins the
  control and its renderer's draws; `--scenario spinner` (`controltest_spinner`, its
  `_vulkan` twin and `controltest_verify_layout_spinner`) its slots, pixels and
  animations on SpinnerDemo.

- **The navigation rail.** `controls::NavigationRail`
  (`include/gweni/controls/navigationRail.h`) is a side rail of pages (Material's
  NavigationRail, WinUI's NavigationView) put together from what exists: docked Left,
  filling its parent's height, it holds a header slot docked Top (`setHeader`, which
  takes the control over and hides the one it replaces, `delayedDelete()`ing it as a
  TabControl does a closed tab, so a header may replace itself from its own press
  handler; `getHeader()` skips the one waiting to go), a footer docked Bottom
  (`getFooter()`, any controls) and the items between them (`internal::NavigationRailItems`,
  the rail's inner panel, so `newChild()` on the rail makes a main item). Both item
  containers enrol a `NavigationItem` in the rail's one `SelectableGroup` as it is
  added (`onChildAdded`) and take it out as it leaves, so a footer item made with
  `getFooter()->newChild<NavigationItem>()` is in the same group as `addItem`'s.
  - *Items.* `NavigationItem` is a `Selectable` that is not toggleable (a click on the
    selected row keeps it selected), with an `ImagePanel` icon (`setImage`, loaded by
    name as `Button::setImage` does; an empty name hides it, but keeps it, since it is
    the badge's anchor) and a `Label` child of its own, both owner-placed in its
    `arrange()`: the Selectable's own Text stays empty and hidden, so the label is a
    control the rail can hide without hiding the row. `setSelected(item)` (only an
    item of this rail; null clears it) and `getSelected()` go through the group, and
    `onSelectionChange` fires once per real change, `control` the new item. Moving the
    selected item between the main items and the footer (`setParent`) takes it out of
    the group and enrols it again, so that fires twice, null and then the item, which
    is selected again after.
  - *Collapse.* The app decides (`setCollapsed`, `isCollapsed`, `onCollapsedChanged`);
    the rail watches no width. Collapsed, each label is hidden (`setHidden`, never
    deleted) and its text is the item's tooltip (`setToolTipText`, kept in step by
    `setText`), and the rail's preferred width is `IconSize` plus the row padding;
    expanded, the tooltips are cleared, the labels shown, and the width is the widest
    shown item's preferred width, or `setExpandedWidth`'s. A collapse or expand is
    one `invalidate()` of the rail with the labels' visibility, so it lays out in one
    pass entering the rail's subtree and its parent's path, and marks only the labels'
    visibility and the items' new bounds. NavigationRailDemo collapses its rail below
    560 units from its own X arrange, before it docks the rail (inside a
    `PlacementScope`, the rail measured again there), so a resize across the width is
    one pass too.
  - *Badges.* `NavigationItem::setBadgeCount(n)` and `setBadgeDot(bool)` make a
    `Badge` (#609) on first use and `attach()` it to the icon's top-right corner, so it
    shows collapsed and expanded alike and a count change is the Badge's own: its slots
    alone, and a layout of the way down to it only when its size changes.
  - *Keyboard.* The rail is one Tab stop (the items take no keyboard input). Its focus
    enters at the selected item (the first enabled one if that is disabled or hidden),
    kept as a logical focus by control id (`getFocused()`, `isNavigationFocused()`);
    Up and Down move it through the main and the footer items, wrapping, Home and End
    to the ends, skipping disabled and hidden items; Return and Space select the focused
    item, Material's behaviour (WinUI selects on focus): moving the focus selects no
    page, so an app does not build pages the user only passes over.
  - *The look.* The textured `NavigationRail` renderer paints the `NavigationRail`
    surface in one slot, and `NavigationItem`'s renderer one slot per row: hidden when
    the row is idle (`Selectable`'s rule), else `NavItemHover`, `NavItemDown`,
    `NavItemFocus`/`NavItemFocusHover`, `NavItemSelected` and its `Hover`, `Focus`,
    `FocusHover` and `Disabled` variants. The selection's indicator is a bar on the
    leading edge drawn in the same slot: a selected surface's 3-unit border, with the
    edge mask keeping it off the top, right and bottom and squaring the left corners.
    The label's colour is `NavItemText`, `NavItemSelectedText` or `NavItemDisabledText`
    (`Colors.NavigationItem`), so a hover writes the row's slot alone and a selection
    the two rows' slots and their labels' glyphs, laying nothing out.
  `tests/unit/navigationRail.cpp` pins it headless, and ControlTest's
  `--scenario navigation-rail` the costs and pixels of a hover, a click, Down and
  Return, a badge count, a collapse, its tooltip and the expand on NavigationRailDemo.
- **Segmented buttons.** `controls::SegmentedButtons`
  (`include/gweni/controls/segmentedButtons.h`) is one row of joined toggle segments
  (Material's segmented button, WinUI's RadioButtons, a QButtonGroup of tool buttons).
  `addSegment(text[, image, imageOnly], name)` returns a `SegmentedButton`, a
  `Selectable` (so a Button) with text, `Button::setImage`'s image or both;
  `setImageOnly(true)` leaves the text out of the segment and makes it the tooltip.
  - *The selection.* Exclusive (the default) or Multi (`setMode`). The exclusive
    selection is a `SelectableGroup`, reused, not copied (RadioButtonController's
    radios keep their own checked state and the controller unchecks its children
    itself, so there was nothing to share): every segment is a member while the row
    is Exclusive, none while it is Multi, and `setAllowNone(true)` gives the members
    their toggling back, so a click on the selected one clears it. An exclusive row
    that does not allow none always has one selected once a segment exists: the first
    added, and after a removal the next enabled one, else the one before; the segment
    itself refuses that selection's deselect (`SegmentedButton::setSelected`, so
    `getSegment(i)->setSelected(false)` cannot clear it either), while the group moving
    the selection on deselects the old one after it holds the new one.
    `removeSegment` takes the segment out of the row at once (hidden, out of the
    group) and `delayedDelete()`s it, since it may be called from that segment's own
    click: an `onSelectionChange` handler runs inside `Button::onPress`, which goes on
    with the segment once it returns. A removed segment keeps the row's handlers until
    it is deleted (an `event::Caller` must not lose a handler while it calls it), and
    the row ignores them once the segment's row is no longer it. A segment the app
    deletes itself leaves the row from its own destructor, while its selection can
    still be read (Base's destructor, which tells the row, runs after the
    `Selectable` part is gone), and one moved to another parent leaves it in
    `onChildRemoved`, with its group, its owner placement and the check's room, its
    handlers kept and ignored as a removed segment's are (an `onSelectionChange`
    handler may move the clicked segment while its `onSelect` calls them). A hidden
    segment is not supported (it keeps its room and its place in the joints and the
    ends): remove it instead.
    `onSelectionChange` fires once per real change with the changed segment: the one
    the selection reached (the one it left fires nothing: its deselect comes while the
    group's selection is already the new one), the cleared one, or the toggled one.
  - *The row.* Owner-placed in its `arrange()`, before `Base::arrange` enters the
    segments (from `MinChangedWalk` (16) children on, that walks only the changed ones
    and calls neither `arrangeHorizontal` nor `arrangeVertical`, `Flow`'s case): each segment
    its content width (or with `setEqualWidths(true)` the widest one's), all the
    tallest one's height (a row its dock or a layout makes taller keeps them at it, at
    its top padding), and each one after the first starting `Joint` (1) unit left
    of the previous one's right edge (`segmentPositions`). In a column
    (`setOrientation(SegmentedButtons::Orientation::Vertical)`) each is its preferred
    height and the widest one's width (`setEqualWidths` changes nothing there), at the
    left padding, each one after the first starting `Joint` above the previous one's
    bottom edge. A segment places its own
    Owner Text and image too, as one group centred in it: the check's room
    (`CheckSize` and `CheckGap`, in every segment while the row `setShowCheck`s, so a
    selection never changes a width), the image, the text, `SidePadding` in from its
    sides. So a hover, a selection and a toggle lay nothing out. A new text that moves
    the check inside bounds that stay (a narrower segment in a row of equal widths)
    marks the segment, so the check is drawn again where `getCheckRect()` says.
  - *The look.* The textured `SegmentedButton` renderer draws one rounded rect per
    segment, rounded only at the row's ends through the edge mask: the first is square
    on its right, the last on its left, the inner ones on both. A joint is its left
    segment's border column alone: a segment after the first is drawn from `Joint`
    units into its bounds with `NoBorderLeft`, so its fill starts where its left
    neighbour's bounds end. Both snap that one logical x, so the joint is
    `max(1, snap(border))` device px at any scale, as wide as the outer border, and a
    segment's state never repaints a neighbour; for the same reason the border colour
    is `Line` in every state (`Segment`, `SegmentHover`, `SegmentDown`, `SegmentOn`,
    `SegmentOnHover`, `SegmentDisabled`, `SegmentOnDisabled`), the state shown by the
    fill. A selected segment of a row that shows checks draws the check icon (kind 0)
    at `getZIndex()+1` in `getCheckRect()` (`depthLayers()` 2). The segment holding
    the keyboard focus is drawn as it is otherwise, with `SegmentFocus`'s border, and
    after the first a third slot paints its left joint in that colour: a rect of no
    width at its fill's left edge, `NoBorderLeft` with the border's width as its
    `reach`, which the renderer widens over exactly the device pixels the neighbour's
    border has. Its own left border could not: a 1-unit joint is 1 or 2 px at 1.5 by
    where it lands and the border always 2, so drawn over its bounds it left a column
    of the neighbour's border beside it on every other joint (3 px in all). The slot is
    hidden while the segment is not focused (`requiredPrimitives()` 3), and the
    scenario's `focus_joints` scans each joint with each segment focused. A column is
    the same turned: the first segment square at its bottom, the last at its top, a
    segment after the first drawn from `Joint` into its bounds with `NoBorderTop`, so a
    joint is the segment above's border row, and the focus joint a rect of no height
    at the fill's top edge with `NoBorderTop` and the same reach (`vertical_joints`,
    `vertical_focus_joints`). It is not an
    inset ring: style 4's alpha is the fill's times the shape's, so a rect with a
    transparent fill shows no border either. The text is `Colors.SegmentedButton`'s
    (`SegmentNormal`, `SegmentHover` (the normal one, so a hover writes no glyph),
    `SegmentSelected`, `SegmentDisabled`; `SegmentCheck` the check's).
  - *The keyboard.* The row is one Tab stop (`SegmentedButton::isTabable()` asks
    `getTabStop()`: the focused segment, else the exclusive selection, else the first
    enabled one), so Tab enters at the selection and Shift+Tab leaves from wherever
    the focus moved. Left/Up and Right/Down step to the previous and next enabled
    segment (in a row and in a column alike), Home/End to the ends, without wrapping; an Exclusive row's selection
    moves with the focus, a Multi row's focus moves alone and Space/Return
    (Selectable's) toggle the focused segment. An Exclusive row's segment does not take
    Return, which has nothing to toggle there, so Enter goes on up to a dialog's
    default button. The keys reach the row because a
    segment does not take them and `Base::onKeyPress` passes an unhandled key up. A
    disabled row disables every segment (`SegmentedButton::isDisabled()` asks the row
    too, so each gets its own state back) and takes no key and no Tab.
  - *The cost.* A hover writes the hovered segment's slot; an exclusive change the two
    segments' slots and their Texts' glyphs (the colour); a multi toggle one
    segment's fill and check; none lays out. `--scenario segmented` holds it on the
    GPU pixels and the frame's counts, at scale 1 and 1.5, and measures every inner
    joint as one run of the border colour as wide as the outer border.
    `tests/unit/segmentedButtons.cpp` pins the selection, the events, the widths and
    joints, the removal and the keyboard, `tests/unit/segmentedLook.cpp` the
    renderer; SegmentedButtonsDemo shows each kind of row.
- **The calendar.** `controls::Calendar` (`include/gweni/controls/calendar.h`) is a
  month calendar (QCalendarWidget, WinUI CalendarView, Material's date picker) over
  `gweni::Date` (`include/gweni/date.h`): a plain proleptic-Gregorian year, month and
  day, with no clock and no time zone, whose arithmetic goes through the day number
  (days since 1970-01-01, Howard Hinnant's days_from_civil and civil_from_days),
  `addMonths`/`addYears` clamping the day (January 31 plus a month is February 28 or
  29), and ISO text both ways (`tests/unit/date.cpp`). Nothing in it reads the
  system's date: "today" is `setToday`'s, since which day it is depends on a time zone.
  - *The fixed grid.* The header's previous and next buttons (`internal::ScrollBarButton`,
    the scroll bars' chevrons) around the title (`internal::CalendarTitle`, a flat
    Button), a weekday row of 7 Labels and 42 `internal::CalendarCell`s, 7 by 6, all
    made in the constructor and owner-placed in the calendar's `arrange()` at constant
    sizes (`CellWidth` x `CellHeight`, 218 x 196 units in all), so its size never
    depends on the month, the view or the selection. The grid's first cell is the first
    day of the week (`setFirstDayOfWeek`, Monday by default, ISO 8601's) on or before
    the month's first day, so the month starts in the first row and the days either
    side fill the rest, dimmed (`CalendarOtherMonthText`). A cell is a Button bound to
    a date, its number and a `CalendarCellLook` (in the month, today, selected, in the
    range and its ends, disabled, the cursor); `CalendarCell::bind` writes the text only
    when it changes and repaints only when the look or the column changes. Showing
    another month (`setDisplayedMonth`, the buttons, a key) binds all 42 again, making
    and deleting nothing, so it writes only the cells whose number or look changed and
    the title. A number of another width (9 to 10) resizes its Text, whose invalidation
    walks up to the canvas: the month change is one layout pass entering the way down to
    the calendar and its parts, nothing beside it. Dates outside `setDateLimits()` or
    refused by `setDateFilter()` are disabled (the cell's `setDisabled`, so no press);
    the header's buttons stop at the limits' months.
  - *The look.* One slot a cell (the textured `CalendarCell`), hidden while it is idle
    (no hover, press, selection, range, today or cursor), as a Selectable's: a
    transparent rect would still write depth. Otherwise the surface its look picks
    (`CalendarCellHover`, `CalendarCellDown`, `CalendarCellSelected` and its hover,
    `CalendarCellInRange` and its hover, `CalendarCellToday`, `CalendarCellFocus`,
    `CalendarCellDisabled` for a selected or ranged disabled date), inset a unit from
    the cell's edges. Today's ring and the cursor's are that slot's border over
    whatever fill it has, so every look is one slot and a hover writes the hovered cell
    and the one the mouse left. A range is one strip along each row: a cell inside it
    joined to its left or right neighbour is square on that side through the edge mask
    (`renderer::SquareTopLeft` ...) and reaches the cell's edge there, the ends (drawn as
    the selection) rounded on their outside and drawing no border on the side they join
    (`renderer::NoBorderLeft`/`NoBorderRight`, unless the cursor's ring is on them), so
    the strip is one piece, and a row's first and last column rounded where the strip
    wraps. The text colours are `Colors.Calendar` (`CalendarDayText`,
    `CalendarOtherMonthText`, `CalendarDisabledText`, `CalendarSelectedText`,
    `CalendarTodayText`, `CalendarWeekdayText`, `CalendarTitleText`; a range's ends are
    selected, so they take `CalendarSelectedText` on the selected fill); a hover keeps the
    colour, so it writes no glyph. The frame is the `Calendar` surface, the title's
    hover and press `CalendarTitleHover`/`CalendarTitleDown` (nothing at rest).
  - *Selection.* Single (the default) selects the clicked date; Range takes a start,
    then an end (the two swapped when the end is earlier; a click after a whole range
    starts a new one), and while only the start is set the hovered date, or the cursor
    when the keys moved it last, is the drawn end, so the range previews; None selects
    nothing. The input handler sets the new hover before it tells the old control of
    the leave, so a leave whose new hover is a cell that takes the preview keeps it and
    the enter moves it in one rebind: a move to the next cell marks those two cells
    alone, not every cell in range twice. A click on a day of the month either side selects it and shows its month.
    `onSelectionChanged` fires once per real change by the user (a range's start and
    its end each are one), never from `setSelectedDate`, `setRange` or any other set.
  - *The cursor.* The calendar takes the focus (its cells take none) and has a cursor
    date of its own, ringed while it has the focus. Left/Right move it a day, Up/Down a
    week, Home/End to the month's first and last enabled day, PageUp/PageDown a month,
    with Shift a year; a move into another month shows it, and a month shown by the
    header or `setDisplayedMonth` takes the cursor in. A move onto a disabled date goes
    on in its direction a day at a time to the first enabled one; an arrow that would
    leave the limits does nothing, while Home, End and a page past a limit stop at the
    nearest enabled date inside it (QCalendarWidget's page), so a page at the limit
    does nothing. Space and Return select at the cursor. A press on a cell gives the
    calendar the focus before the cell hears of the press (the input handler focuses
    the nearest keyboard-enabled ancestor on the press), so `onKeyboardFocus` moves the
    cursor to the pressed cell itself: otherwise the focus would ring the old cursor
    date for one frame and the click would mark that cell too. The ring goes in
    `onLostKeyboardFocus`, which `Base::focus()` calls while the focus is still the
    calendar's, so the calendar takes it off by hand there.
  - *The views (WinUI's zoom-out).* A press on the title shows the year's months
    (`View::Year`, the short month names), a second one twelve years (`View::Decade`:
    the decade and a year either side, dimmed, titled "2020 – 2029"); a press on a
    month or a year, or Space, zooms back in. They reuse the first 12 cells, 4 to a row
    over the weekday row's and the grid's room, the weekday row and the other 30 cells
    hidden, so the calendar keeps its size; there the arrows move a month or a year
    (Up/Down four), PageUp/PageDown a year or a decade, and a month or a year with no
    date inside the limits is disabled (the filter is not asked). A view change moves
    the cells under a resting mouse, so it calls `Canvas::hoverMayHaveMoved()` and the
    hover goes to the cell under the mouse once the layout has placed them. It also puts
    another date under the mouse, so a cell takes a double-click only while it shows the
    date and view its first press hit (`CalendarCell::onMouseDoubleClickLeft`): a quick
    second press on Apr, on a year or on a day of the next month does nothing, instead of
    choosing the date the first click put there; a release chooses only the date and
    view its press hit too (`Calendar::onCellPress`), so a held cell a PageDown or a
    zoom by Space rebinds selects nothing. The month and year kept
    (`getDisplayedMonth/Year`) are the cursor's in every view (`cursorMoved`), and a
    zoomed-out view fits the cursor from them, so `setView()` shows them whatever set
    them last, a zoomed-out view's keys or `setDisplayedMonth`, in either order; a
    press moves the cursor to its cell, and one let go elsewhere fits a cursor it
    moved out of the month (year) shown back into it (`fitCursorBack`). Zooming
    out and back in gives the month's frame back,
    byte for byte.
  `tests/unit/calendar.cpp` pins the grid for every first weekday, the month change,
  the limits and the filter, every key, both selections and the views headless;
  `--scenario calendar` holds the costs and pixels on CalendarDemo, whose four
  calendars show single, range, limited weekday-only and Sunday-first selection.
- **The date and time fields.** `controls::DateEdit` (`include/gweni/controls/dateEdit.h`)
  and `controls::TimeEdit` (`include/gweni/controls/timeEdit.h`) are one mechanism,
  `internal::SectionedEdit` (`include/gweni/controls/sectionedEdit.h`): a `TextBox`
  showing a value formatted from a pattern of sections, typed into freely and stepped
  (QDateTimeEdit, WinUI's DatePicker and TimePicker). It is no editor of its own: the
  text is a TextBox's, and the value is read from it as a whole. The value is a
  `SectionedEdit::Value`, a `gweni::Date` and a `gweni::TimeOfDay` (`date.h`: an hour
  0-23 and a minute, `addMinutes` wrapping at midnight, `hour12()`/`hourFrom12()` for
  the 12-hour clock, `toText(twelveHour)` and the lenient `fromText`;
  `tests/unit/timeOfDay.cpp`), ordered by the date and then the time, so one range
  clamp serves both; a date field leaves the time at 00:00 and a time field the date
  at 1970-01-01.
  - *Sections.* `setFormat` takes a fixed vocabulary: `YYYY`, `MM`/`M`, `DD`/`D`,
    `HH`/`H` (0-23), `hh`/`h` (1-12, with `AP`), `mm` and `AP`, every other ASCII
    character a separator shown as it is. A pattern is a date's (year, month and day)
    or a time's (an hour, the minute, AP exactly with a 12-hour hour), each section
    once and a separator between two, and a DateEdit takes only a date's and a
    TimeEdit only a time's (`formatAllowed`); a time's hour comes before its minute
    and AP last, the order the parse reads, so a field can read back what it shows
    (`mm:HH` and `AP h:mm` are refused); anything else is refused, the format kept. A
    date's year is 1..9999 whatever the range (`clampValue`), so it fits the four
    digits of the width, and a typed year of five digits is no date. A value, a range
    end or a `setToday` that is no date or time (a 13th month, 25:00) is refused, the
    field keeping what it had, so nothing shown or stepped is ever invalid. The section
    under the caret is found from the text as typed, not from the format: its
    alphanumeric runs, the caret in a run or at its end being in it and one between two
    in the next (`sectionAt`), so it works on half-typed text too.
  - *Stepping.* Up and Down step that section by one, wrapping inside it with no carry
    (QDateTimeEdit's rule): the day 31 to 1 of the same month (30 to 1 in a 30-day
    one), December to January of the same year, the minute 59 to 0 of the same hour,
    the hour at 24 (so 11 AM goes to 12 PM on a 12-hour clock), AP switching; a month
    or year step clamps the day to the new month's last. PageUp and PageDown take a
    year in a date's day and month sections and ten in its year's, ten minutes
    (rounded up to a multiple of the minute step) in the minute's, twelve hours in the
    hour's and AP's. `setMinuteStep` steps the minute to the step's next multiple, up
    or down, so a typed 07 steps to 15 or 0 by 15 and stays 07 until stepped. A step
    whose value the range clamps back, or that the filter refuses, goes on in its
    direction (a weekday-only field steps Friday to Monday; at a limit a day wraps
    round to the range's other end), and changes nothing when no value is taken. A
    year or month step (the day section's PageUp and PageDown included) goes on from
    the day it began with, clamped only for the value tried, so a weekday-only January
    30 refused on February 28 goes to March 30, not March 28. A step from empty searches on a day at a time (a minute step for a time)
    from `setToday`'s value to the first the filter takes, whatever the section. A or
    P typed in the AP section sets it. The caret stays in its section, as far into it
    as it was. Typed text is read before a step, so Up after typing steps what was
    typed.
  - *The lenient parse.* On Return (the press, which then goes on up to a dialog's
    default button as a TextBox's does) and when the field loses the focus, the text
    is read as a whole: a date as three digit groups split by anything that is no
    digit, in the format's order of year, month and day ("2026-11-1", "11/1/2026" for
    M/D/YYYY), or one group of 8 or 6 digits split at the format's widths, a one- or
    two-digit year in 2000-2099, a letter making it no date; a time as
    `TimeOfDay::fromText` reads it, in either clock ("1430", "930", "2:30 pm", "12 am"
    is 00:00). A value is clamped to `setRange`, and one the filter refuses, or text
    that is no value, reverts to the last value, as Escape does (it takes the key only
    when there is typed text to drop, so a dialog's Escape still gets through). An
    empty text is no value only with `setAllowEmpty(true)`; a step from empty shows
    `setToday`'s date (00:00 for a time). `onValueChanged` fires once per real change
    by the user, never from `setDate`, `setTime`, `setRange` or any other set.
  - *Why the width is fixed.* A field's width is its format's widest text at its font,
    each digit place the widest digit, AP the wider of AM and PM, the separators, the
    padding, a unit for the caret and the children docked Left or Right (the calendar
    button), reported as its request (`requestedSizeExtra(X)`), so a parent placing it
    by its request gets that width too and a width the app asks for is not used; the
    measure is kept for the font and the renderer's `textLayoutSerial()`. So a
    new value never resizes the box, and with its Text keeping its layout for a string
    of the same size (`setSameSizeKeepsLayout`) a step that keeps the string's width, a
    digit for a digit in a face whose digits are one width, lays nothing out and
    writes the field's own slots and the new string's glyphs alone; one that changes
    it (9 AM to 10 AM) lays out the field and its Text alone.
  - *The popup.* A DateEdit holds an `internal::DateEditButton` docked at its right
    inside it, a Button taking no keyboard input and no Tab stop (a press on it focuses
    the field), drawn by its own renderer: a slot hidden at rest and the
    `DateEditButtonHover`/`DateEditButtonDown` surfaces, and a down chevron (icon kind
    1) at z+1 in the `DateEditButton`, `DateEditButtonHover` and
    `DateEditButtonDisabled` text colours; the field itself draws as a TextBox. A press
    on it, Alt+Down or F4 open a `Popup` made on the first open (`Base::createPopup`,
    so the field owns it) and kept (not while the field is disabled or read-only:
    then the button is disabled with it and nothing opens the calendar, an open one
    closing), holding an `internal::DateEditCalendar` (a
    `Calendar` in Single mode, docked so the popup is its size) opened below the field:
    each open reads typed text first, then gives the calendar the month view, the
    field's range as its limits, its filter, its today and the date selected with the
    cursor on it (on today's, clamped, when the field is empty), and the keyboard
    focus. A day chosen (a click, Space or Return) sets the field, closes the popup and
    focuses the field; it listens to `Calendar::onDateChosen`, which fires on every
    choice of an enabled day in Single or Range mode, the day already selected too
    (when `onSelectionChanged` does not). Escape is the calendar's
    (`DateEditCalendar::onKeyEscape`, the canvas offering it to the focus in the popup
    first): it closes the popup with nothing changed and focuses the field. A press
    outside closes it as any popup's does. The range and the filter are the calendar's,
    so a typed and a picked date agree. The canvas shows one popup at a time, so a
    DateEdit inside a Popup opens no calendar: the open closes the host popup, which
    hides the field, and the calendar closes with its hidden anchor, as a ColorEdit's
    picker does in a Popup. A TimeEdit has no popup: the toolkits' time pickers are a spinning list per
    part or a clock face, for touch, and a typed time with stepping and a coarse minute
    step picks what they pick.
  `tests/unit/sectionedEdit.cpp`, `dateEdit.cpp` and `timeEdit.cpp` pin the formats,
  the steps, the parse, the reverts, the range, the filter, empty fields, both clocks,
  the minute step, the events and the popup headless; `--scenario date-time` holds the
  costs and pixels on DateTimeDemo.
- **The path field: a TextBox, the app's browse action, a path package.**
  `controls::FilePathEditor` (`include/gweni/controls/filePathEditor.h`) is a TextBox
  whose text is a file or folder path, with an `internal::FilePathBrowseButton` docked
  Right inside it (DateEdit's calendar button pattern: no keyboard input, no Tab stop,
  drawn as three dots over the `DateEditButtonHover`/`Down` surfaces, so a press
  focuses the field, not the button).
  - *Browsing is the app's.* gweni's `platform::fileOpen`, `fileSave` and
    `folderOpen` are stubs that return cancelled, so the field shows no dialog:
    `setBrowseHandler((current, mode, filters, reply))` gives the app's, the button is
    hidden without one, and a click, Alt+Down or F4 on the focused field (or
    `browse()`) calls it with the text, `setMode(OpenFile|SaveFile|Folder)` and `setFilters` (a name and its patterns,
    which gweni does not match: they are the dialog's). The reply, called at once or
    later with the path chosen ("" for none), holds the field's control id and the
    request's serial, as ColorEdit's eyedropper reply does: one for a field deleted
    meanwhile finds none, and a second reply, one for a request a later `browse()` or
    a new handler superseded, and one after the field was disabled or made read-only
    (which drop the pending request) are not taken (`takeReply`). Held browse
    keys ask once per press, whether the reply is pending or immediate; release
    (even Alt before Down) or losing focus rearms the field's local key state.
    A new press supersedes a pending request, and asking commits no typed text
    and invalidates nothing. The state is set before the handler is called,
    since it can move focus, replace itself or delete the field synchronously.
    Without a handler both shortcuts pass through as for a plain TextBox; with
    one, disabled or read-only fields consume them without asking. Other keys,
    including Ctrl+O, keep their inherited behavior.
  - *A path taken is the user's pick.* A reply and a drop go through one `takePath`:
    the whole text replaced as a paste (`setEditedText` and one Paste-kind undo step,
    so Ctrl+Z gives the text before it back and a mixed field is given its value),
    the validator run, and the edit committed, so `onEdit` is Begin, Update, Commit
    (an edit being typed gets the Update and the Commit). The path already shown, an
    empty one and a field that takes no edit change nothing and fire nothing. Typed
    text commits as any TextBox's, on Return or a lost focus, and `valueText()` is the
    path.
  - *Validation.* TextBox's validator and message line, plus
    `checkExists(path, mode)` through `GWENI_USE_FILESYSTEM` (`error_code` overloads,
    so a path the system cannot stat is one that does not exist): OpenFile needs
    something that exists and is no folder, Folder a folder, SaveFile no folder and
    an existing parent folder if it names one; an empty path passes.
    `setExistsValidation(true)` installs it for the mode read when it runs. The web
    tree has no file system to ask (`existsCheckAvailable()` false): every path
    passes there.
  - *The path package.* An in-app drag whose `draganddrop::Package` is named
    `FilePathEditor::PathPackageName` ("gweni.path") carries its path in
    `Package::text` (`setPathPackage(source, path)` makes a control its source). An
    enabled, editable field accepts one with a path, and while it is over the field
    the field is drawn in the `TextBoxDropTarget` surface (`TextBox::isDropHighlighted()`,
    false for every other box; the hover enter and leave `redraw()` the field alone,
    one slot); the drop is a `takePath`, never a reparent of the source. The drag
    core takes the press from the Button holding it as a drag starts (an item
    drag's at once, a control drag's once its source's `dragAndDrop_shouldStartDrag()`
    has said yes), so a Button made a source is not left looking pressed once its
    release goes nowhere, while a press on a tab that refuses its drag (a TabControl
    allowing no reorder) stays the tab's and a release after a small move still
    selects it. OS file drops are not in-app drags, and gweni has
    no input for them.
  - *Text left of the button.* `Label::textClipRightInset()` (0 by default, so every
    other Label is as before) cuts the field's Text left of the button whether it fits
    or not, and TextBox's caret scroll keeps the caret and the text's end left of it,
    so a long path scrolls under nothing; the textured TextBox renderer cuts the
    selection and the caret at the same inset (the button draws nothing at rest, so
    a selection under it would show).
  - *In the property grid.* The registry's `"path"` type is a FilePathEditor whose
    Escape cancels its edit, its mode (`PropertyEditorHints::pathMode`: "open",
    "save", "folder") and exists-validator (`pathMustExist`) from the hints; its
    filters and browse handler are set on the row's editor.
  `tests/unit/filePathEditor.cpp` pins the button, keyboard browsing and held-key/focus
  rearming, the reply-by-id rule, the validators and the drop headless (the handler
  gets the text and filters as values, which a reply in the call leaves as they
  were); `--scenario file-path` holds the costs and pixels
  on FilePathDemo (ControlTest's `--list`), whose handlers answer from a list at once
  and on a canvas timer, beside a validated field, path package sources and a
  PropertyGrid with a path row. Its F4 and Alt+Down checks settle focus first,
  measure only the affected field's writes and pixels, and check the grid's
  forwarded row, value and full edit lifecycle.
- **The stepper.** `controls::Stepper` (`include/gweni/controls/stepper.h`) is a
  multi-step flow (Material's and MUI's Stepper, Qt's QWizard): numbered steps in a
  header and a page per step, one shown at a time. `addStep(title, subtitle)` returns
  the step's page, a plain `Base` the app fills.
  - *Its relation to PageControl.* `PageControl` is the older, plainer form: pages and
    Next/Back/Finish buttons, with no indicators, no states and no veto. The Stepper
    keeps its approach, one container (the page area, in the stepper's body) holding
    every page with only the current one shown, so a hidden page is never laid out
    (`Base`'s layout passes over hidden children), and leaves `PageControl` as it is.
  - *The states.* `setStepState(i, Auto|Done|Error|Disabled)`; `getStepLook(i)` is
    what shows (`StepLook`: Pending, Current, Done, Error, Disabled). Auto, the
    default, follows the current step: before it Done, at it Current, after it
    Pending. Done, Error and Disabled show whatever the current step is.
    `setStepOptional(i)` adds an "Optional" caption under the title. `setCurrentStep(i)`
    is the app's direct move and fires nothing.
  - *The header.* Each step is a `StepperStep`, a Button whose text is its title, with
    the subtitle and the caption as Owner Texts under it. Its indicator is a circle of
    `IndicatorSize` (24) at its top left, the title `LabelGap` to its right in both
    orientations (MUI's vertical stepper keeps it beside the circle too), so the
    connectors meet every indicator's centre whatever lines a title block holds. The
    textured `StepperStep` renderer draws the circle in `StepperIndicator`,
    `StepperIndicatorCurrent`, `StepperIndicatorDone`, `StepperIndicatorError` or
    `StepperIndicatorDisabled` (each but Disabled's with a `-Hover` while a clickable
    step is hovered; `StepperIndicatorFocus`'s border while it has the focus), the
    check (icon kind 0) at `getZIndex()+1` when done, and the number or "!" as a text
    run of its own at `getZIndex()+1` (`depthLayers()` 2), Badge's way: the two
    strings are measured in the step's X measure, so a new look writes the step's
    slots and glyphs and lays nothing out. The title is `StepperTitle`,
    `StepperTitleCurrent`, `StepperErrorText` or `StepperTitleDisabled`, the captions
    `StepperSubtitle`, the indicator's text and check `StepperNumber` (a disabled
    step's number in `StepperTitleDisabled`, muted as its title is)
    (`Colors.Stepper`). A step is exactly its title block's measured width, and as a
    Label it clips each child to a rect of its own (`getChildClipRect()`): the title to
    Label's ink-margin rect, and the subtitle and the "Optional" caption to none, so
    they draw in the stepper's region; a clip to the step's bounds would cut their ink
    past the last pen (at a scale, the widest line's last column).
    Between two steps a `StepperConnector` draws a 1-unit rule
    (icon kind 6) through its middle, in `StepperConnector`'s or, when the step after
    it shows as done, `StepperConnectorDone`'s top colour.
  - *The orientations.* The stepper owner-places its steps, connectors and body in its
    `arrange()`, before `Base::arrange` (SegmentedButtons' reason). Horizontal (the
    default): the steps in a row, each its own width, the connectors sharing what is
    left (`ConnectorGap` from each step; the preferred width gives each
    `ConnectorMinLength`, and a stepper given less shortens them), the body under
    the whole header `HeaderGap` down, filling the rest of the stepper's height.
    Vertical (`setOrientation`): the steps in a column `StepSpacing` apart, the body
    under the current step, indented to its title, each connector from under its
    indicator to above the next one, so the one beside the page runs down past it.
  - *Navigation and the veto.* The body's navigation bar has Back at its left and Next
    at its right (`backButton()`, `nextButton()`, focusable dialog-style Buttons;
    `setShowNavigation(false)` hides the bar). `next()`, `back()` and `goTo(i)` ask
    `onStepChanging` first, with (from, to) in `info.point`, to in `info.integer`
    (and `getChangingFrom()`/`getChangingTo()` while it runs); a handler that calls
    `vetoStepChange()` leaves the current step, the shown page and every look as they
    were, and may set the step's state to Error (a form that does not validate).
    Otherwise the step changes as `setCurrentStep` does and `onStepChanged` fires.
    A handler may move the stepper itself: the ask nests (its veto flag saved and
    given back, TabControl's `requestClose` way), and a change made meanwhile wins.
    `next()` and `back()` pass over Disabled steps and `goTo` refuses one. With no
    enabled step after the current one Next reads "Finish" and `next()` is the
    Finish: it asks `onStepChanging` with to = `getStepCount()`, so the last page can
    veto it too, then fires `onFinish`, the step unchanged. Back stays enabled on the
    first step, where `back()` does nothing, so a step change repaints no button but
    Next's text when it turns to or from "Finish".
  - *Linear and non-linear.* Linear (`setLinear(true)`, the default): the steps take
    no mouse and no keys, and only Next, Back and the app's `goTo()` move.
    Non-linear (MUI's non-linear stepper): every enabled step is clickable (the
    finger cursor, the hover looks) and a click goes to it through the same veto; the
    steps are one Tab stop (`getTabStop()`: the focused step, else the current one,
    else the first enabled one), in which Left/Right, or Up/Down when vertical, move
    the focus over the enabled steps (`moveFocus`, no wrapping) and Return or Space
    go to the focused one. Escape is not taken. A Disabled step is never clicked,
    focused or gone to. Tab walks the children in order, so the steps come before
    the body (`addStep` brings the body to the front) and in the body the page area
    before the navigation bar (Center is filled after the edges): Tab goes through
    the steps' stop, the page's controls, Back, then Next.
  - *The cost.* A step change marks the steps whose looks change (their circles,
    checks, numbers and titles' colours), the connectors whose colour changes, the
    old page's hide and the new one's show and Next's text when it changes; it lays
    out the page area (and, vertical, the header, whose steps after the page move).
    A horizontal stepper's height follows the shown page's, so a flow whose pages
    differ in height gives the stepper a height of its own (StepperDemo's linear
    one) to move nothing below it. A change moves controls under a resting mouse (a
    new page, and vertical the steps after it), so it calls
    `Canvas::hoverMayHaveMoved()` and the hover is hit-tested again once laid out. A
    hover on a clickable step writes its circle's slot alone. `tests/unit/stepper.cpp` pins the looks, the events, the veto, both
    modes, the keys and the hidden pages, and `--scenario stepper` the costs and
    pixels on StepperDemo (a linear stepper with a name field that vetoes Next while
    empty, a vertical non-linear one and one with a disabled step).
- **The search combo box: options as data, a virtual list in a Menu.**
  `controls::SearchComboBox` (`include/gweni/controls/searchComboBox.h`) is a `Button`,
  as `ComboBox` is, over options held as data: `addOption(label, name)`,
  `setOptions`, `clearOptions`, each option a label, a name (`getValue()`, the label
  when it has none) and its label lower-cased once, kept beside it. Nothing about an
  option is a control, so a box of 3 000 options holds no more controls than one of 30.
  `getSelectedIndex()`/`setSelectedIndex()` (no events) and `onSelection` are the
  pick-one API; Up and Down on the closed box step the selection, as a ComboBox's do.
  The textured skin draws it with `ComboBox`'s look through one helper,
  `paintComboBox` (the Button surface for the state: disabled, down or open, hovered,
  normal; the chevron at z+1 in the right padding), which the `ComboBox` renderer
  calls too, so a plain box showing the same text at the same size draws the same
  pixels as a ComboBox (`tests/searchComboBoxLook.cpp`, on both backends).

  **The list** is an `internal::SearchComboBoxList`, a `Menu` made on the first open
  as a canvas child and opened with `openNextTo(box, Below, 0)`: the canvas follows it
  (it is placed next to the box in every pass the box moves in, in that frame), closes
  it on a press outside it and the box, and leaves a `Popup` the box is in open under
  it (a Menu opened over the popup is not outside it), where a Popup of its own would
  have closed that one (the canvas shows one popup at a time). It takes the box's
  canvas width in its own arrange. It holds one `internal::SearchComboBoxOptions`, a
  `VirtualList` of pooled `internal::SearchComboBoxRow`s that is always `MaxShownRows`
  (10) rows high, so its pool (the viewport's rows plus one) never follows the
  matches; the Menu is cut to the shown rows (`SearchComboBoxList::calculateSize`), its
  own scrolling off, and past 10 rows the virtual list scrolls. The binder maps a
  pooled row to `m_matches[position]`, a vector of option indices. A row takes no
  keyboard focus, and the Menu says `pressKeepsKeyboardFocus()` (a `Base` virtual the
  input handler's focus search stops at), so a press on a row leaves the focus where
  it is and the click picks with a field's edit intact.

  **The highlight** is an option index and its place among the shown rows
  (`getHighlightedIndex()`), shown on whichever pooled row holds it (the `MenuHover`
  surface), as a source-mode DataTable shows its selected item. Up and Down move it
  while the list is open, wrapping, and keep it in view with
  `VirtualList::scrollToItem`; Return picks it, Escape closes the list. A real mouse
  move over a row highlights it (`onMouseMoved`, not the hover, which follows rows
  scrolled under a resting mouse). Moving it rewrites its two rows alone.

  **Filterable** (`setFilterable(true)`) makes an `internal::SearchComboBoxField` on
  first use, so a plain box has none: a `TextBox` the box places over its text area,
  owner-placed, drawn with no frame (`paintTextBoxMarks`, the TextBox renderer's
  selection and caret, shared). It shows the value and takes the keyboard (the box
  then takes none and is no Tab stop, so a press on its chevron keeps the field's
  focus); Up, Down, Return and Escape go to the box. Each edit is the query: an
  `insertText()` is one edit however many text changes it makes (typing over a
  selection erases it, then inserts): it matches the lower-cased query against the
  cached labels, a substring anywhere (ASCII letters only are folded), every option
  for an empty query, the first match highlighted (the option whose label is the
  query, if one is, so in a single-select free-text box Return picks what Tab would),
  and then fires `onTextChangedCaller`.
  Then only the pooled rows whose option changed are bound again (`rebindChanged`,
  comparing each row's key, its option or one of the two rows below, before and
  after; `getRowBindCount()` counts the binds): a keystroke matches over data, makes
  and deletes no control, writes the shown rows' slots and glyphs and the field's at
  most, and lays out the box and its list, in one pass. The shown rows can still be
  written when the match count changes: the Menu's new height gives every row on
  screen a new clip box. A query matching nothing shows one disabled "No matches" row.
  The list closing without a pick, Escape and the field losing the focus give the
  field back the value's text, and so does a pick, the selected option's included
  (`select()` leaves an unchanged index alone, so `pick()` shows the value itself):
  otherwise the query would stay in a free-text field and be taken as a value when it
  lost the focus. The field takes the box's font (`setFont`), and a disabled box
  closes its list and opens none: a click on its field, typing and its keys open
  nothing and pick nothing (`showList()`, `pickPosition()` and the key handlers
  check `isDisabled()`), and its field losing the focus gives back the value's text
  instead of taking a free-text value.

  **Options refilled while the user types** (an app's async search: `setOptions()`,
  or `clearOptions()` and `addOption()`, from `onTextChangedCaller`, which runs after
  the box filtered for that edit, so the refill filters again) leave the field's text and the query as they are,
  and the open list shows the new options matching it. "While the user types" is a
  flag, not a comparison of the field with the value (an emptied query with nothing
  selected would look like none): an edit of the field sets it, and showing the value
  (a pick, Escape, a close, a lost focus) or a multi-select pick emptying the field
  clears it. **The value is data, not an index**: the selected option and each
  multi-select pick keep their label and name. `setOptions()` puts the selection, and
  each pick of an option, on an equal option (the same label and name); with none it
  is *held*: still the value (`getValue()`, the shown text, its chip,
  `getSelectedValues()`, what Escape and a lost focus show again) at no index
  (`getSelectedIndex()` -1, `isSelectionHeld()`, left out of `getSelectedIndices()`),
  and an equal option brought back by `setOptions()` or `addOption()` is its again.
  So an async search that drops the selected host or a picked chip from its results
  loses neither; only a pick, the user's x or Backspace, or the app's
  `setSelectedIndex()`/`setSelectedIndices()` change them. With nothing selected the
  first option is, except while the user types, when it is none, so the value is
  never a result nobody picked and the pick that ends the edit fires `onSelection`;
  `addOption()` then selects nothing either. Closed, the list's shown options are
  emptied, so no index into the old options is left. A box fitting its widest label
  changes width with each result set, so a box of search results is given a width.

  **Free text** (`setAllowCustomValue(true)`, filterable too) shows an Add “text” row
  after the matches whenever the text is no option's label (case aside), alone and
  highlighted when nothing matches; Return on it, a click on it, Return with the list
  closed and the field losing the focus with such a text fire `onCustomValue` (the
  info's string). A handler's `refuseCustomValue()` keeps the value; the field keeps
  the text in the skin's `SearchComboRefusedText` colour (`SkinTextColor::SearchComboRefused`,
  so a theme edit reaches it) until it is edited, something is picked or Escape gives
  the value back. Taken, the text is the value (`getValue()` the text,
  `getSelectedIndex()` `NoOption`, `hasCustomValue()`), kept through `addOption()` and
  `setOptions()`; the box adds no option, and a text that is an option's label picks
  that option instead. The list closing on a press outside leaves a free-text field's
  text as it is, for Return or the lost focus to decide; Escape gives the value back,
  the list open or closed (`onKeyEscape`, the field edited). In a `Popup` the field is
  offered the key before the canvas (`input::onKeyEvent` gives Escape to a focus inside
  the shown Popup first), so that Escape too is the box's, the popup stays open, and the
  next Escape, closing the popup, has nothing to take. A live drag takes Escape before
  either: it cancels, leaving the query, list and popup for the next Escape, and its
  mouse release drops nothing. A field outside the shown Popup
  never sees the key while the canvas closes something with it: when that is the box's
  list, open over the popup (Tab out of it, or a popup the app opened over the open
  list), `listVisibilityChanged` reads `Canvas::closingOnEscape()` and gives the value
  back, as the field's own Escape would.

  **Handlers that open a dialog or move the focus.** Each event (`onSelection`,
  `onSelectionChange`, `onCustomValue`, `onTextChangedCaller`) is called through
  `callEvent()`, and comes after the box's own work where that work does not depend on
  it: an edit has opened or filtered the list, a pick has closed the list, shown the
  value and focused the input, a multi-select pick (the Add row's included) has
  emptied the field for the next query, before the event. A handler that pushes a
  modal (a `dialogs::confirm` asking whether to add a host) or focuses another field
  (a form's auto-advance) takes the focus from the field. While the box is at work
  (a `SearchComboBox::Busy` alive: an event, a pick, a text resolved) that lost focus
  only closes the list and is noted; when the outermost `Busy` ends, if the field has
  not got the focus back, the box does what a lost focus does (`settleLostFocus()`):
  the value shown, or a free-text box's text taken or refused, once, so
  `resolveText()` never runs under a handler (a refusal held, no query turned into a
  chip, no `onCustomValue` nested in an `onTextChangedCaller`). After a pick that is
  nothing (the field shows the value, is empty, or is refused); after an edit or a
  chip's x it takes what was typed. `onCustomValue` must come first (its refusal
  decides the rest); after it the box focuses its input only if the keyboard focus is
  where it was before the pick (`focusInputUnlessMoved()`). A handler's throw goes on
  to the box's caller (`~Busy()` is `noexcept(false)`, and settles only when nothing
  unwinds), and the lost focus it left noted is dropped. A refill (`setOptions()`, an
  async search's results) highlights the first shown row and scrolls it into view.

  **Multi-select** (`setMultiSelect(true)`) holds picks in order, each an
  owner-placed, removable `Chip` that takes no keyboard (a press on it keeps the
  field's focus or gives it to the box). A pick of an option not picked adds it and
  of a picked one takes it away, a picked row draws a check (the row renderer's second
  slot, an icon at z+1), the list stays open, and a filterable box's field is emptied
  for the next query. The chip's x, and Backspace in the empty field or on a plain
  box, take a pick away (the chip hidden at once and deleted after the frame: this
  runs from its own button's click). `onSelectionChange` fires once per change;
  `getSelectedIndices()`, `getSelectedValues()` and `setSelectedIndices()` (no events)
  read and set the picks, and a taken free-text value is a pick of its own, once.
  **The chip wrap** is the box's own (`flowRects(width, ...)`, about 40 lines, until
  #564's flow layout takes it): the chips left to right from the text inset at their
  preferred widths, `ChipGap` apart, a new row `RowGap` below when the next does not
  fit, the field after the last chip when `MinFieldWidth` fits beside it and on a row
  of its own otherwise. It is a function of the chips' preferred widths and the box's
  width, so `calculateSize(Y)` (where every width is final) takes the box's height
  from it and the X and Y arranges place the chips and the field from it: a chip that
  wraps or goes lays the box (and its parent's path, when its height changes) out in
  one pass, and the open list is at the box's new bottom edge in that frame. The box's
  height flag is Expand, so a request is the least it is; `setMultiSelect(false)`
  gives back the flag it had.

  `tests/unit/searchComboBox.cpp` pins every mode headless; `controltest_search_combo`
  (`--scenario search-combo`, and `_vulkan`, and `controltest_verify_layout_search_combo`)
  holds a keystroke's frame equal at 30 and 3 000 options, the highlight's move to its
  two rows, a pick to the frame before opening but the box, and a wrapping chip to the
  box, its list and the controls it moves. SearchComboDemo (the shell's "Search combo
  box") has a ComboBox beside a plain box, a searchable box over 300 generated
  references, a free-text host box with a validator and two multi-select boxes.
- **The command palette: commands as data, the search combo box's list, a fuzzy scorer.**
  `controls::CommandPalette` (`include/gweni/controls/commandPalette.h`) is VS Code's
  Ctrl+Shift+P: a Popup at the canvas's top centre holding a `TextBox` with the keyboard
  focus (its placeholder "Type a command" shown while it is empty, focused or not:
  `TextBox::placeholderWhileFocused()`, false for every other box) and, under it, the app's commands that match what
  is typed, best first; Return runs the highlighted one.

  *Commands are data.* `addCommand({id, label, category, shortcut, enabled,
  isEnabled})` keeps a command (one whose id is held already is replaced in place),
  `removeCommand(id)`, `clearCommands()`; `onCommand` fires with the id in the info's
  string. A disabled command (the flag, or the predicate, asked at each match) is not
  listed. The shortcut is only shown: the palette binds no key but its own.

  *The shared list.* `controls::FilteredList` (`include/gweni/controls/filteredList.h`)
  is the part of the search combo box both controls use, not a control: the options'
  lower-cased texts (ASCII letters folded, every other byte kept), the query as typed and
  lower-cased, the matches (indices into the options, in shown order) filled by a
  pluggable `Matcher` (`substringMatcher()` by default, the search combo box's), an
  optional trailing row that is no option (the Add row, "No matches", the palette's "No
  matching commands") with whether it takes the highlight and is bound again every time,
  the highlight (a position and the option it shows) and its keys (`step()`, wrapping;
  `page()`, stopping at the ends; `rowHovered()`), and `rebindChanged()`, which tells the
  `VirtualList` the new row count and binds again only the pooled rows that now show
  another key, telling the others their highlight alone. The owner keeps what an option
  is (a label and a name, a command) and binds its own rows. SearchComboBox was moved
  onto it with its counters, pixels and scenario line byte for byte as before.
  Categories (one level, `addText(text, category)`): with any option in one, `match()`
  groups the matches by a stable counting sort, O(matches + categories), into
  `shownKeys()`: those in no category first, then each category in index order behind
  a header key (`headerKey(c)`, `isHeaderKey()`: the top bit of `size_t` plus the
  category, clear of the owner's keys near `NoItem`), a category with no match getting
  no header. A header takes no highlight: `step()` and `page()` pass over it,
  `highlight()` on it is none, `rowHovered()` leaves the highlight. With no category,
  `shownKeys()` is the matches themselves and nothing is grouped, so the palette's path
  is the one it was. SearchComboBox binds a header in the same pool
  (`SearchComboBoxRow::setHeader`, disabled, in `SearchComboHeaderText`).
  Option icons (`Option::icon`, an image under the resources) are the search combo box's
  alone: once any option has one, each pooled row makes one owner-placed `ImagePanel`
  (`SearchComboBox::IconSize` square) the first time it is bound and keeps it, its text
  inset by the column, so a keystroke makes no control and a row whose icon stays
  changes nothing (a row shown another icon loads it); a single-select box keeps a
  column before its text with the selection's icon, a multi-select pick's chip its
  option's icon at the same size (`Button::getImagePanel()`).
  The multi-select limit (`setMaxSelected(n)`, 0 none) is the search combo box's too,
  through `FilteredList::setSkip(key)`: at it an unpicked option's row and the Add row
  take no highlight (the keys and the mouse pass over them as over a header) and are
  bound disabled, a pick reaching one anyway or a free text past it is refused with
  `onPickRefused`, and only reaching or leaving the limit binds the pooled rows again.

  *The scorer.* `text::fuzzyMatch(query, text, score)` and `text::fuzzyRank`
  (`include/gweni/text/fuzzyMatch.h`, after fzf's and VS Code's, kept small) read both
  strings as UTF-8 code points (a byte that starts no valid sequence one of its own, past
  every code point) and fold ASCII letters only. The query matches when its code points
  appear in the text in order. The score is the best over every way they appear: 16 per
  matched point, +10 at the text's start, +8 at a word start (after a space or one of
  ``:-_/.,()[]``), +7 at a camelCase hump (an upper-case ASCII letter, read from the
  text's own case, after a lower-case one or a digit), +5 right after the previous match,
  and a gap of d points between two matches costs 3 + (d-1); the points before the first
  match cost nothing. So a prefix beats a word start, a word start a hump, a hump a
  scattered match, a run the same letters with gaps. It is one row of a table per query
  point over the text's points, the affine gap kept as a running best, O(query × text);
  `text::FuzzyMatcher` decodes the query once and keeps its buffers across texts. The
  palette ranks with `text::fuzzyRank` over `matchText()`, `"category: label"` (the label
  alone without a category), leaves the disabled commands out, and sorts by score, then by recency (`setRecentFirst(true)`, the default:
  the last `getRecentLimit()` (10) run, the latest first), then by the order added, so
  equal scores come out the same every time. An empty query lists the recent commands
  first and then the rest by category and label (an order kept until the commands
  change). `tests/unit/fuzzyMatch.cpp` pins it.

  *The accelerator and the popup.* The palette is a hidden control that draws nothing
  (`GWENI_DRAWS_NOTHING`), put anywhere on the canvas; `attach(canvas, "Ctrl+Shift+P")`
  registers the key on the canvas (`Base::addAccelerator`, so `input::handleAccelerator`
  finds it whatever has the focus, but not under a modal, whose accelerators are the only
  ones looked up) and toggles the palette, and `detach()` (and the palette's deletion)
  takes away that caller alone, not one another palette registered since. `open()` makes
  the popup and its controls the first time only, empties the field, lists every enabled
  command, highlights the first and opens the popup with `PopupPlacement::CanvasTop`: at
  the canvas's top centre, `Popup::CanvasTopInset` (32) down, kept inside the canvas, with
  **no anchor** (`Popup::open(control, CanvasTop)` takes the control only for its canvas),
  so a press anywhere outside it closes it, no anchor's hide or deletion does, and the
  canvas does not re-enter it in every layout pass as it does a popup that follows an
  anchor (its width follows the canvas, whose new size invalidates it). It is `Width`
  (600) wide, less on a canvas narrower than that and `2*CanvasInset`. It closes on
  Escape (the field does not take it, so the canvas's `escapePopup()` does), a press
  outside, a command run and the accelerator again; however it closes, the keyboard focus
  goes back to the control that had it at the open, if still shown, unless the close gave
  it to another (a press outside on a control). A run closes first and then fires
  `onCommand`, so a handler opening a dialog gives the focus back where it was. A press
  anywhere in the popup off the field (its padding, the list's bar, the "No matching
  commands" row) keeps the field's focus (`pressKeepsKeyboardFocus()` on the popup and
  the list, as on the search combo box's list), and a palette deleted while open closes
  first (the focus given back; not inside a canvas's teardown, as
  `Base::dropOwnedPopups`), so the popup, deleted after with its owner, calls nothing.

  *The rows and the keys.* The list is a `VirtualList` (`internal::CommandPaletteList`)
  always `MaxShownRows` (10) rows high, so its pool never follows the query, and the
  popup (`internal::CommandPalettePopup`) is cut to `min(shown rows, MaxShownRows)` in its
  Y measuring. A row (`internal::CommandPaletteRow`) is a SearchComboBox row, so it has
  that row's look and highlight (the `MenuHover` slot, hidden at rest) and takes no focus,
  with three Labels docked in it: the category (`"View:"`, in `CommandPaletteCategoryText`)
  on the left, the shortcut right-aligned (`CommandPaletteShortcutText`) and the label
  filling the rest in the row's text colour; each is set only when its string changes.
  The field (`internal::CommandPaletteField`) gives Up and Down (wrapping), PageUp and
  PageDown (a page, stopping at the ends) and Return to the palette (its press and its
  release, with nothing highlighted too, so a Return never moves the focus on as a
  single-line TextBox's release does), takes Tab and Shift+Tab and does nothing with
  them (the palette has one focusable control, and a Tab to an app control behind the
  open popup would leave it open and deaf to keys), and keeps Home, End and editing; a click on a row runs its command and a real mouse move highlights it.

  *The cost.* A keystroke ranks the command data again (a decode and a table per
  command, no control touched) and goes through `rebindChanged()`: only the pooled rows
  that now show another command are bound, nothing is made or deleted, and the layout it
  runs is the popup's (its height when the shown count crosses `MaxShownRows`, a row whose
  category's width changed). So the pool, the popup's controls, the live ids and a
  keystroke's frame are the same at 50 commands and at 5 000. `tests/unit/commandPalette.cpp`
  pins the behaviour headless; `controltest_command_palette` (`--scenario
  command-palette`, and `_vulkan`, and `controltest_verify_layout_command_palette`) holds
  the open to the popup's pixels at the top centre, a settled open frame to nothing,
  Down to its two rows, Return to the frame before opening but the demo's label, and the
  keystroke "i" after "h" to the same frame at 50 commands and at those and 4 950 that
  match neither. CommandPaletteDemo (the shell's "Command palette") holds 300 generated
  commands in ten categories, every fourth with a shortcut and every thirteenth disabled,
  a button that opens it and a label naming the last command run.

- **Scale and the device-pixel grid.** Controls lay out in logical units (integers);
  `renderer::Base::translate()` turns them into device pixels at `scale()` (set by
  `Canvas::setScale`). It snaps **edges**, not origin and size apart: a point is
  `snap(x+offset.x)`, a rect is `x0=snap(x+offset.x)`, `x1=snap(x+offset.x+w)`,
  `w=x1-x0`, and the same in y, where `Base::snap(v)` is `floor(v*scale+0.5)`. So
  two rects that meet in logical units meet on one device-pixel edge at any scale,
  with no seam or 1 px overlap. The SDF radius is `snap(radius)` and a border
  `max(1, snap(border))`, so a border stays a whole number of device pixels; icon
  strokes are relative to their rect and scale with it. At scale 1 all of this is
  the identity. Text is drawn at `font.size*scale()` px from its snapped origin
  (see "Hybrid text"), while `measureText` stays in canvas units. `scale()` is the
  scale of the space being drawn in: the canvas's, times every ZoomPanel's zoom the
  control is in (see "The zoom panel").
- **Where the scale comes from, and a change of it.** The GLFW examples size the
  canvas in logical units: `app::fitCanvasToWindow` (`source/app/device.cpp`,
  run once when the window is made and from the framebuffer-size and content-scale
  callbacks, `app::Window::fit`) gives the renderer the framebuffer in device pixels as its view, and the
  canvas `round(framebuffer/scale)` at `scale = glfwGetWindowContentScale x` the manual
  factor (`--scale`, else `GWENI_SCALE`, else 1; it multiplies, so it is also an app
  zoom). An offscreen capture and the EGL context have a content scale of 1. A visible
  window is created with `GLFW_SCALE_TO_MONITOR`, so on X11 and Windows it is its
  requested size in logical units too. The cursor arrives in window coordinates;
  `input::GLFW3` maps it with `input::windowToLogical` (`x*(fbW/winW)/scale`, before
  truncating, so the deltas are logical as well) through the sizes and scale the same
  call sets with `setWindowMetrics`, and the canvas only sees logical units. That one
  formula is right where window coordinates are points (macOS, scaled Wayland) and
  where they are pixels (X11, Windows). In the browser the window is
  emscripten-glfw's with `GLFW_SCALE_FRAMEBUFFER`: its window coordinates are CSS
  pixels, its framebuffer the canvas's CSS size times `devicePixelRatio` (floored) and
  its content scale `devicePixelRatio`, and the canvas element follows the size of the
  page's `#canvas-container`; a page resize and a change of `devicePixelRatio` (a
  zoom, or a move to another display) come as the same two callbacks, so the same
  `fitCanvasToWindow` and `windowToLogical` serve it (`web_input` checks a 640x480 CSS
  container at `devicePixelRatio` 2: a 1280x960 framebuffer and a 640x480 canvas laid
  out as a capture's at `--scale 2`). `Canvas::setScale` reaches
  `Base::onScaleChanged` on every control, in one walk (`Base::scaleChangedSubtree`,
  each control invalidated once without walking up), which invalidates its layout and marks it
  `StateChange_Geometry` once, so the next frame lays the tree out again and re-emits
  every primitive and clip box at the new scale; the text runs re-lay themselves,
  their `px` being in the run cache key. `ControlTest --scenario scale`
  (`controltest_scale_roundtrip`, every control) checks that 1 -> 2 -> 1 comes back
  byte for byte and that the 2x frame is a canvas built at scale 2.
- **Clip boxes.** Every primitive slot and every glyph slot carries the `clipRegion()`
  current when it was drawn, as a `Box` of four `uint16_t` corners (`m_clippingBoxes`,
  `m_textClipBoxes`), its edges snapped like the vertices' and clamped to `[0, 65535]` with
  `x1 >= x0`, `y1 >= y0`, so an empty region is an empty box. Each list lives in a 2D
  `GL_RGBA16UI` texture (`m_clipTexture`, `m_textClipTexture`, on texture unit 1),
  one texel per slot, `SlotRenderer::kClipColumns` (2048) slots a row: slot `s` is
  texel `(s % 2048, s / 2048)`, read with `texelFetch` (nearest filtering, as an
  integer texture needs). The fragment shaders `discard` outside `[x0,x1) x [y0,y1)`.
  Both programs take the slot from the vertex shader as a `flat uint`,
  `slotBase + (gl_VertexID >> 2)`: each chunk is drawn from index 0 of its own slots
  with its attributes pointed at its first slot (the `slotBase` uniform, set per
  chunk), every slot exactly 4 vertices, and the four vertexes of a slot carry the
  same value, so whichever is the provoking vertex gives it. (The primitive shader
  read `gl_PrimitiveID >> 1` in its fragment stage before, which GLSL ES 3.00 lacks and
  a Vulkan fragment shader has only with geometry shaders; the text shader always took
  the slot from the vertex, since each of its draws covers only some of its chunk's
  slots, below.) The boxes are uploaded like the vertices, dirty slots only, compared
  by bytes (`uploadDirtyClipBoxes`): each dirty run is one `glTexSubImage2D` per row
  piece it covers (its part of its first row, the whole rows between, its part of its
  last), straight from the mirror, whose rows are consecutive. The boxes the mirror
  gained since the last upload go up with the dirty runs. Only when the texture's rows
  no longer hold the mirror is it re-allocated, with the power of two rows at or above
  1.5 times what the mirror needs, and every box sent again, as a vertex buffer's
  regrow does (`FrameStats::bufferRegrows`; see "Incremental GPU upload" below). Its
  height is a power of two (grow-only): llvmpipe compiles a shader variant per sampler shape,
  power-of-two or not among it, so any other height compiled one more mid-frame (with
  LLVM's C++ allocations in `gweni_bench`'s `allocs_flush`); 2048 wide and up to 2048
  rows (GLES 3.0's least `GL_MAX_TEXTURE_SIZE`) holds 4 M slots. The bytes sent are
  those the buffer textures were sent, and only `FrameStats::uploadCalls` changed: a
  run that crosses a row boundary is two or three calls where it was one. Over
  `gweni_bench`'s scenes at their default N (`upload_calls_total` before -> after, every
  other counter, `upload_bytes` included, the same): `build` 4 -> 5, `drag` 140 -> 160,
  `scroll` 60 -> 99, `type` 51 -> 62, `add-remove` 40 -> 50, `resize` 1630 -> 1640,
  `scale` 7416 -> 7425, `tree-toggle` 38640 -> 38680; `idle`, `hover-sweep`,
  `set-text`, `animate` and `bring-to-front` unchanged. `startClip()`/`endClip()` do
  nothing in this renderer. `GWENI_CLIP_DEBUG=<inset px>` shrinks every box by the
  inset on each side, which shows the boxes on screen.
- **One text draw per font atlas.** Every loaded font has its own freetype-gl atlas
  texture: a coverage font per (face, `coverageSize(px)`, bold) below the SDF threshold, one SDF font
  per (face, bold, italic) at or above it (see "Hybrid text"). Each `TextRun` records the `FontData` it was laid out in,
  and each `FontData` keeps the text ids of its runs (`textRuns`). `flush()` binds
  each atlas in turn and draws its runs with one `glMultiDrawElements` per index chunk
  they reach (or, without multi-draw, that draw's ranges as a loop of `glDrawElements`,
  counted as one draw; "One GL subset" above), one per atlas until the glyph slots outgrow a chunk
  (`FontData::drawChunks`, built by `buildTextDrawList`): the glyphs in use of each
  run that is not hidden, adjacent ones merged, split at the chunks' edges, in slot
  order, as index ranges of the static glyph-quad buffer from the chunk's first slot,
  with the atlas's `TextMode` in the `textMode` uniform. That list is what keeps a
  hidden run, a freed one and a shrunk run's tail off the screen: no index is ever
  written for them, so hiding, showing or shrinking a run uploads no index (there are
  none to upload) and marks only its font's list for rebuilding (`markTextDrawList`).
  A run marks it only when what it puts in the list changes (`drawnRange`: its first
  slot and glyph count, or nothing while hidden or empty) or it moves to another font
  (`setTextRunFont` marks both), so a string relaid in the same slots and length, a
  Label given a new string as long as the old one, rebuilds nothing. A rebuild is
  still O(runs in the font) and a sort, but refills the entries already in
  `drawChunks` and a scratch vector of ranges, so in steady state it allocates
  nothing; a debug build checks every list it did not rebuild against a rebuild
  (`verifyTextDrawList`) and asserts that they match.
  The slots are never moved for this, so the dirty-slot upload is the same with one
  font or many.
- **A font is held by its owners and by the runs laid out in it.** Every caller
  holding an equal `Font` shares one entry (two Labels in the same font, a skin's
  default font and the Texts drawn in it), so `loadFont`/`freeFont` are a counted
  pair: each successful load adds one to `FontData::owners`, each `freeFont` takes
  one back, and a font is freed only when none is left. Even then it is deleted only
  if no run is laid out in it; otherwise it is marked `freed`, every run keeps
  drawing from the same atlas, and it goes when its last run leaves it
  (`setTextRunFont`), unless a `loadFont` gives it an owner again first. That
  matters most for an SDF atlas, which every size of the face shares, but holds in
  every mode. A font loaded only by a use (`ensureFont`, from `renderText` or
  `measureText`) has no owner. Once its last run has left it, it is kept for
  `SlotRenderer::kIdleFontFlushes` (60) flushes, about a second, and then erased by
  the next `flush()` (`FontData::idleSince`, `eraseIdleFonts`) unless a run is laid
  out in it or a `loadFont` owns it before then: so the sizes a zoom or a canvas
  scale passes through do not stay, while a size a zoom wiggles back across, a
  scale cycled through, or a font a dialog closed and opened again draws in is not
  rasterised again. (Erased at once, as a freed one, it cost the bench's `build`
  scene its primer's bold font, rasterised again in the measured frame, 19 times the
  update phase's instructions, and its `scale` scene a re-rasterised atlas at every
  scale change, three times the render phase's.) A freed font used again is a use's
  from then on. One no run was ever laid out in (a measure-only font) stays cached
  until a `freeFont` asks for it.
  `setTextAA` is the one place a font goes with runs in it: it takes the coverage
  fonts' runs off every list (they keep their slots and draw nothing until their next
  `renderText` lays them out in the new mode) and loads each again with the owners it
  had. A font loaded at one `scale()` and freed at another gives back its owner on
  the drawn key if it has one there, else on the measured one (`font.size`).
- **A missing face is drawn in a built-in font.** The library embeds
  `resources/OpenSans.ttf` (Apache-2.0, `resources/OpenSans-LICENSE.txt`): the build
  turns it into a byte array (`cmake/embedFile.cmake`, `generated/fallbackFont.cpp`
  in the build tree). When a face's file is missing or freetype-gl cannot read it,
  `loadFont` logs that error, then loads this font from memory
  (`texture_font_new_from_memory`) into that key's own manager and atlas, set up for
  its mode like any face, logs `using built-in fallback for <face>` and returns
  `Font::Status::LoadedFallback` (`FontData::fallback`, so a second `loadFont`
  says so again). It is in `m_fonts` like a loaded face, so it is loaded and
  reported once per key, and `ensureFont` counts it as loaded. Only if that fails
  too, or with `setFallbackFont(false)` (a test hook), does the key go into
  `m_failedFonts`, its text drawing nothing and measuring `(0,0)`. This is a
  *file* fallback for a whole face; a codepoint a face has no glyph for is the glyph
  fallback chain's ("Font fallback" below).
- **Grayscale text on the pixel grid.** Each font's atlas is depth 1 (`LCD_FILTERING_OFF`):
  one coverage byte per texel, a `GL_R8` texture uploaded as `GL_RED` with
  `GL_UNPACK_ALIGNMENT` 1, a third of the bytes an RGB atlas takes. The vendored
  freetype-gl rasterises a hinted depth-1 atlas with `FT_LOAD_FORCE_AUTOHINT |
  FT_LOAD_TARGET_LIGHT`, which snaps to the grid vertically only, so stems keep their
  horizontal position. A glyph's
  advance comes from that same hinted load, in whole pixels, and kerning is rounded to
  whole pixels too, so the pen stays on whole pixels and identical glyph pairs get
  identical gaps; `text_buffer` places each quad at `round(pen.x) + offset_x`, as wide
  as its bitmap, so every pixel samples exactly one texel, and keeps the pen's
  fraction in the vertex's `shift` (zero while hinted).
  `renderText` lays out through `text_buffer_add_text`, and `measureText` walks the same
  pens without building a `text_buffer_t`: `SlotRenderer::walkPens` is the one pen walk
  that `textPens` (so `measuredPenShifts`), a coverage `measureText` and `measureCarets`
  read, stepping through the codepoints as `text_buffer_add_text` does and adding each
  glyph's kerning against the codepoint before it and its advance, so the measured width
  (the widest line's final pen) is the drawn advance. It finds each glyph in its `FontData`'s table
  (`FontData::glyph`: an array for ASCII, a map above, filled on first lookup and freed
  with the font, which `layoutSdfText` looks its glyphs up in too) instead of
  freetype-gl's linear search over the font's glyphs; `tests/measureTextPens.cpp` holds it to a `text_buffer_t`'s pen
  (`measureTextWithTextBuffer`, line by line) in every coverage size, mode and scale. The
  measured height of one line is the line box, `ceil(font->height)` (ascender-descender, no
  line gap) whatever the string; in an SDF font `ceil(font->height*px/48)`. A string with
  `'\n'`s, which `renderText` draws on as many lines (an unwrapped `Text`, a tooltip), is
  measured as an SDF one is: the widest line, and `ceil(lineBox + (lines-1)*lineStep)`, a
  trailing `'\n'` an empty last line. `SlotRenderer::lineStep` is the distance freetype-gl
  draws lines apart, `ascender - (int)descender` (`text_buffer_finish_line` moves the pen
  down by the truncated descender, the next glyph by the ascender), less than the line box
  (14.76 against 14.98 at 11 px); in an SDF font `round((ascender-descender)*px/48)`.
  `lineHeight(font)` reads that
  same metric (`SlotRenderer::lineBoxHeight`) without laying a string out, so it is
  `measureText(font, " ").y` exactly (`tests/lineHeight.cpp`). The text shader outputs
  `vec4(color.rgb, color.a * coverage)` under the colour's `SRC_ALPHA, ONE_MINUS_SRC_ALPHA`
  blend, so coverage is applied once (the alpha's is `ONE, ONE_MINUS_SRC_ALPHA`); no gamma or contrast curve is applied
  (`markup.gamma` is 1). `tests/textGrayscale.cpp` pins all of this.
- **LCD subpixel text (opt-in).** `SlotRenderer::setTextAA(TextAA::{Grayscale, LcdRGB,
  LcdBGR})`, or `GWENI_TEXT_AA=gray|rgb|bgr` at construction; Grayscale by default, and
  then every output is the grayscale path's byte for byte. In an LCD mode a coverage-range
  font resolves to `TextMode::LcdRGB`/`LcdBGR` (the mode is part of the `FontKey`, so
  grayscale and LCD fonts never share an atlas) and loads a depth-3 atlas
  (`LCD_FILTERING_ON`): freetype-gl rasterises it with FreeType's LCD filter
  (`FT_RENDER_MODE_LCD`), one coverage byte per subpixel, uploaded
  as `GL_RGB8`/`GL_RGB` initially and in the dirty bands. The text fragment shader has a
  dual-source output (`layout(location=0, index=1) Coverage`): for an LCD atlas it is the
  texel's `.rgb` (`.bgr` for BGR) times the colour's alpha, and `flush()` draws that
  atlas's runs under `glBlendFuncSeparate(GL_SRC1_COLOR, GL_ONE_MINUS_SRC1_COLOR,
  GL_ONE, GL_ONE_MINUS_SRC1_ALPHA)`, putting the previous blend back after, so each
  channel blends by its own subpixel's coverage and the alpha by the mean one. The
  other modes leave `FragColor` as it was and their blend does not read `Coverage`.
  **Glyphs sit at 1/3 device px.** An LCD font sets freetype-gl's
  `texture_font_t::subpixel_positions` to 3 (a gweni patch, before its cache loads):
  glyphs load with `FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT` (vertical-only
  hinting, so the outline's x is the design's), advances are the unhinted
  `linearHoriAdvance` and kerning is `FT_KERNING_UNFITTED` unrounded, so the pen is the
  exact fractional sum. `text_buffer_add_char` rounds the pen to the nearest third,
  puts the quad on the whole pixel below it and draws the image of that phase
  (`texture_font_get_glyph_phase`): the outline moved right by `phase*64/3` 26.6 units
  (`FT_Outline_Translate`) before `FT_Render_Glyph(FT_RENDER_MODE_LCD)`, each phase a
  glyph of its own in the atlas, keyed by `texture_glyph_t::phase`. The cache is
  rasterised at phase 0 and the other phases as runs first need them; three phases of
  8-16 px ASCII take 1-3 % of the 1024x1024 atlas. The vertex's `shift` is `phase/3`.
  `measureText` walks the same pens (`walkPens`; the phase moves the quad, not the pen),
  so its width (the final pen, rounded up) is the drawn one, and it rasterises no phase
  variant: `renderText` does on the run's first draw; at a canvas scale an LCD run gets no
  `measuredPenShifts`, since unhinted pens scale linearly. **Contrast:** blending sRGB
  values, light text over a dark background comes out thinner than dark over light, so
  the LCD branch of the text shader raises each subpixel's coverage through
  DirectWrite's enhanced-contrast curve `c*(k+1)/(c*k+1)`, `k = contrast * luminance`
  of the text colour: white text gets the most and black none. `contrast` is
  `setTextContrast()`, `GWENI_TEXT_CONTRAST=<f>` at construction, default 1 (mid
  coverage 0.5 becomes 0.67 for white); 0 turns it off. Grayscale and SDF text do not
  use it. The SDF range stays
  grayscale in every mode. **Without dual-source blending** (a GLES context without
  `GL_EXT_blend_func_extended`, WebGL 2, `GWENI_GL_NO_DUAL_SOURCE=1`) the LCD modes fall
  back to grayscale with one warning per renderer ("One GL subset" above). `setTextAA` at runtime replaces every coverage-range font with
  one in the new mode (its runs drop out of the draw lists and draw nothing until laid out
  again) and raises `renderer::Base::textLayoutSerial()`; `Canvas::updateCanvas` sees the
  new serial and calls `onScaleChanged()`, the whole-tree re-layout a scale change uses, so
  the next frame is the one a canvas started in that mode draws. `tests/textAA.cpp` pins
  it: stem edges blue-left/red-right in rgb, mirrored in bgr, R == B in gray, and runtime
  switches matching fresh renderers pixel for pixel; `tests/textSubpixel.cpp` the
  positions (each glyph within 1/3 px of FreeType's own unhinted pens, at scale 1 and
  1.5), the atlas fill and the contrast curve. `renderer::Vulkan` blends it with the
  `dualSrcBlend` device feature and falls back to grayscale without it.
- **Hybrid text.** With the effective size `px = textPx(font) = font.size*scale()`,
  text below `GWENI_SDF_TEXT_MIN`
  (default 18 px; `0` = SDF everywhere, a large value = coverage everywhere) keeps the
  hinted grayscale coverage atlas (above) of its (face, `coverageSize(px)`, bold, italic). At or
  above it, a font resolves to its (face, bold, italic) one R8 signed-distance-field atlas (1024²,
  rasterised by FreeType's `FT_RENDER_MODE_SDF` at 48 px with a 6 px spread, unhinted),
  shared by every size. `layoutSdfText` scales that atlas's metrics and unhinted
  advances by `px/48` and puts the baseline on a whole pixel, for `measureText` and
  `renderText` alike. The text shader's SDF mode anti-aliases the 0.5 edge over about a
  screen pixel (`smoothstep` with `w` from the field's gradient) and discards where it
  draws nothing, so a glyph's padded quad writes no depth. A size change inside the SDF
  range therefore re-lays only that run: its vertex slots are uploaded and nothing else
  (the glyph indices are static).
- **Coverage sizes are whole device px.** A grayscale coverage atlas is rasterised at
  `SlotRenderer::coverageSize(px)`, `px` rounded half up to a whole device px (at
  least 1), in every tree and at every canvas scale: `resolveFont` keys it so, while
  the run keeps its exact `px` (`TextRun::px`) and `measuredPenShifts` puts each glyph
  at its measured pen times the scale, rounded to a whole pixel, so the run still
  ends where the layout sized it. So 11 px text at 1.5 is drawn from the 17 px atlas,
  not a 16.5 px one, and a continuous zoom (a ZoomPanel) on coverage text passes
  through whole sizes only, at most one atlas per size below the SDF threshold per
  face, each erased `kIdleFontFlushes` flushes after its last run left it (above). An LCD atlas keeps the exact
  `px`: its glyph images are rasterised at the 1/3 px phases of the unhinted pens at
  that size, which a whole-px shift would not keep. Positions, rects, lines and SDF
  text stay continuous. At a whole canvas scale nothing changes; at 1.25 and 1.5 the
  coverage text's pixels moved (no checked-in sample is at a fractional scale).
  `tests/zoomTextAtlases.cpp` sweeps a ZoomPanel 0.25 -> 4 -> 0.25 in 200 steps (16
  whole sizes and the SDF atlas, never more than one font more per size passed
  through, none left once 60 frames have passed, and a size come back to a few frames
  later uploading nothing).
- **Text at a canvas scale.** `renderText` resolves and lays a run out at
  `px = font.size*scale()` (11 px UI text at scale 2 is 22 px, in the SDF range), from
  its origin snapped to a whole device pixel by `translate()`; a `TextRun` keeps the
  `px` it was laid out at, so a run drawn again after a scale change is re-laid even in
  the SDF atlas both sizes share. `measureText` measures at `font.size`, in the font that
  size resolves to at scale 1, so it returns **canvas units** and a layout is the same
  at every scale (`controltest_scale_bounds`). This deliberately differs from the legacy
  OpenGL and Software renderers, which return scaled pixels. Where a run is drawn as
  grayscale coverage, its drawn font's hinted whole-pixel advances are not the measured
  ones scaled, whether it was measured as coverage or as SDF (an SDF `font.size` drawn
  below the threshold: 20 px at 0.75 is drawn at 15 px, 24 px at 0.5 at 12), so
  `measuredPenShifts` moves each drawn glyph to its measured pen position times the
  scale (rounded to a whole pixel for a coverage draw): the run ends where the layout
  sized it, and a caret placed from `measureText` falls between the glyphs it means
  (without it, "AVATAR Toyota WAVE fly" at 24 px times 0.5 had a glyph 2.9 px off). Nor
  is the drawn font's line step the measured one scaled, each truncating its descender to
  a whole pixel: at 10 px times 1.5 it is a pixel longer per line, so the lines of a run
  with `'\n'`s would end below its box. `measuredPenShifts` also moves each of its glyphs
  down by whole pixels, to within half a pixel of the measured line's baseline scaled
  (relative to the first line, so a one-line run moves nothing), in grayscale and LCD alike.
  Only a run whose layout is linear in px needs no x shift: one drawn in an LCD font
  (unhinted, to within its 1/3 px) and an SDF `font.size` drawn as SDF. The SDF one's line step
  is rounded to a whole pixel at each px (20 px at 1.5 steps 41 px against 27 times
  1.5), so the line correction applies whatever the measured mode, drawn as SDF or as
  coverage (20 px at 0.75 is drawn at 15), at a canvas scale and in a `ZoomPanel` alike.
  At scale 1 nothing of this changes a byte. `tests/scaledText.cpp`, `tests/scaledSdfPens.cpp`
  and `tests/multiLineText.cpp` pin it.
- **Ink past the pens: the Label's clip margin.** `measureText` measures pens (whole-pixel
  advances and kerning, `ceil`ed), never ink, and a Label is sized to that box, so a
  glyph's ink can reach past it: a leading 'J' a pixel left of it at scale 1, a trailing
  'g' at 10 px times 1.25 two device columns right of it (the glyph is rasterised at
  `size*scale`, and `measuredPenShifts` places its pen, not its ink), LCD text's filter
  fringe a pixel left of the first glyph, SDF's anti-aliased edge a pixel out. Rather
  than measure ink, which would change layout at scale 1 and could not bound ink drawn
  at `size*scale` without making layout depend on the scale, a Label lets the ink show:
  it does not clip as one (`shouldClip()` is false) but gives each child a clip rect of
  its own (`getChildClipRect()`), its bounds `{0, 0, w, h}` for every child but its
  Text (the region clipping at the bounds gave before) and, while the Text lies wholly
  inside the Label, the bounds widened by `Label::inkMargin(font.size)` =
  `ceil(size/12)+1` canvas units on the left and the right. The margin is measured by
  `tests/labelInkOverhang.cpp`, which sweeps every printable ASCII glyph as a run's
  last and first at 8 to 24 px, scales 1 to 2, grayscale, LCD and SDF, on GL and
  Vulkan, against the run drawn alone: the ink reached up to 4 device px past the box,
  and the fewest whole units that showed all of it, the edges snapped, were 2 up to 18
  px and at 23 and 3 at 19 to 22 and 24; the margin is about a twelfth of the size plus
  a unit for the fringe and the snapping (one unit more than was needed at 13 to 18 and
  23 px), and the test fails if any run needs more than `inkMargin`. Ink may so reach up
  to the margin into a neighbour's area, as text does in any toolkit, and the rect is
  still cut by every clipping ancestor's region (a Label at a ScrollControl's edge draws
  nothing outside its viewport). A Text that is not wholly inside (a Label narrower than
  its text, whose unwrapped Text keeps its measured width, `Text::policyResize`; a
  TextBox's scrolled text) is clipped at the bounds as before, and so are the lines of a
  wrapped Text, which are its children, except that a long word overflowing its line is
  not seen (the Text's bounds fit) and shows up to the margin. The rects are members
  (`m_childClip`, `m_textClip`) worked out again when the Label's size, its Text's
  bounds or its font change, and a change marks the subtree of each child whose region
  it changed, through `Base::clipRectRegionChanged()`, the ancestor walk
  `childRegionChanged()` makes, on two rects; so `hasChildClipRects()` stays false and
  a Label's new size marks no more than it did. `TabButton`, which never clipped, gives
  no rects, and a subclass that overrides `getChildClipRect()` gives Label's for the
  children it does not clip itself. The Inspector says `clips per child` for such a
  control. Layout and every `--dump-bounds` listing are unchanged; the pixels change
  only in the ink edge columns that were cut off. `tests/labelInkOverhang.cpp` also pins
  the narrow Label, the scrolled TextBox, the ScrollControl edges and a fit toggled by a
  resize and by a text change against fresh builds, and `tests/unit/labelClipRects.cpp`
  the rects and their marks.
- **A moved run is a fresh layout.** A same-string run that only moved is not laid
  out again: `renderText` adds the whole-device-pixel delta to its glyph vertexes.
  That equals a fresh layout at the new place only if each sum is exact, and an SDF
  quad's corners (pen and offset times `px/48`) and a coverage run's
  `measuredPenShifts` are fractions a float holds only rounded. So the rebuild rounds
  each corner's offset in the run to 1/256 device px before it adds the run's
  position: a dyadic offset plus a whole pixel is exact while |x| < 65536, and so is
  every later move. Without it a Window dragged around and back at `--scale 2`, its
  11 px text drawn as 22 px SDF, came back a few ulps off and changed SDF edge
  pixels (`controltest_clip_scale200`). `tests/textRunCache.cpp` moves SDF, coverage
  and LCD runs away and back and in steps and compares each with a fresh layout.
- **Colour spans in a text run.** A run's colour is baked into its glyph vertexes, so
  highlighting a line one text id per token would multiply the ids, runs and draws.
  `renderer::Base::renderText(textId, font, pos, z, text, spans)` takes
  `renderer::ColorSpan`s instead: sorted byte ranges of the string, each a colour; a
  glyph takes the colour of the span holding its codepoint's first byte, one in no
  span the draw colour, all opaque. The run is laid out as the plain call lays it
  out, so it measures as `measureText` says. `renderer::Base`'s default sets the draw
  colour to the first span's and makes the plain call. `SlotRenderer` keeps a run's
  spans and its glyphs' byte offsets (`glyphByteOffsets`, the layout's walk: no glyph
  for a `'\n'`, an ignorable or a codepoint the face has none for) in
  `m_textRunSpans`, by text id, and only a flag in the `TextRun` (in `hidden`'s
  padding): the first version kept two vectors in every run and `build`'s
  `alloc_bytes` grew by 184 KB at N=1000, and its span comparisons cost the plain
  call +1.7 % of `render` in `scroll` and `tree-toggle`. A run with spans, or one
  drawn plain after it had some, given the same string, font and size is not laid out
  again for a new colour or new spans: `colorTextRun` writes each glyph's colour and
  marks for the upload only the glyph slots whose colour changed, with the arithmetic
  the markup's foreground colour is made with, so a glyph in the draw colour has the
  plain call's bytes. Since #686 the plain call on a run that never had spans does
  the same for a new colour or text level ("Control opacity"): the glyph bytes are
  the rebuild's, so the pixels are unchanged.
  `tests/colorSpans.cpp` (GL and Vulkan) draws three spans in their colours, writes
  only the changed glyphs' slots for a span change with no atlas upload, and holds
  the plain call to its old bytes; `tests/unit/colorSpans.cpp` the default and
  `StubRenderer`'s record (`textSpans`). A `CodeEditor` line's run, an
  `internal::CodeLineText`, has a skin renderer of its own (the textured skin's
  `CodeLineText`) that draws through the overload; every other Text's renderer is the
  plain call it was (a virtual check of every Text for spans cost `resize` +1.3 % of
  `render`).
- **Every caret from one layout: `measureCarets`.** `renderer::Base::measureCarets(font,
  text, xs)` gives the x of each caret position of `text`, one per codepoint boundary
  of `utf8Next`'s walk with 0 and `text.size()` included, so the codepoint count + 1
  entries: `xs[k]` is by definition `measureText(font, prefix to boundary k).x`, 0 for
  the empty prefix. The base class's default is that definition, one `measureText` per
  prefix, so a backend that does not override it answers as before. `SlotRenderer`'s
  override lays the string out once and reads the pen before each codepoint: in a
  coverage font (grayscale or LCD) `walkPens`, the walk `measureText` makes; in an SDF
  font `layoutSdfText`; both `ceil(max(width, pen))` before each codepoint, the widest
  line so far. A `measureText` of a prefix is the same walk stopped there, so each x equals it
  by construction. Where freetype-gl's codepoint steps (`utf8_surrogate_len`) are not
  `utf8Next`'s (malformed UTF-8) or the string holds a NUL, it falls back to the
  default. `Text::closestCharacterIn`, under every TextBox click and drag-select move,
  makes one such call per probe instead of a `measureText` per caret, so it costs
  O(L) glyph layouts for a line of L codepoints, not O(L²); `controls::Base::measureCarets`
  counts it as one measure (`measureTextCalls()`). `tests/measureCarets.cpp` pins the
  equality and `getClosestCharacter`'s answers against the old per-prefix walk in every
  mode and at scale 1.5; `tests/unit/closestCharacter.cpp` the one call per probe.

## Syntax highlighting

`text::Tokenizer` (`include/gweni/text/tokenizer.h`) is one line at a time: `tokenize(line,
start, tokens)` appends the line's `Token`s (a byte range and a `TokenKind`, ascending, not
overlapping; a byte in no token is plain) and returns the state the next line starts in.
The kinds are a fixed set every language maps onto, so a theme gives each one colour:
plain, keyword, string, number, comment, key, punctuation, heading, emphasis, strong,
code, link, template, added, removed, hunk and meta. The state, `TokenState`, is six
`uint32_t` words a language uses as it likes (all zero its usual start) and that are
compared to tell whether an edit changed what the next line starts in; a tokenizer keeps
nothing between calls, so a cache can redo any line from its start state
(`tests/unit/highlightLanguages.cpp` tokenizes every line twice and fails on a
difference). A language nested in another keeps its state in the words after the outer
one's first (`TokenState::nested`, `inner`), so Jinja over Markdown over a fence's
language (up to three words, bash's heredoc) fits.

**The languages** are hand-written state machines, one file each in
`source/text/highlight/` with the shared byte classes in `scan.h`, registered by name
(`findLanguage`, `registerLanguage`, `languageNames`; `languageForFileName` maps
`*.yaml`/`*.yml`, `*.json`, `*.md`, `*.md.j2`, `*.diff`/`*.patch` and `*.sh`). YAML: document
markers and directives, keys (a scalar before `: `, flow collections included), plain
scalars that are numbers or the literals, quoted ones, comments, sequence dashes, anchors,
aliases and tags, and block scalars, whose lines are strings while blank or indented past
the node they belong to (the key's column, or an entry's `-`), the state `{1, column}`.
JSON, with JSONC's comments. diff: the file headers, a hunk header, and in a hunk (its old
and new line counts in the state) `-` and `+` lines whatever they look like. bash:
comments at a word's start, keywords as whole words, assignments, `'...'` and `"..."` over
lines with the `$variables` cut out of the latter, and heredocs (the delimiter's FNV hash
and length in the state; a `<<` inside a `$(( ))` or `(( ))` on its line is a shift and
opens none, nor does a here-string `<<<`). Markdown: ATX headings, thematic breaks, quote and list markers,
HTML comments over lines, code spans, strong, emphasis, links and escapes, and fences
whose body is tokenized by the fence's language (yaml, json, bash or sh, diff), its state
nested after the fence's word (bits for the mode, the language, `~` and the length), Code
for any other.

**Jinja** is an overlay, `text::makeJinjaOverlay(host)`: the tags `{{ }}`, `{% %}` and
`{# #}` are cut out of each line first (a quoted string in a tag closes nothing), each of
which may run over lines, the open one in the state's first word and the host's state
after it. The host tokenizes the line with each tag's bytes made `x`s, so the Markdown
around a tag reads as if the tag were a word (a heading or a `**...**` holding one is
still one, cut at the tag); a line wholly inside tags is none of the host's and leaves its
state as it was, so a fence or a YAML block scalar inside one goes on past a comment line.
A `{% %}`'s statement name is a keyword, a quoted string a string, the rest template,
`{# #}` a comment. The registry's `markdown+jinja` is Jinja over its own `markdown`.

**The cache**, `text::HighlightCache` (`include/gweni/text/highlightCache.h`), keeps each
line's tokens, the state it was tokenized from and its end state, following a `Document`
through its own observer (`attach`) or a caller's `linesChanged()` (the editor's, first in
its own observer, so a row bound there reads the edited lines' tokens). Lines `[0,
frontier())` are known fresh. A line past the frontier is checked when asked for: walked
in order, a line whose text is unchanged and whose start state is the previous line's end
is fresh as it is, at the cost of one comparison, and any other is tokenized again. So an
edit tokenizes its lines; when its last line's end state is what it was the lines after
are compared, not tokenized, and an edit that changes no state tokenizes one line. One
that does (an opened fence, block scalar or `{# ...`) tokenizes through the last line on
screen (`setVisibleLines`, the pooled rows' lines, moved with their lines by an edit above
them, as the list's anchor moves, so lines inserted above the screen take the pass to the
lines on it after the shift, not those at the old numbers) and no further: the lines below keep
what they had, and are compared or tokenized when a row is bound to them or they are
scrolled to (the laziness has a price only once: a jump to the end after such an edit
walks the comparisons down to it). Lines inserted or removed shift the entries after them
(a vector of entries, as the `Document`'s own vector of lines), which are not tokenized
again. The change handler gets the lines whose tokens an edit's pass changed, for their
rows to be coloured again (`tests/unit/highlightCache.cpp`, with a toy language; each
language's file holds seeded random edits through the cache equal to a fresh tokenize,
and the pass stopping at the screen's last line).

**In the editor.** `CodeEditor::setLanguage(name)` (or `setTokenizer`) highlights its
lines: each `CodeLine`'s run is an `internal::CodeLineText` holding the colour spans of its
line's tokens in the skin's `Colors.CodeEditor.Tokens` (one per `TokenKind`, in
`textColorRegistry()` as `CodePlain` to `CodeMeta`, Tokyo Night's in `setThemeColors()`;
the line's own colour follows `CodePlain`), set when the row is bound, when an edit's pass
changed its line's tokens and in `updateColors()` (a theme edit). New spans mark
`StateChange_Text` alone, so the run is re-coloured and not laid out ("Colour spans in a
text run"). `tests/unit/codeEditorHighlight.cpp` holds the rows to their lines' spans,
and `controltest_code_editor` an opened block scalar to the rows on screen below it, with
no line past the screen tokenized; the `code-edit` bench scene, highlighted, opens and
closes a block scalar every ten frames, and `bench_scaling` holds its counters at
N=10 000 to N=1 000.

## Font fallback

Two mechanisms are both called fallback; they answer different questions.

- **The file fallback** (`SlotRenderer::setFallbackFont`, `m_fallbackFont`,
  "A missing face is drawn in a built-in font" above) is about a *face*: a font whose file is
  missing or unreadable is loaded from the embedded OpenSans instead, as a font of its own
  (`Font::Status::LoadedFallback`). It changes which face a whole run is in.
- **The glyph fallback chain** (`SlotRenderer::setGlyphFallback(face, chain)`, the skin
  config's `"fontFallback"`, freetype-gl's `texture_font_t::fallback`) is about a
  *codepoint*: a run stays in its own face, and a codepoint that face has no glyph for is
  drawn from the first face of its chain that has one, in the same run, atlas and draw.

**The chain.** `setGlyphFallback(face, chain)` sets a face's chain, `""` the default one
that every face without its own takes; `glyphFallback(face)` is the chain a face's fonts
use, less the face itself and repeats (so a face's own chain may be empty, and its own
missing glyph shows). The textured skin sets it from `DefaultSkin.json`:
`"fontFallback": {"default": ["DejaVuSansMono"], "<face>": [...]}`, read by
`TexturedSkin::init` before it loads the default font (`IResourceLoader::setGlyphFallback`,
a no-op on renderers without one). The shipped config's default chain is DejaVu Sans Mono
alone, so the arrows, ✓ ✗ ⚠, ★ and box drawing OpenSans lacks are mono glyphs in
proportional text; DejaVu Sans Mono's own chain is empty. The renderer sets no chain by
itself. A chain changed after fonts are loaded loads the fonts whose chain it changed again
with their owners (`reloadFonts`, which `setTextAA` uses too) and raises
`textLayoutSerial()`, so their runs are laid out again on the next frame.

**One atlas, the run's.** Each chain face becomes, for a font that needs it, one more
`texture_font_t` on the **primary** font's atlas (the same `font_manager_t`'s), at the
primary's size and mode: the coverage size and hinting, LCD's `subpixel_positions`, SDF's
`sdf_spread` and base size. A run is still one `TextRun` with one `FontData`, so
`buildTextDrawList`, the backends' text programs and `text_draws` are what they were.
freetype-gl asks the chain through a callback, `texture_font_t::fallback(fallback_data,
index)` (`SlotRenderer::glyphChainFont`, the font's `GlyphChain`), when
`FT_Get_Char_Index` gives 0 for a codepoint that is not 0: chain fonts are tried in order
and each is made only when the walk reaches it, so a font whose codepoints are all its own
opens none. That is why it is a callback and not a list of fonts: making a `texture_font_t`
loads its null glyph into the atlas, which would move a Latin run's atlas bytes. A glyph
taken from a chain font is kept in the primary's `fallback_glyphs` (and so in
`FontData::glyph()`'s table), `texture_glyph_t::font` naming the font it came from. Only
when no chain face has the codepoint does the primary's own missing glyph show. A chain
font starts with an empty cache, no ASCII warm-up, and is deleted with its primary's
`FontData` (`GlyphChain`'s destructor); #552's idle-flush wait for a font no load owns
applies to the primary as before. Each chain face's file is read into memory once per
renderer and shared by every font using it (`glyphFallbackBlob`, held in
`m_glyphFallbackBlobs` for the renderer's life, so a font made again, at another size or
after every font using it went, reads nothing; `glyphFallbackFilesRead()` counts the
reads), and loaded from memory (`TEXTURE_FONT_MEMORY`), since a file-backed
freetype-gl font opens its file again on every glyph load. A config that names a chain
face whose file is missing reports it (`Glyph fallback font file not found: <path>`), drops
it and fails `init` ("Missing resources").

**Metrics.** The line height and baseline are the run's face's. In proportional text a
chain glyph moves the pen by its own face's advance, and two glyphs of different faces are
not kerned. That needs no check in the walks: `text_buffer_add_char`, `walkPens` and
`layoutSdfText` look a pair up by the previous codepoint in the glyph's own table
(`texture_glyph_get_kerning`), a font's table holds the pairs of its own glyphs only
(`texture_font_generate_kerning`), and a chain font, its primary's alone, is asked only for
codepoints the faces before it lack, so every codepoint a table names is drawn by the font
that holds it (`texture_glyph_get_kerning_glyph`, which compares the glyphs' fonts, says
so outright for two glyphs). A walk over text with chain glyphs costs what it did. Since
the three walks take the same glyphs, `measureText` and `measureCarets` give the drawn
width with chain glyphs as with any other.

**Default-ignorables draw nothing.** U+200B..200D (zero-width space, non-joiner, joiner),
U+2060 (word joiner), U+FE00..FE0F (variation selectors, as in "⚠️") and U+FEFF have no
advance and no glyph slot in every face and mode: `ftgl::utf8_is_ignorable` is the one
predicate, and `text_buffer_add_char` (coverage and LCD), `walkPens` (their measures and
carets) and `layoutSdfText` (SDF) skip such a codepoint before any glyph lookup. It still
takes a caret position (a codepoint boundary), at the same x as the one before it, and it
is the `previous` of the next codepoint, so no kerning pair spans it.

**Terminal cells in a fixed-width face.** A run whose face is `FT_IS_FIXED_WIDTH`
(`texture_font_t::fixed_width`, DejaVu Sans Mono) lays every codepoint in whole cells, as a
terminal's `wcwidth` does, so tables CLI tools pad line up: `gweni::text::cellCount(cp)`
(`include/gweni/text/cells.h`) is 2 for East_Asian_Width Wide and Fullwidth (with the
blocks the UCD defaults to W), 0 for combining marks (Mn, Me) and the ignorables above, 1
for everything else, Ambiguous included. It goes by codepoint whichever face draws the
glyph: ⚡ U+26A1 and ☔ U+2614 take 2 cells though DejaVu Sans Mono draws them one cell
wide. Its range tables (`source/text/cellWidthTable.inc`) are generated by
`tools/gen_cell_widths.py` from the UCD's `EastAsianWidth.txt` and
`DerivedGeneralCategory.txt`, at the Unicode version `cellWidthUnicodeVersion()` names
(18.0.0); the script downloads them or reads `--ucd DIR`, and regenerating an unchanged
version writes the same bytes. `loadFont` sets a fixed-width font's
`texture_font_t::cell_width` to its advance for `0` as that font loads it (a whole pixel
when hinted, the base size's unhinted one in an SDF font, scaled with the run) and
`cells` to `cellCount`. Then `texture_font_cell_place` places each glyph: the pen moves by
`cells*cell_width`, and the glyph's advance box is centred in its cells (a zero-cell
glyph with an advance over the cell before the pen, one without at the pen, so a
combining mark is drawn over its letter), the offset a whole pixel in a hinted font
without subpixel positions, and quantised with the pen to 1/3 px in LCD. A font with cells
is not kerned. `text_buffer_add_char`, `walkPens` and `layoutSdfText` all go through it, so
every caret is a whole number of cells. A font that is not fixed-width has `cell_width` 0
and is laid out by its own advances.

`tests/glyphFallbackChain.cpp` pins the freetype-gl patch (the callback, the borrowed
glyphs' cache and owner, no kerning across fonts, every table's pairs of one font),
`tests/glyphFallbackText.cpp` the chain in `SlotRenderer` in grayscale, LCD and SDF
(Latin text reading no chain file and
drawing as with no chain, a chain glyph being the chain face's image in one run and one
draw, the chain's order, the measures, the shared file, a chain set late),
`tests/skinFonts.cpp` the skin's `"monoFont"` and `"fontFallback"`,
`tests/ignorableText.cpp` the ignorables in every mode, and `tests/monoCells.cpp`
`cellCount`'s table and a box-drawing table in DejaVu Sans Mono at 8 to 24 px (coverage
and SDF) and scale 1, 1.5 and 2, its carets whole cells and its three rules unbroken and
in the same device px in every row, on GL and Vulkan. UnicodeTextDemo shows a symbols line
through the chain, a log table in the mono face whose last row is CJK, and the CJK line,
both drawn from the lazy face below.

### The lazy CJK face

Droid Sans Fallback Full (Apache 2.0, 4 MB: CJK ideographs, kana, Hangul jamo, fullwidth forms) is the last face of the
default chain and of DejaVu Sans Mono's. It is too large to load for every run, so it is
loaded only when a run misses a codepoint it has, and on the web it is not in a page's
download until then.

**The symbol faces** come after it in both chains, lazy the same way: Noto Sans Symbols 2,
Noto Sans Symbols, Noto Sans Math and Noto Emoji (its monochrome outlines), OFL 1.1, from
one google/fonts revision (`GWENI_SYMBOL_FONTS` in `cmake/LazyFont.cmake`, each with its
`OFL.txt` as `resources-lazy/<face>-LICENSE.txt` and its range manifest beside it; an
offline configure takes `-DGWENI_LAZY_FONT_DIR=<dir>` of `<face>.ttf` files, each checked
against its pinned hash). They hold the symbols a terminal shows that no face in
`resources/` has: Claude Code's ⏺ U+23FA, ⏵ U+23F5 and ⏸ U+23F8 (Symbols 2), ⎿ U+23BF
(Symbols), ⧉ U+29C9 (Math) and ✅ U+2705 (Emoji). Together they are 4.6 MB, hence lazy;
after the CJK face, a codepoint it has keeps being drawn by it, and a run with none of
their codepoints reads none of them (`tests/fontRanges.py` holds the manifests, the chain
order and the six codepoints' coverage; `tests/fontFaces.cpp` draws them).

**Outside `resources/`.** `cmake/LazyFont.cmake` downloads the font at configure time from
an immutable AOSP revision, checks its SHA-256 (`cmake/fetchPinnedFile.cmake`; an
existing file with that hash is reused, `-DGWENI_CJK_FONT_FILE=` takes a local copy) and
puts it, its license and its range manifest in `<tree>/resources-lazy/`
(`resources-lazy/README.md`). The examples, the bench and `gweni_unittests` mirror that
directory beside their binaries, and `ResourcePaths::Type::LazyFont` looks there
(`<exe dir>/resources-lazy/<file>.ttf`), whatever `--resources` says.

**Declared ranges.** A lazy face is declared beside its chain entry, CSS `unicode-range`
style: `"fontFallback"` takes, besides a face name, an object
`{"face": ..., "file": ..., "unicodeRange": "U+0E3F, ..., U+3400-4DB5, U+4E00-9FA5, ..."}`, which the
skin passes to `SlotRenderer::setGlyphFallbackSource(face, file, unicodeRange)` (parsed and
checked there, no file opened). `tools/gen_font_ranges.py` writes the ranges from the
face's Unicode cmap with Python's standard library (no fonttools), glyph 0 and non-scalar
codepoints left out, into `resources-lazy/DroidSansFallbackFull-ranges.json`;
`tests/fontRanges.py` (`font_ranges`) checks it against FreeType and requires the skin
config to declare the same string. `glyphChainFont` skips a link whose ranges do not hold
the missed codepoint before it looks its file up, so a miss outside them (a codepoint no
face has, U+10FFFF) never opens, reads or fetches the face.

**Native: read on the first miss.** The first miss inside the ranges reads the file into
the renderer's blob and makes the chain font, as for any chain face; Latin text and misses
outside the ranges read nothing (`tests/cjkFallback.cpp`).

**Web: fetched once a run that misses it is shown.** In a page the directory is copied
beside the page and is in no `.data`, so a page that shows no CJK downloads nothing. A miss
inside the ranges whose file is not in the page's file system is pending
(`SlotRenderer::lazyFacePending`): the chain callback returns
`TEXTURE_FONT_FALLBACK_PENDING`, and freetype-gl gives the font's notdef
(`texture_font_t::fallback_pending`) and keeps the glyph nowhere, as `FontData::glyph()`
does not either, so the codepoint is asked for again once the face is there. The run laid
out with it waits (`m_lazyPendingRuns`, by text id), and `flush()` starts the fetch
(`fetchShownLazyFaces`, `fetch()` of `resources-lazy/<file>` relative to the page, the
bytes written to the page's file system) only once a waiting run is shown, once per path
per session. A run culled wholly outside its clip box (scrolled out of view) does not count
as shown either. Shown, not laid out: the render walk lays out a hidden control's text too
(`Text::update` draws the run and then hides it), so with `--eager-pages` the demo shell's
hidden UnicodeTextDemo page measures and lays out CJK at start-up but fetches nothing
until it is shown (`cjkshell` opens `OpenGLCore.html?eager-pages` to check this).
The default lazy shell builds the page only when it is shown.
The fetch's end (`gweni_lazy_face_arrived`, told to every live renderer) loads
again the fonts whose chain names the face (`reloadFonts`), which raises
`textLayoutSerial()` once, and the canvas lays the whole tree out again with the glyphs. A
failed fetch is one log line (`Glyph fallback font could not be fetched: <path>
(<why>)`), the face is skipped from then on and never fetched again, and what drew as the
notdef draws as the font's own missing glyph, the same image. `lazyFaceFetches()`,
`lazyFaceArrivals()` and `lazyFaceFailures()` count them (0 natively), and ControlTest's
`gweni_web_glyph_fallback()` reads them with the window renderer's serial;
`tests/web/interactive.mjs`'s `cjk`, `cjkfail`, `cjkshell` and `nocjk` checks hold the
fetch to this, and `web_site_smoke` (`tests/web/site.mjs`) fails on a request for the
package from any page that shows no CJK and requires the gallery at UnicodeTextDemo to
fetch it once.

**Captures preload.** A capture must not draw what depends on a fetch's timing, so the
apps' capture modes and `gweni_unittests` read every chain face before the first layout
(`SlotRenderer::preloadGlyphFallbacks()`, the bytes only: no font or atlas is made, so a
preload changes no pixel). In a page, `pre.js` first fetches the lazy package's faces
(`Module.gweniLazyFiles`, generated by `page.cmake`) into `/resources-lazy` before `main`,
for a run that may be a capture or a page made with `gweni_web_page(<target>
PRELOAD_LAZY)` (`gweni_unittests.html`); a file the runner mounted there is left as it is.
`pre.js` cannot know before `main` which of the apps' many flags make a capture, so it
takes any argv with a flag the interactive window does not take (`--control`, `--demo`,
`--size`, `--scale`, `--resources`, `--renderer`, `--loop`, `--stats-overlay`,
`--depth-view`, `--verify-layout`, `--verify-idle`, `--eager-pages`) for one: a window
misread is only an early download, while a capture misread would exit 2
(`web_controltest_shot_no_headless`, a `--shot` without `--headless`).
A face that does not load makes a capture degraded (exit 2).

**A full atlas.** A 1024² SDF atlas holds about 250 CJK glyphs at the 48 px base size. A
font reserves its face's missing glyph (`texture_font_t::notdef`, glyph index 0) before its
first glyph past ASCII, while the atlas has room for it; a glyph that then finds no room,
its own or one a chain font would lend on the shared atlas (`texture_atlas_t::failed_regions`
tells that from a glyph with no image), goes into the font's `unfit` list, is drawn as the
notdef from then on and is never rasterised again. `texture_font_t::atlas_full` tells
`SlotRenderer::fontAtlasFull`, which counts them (`glyphsOverAtlas()`) and logs the atlas's
first one: `Font atlas full (<face>, <mode>, <px>, <W>x<H>): glyphs that do not fit draw as
the missing glyph, from U+XXXX` (`tests/cjkFallback.cpp` fills an SDF atlas with 600
ideographs). An LCD font's other subpixel phases (1 and 2) are not unfit when they find no
room: that lookup gives NULL, as before, and the layout draws the codepoint's phase 0 image
on the pixel below (`tests/lcdPhaseAtlasFull.cpp`). There is no atlas growth.

## Rich text: faces, metrics, `text::RichLayout` and `RichText`

One paragraph of text in several styles (bold, italic, inline code, a colour, a link)
wraps as a whole: the layout is headless data (`text::RichLayout`), drawn by one control
(`controls::RichText`) with a text run per piece and a slot list for what is not text, and
selected through a model its container holds (`text::SelectionModel`). It is the layer the
Markdown view, the log view's wrapped rows and a highlighted code view build on.

**Real faces, from a family table.** `Font` has `bold` and `italic`, both in `==`, `!=` and
`std::hash<Font>`, and both in the atlas keys: the coverage key is `(face, px, bold,
italic)`, the SDF key `(face, bold, italic)`. A font's `facename` is a family's name or a
face file's: `IResourceLoader::setFontFamily(name, FontFamily)` (`SlotRenderer`'s) maps a
family to its regular, bold, italic and bold-italic face files, and
`SlotRenderer::fontFaceName(font)` picks the file of its `(bold, italic)`. The textured skin
reads the table from the skin config's `"fonts"` object:

```json
"fonts": {
    "OpenSans": { "regular": "OpenSans", "bold": "OpenSans-Bold",
                  "italic": "OpenSans-Italic", "boldItalic": "OpenSans-BoldItalic" },
    "mono":     { "regular": "DejaVuSansMono", "bold": "DejaVuSansMono-Bold",
                  "italic": "DejaVuSansMono-Oblique", "boldItalic": "DejaVuSansMono-BoldOblique" }
},
"monoFont": "mono"
```

so the skin's default font (`OpenSans`) draws Open Sans 1.10's static Bold, Italic and Bold
Italic (`resources/OpenSans-*.ttf`, under the family's `OpenSans-LICENSE.txt`), and `mono`,
the skin's `monoFont`, DejaVu Sans Mono 2.37's four faces (`resources/DejaVuSansMono*.ttf`,
from Debian's fonts-dejavu-core and -extra), so a terminal's bold and italic cells are
in the bold and oblique faces. A style the family has no face for,
or whose file is missing, draws the family's regular face, and the renderer prints one
line per such face the first time a font asks for it (the built-in OpenSans only when the
regular file is missing too, "A missing face is drawn in a built-in font"). A missing
style is not a missing resource: a capture still exits 0. Nothing is emboldened or slanted
on the CPU or in the shader (freetype-gl's `markup.bold` stays 0): bold is the bold
file's glyphs. A face's glyph fallback chain ("Font fallback") is its family's, whichever
style draws it. `tests/fontFaces.cpp` pins each style's file and pixels at coverage and
SDF sizes and scales 1 and 2, on GL and Vulkan, and the one line of a missing face.

**Font metrics and one baseline.** `renderText` places the top of a run's line box, so a
line of several fonts needs each font's ascender to share a baseline.
`renderer::Base::fontMetrics(font)` gives the `ascender` (line top to baseline),
`descender` (`lineHeight - ascender`) and `lineHeight`, in whole canvas units, the same at
every canvas scale, like `measureText`: `SlotRenderer` reads them from the measure font at
`font.size` (an SDF one as `layoutSdfText` places its baseline, `roundf(ascender*px/48)`; a
coverage or LCD one as `text_buffer_add_char` truncates the pen, `floor(ascender)`), and
the baseline `renderText` draws is the device row of `pos.y + ascender`,
`snap(pos.y + ascender)`, at every scale (`tests/fontMetrics.cpp`, scales 1, 1.25, 1.5 and
2, coverage and SDF, GL and Vulkan). At a scale other than 1 the run is drawn from another
font (at `px`, often SDF), whose own whole-pixel ascender is not the scale times the
measured one, so `renderText` moves the run by whole device pixels to put its first
baseline on that row: without it each font's run landed its own fraction of a unit off,
and a RichText line's mono code sat 2 device px above its text at scale 2. At `px ==
font.size` it is the measured font and nothing moves, so scale 1 draws as before.
`TextRun::position` holds the moved origin, so a run moved to an origin whose baseline
rounds the other way is still byte for byte a fresh layout. `renderer::Base`'s default derives them from
`lineHeight()` (StubRenderer's, `tests/unit/fontMetrics.cpp`). A control asks through
`Base::measureFontMetrics`, counted in `measure_calls` with the other measures.

**`text::RichLayout`** (`include/gweni/text/richLayout.h`) takes spans (`RichLayoutSpan`:
text, font, a url flag, padding) and gives lines (`RichLine`: top, height, baseline, width,
the paragraph bytes it covers) of positioned pieces (`RichPiece`: one span's run on one
line, its text, its line-box top-left `pos`, width, carets and font metrics), measuring
through a `RichMeasure` (a control's `Base::measureCarets` and `measureFontMetrics`).
`setSpans` measures each span's `'\n'`-free segment once; `breakLines(width)` breaks the
measured spans with no measure but of a piece that starts inside its span (measured on its
own, so a piece's width and carets are what it draws), so a new width measures almost
nothing. A line breaks at a `'\n'`, after a run of spaces, and in a url span after `/`,
`-`, `?`, `&` or `=`; a word goes on the line if it fits to its last visible character,
else on the next line, and a word wider than the width breaks at any codepoint, filling its
line first; the spaces ending a line take no width and are in no piece, a span's leading
spaces after an open line's last word hanging past the edge with them (never a line of
their own). A line's baseline
is its pieces' largest ascender, each piece's top at `baseline - ascender`, its height
reaching the largest descender. Kerning across a span edge is lost. `tests/unit/richLayout.cpp`
pins the breaks, the shared baseline across sizes, empty spans and a span ending mid-word.

**`controls::RichText`** is one paragraph, with no children: `setSpans`, `setSpan`,
`setSpanText`, `appendSpan` (`RichSpan`: text, a style of `Bold`, `Italic`, `Code`, `Strike`,
`Underline` combined, a colour, a url). A Bold or Italic span takes its family's face of
that style at the paragraph's font size, a Code one the skin's mono face at that size with
`CodePadding` (3) either side; a span's colour is its own, the skin's `Label.Default`, or a
link's `RichText.Link`. It is as wide as its text on one line and, in its Y pass, as high
as its lines at the width its X pass gave it (the measures kept across widths, so a width
change re-breaks only). The textured renderer draws a text run per piece at `z+1` (a piece
per colour, since `renderText` bakes the draw colour into its glyphs), and a variable slot
list that follows the pieces, as the plot histogram's does: each code piece's background
(`RichTextCode`) at `z`, each underline (a link's included) and strikethrough, icon kind 6
rules in the piece's colour, at `z+2`, then the selection's rects at `z+1`, behind every
glyph (glyph i of a run sits at `z+1+(i+1)/(n+1)`) and last, so a selection change shifts
no other slot. It keeps what it drew in each run and slot and draws again only what
differs, so a changed span or a new width writes that paragraph's runs and slots alone,
and a settled frame nothing (`depthLayers()` 3).

**Links.** A link is a run of consecutive spans with one url, hovered whole: its spans in
`RichText.LinkHover` with the `cursor::Finger` cursor (CSS `pointer` on the web), `Beam`
over the rest of the text, marking `StateChange_Text` so only those runs and underlines are
drawn again. A press and a release on the same link, with nothing selected between them,
call `onLinkClicked` with the url in `info.string` and the link's first span in
`info.integer`; gweni opens nothing, the app routes the url. The theme names
`RichTextCode`, `RichTextSelection`, `RichTextLink` and `RichTextLinkHover`, so the theme
editor shows them.

**The selection model.** `text::SelectionModel` (`include/gweni/text/selectionModel.h`) is
an anchor and a focus, each a `SelectionPosition`: a block path (the block's index in its
parent's blocks, from the outermost; empty for a lone paragraph) and a byte of the block's
shown text. Positions order by path, a block before the blocks inside it (`{1} < {1, 0} <
{2}`), then by byte; `range(block, length, bytes)` gives a block its part (the start block
from the start, the end block to the end, a block between them whole), and `serial()` moves
on each change. The outermost container holds it: a lone `RichText` its own, a document its
blocks' (`setSelectionModel(model, path)`, then `selectionChanged()` on each block whose part
changed). The container hit-tests: `RichText::positionAt(local)` is the byte nearest a
point (the line whose box holds its y, the nearest caret on it, a mark kept with its base),
so a drag across blocks is the container's, with no capture handed between paragraphs. A
paragraph draws its part as one rect per line (`selectionRects()`), a selected line break
widening it by `breakSelectionWidth()`. On its own a RichText selects with the mouse and
keys: a press puts both ends at the byte under it (Shift moves the focus alone), a drag
extends it, a double-click selects the word, blank run or punctuation run under it
(`text::wordAt`), Ctrl+A everything, Ctrl+C copies the selected text as shown through
`platform::setClipboardText`, and Escape clears it; it takes the keyboard focus on a press
and is no Tab stop, and new spans clear its own selection. `tests/unit/selectionModel.cpp`
and `tests/unit/richTextSelection.cpp` pin the model and the paragraph's selection;
`controltest_rich_text` (and `_vulkan`) runs RichTextDemo through a span edit, a new width,
a link's hover and click, a drag, a double-click and Ctrl+A, each held to the paragraph.

## Markdown: the block model, the diff and `MarkdownDocument`

A Markdown text (CommonMark 0.31 with GFM tables, strikethrough and autolinks) is shown as
a column of block controls that `setMarkdown` keeps across edits, so a live preview's
keystroke lays out and redraws the block it changed. The parse and the diff are headless
data (`include/gweni/text/markdown.h`), the controls `controls::MarkdownDocument` and
`controls::MarkdownView` (`controls/markdownDocument.h`, `controls/markdownView.h`).

**The block model.** `text::parseMarkdown` runs md4c (0.6.0, plain C, MIT, from vcpkg in
every tree, wasm32 included; only `source/text/markdown.cpp` includes `<md4c.h>`) and
builds, from its SAX callbacks, the document's top-level `MarkdownBlock`s: a `Paragraph`
or a `Heading` (level 1..6) holds `MarkdownSpan`s (text, the style bits `Bold`, `Italic`,
`Code`, `Strike`, a link's url, an image's alt text and src), a `CodeBlock` (fenced or
indented, its language) and an `Html` block their text verbatim, a `List` (ordered, its
start and delimiter or bullet, tight or loose), `ListItem`, `Quote`, `Table`, `TableRow`
(the header row first, each column's `Align` on the table) and `TableCell` their children;
a `Rule` holds nothing. A tight list item's text, which md4c reports with no paragraph,
gets an implicit `Paragraph`, so a container holds blocks only. What is shown as text: an
entity decoded (the numeric ones and 35 common names; another name as written), a soft
break as a space, a hard break as `'\n'`, raw HTML (a block or inline) as it was written,
a bare URL autolink without the trailing `?!.,:*_~` GFM leaves out (md4c keeps a `.`; a
`<...>` autolink keeps them, told apart by the `<` just before its text in the source),
`www.` given `http://`, an e-mail `mailto:`; footnotes and task lists are not enabled, so
their syntax is text. A NUL byte is U+FFFD everywhere, replaced in the input before md4c
sees it (which copies it raw, twice, into a code or HTML block). Quotes and lists nest
`MarkdownMaxNesting` (32) deep at most: one deeper is no block of its own, its blocks (a
tight item's text a paragraph) going into the deepest container kept, so the model, its
hashing, the diff and the controls built from it all recurse a bounded depth: 1 KB of `>`
was enough to overflow the browser's stack in `Base::getCanvas()`, and 20 KB natively.
Each block's `hash` is FNV-1a over its type, attributes, content and
its children's hashes, over fixed-width fields, so two blocks with one hash are taken to
be the same block, at any position and on every target (`tests/unit/markdownBlocks.cpp`
pins its values, on wasm32 too).

**The diff.** `text::markdownDiff(old, now)` gives each new block a `MarkdownBlockMatch`:
`Kept` (an equal hash: the common prefix and suffix, then a longest common subsequence of
the middle by hash, run only while the middle is at most `MarkdownDiffLimit`, 2^20,
old-times-new blocks; then a block left over whose hash an old one left over has, the
first such in order, through a map of each hash's old blocks, so the pass is linear and a
swap or a move keeps both), `Changed` (paired in order within each gap between two
in-order matches with an old block of its type: its control is kept and given the new
content, and a container's children are diffed the same way) or `New`. An old block no
entry names is gone. So an edit inside a nested list's item is the top list Changed, its
items Kept but the one holding the nested list, that list Changed and the edited item's
paragraph Changed (`tests/unit/markdownDiff.cpp`).

**The document.** `MarkdownDocument` is an `internal::MarkdownColumn`: its blocks stacked
top to bottom, each owner-placed (`Placement::Owner`), as wide as the column less its
padding and as high as it asks to be there, the skin's `MarkdownBlockSpacing` between two
(`MarkdownTightSpacing` between a tight list's items). Widths are placed in the X arrange
and y and heights in the Y arrange, before the blocks are arranged, so a block that keeps
its height lays out alone, and the blocks below one that grew are moved, which does not
dirty their subtrees ("Which controls a pass enters"); their slots are still written,
since vertices hold device positions. `setBlocks` applies the diff: a Kept block's control
is untouched, a Changed one's `MarkdownBlockControl::setBlock` gets the new block, a New
one is built, a gone one is hidden at once and deleted with the next delayed deletes (it
may be the RichText whose link click called `setMarkdown`), and the controls are put in
the blocks' order among the children by moving only those out of a longest run already in
order, so an insert renumbers the z of the inserted block alone. The same text again does
nothing at all, and a text parsing to the same blocks lays out nothing. The blocks:

- a paragraph, a heading, a table cell and raw HTML are an `internal::MarkdownText`, a
  `RichText` of the block's spans (an image among a paragraph's text is its alt text, or
  "image", on a `RichSpan::Placeholder` span, drawn on the `MarkdownImagePlaceholder`
  surface); a paragraph that is one image is an `internal::MarkdownImage` ("Images whose
  bytes arrive later", below), and so is a table cell that is one image, in its cell; a heading is bold at `headingSize(level)`, the
  skin's `MarkdownHeading1..6` (24 to 12) scaled by the body font's size over 11, so the
  large ones are SDF text and the body coverage; inline code is drawn on `MarkdownCode`;
- a rule an `internal::MarkdownRule` (an icon kind 6 rule, `MarkdownRule`'s colour);
- a quote an `internal::MarkdownQuote`, a column of its blocks right of a bar
  (`MarkdownQuoteBar`), nested as deep as the text;
- a list an `internal::MarkdownList`, a column of `internal::MarkdownListItem`s, each a
  column of its blocks `MarkdownListIndent` in, its marker a MarkdownText right-aligned
  `MarkerGap` before them on their first line: the number from the list's start and its
  delimiter, or a bullet by the list's depth (U+2022, U+25E6, U+25AA); an item inserted in
  an ordered list renumbers the ones after it;
- a code block an `internal::MarkdownCodeBlock`: the code in `codeFont()` (the skin's mono
  face at the body size) on `MarkdownCodeBlock`, `Padding` in, coloured by
  `setCodeHighlighter((language, code) -> spans)` when the document has one (spans that do
  not make up the code show plain; none ships). By default it scrolls sideways in an
  `internal::MarkdownCodeScroll`, one line per line of code, the block taller by
  `ScrollBarThickness` when the code is wider; a vertical wheel over it goes on to the
  page. With `setCodeWrap(true)` the same text control is the block's own and wraps;
- a table an `internal::MarkdownTable`, a grid of MarkdownText cells, the header row's bold
  on `MarkdownTableHeader`, `Border` lines (`MarkdownTableBorder`) round and between them,
  each column as wide as its widest cell on one line when they fit and narrowed by
  `splitColumns` otherwise (a column under an even share keeps its width, the rest share
  what is left in proportion), its cells then wrapping; a cell narrower than its column is
  placed by the column's alignment. A cell keeps its control by its row and column, so an
  edited cell is the only one measured again. The grid is drawn from the column and row
  edges its arrange works out, so an arrange that moves them marks the table
  (`StateChange_Background`) even when its bounds stay, and its renderer rewrites the
  slots of the lines that moved (`tests/markdownTableEdit.cpp`: an edited table draws
  what the text built fresh draws).

**Width and height: hosting a `MarkdownDocument`.** The document is laid out at the width
its parent gives it, and its preferred height, worked out in the Y pass from that width,
is its blocks' heights and the spacing; its preferred width is its widest block's on one
line. It is docked Top by default and needs no ScrollControl and no canvas-wide state:
fonts come from the document (`setFont`, else the skin's), sizes from its skin's
`Metrics`, and the selection is its own. So a host gives it a width in its X arrange and
reads its preferred height in its Y pass, as a log view's row (#557) will. Like
`layout::Flow`, a Y measure before this pass's X arrange (a ScrollControl measuring its
content first) enters no block and keeps the last height.

**`MarkdownView`** is a document in a vertical ScrollControl whose bar always shows,
disabled while the document fits (a stable gutter: a bar that came and went with the height
would change the width the document is laid out at, costing a second pass). Its preferred
height is its requested height alone (`sizedByRequest(Y)`): a ScrollControl measures its
content before laying it out, so the document's height there is one width late, which
`--verify-layout` reports; a host that wants the content's height uses a
MarkdownDocument. Its `onLinkClicked` forwards the document's, which forwards every
block's: one `(url)` callback, `info.control` the view (the document's, the document),
gweni opening nothing. A document's blocks come from `setMarkdown` alone (its column's
`setBlocks` is private there), which keeps the text, the paths and the selection in step.

**The theme.** The surfaces `MarkdownCode`, `MarkdownCodeBlock`, `MarkdownQuoteBar`,
`MarkdownRule`, `MarkdownTableHeader`, `MarkdownTableBorder` and `MarkdownImagePlaceholder`
are in `tokyonight::surfaceRegistry()` (the theme editor's rows), the links take
RichText's `RichTextLink`/`RichTextLinkHover`, and the sizes are `skin::Base::Metrics`
a theme's `"metrics"` sets (`MarkdownBlockSpacing`, `MarkdownTightSpacing`,
`MarkdownListIndent`, `MarkdownHeading1..6`): spacing is read as a column lays out, and a
list item's indent and a heading's size are applied again in `updateColors()`, so
`ThemeEditor::applyToCanvas(canvas, true)` shows a change (`tests/unit/markdownView.cpp`).

**Images whose bytes arrive later.** An app shows a document long before its images'
bytes are there (the dashboard fetches `attachment:N` over HTTP after laying the text
out), so an image is a `gweni::ImageHandle` (`include/gweni/imageHandle.h`) the app fills
in, shared (`std::shared_ptr`) by every block and document showing it.
- *Its life:* `None` (made by the app, nothing known), optionally `Sized` (`setSize(w, h)`:
  the dimensions, from the app's metadata), then `Bytes` (`setBytes`: an encoded PNG or
  JPEG, its header read by `imglib::probeImage`, whose width and height replace the size;
  bytes that are neither fail the handle) or `Failed` (`setFailed`: the bytes dropped).
  A failed handle may be filled in again. A call that changes nothing notifies nothing.
  The handle holds the bytes and decodes nothing: each block's renderer decodes them as
  its `ImagePanel` loads them (`setImageData`, the image pages of "Images from memory"),
  so a handle needs no renderer and outlives any canvas.
- *Its watchers:* an `ImageHandle::Watch` (a function and the handle, held) is called
  after every change. A deleted or reset watch unregisters itself, from inside a
  notification too, where a watch deleted by an earlier one is not called and one made is
  first called on the next change; a notification keeps the handle alive even when a call
  deletes every watch holding it (`tests/unit/imageHandle.cpp`).
- *The resolver:* `MarkdownDocument::setImageResolver((url) -> handle)` (and
  `MarkdownView`'s) is asked for a paragraph that is one image (`![alt](src)`, spaces
  aside; `internal::MarkdownImage::isImageParagraph`), and for a table cell that is one
  (`isImageCell`), when its block is built or its source
  changes, and for every image shown when a new resolver is set, once per source
  whatever it answers (a null answer is not asked for again on a Changed match or a new
  font). No resolver, or a null handle, keeps the alt text. A block the diff keeps keeps its handle, its look and its
  texture; one Changed with the same source keeps its handle (only its alt text set); a
  paragraph turned from an image into text or back is built anew
  (`MarkdownBlockControl::shows`).
- *The block's looks:* `Alt` (no handle, nothing known, failed: the alt text on its
  placeholder, as a paragraph draws it, so a failure writes nothing), `Box` (the size: a
  box of the image's size, one image px a unit, scaled down to the block's width keeping
  its aspect, `MarkdownImage::boxSize`, on `MarkdownImagePlaceholder`, the alt text inside
  `AltInset` in on no placeholder of its own), `Image` (the bytes: an `ImagePanel` in that
  box, Stretch, the alt text emptied, so a selection through it copies nothing of it:
  shown with no spans, it holds no slot and lays out the same whether the block was shown
  all along or shown after it was filled in while hidden (`controltest_hide_show_each`);
  bytes the renderer cannot decode draw its missing image there). The bytes are loaded at
  a longest side of at most `MarkdownImage::MaxImageSide` (2048 image px, the largest image
  page), so a wider screenshot is reduced through its mip chain instead of failing; the
  panel loads them again whenever the handle it shows is another one or its serial moved
  (a serial counts one handle's changes, so two handles filled once each have the same).
  A notification that changes the look or the box calls `invalidate()` and marks the
  background of that block alone, so the next layout enters it, its ancestors and the
  blocks below it (moved, their subtrees not entered) in one pass
  (`tests/unit/markdownImage.cpp`, `--scenario markdown-images`).
- *Between frames:* the app fills a handle in from the UI thread outside
  `renderCanvas()` (a fetch's completion posted with `Canvas::post`, an animation, input):
  the notification marks layout, which belongs to the update phase. A fill made while a
  `RenderWalkScope` is open is still applied, but `controls::noteRenderWalkCall` reports it
  as a tree change in the walk is (one stderr line, `ImageHandle <operation> (rendering
  <Type>)` in `renderWalkMutations()`), and ControlTest exits non-zero on it.
- *A click:* in the `Image` look the block takes the mouse over its box (its alt text none, the
  cursor `Finger`); a left press there holds the mouse (`MouseFocus`) and its release over the
  box calls `MarkdownDocument::onImageClicked` with the source in `info.string` and the block in
  `info.control` (its `getHandle()` the bytes, for an app's viewer); a release off the box, or a
  press on an image not shown yet, calls nothing (`tests/unit/markdownImage.cpp`).
- *In a table:* an image cell's `MarkdownImage` (`MarkdownTable::getImage`, and
  `getCellControl`, what a cell shows) is measured and placed as a text cell is: its
  natural width is the image's, so side by side images share the table's width as wide
  text does (`splitColumns`), each scaled down to its column's room keeping its aspect,
  the row as tall as its tallest box. The cell's `MarkdownText` is kept, hidden and empty
  (no slot, nothing copied); a selection through the table copies the image's alt text in
  its place. A cell turned to text gets its text back and its image deleted; one turned to
  an image gets a new one (`tests/unit/markdownImage.cpp`).
- *v1's limits:* an image among a paragraph's or a cell's text keeps its alt text (drawing it inline
  needs inline boxes in `text::RichLayout`), and an image link's url is on its alt text
  only.

MarkdownDemo's reference document has three: attachment:1 (a 1600x120 PNG, scaled down
to the view) given its size in the demo's second frame and its bytes in the third,
attachment:2 (a JPEG) its bytes in the third with no size first, attachment:3 failed in
the second. The schedule counts the demo's update phases in an animation, never time, so
every capture, a `--stats` run's frozen clock included, sees the same frames, and each
capture's three settle frames show the settled images (`pauseDelivery()` and `deliver()`
let the scenario make the steps one a frame).

**Selection across blocks.** The document holds one `text::SelectionModel` and gives every
text it shows the model and its path in reading order (`getSelectables()`): a block's path
is its index in the document's blocks and in each block holding it; a list item's marker
is `{item..., 0}` and its blocks `{item..., 1+j}`, a table cell `{table..., row, column}`,
a code block's text the block's own path. A press in a text puts both ends there (RichText's
own handling, on the shared model); a drag goes on into whichever text is under the mouse
(`positionAt`: the text over the point, else the nearest across on its line, else the start
of the first text below it), a double-click selects a word, Ctrl+A everything and Escape
clears (RichText's `selectAll`, `clearSelection` and `copySelection` are virtual, and a
Markdown text hands them to its document). After each change only the texts whose part of
the selection changed are marked (`selectionChanged()` compares each text's range with the
one it was last told). Ctrl+C copies `getSelectedText()`, what is shown as plain text: each
text's selected part, a tab between two cells of a row (an empty cell inside the selection
keeps its tab), a space between a list marker and its item's first text, a newline between
any other two texts (so an empty item's marker is on a line of its own). Across
`setMarkdown` each end of the selection, a collapsed caret's too, stays on the control of
the text it was in, at that text's new path, its byte clamped to the new text and moved
back to the start of its code point, so an edit of another block or one
inserted above keeps the selection; it is cleared when the block an end is in goes
(`tests/unit/markdownSelection.cpp`). The paths are `(block path, char)`, which a log
view's row maps to its `(item, char)`.

**Tests.** `tests/unit/markdownBlocks.cpp`, `markdownDiff.cpp`, `markdownDocument.cpp`,
`markdownCodeTable.cpp`, `markdownView.cpp` and `markdownSelection.cpp` are headless.
`controltest_markdown` (and `_vulkan`, `controltest_verify_layout_markdown`) runs
`--scenario markdown` on MarkdownDemo, the checked-in `resources/MarkdownDemo.md` in a
MarkdownView: an edit of the first paragraph keeps every control, lays out in one pass
entering no more than the paragraph and its ancestors (and the inner panel and the
document once more, as the view measures its content again), renumbers no z and writes
the paragraph's slots alone; one that makes it taller only moves the blocks below; an
unchanged `setMarkdown` writes and lays out nothing; a drag across a paragraph, the lists,
the code block and the table copies the expected plain text, which an edit of another
block keeps selected; a link click reaches the demo; and the code block scrolls sideways
and wraps.

## Item selection data

`controls::ItemSelection` (`controls/itemSelection.h`) is headless selection data for
virtual views. It holds the app's stable `uint64_t` keys in an unordered set, with
optional anchor and focus keys (all key values, including 0 and `UINT64_MAX`, are valid).
`SelectionMode::Single` is the default; `Multiple` allows toggles, inclusive ranges and
select-all. `getSelection()` returns the unordered membership, and `contains(key)` is
an average O(1) lookup for a pooled row. `setSelection(keys)` accepts keys in order:
the first becomes the anchor and the last the focus, duplicates ignored; Single keeps
only the first. Returning to Single keeps the selected focus, else the selected anchor,
else the lowest selected key.

There are no events or input/render dependencies in the model. A view calls `select`
for a plain click or navigation, `toggle` for Ctrl+click, `extendTo` for Shift+click
or Shift+navigation, and `selectAll` for Ctrl+A. Their boolean result reports a
membership change, allowing the view to update the look of its pooled rows and fire
one user event. Moving the focus or anchor alone returns false; toggling a key off
keeps it as both ends, so Shift can start there. `setSelection` and
`setSelectionMode` notify nothing.

An operation borrows an `Order`: its visible count and the app's `key(index)` and
`indexOf(key)` callbacks, matching `VirtualListReorder`'s key scheme. An absent/hidden
key maps to `NoIndex`. No order is cached, so a range uses the current visible order
even after sorting or inserting/removing items above it. A range replaces membership
unless `additive` (Ctrl+Shift) is requested, keeps the anchor, and moves the focus.
A hidden anchor falls back to the visible focus, then the target; a hidden target
does nothing. Select-all replaces membership with the current visible keys and keeps
visible ends, using the first key for either missing end. In Single mode toggles
and ranges select one key, and select-all does nothing.

Filtering, collapsing and scrolling do not remove hidden selections. On an actual
model deletion, the owner calls `erase(key)` (which also clears either end on that
key) or replaces the selection. Ordinary clicks and toggles ask no order at all;
ranges visit only their interval and select-all visits every visible key. Replacing
membership also releases the previous keys.

**In DataTable's source mode** (`DataTable::setSelectionMode(SelectionMode::Multiple)`)
the table holds one `ItemSelection`, keyed by the app's ids (`setItemKeys(keyOf,
indexOf)`, or the item index without them, in which case `setItemCount` drops the
keys past the new count). A row press calls `select`, `toggle` with Ctrl, `extendTo`
with Shift (additive with Ctrl+Shift) over the items in order (`itemOrder()`); the
row keys move from the focus, `select` plain and `extendTo` with Shift; Ctrl+A is an
accelerator the table adds only in Multiple, which `AccelOnlyFocus()` keeps to the
focused table. When membership changed the table sets each pooled row's look from
`contains(key)` (`Selectable::setSelected` marks only a row whose look changed) and
fires `onSelectionChange` once, with the focus's item; a row bound later takes its
look the same way (`bindRow`), so the set follows a sort (the app's reorder and
`rebind()`) and a scroll. `getSelection()`, `setSelection(keys)` and `deselectKey`
are silent; `getSelectedItem()` is the focus's item if selected, else the anchor's.
Single, the default, is the item selection it was, the model unused
(`tests/unit/dataTableMultiSelect.cpp`).

**In TreeTable** the keys are the `NodeId`s (the table sets `setItemKeys` over
`nodeForItem`/`itemForNode` itself) and the item order is the shown order, so a
range runs through expanded children and, sorted, in the order shown. A placeholder
row's key, `NoNode`, is the table's unselectable key (`DataTable::setUnselectableKey`):
a click on it selects nothing, a row key passes over it and a range or Ctrl+A leaves
it out. In Multiple the single node (`m_selectedNode`) stays `NoNode`, so none of
Single's moves runs: a collapse leaves a hidden selected child selected, with no
event, and an expand shows it selected again; a node removed (`removeNode`,
`resetChildren`, through `eraseRecords`) leaves the set, firing `onSelectionChange`
once. `getSelectedNode()` is the selected focus, else the selected anchor; Right,
Left, Return and `*` act on the focus. Back to Single, the node the model keeps
(the focus, else the anchor, else the lowest id) is the selection, hidden or not
(`TreeTable::getSelection()` is it in Single)
(`tests/unit/treeTableMultiSelect.cpp`).

**In VirtualList** the selection is off by default, so no row stays selected and a
default row still takes the focus, as before. `setSelectable(true)` or
`setSelectionMode(mode)` turns it on: the list holds an `ItemSelection` keyed by
`setItemKeys(keyOf, indexOf)` (the index without them, which `insertItems` and
`removeItems` do not shift, and `setItemCount` drops the keys past a smaller count),
adds Ctrl+A (`AccelOnlyFocus()` is true only while selection is on, so LogView's own
accelerators are as they were) and takes the keyboard focus and the Tab stop from
its pooled rows (each row it took them from gets them back when it is turned off).
A default row's press, or a factory row's call to the public `rowPressed(row)`,
selects as DataTable's rows do, then fires `onItemPressed`; Up, Down, PageUp,
PageDown, Home and End move the focus, Shift extending. A row that is a `Selectable`
is set selected from the set before the binder runs (`syncRowSelection`) and after
each user change (`syncSelectionLooks`), and a binder may read `isItemSelected()`.
`getSelectedKeys()`, `setSelectedKeys(keys)` and `deselectKey` are named apart from
the subclasses' own `getSelection`/`setSelection` (CodeEditor, LogView, Terminal)
and fire nothing (`tests/unit/virtualListMultiSelect.cpp`).

**What a gesture costs.** A gesture changes the set, then sets each pooled row's
look from it, so it writes the slots of the rows on screen whose look changed (and
the hover's), whatever the item count; Ctrl+A writes the rows on screen alone,
though the set then holds every key. A key that moves the focus asks for it in
view, which the next layout resolves (one pass, the same as in Single).
`--scenario multi-select` holds VirtualListSelectDemo (a list keyed by its items'
ids, with inserts and removals at its top, ControlTest's `--list`),
DataTableVirtualDemo and TreeTableDemo (each with a "Multiple selection" check box,
`setMultiSelect`; the table keyed by record) to that at 1 000 and 100 000 items,
checking every shown row's look against the app's id for its item, and carries a
set across a sort, edits above the viewport and a scroll; the bench's
`multi-select` scene is its cycle of a click, a Shift range and two Ctrl toggles
(`scaling=local`).

## Reordering by drag and drop

A list's items are reordered, within it or between lists, by dragging them
(`include/gweni/controls/reorderable.h`, issue #613). gweni only reports a drop:
`Reorderable::setOnItemDropped`'s handler gets an `ItemDrop` (the source list, the
item's key, its index there as it drops, the target list and the index it lands
at once it has left the source, SortableJS's `newIndex`), and the app applies it
to its data and shows it (a card moved, `DataTable::setRowOrder`, a vector edited
and `refresh()`). A drop where the item already was is not reported.

**One drag core.** GWEN's `draganddrop` (`source/dragAndDrop.cpp`) carries every
drag, the tabs' and the docks' as before. Its package names, for an item drag, the
list it comes from (`Package::sourceList`) and the item's key (`Package::key`), and
the core takes the list, not the pressed row, as `SourceControl`, so a pooled row
given another item takes nothing with it. It has an explicit `cancel()`; Escape
goes to a live drag ahead of the shown popup and the focus (`input::onKeyEvent`),
its release going nowhere; a release over nothing that takes the package, or where
its target refuses it (`setDropRefused`, the cursor `No`), cancels; an item drag's
list hidden (checked in the update phase) or deleted cancels. A cancel calls no
`handleDrop` and ends the source's drag with `false`. A cancel the release did
not make (Escape, the list hidden or deleted, the item gone) leaves the button
that held the drag down, and its release on that canvas is taken as a drop's is
(`draganddrop::takeCancelledRelease`), so it reaches no control under the mouse:
not a scroll bar's track, not another card's Button with no press of its own; a
left press first (the release lost off the window) forgets it. The move frames redraw
nothing of their own (the old `redraw()` of the hovered control on every move is
gone, which cost a TabStrip drag two controls and a layout pass a move). While a
drag is live the input handler leaves the hover where it is and the core
hit-tests its target itself, so the rows the cursor crosses take no hover look; an
item drag takes the hover from the pressed control as it starts (a pooled row
bound to other items as the list scrolls would look hovered otherwise) and lets
go of the pressed Button with no click; the hover is hit-tested again when the
drag ends. A press on a part of an item (a Label in a card) starts its list's
drag through `Base::dragAndDrop_takesDescendantDrag`, which only a reorderable
`ScrollControl` answers for its inner panel's descendants, so a tab's close button
still drags nothing; a part that took the mouse for a gesture of its own (a
Slider's thumb, a TextBox's selection, a nested scroll bar: `MouseFocus` set and
no Button) keeps it, and its list starts no drag. The item is the one pressed, not
the one under the press point when the mouse has moved 5 units: the core tells the
pressed control of the press (`Base::dragAndDrop_pressed`), where a reorderable
list notes the item's key (`Reorderable::pressedAt`), and the package is made for
that key at its index then (`beginPressedDrag`), so a live insert above it or a
scroll between the press and the move drags the item pressed, and one gone by
then starts no drag. `draganddrop::currentCursor()` is the cursor the core asked
for, since natively `platform::setCursor` does nothing (`platform::setCursorHandler`
replaces what it does, for an app's own window or a test). A drag sets the Normal
cursor as it starts, over whatever cursor the pressed control had set, and a
target hidden under the cursor (itself, or its page as a TabControl leaves it)
stops being the target, and a hidden source list cancels the drag, in the update
phase before the layout (`draganddrop::beforeLayout`), so the looks this hides or
parks are laid out in that frame's one pass; one the layout itself hides is found
after it and left for the next update phase (the canvas has work until then),
and a release before then drops nothing into it.

**`Reorderable`, the part a list owns.** `ScrollControl::setReorderable` gives a
`ScrollControl` (every list is one) a Reorderable, to which it forwards its
`dragAndDrop_*` hooks; without one each hook is `Base`'s, so a `ScrollControl`
an app drags with `dragAndDrop_setPackage` or drops onto keeps GWEN's drag and
drop; a Reorderable replaced or taken away while it is the drag's target has the
core find the target again at the resting cursor in the next update phase
(`draganddrop::targetChanged`), so the new one is entered. An adapter subclass says what the items are: `itemCount`,
`keyAt`, `indexOf` (`NoItem` once gone), `gapAt` (the gap nearer a point of the
panel, by the half-height rule), `gapPosition`, `itemRect` and `itemAt`, all from
the list's geometry, never a hit test. The rules: a list takes its own items while
`setReorderWithin` (and the adapter's `reorderWithinNow()`) allow, another list's
while both are in one `ReorderGroup` (a plain object, like `SelectableGroup`) and
`setAcceptsFromGroup`; a list that refuses the item is no target, so there is no
gap and the cursor is `No`. `setCanDrop(source, key, target, index)` is asked
when the gap changes, an insert or removal moving its index included, and a
refused gap shows nothing, the cursor `No`, a release there cancelling. Every
such check asks the list's rules again too, so a table the app sorts during a
drag within it shows no gap from then on. `setCanDrag(key)` (SortableJS's
`filter`) is asked as a drag of one of the list's own items would start: an
item it refuses starts no drag, so its press stays a click. The demo's three
rules are all three: Todo reorders and takes
nothing else, Running and Done take any column's cards and do not reorder, and
nothing goes above Todo's pinned card (`setCanDrop`), which does not move itself
(`setCanDrag`).

**Keys and live data.** A drag follows its item by key, and the indexes it holds
(the dragged item's, the gap) are kept by arithmetic as the list reports inserts
and removals (`itemsInserted`, `itemsRemoved`; VirtualList's `insertItems` and
`removeItems` call them), the gap staying before the item it was before; an edit
the list cannot describe (`itemsChanged`: VirtualList's `setItemCount` and
`refresh()`, DataTable's `rebind()`) looks the dragged item up again and finds the
gap again. Only the dragged item gone cancels the drag; no other change does.
The drag ends before the drop handler runs, so the app's own removal of the item
applying the drop is a plain edit. The adapters:
- `CardReorder`: the visible children of a ScrollControl's inner panel (cards
  docked Top), each keyed by its control id, the gap from their bounds, the bar
  centred between two cards. Its keys are its own and cheap (`cheapKeys()`), so the
  gap is held as the card after it, and a card the app adds, removes, reorders,
  hides or shows during the drag, found in the list's next layout through the canvas's
  `treeSerial()` and changes in visible count or held key indexes, keeps the
  bar before that card. A hide/show pair keeping the count is detected too;
  the dragged card deleted or hidden cancels. A release in the same input
  phase as such an edit (a live update applied between two frames, then the
  mouseup) comes before that layout, so the drop finds the gap again itself,
  before its card or at the end, and asks `canDrop` again for the index that
  gives. These checks run only during a drag, in card layouts and at the drop;
  a VirtualList's layout never calls its app key functions.
- `VirtualListReorder`: a VirtualList's items, keyed by the app's `key(index)` and
  `indexOf(key)`, asked only at a press (`key`), as a drag starts (`indexOf`), as
  it drops and on a list change:
  a move or a scroll frame asks the app nothing. The geometry is
  `index*rowHeight` less the offset (in variable mode the height index's offsets
  from the anchor).
- `DataTable::setRowsReorderable` (row mode: a CardReorder over the body, each row
  keyed by its control) and `setItemsReorderable(keyOf, indexOf)` (source mode: a
  VirtualListReorder over `DataTableVirtualBody`); `setRowsReorderable(false)`
  turns either off. While the table has a sort
  column it takes none of its own rows (`reorderWithinNow()` is false: no gap, the
  `No` cursor), while a row dragged out of it drops on another list; and a header
  click goes ascending, descending and back to no sort, a table without reordering
  alternating as before.

**The looks.** Two one-slot controls in the list's panel, made when needed
and kept as its last children (numbered after the rows, the indicator last;
put back there by `Base::bringToFrontKeepingLayout()`, which invalidates
nothing, so a card appended or a pool grown in a layout pass costs no second
one), owner-placed from the adapter's geometry and held by control id, so an app that
clears the panel leaves nothing dangling: `internal::DropIndicator`, a 2-unit bar
across the panel at the gap (theme surface `DropIndicator`; a gap on the panel's
or the viewport's top or bottom edge has its bar wholly inside, not half cut off
over the list's border, and one past the viewport's edge, an item under the
cursor partly scrolled out with the cursor in its outer half, has its bar at
that edge, since a release drops there), and
`internal::DragSourceVeil`, over the dragged item's rect (`DragSource`). The veil
is placed from the item's index, not applied to the row that shows it, so on a
pooled list it is over whichever row holds the item, follows it as rows are
bound to other items and goes while the item is out of view, with no change to
the bind path; the cards' and the tables' work the same way. It is in front of
the item in depth and translucent (`DragSource`, 0xc0), so the item shows as a
placeholder, its fill and text dimmed through it (the renderer's sorted pass draws
the text behind it first; before #685 the text was hidden, since every glyph was
drawn after every slot). A look's visibility changed inside a layout pass dirties layout again,
so while its list is in the drag a look that shows nothing (a refused gap, the
item scrolled out) is parked far above the panel, a pure move. The indicator is
created or unhidden and parked when the target is entered, even for a refused
gap, so auto-scroll or a live edit first allowing that gap during layout only
moves it; the veil likewise when the drag starts, even with the item out of view
(live inserts or a scroll since the press), so auto-scroll or a wheel bringing it
into view during layout only moves it. A cancellation during a pass clears the
looks' drawing at once (`setShouldDrawBackground(false)`, the renderers hiding
their slots) and posts their hide to the next update. It does not park them:
the target's panel may already have been arranged, and moving its bar then
would leave layout dirty and cause a second pass. Taking a look into use again
restores its drawing, and the posted hide's use serial leaves it alone
(`indicatorShown()`, `veilShown()` say whether one shows). `ScrollControl::arrange`
ends with `Reorderable::listArranged()`, which resolves the edits, finds the gap
again under a resting cursor once the list scrolled and places the looks; they
were placed after the panel was arranged, which marks the way down to them, so
it arranges the panel once more, entering only them, and the pass leaves nothing
dirty. A wheel during the drag goes to the control under the cursor
(`Canvas::inputMouseWheelOnAxis` hit-tests it, the hover staying), which may
scroll something other than the target: a page holding the lists, or another
list into place under the cursor. When a control takes it, the core
(`draganddrop::wheeled`) finds the target and the gap again at the resting
cursor in the next frame's update phase, before its layout
(`draganddrop::beforeLayout`, once the frame of the wheel has laid the scroll
out; the canvas has work until then), as a move there would: a new gap's bar is
placed in that frame's one pass, a list carried from under the cursor is the
target no more (a release then cancels), and the list now there is. The frame of
the wheel itself still shows the old gap.

**Auto-scroll.** While the target is a ScrollControl that scrolls vertically and
the cursor is in the top or bottom band of its viewport (`DefaultAutoScrollBand`,
24 units) with content to scroll that way, one `anim::Animation` registered on the
list scrolls it every frame through `setVerticalScrollOffset` (what a wheel notch
calls), at `DefaultAutoScrollSpeed` (600 units a second) times the cursor's depth
into the band over its height, on the canvas clock with the part of a unit not
yet scrolled carried, so stepped captures are deterministic. It is removed at the
content's end (as the last layout gave it), when the cursor leaves the band, on
the target's hover leave and when the drag ends, so a settled frame runs none.

**What a frame costs.** A move that keeps the gap changes no control and lays
nothing out; one that changes it changes the indicator alone, in one pass that
enters only the way down to it (12 entries for canvas, list and indicator in the
headless test, its rows not entered). An auto-scroll frame of a VirtualList is
the plain scroll of that distance plus the two looks (22 and 24 controls changed
for 10 units). `gweni_bench`'s `reorder-drag` (a drag across the gaps of an
N-item VirtualList, then 10 frames of auto-scroll) is `scaling=local`: every work
counter is the same at N=1000 and N=10000, and `bench_scaling` holds it there.

**Trees: `TreeTableReorder`** (#1005). `TreeTable::setNodesReorderable(true)` gives a
TreeTable's body a `TreeTableReorder` (`include/gweni/controls/treeTable.h`), a
`VirtualListReorder` keyed by `NodeId` (`nodeForItem`, and `itemForNode` at a press, a
drag's start, a drop and a list change). A tree has more than one drop place at a gap:
`Reorderable` takes an adapter's refinement of the gap, its **variant**
(`variantAt(gap, point)`, kept across the list's edits by `variantAfterEdit`), and a
new variant is a new place as a new gap is (the rule asked again, the indicator placed
again). Four hooks make the rest the adapter's: `allowsDrop` (by default the
`setCanDrop` rule with `targetIndexFor`), `indicatorRect` (by default the bar across
the panel), `indicatorFramesItem` (the indicator drawn in the `DropIndicatorInto`
surface over a whole item instead of the bar: `DropIndicator::setFramesItem`, one
slot either way) and `reportDrop` (by default the `ItemDrop`; an override calls
`endDrag(source)` before the app hears of it).

Over a node's row the top quarter is the gap before it, the bottom quarter the gap
after it and the rest a drop into it (`IntoVariant`; a lazy node's placeholder row
takes none, the half-height rule). At a gap the variant is the depth: the cursor's x,
a level per `TreeTable::Indent` from where the tree cell's indent starts, held
between the row below's depth (0 at the end) and the row above's, one more when the
row above shows its children (then only that one). Depth d after the row above drops
after its ancestor at depth d, or as its first child at its depth plus one; a
placeholder stands for its loading node's absent children. The indicator is the
gap's bar indented to d's level, or the row framed. A drop is a
`TreeTableReorder::NodeDrop`: the dragged keys, the new parent (`TreeTable::Root` for
a root) and the index in the parent's children in the app's order once the dragged
nodes have left them, what `moveNode` takes (in a sorted tree the index of the shown
sibling after the gap; the app's move then puts it in its sorted place). A drop into
a dragged node or under it is refused, `setCanDrop(source, keys, parent, index)` is
asked once per change of the place, and a drop where the node already is reports
nothing.

With multi-selection a drag of a selected node drags the selection: the selected
nodes no other selected one holds, in the tree's order, taken as the drag starts
(`draggedKeys()`); the veil is over the pressed node's row. A drag selects nothing (a
row selects on its release, which the drop takes). A collapsed node with children, or
advertised ones, held as the place for `ExpandDelay` (0.7 s of the canvas clock)
expands, unless it is a dragged node or under one (a place always refused): a canvas timer owned by the tree, set as the place becomes it and cancelled
as it changes (the adapter's destructor leaves a pending one to fire as nothing); a
lazy node asks `onChildrenRequested`, its placeholder shows, the answer replaces it
and the place stays into it. Auto-scroll is Reorderable's. TreeTableDemo applies its
drops with `moveNode` (nothing into a file) under a filter bar recipe: a ToolBar of a
search TextBox (`setFilter` by name), Folders and Files Chips (a predicate leaving a
kind out) and a Sort DropDownButton. `gweni_bench --scene tree-drag` is
`scaling=local` (a place change writes the indicator alone, a kept place nothing; its
table is widened so the rows end on a 64-unit boundary, the overlap index's cells, so
the translucent drop-into frame shares no cell with the thumb, whose length follows
N), and `tree-filter`'s allocations follow N by design (bench_scaling's EXCLUDED).

Tests: `tests/unit/dragAndDrop.cpp` (the core, the tabs' and docks' drags),
`reorderable.cpp` (the rules, the indexes, re-resolution, the looks),
`cardReorder.cpp`, `virtualListReorder.cpp`, `dataTableReorder.cpp`,
`treeTableReorder.cpp` and `treeTableFilter.cpp`, and
`ControlTest --scenario reorder --require-one-pass` on ReorderDemo
(`controltest_reorder`, `_vulkan`, `controltest_verify_layout_reorder`), whose
comment lists its checks, with `--scenario tree-table-dnd` and `tree-table-filter` on
TreeTableDemo (`controltest_tree_table_dnd`, `_filter`, their `_vulkan` and
`controltest_verify_layout_` twins).

## The zoom panel

`controls::ZoomPanel` (`include/gweni/controls/zoomPanel.h`) shows its subtree at a
continuous zoom and a pan: a content point `p` is drawn at the panel's origin plus
`pan() + p*zoom()` canvas units. Its children go into an inner panel
(`getInnerPanel()`, owner-placed at the panel's top left, `contentSize()` units large:
`setContentSize`, or the panel's own size on an axis given a negative one), which lays
out in its own units as always: a zoom or a pan only moves the content on screen. The
zoom is clamped to `setZoomRange` (0.25..4 by default). Everything inside draws,
clips, hit-tests and sizes its text as it would on a canvas at
`Canvas::setScale(canvasScale*zoom)`: ButtonDemo in a panel filling a scale-1 canvas
at 2, 1.5 and 1.37 draws the very pixels ButtonDemo draws on a canvas at that scale,
and every device px hits the same control (`controltest_zoom_panel`).

- **The transform stack.** `renderer::Base` draws through a `renderer::RenderTransform`
  (`baseRender.h`): the device px the space's origin is at, a whole px
  (`originX/Y`) and a fraction in [0, 1) kept apart (`fractionX/Y`), its scale in
  device px per unit (the canvas's times every zoom the space is in), and an optional
  device-px clip (`bounded`, `deviceClip`). `setScale()` resets it to the identity at
  that scale and `scale()` is the transform's, so `translate()` (a rect's edges
  snapped as `deviceX(v) = originX + floor(fractionX + v*scale + 0.5)`), the clip
  boxes (`makeClipBox`, cut to `deviceClip` when bounded), the SDF radius and border,
  `drawLine`'s thickness and stroke start, the icon strokes and `SlotRenderer::textPx`
  all work at the effective scale, and with no fraction a space at a whole px draws
  as one at 0 does, shifted. The render drain (`Base::drainRenderQueue`) carries a
  `RenderState` (offset, clip region, transform) on both of its paths, the whole-tree
  walk and the sorted queue that rebuilds each entry's state down its `m_actualParent`
  chain: at a control that `transformsChildren()` (`innerRenderState` →
  `enterChildSpace`) the children's state becomes offset 0, a clip region that is as
  good as none (`SpaceClipReach`), and the transform the control makes
  (`childRenderTransform`: for a ZoomPanel its origin on the whole device px
  `translate()` put it at, plus the pan in device px, at the outer scale times the
  zoom) with, as its device clip, the region it was entered from in device px (cut
  to any outer one). After the drain the renderer is back at the canvas's own
  transform. `childRegionChanged()` answers yes above a transforming parent, so a
  resized control under a panel re-stamps its children's clip boxes.
- **The input mapping.** Two hooks on `Base`, `toChildSpace`/`fromChildSpace`, map a
  transforming control's own units to the space its children are placed in and back
  (identity by default; a ZoomPanel's `(p - pan)/zoom` and `pan + c*zoom`).
  `getControlAtWalk` maps the point through them before it searches the children,
  taking the unit the point's unit starts in (floor), as the input layer turns a
  device px into the canvas unit `floor(px/scale)`, so a hit lands where it does on a
  `setScale` canvas. `localPosToCanvasF`/`canvasPosToLocalF` walk the actual-parent
  chain through them (nested panels multiply); `localPosToCanvas` rounds to the
  nearest unit and `canvasPosToLocal` floors. A new zoom or pan calls
  `Canvas::hoverMayHaveMoved`, so the control under a resting mouse is hovered.
  A `Dragger` (a scroll bar or slider thumb, a splitter, a window's title bar) and a
  `Resizer` move their target by the mouse taken into the units of the control the
  target is placed in (its actual parent: the inner panel for a control added to
  the ZoomPanel itself, as a window is; `canvasPosToLocal` of the mouse, less the
  hold in the target's own units), so
  the grabbed point stays under the cursor at any zoom (at zoom 1 the same integer
  arithmetic as before). A DragNumber's scrub stays in canvas units (a value step per
  screen unit).
- **On-screen rects.** `Base::getCanvasBounds()` is a control's rect as it is drawn,
  its size zoomed too, each edge rounded to a canvas unit. The tooltip box
  (`ToolTip::setContentFor`/`placeFor`), `Popup::anchorRect`, a Menu's anchor
  (`Menu::canvasPosition`, `followAnchor`), a ComboBox's list (below the box, as
  wide) and the inspector's highlight are placed from it. They are canvas children,
  so they draw at canvas scale, not zoomed. A popup or menu anchored in a panel
  follows its anchor, so with one open a zoom or pan frame lays it out again.
- **The wheel and the pan.** The wheel bubbles up from the hovered control
  (`Base::onMouseWheeled`), so a ScrollControl under the cursor that can scroll takes
  it; otherwise `ZoomPanel::onMouseWheeled` zooms by `WheelStep` (1.1) a notch about
  the cursor (`zoomAt(zoom, at)`: the content point under `at` stays there), and takes
  the wheel at the range's ends too. A press goes first to `Base::pressGesture` of the
  hovered control and its ancestors (`Canvas::inputMouseButton`, on a press with no
  button down and no mouse capture): a ZoomPanel takes a middle or right press, or a
  left one with Space held, with its `PanGesture`, an `InputCapture` that has the
  canvas's input until the release, so the hover and the focus stay. Once the mouse
  is `PanThreshold` (3) units from the press the content follows it; let go before,
  the press and the release are given to the canvas as they would have been, so a
  right click opens the control's context menu and a click presses. The press that
  starts a pan closes the open menus and the popup as any press there does
  (`closeMenus`, `popupPressed`). The horizontal wheel, and so Shift+wheel (which the
  canvas makes horizontal), zooms nothing: the panel takes it (`onMouseWheeledH`) so
  nothing above it scrolls sideways instead, and a pan's capture drops the horizontal
  wheel. A capture gets the wheel's axis before the Shift mapping, so a vertical
  notch with Shift held zooms mid-pan as one without it does. A wheel notch during
  a pan zooms about the cursor
  and the drag goes on from there (the gesture takes the mouse and the pan anew),
  so the content point under the cursor stays under it. The release moves the
  canvas to where the mouse is; keys during a pan go to the capture. A disabled
  panel neither zooms nor pans, and `setZoomRange` keeps its low end at
  `MinZoomLimit` (1/1024) or above.
- **Known limits.** Space is a key like any other before it is a pan's modifier: held
  over a focused TextBox it types a space, over a focused Button it presses it. A
  ComboBox's list and a context menu are placed once, when they open, so a wheel
  zoom over the panel with one open leaves it where it was (scrolling a
  ScrollControl under an open list does the same); a pan's press closes them.
- **Cost.** A zoom marks the inner panel's subtree `StateChange_Geometry |
  StateChange_Text`, a pan `StateChange_Geometry`, and neither invalidates: the frame
  runs no layout pass, calls `invalidate()` nowhere and renders the subtree alone,
  every control re-emitting its slots at the new transform (its clip boxes re-stamped)
  and every text run re-laid at the new px on a zoom (`renderText`'s run cache keys
  on px), so it writes the subtree's slots and nothing outside it, and the next frame
  writes nothing. A zoom inside the SDF range uploads nothing to an atlas; one that
  crosses coverage sizes rasterises the whole-px size it reaches (unless it was
  drawn in the last second), and the size it left goes a second later (see
  "Coverage sizes are whole device px"). So a frame is O(the panel's
  subtree), not O(the change): a pan moves every slot on the CPU, which a backend
  per-region transform would make free (not done). `tests/unit/zoomPanelRender.cpp`,
  `zoomPanelInput.cpp`, `zoomPanelGestures.cpp`, `tests/zoomTextAtlases.cpp` and
  `--scenario zoom-panel` pin it; ZoomPanelDemo (in ControlTest's `--list`, not in the
  shell) holds a Button with a tooltip, a ComboBox, a DragNumber, a TextBox and a
  ScrollControl at 1.25x.

## The gradient editor

`gweni::Gradient` (`include/gweni/gradient.h`) is a colour ramp as a value type with no
control behind it: stops of a position (clamped to 0..1, NaN 0) and a straight-alpha
RGBA `Color`, kept sorted (stably, so stops at one position keep the order they came
in) and never fewer than one (a gradient of none has one black stop at 0, and
`removeStop` refuses the last). `evaluate(t)` is the first stop's colour before it and
the last's from it on; between two stops it is each 8-bit channel, alpha included, at
`a + (b-a)*u` rounded to the nearest level, u being t's place between them, and at a
position two stops share it is the later one's. That is the arithmetic of the bilinear
fill (style 6): a span drawn with its left corners one stop's colour and its right ones
the next's has, at each pixel centre, the colour `evaluate()` gives there, exactly on
llvmpipe and lavapipe (`tests/gradientSpan.cpp`; a translucent span over black is one
level off at most in the browser, whose blend rounds `c*a/255` otherwise). In Constant
mode a stop's colour holds to the next one (Blender's). `addStop(t)` takes evaluate(t)'s
colour, so the ramp looks the same; `moveStop` keeps the index while the stop stays
between its neighbours and otherwise passes as few stops as it must (moved right it goes
before a stop at its new position, moved left after one). `tests/unit/gradient.cpp`
pins it.

`controls::GradientEditor` (`include/gweni/controls/gradientEditor.h`, Blender's
ColorRamp, Unity's Gradient editor) edits a gradient the app owns (`setGradient`, its
own black-to-white one without). **Composition:** four Owner children placed in its
`layout()`: an `internal::GradientBar` (the ramp, taking no mouse) half a handle in from
each side, an `internal::GradientStopStrip` the whole width right under it, holding an
`internal::GradientStopHandle` per stop, and under the strip the selected stop's row, a
`ColorEdit` and a `DragNumber` of its position (0..1, `%.3f`). The editor is Fixed in X
(320 by default) and Elastic in Y, its parts' height. The strip places the handles in
its own `layout()`, each `HandleWidth` wide centred on its stop's column (the bar's left
plus `round(t*width)`), so a moved stop lays out the strip alone. **The handles are the
strip's children in stop order**: a stop that passes another has its handle moved with
`bringNextToControl` (gapped z relabels that one handle), so Tab and Shift+Tab step
through the stops in order with no tab code of the editor's own, and a handle taking
the focus selects its stop. **Input:** a press on the strip away from a handle adds a
stop there of `evaluate(t)`'s colour, selects it, focuses its handle and drags it; a
press on a handle selects and drags it (`MouseFocus` held, as a `Dragger` does), clamped
to 0..1 and past other stops, the dragged handle's own stop whatever a Tab selects
meanwhile; Escape mid-drag (the focused handle's) gives back every stop and handle as
the press saved them, order included (two stops at one position are a Linear ramp's hard
edge, which a move back alone would swap), and the mouse moves nothing more until the
release; a drag ends with its release (on the handle, or on the strip for a press and
release that came in one batch), when the editor is hidden (`onVisibleChanged()`), when
another control takes `MouseFocus` from its handle (`isDragging()` asks for it) and when
its handle is deleted; Left/Right nudge the focused handle's own stop by 0.01 (Shift 0.1), selecting
it, Delete removes it (not the last, nor during a drag) and focuses the next, a
double-click opens the ColorEdit's picker, and the row's fields recolour and move the
selected stop. Every change that places the handles calls `Canvas::hoverMayHaveMoved()`,
so a handle added or nudged under the resting mouse is the hovered one (a second press
where a strip press added a stop is its handle's, not the strip's) and one moved from
under it loses its hover. Disabled, the handles take no keyboard input or Tab (a focused
one loses the focus), so a press changes no selection. `onChanged` fires once per real
change by the user, the changed stop's index in `info.integer`; the app's own edits fire
nothing, and the app calls `gradientChanged()` (which ends a drag) after editing the
gradient itself (`tests/unit/gradientEditor.cpp`).

**Drawing and what a change writes.** The textured `GradientBar` renderer keeps a slot
list of three plus one per pair of stops (resized with the stop count, as the plots'
are): [0] a checker of a transparent fill under the whole bar (`ColorChecker`'s cells,
in `GradientBarFrame`'s border), then at z+1 (`depthLayers()` 2), [1] a flat span of
the first stop's colour up to its column, [2] one of the last stop's from its column
(each hidden at no width) and [3+i] a bilinear span from stop i to stop i+1 (flat in
stop i's colour in Constant mode, hidden for two stops in one column), so a translucent
ramp shows the checker through it. Each span is the bar's whole height and draws the
frame's border itself, through `drawBilinearRect`'s edge-mask overload (style 6 takes
style 4's mask, `renderer::RoundedEdge`): on its top and bottom, and on a side where it
meets the bar's edge, rounded there with the frame, while where it meets another span
that side is square with no border. So the border is the frame's `max(1, snap(width))`
device px on every side at any scale; spans inset by the border's width in logical
units were not, since a logical unit snaps to 1 or 2 device rows by position (at 1.5 a
2 px top border over a 1 px bottom one, at 1.25 a row of checker left inside the frame).
A translucent span's border rows are its border colour at the span's alpha over the
checker's own border rows, the same colour within a level. A `GradientStopHandle` is a filled
triangle (icon kind 7) pointing up over its top `MarkerHeight` units and a checker
swatch of its stop's colour, in `GradientStop`, `GradientStopHover`,
`GradientStopSelected` (or dragged), `GradientStopFocus` or `GradientStopDisabled`. Both
renderers draw every slot each time their control is marked, and a slot whose bytes stay
is not written, so the work is local with no cache of what was drawn (a few stops): a
moved stop writes its handle and the spans beside it (its flat end when it is the first
or the last), a reorder the spans whose ends changed, a new
colour its swatch and the spans beside it, a hover the handle alone, a settled frame
nothing (`tests/unit/gradientEditorRenderer.cpp`, on a recorder that counts a slot only
when what it was drawn with changes). `--scenario gradient-editor` holds each drag,
typed-colour, add and delete frame of GradientEditorDemo's Constant ramp to the ids of
what it touched and the drag to no pixel outside the editor, and first scans each
bar's border rows and columns (`bar_borders`), also registered at `--scale` 1.5 and
1.25 (`controltest_gradient_editor_scale150`, `_scale125`). GradientEditorDemo (the
shell's "Gradient editor", the README gallery) shows an opaque, a translucent and a
Constant ramp and a strip of 32 swatches sampling the first one's `evaluate()`, set again
on its `onChanged`, and five presets under the first.

**Presets (#1001).** `setPresets(list)` adds a row of `internal::GradientPresetButton`s
under the fields, `PresetWidth` by `PresetHeight` (48 by 18) units, `PresetGap` apart,
wrapping at the control's width (Fixed in X, so its Y measure reads the width the X pass
gave it), the editor taller by `Gap` plus the rows; a button is a `Button` holding a
`GradientBar` inset `Inset` (3) units that shows the button's own gradient
(`GradientBar::setShownGradient()`; the bar renderer draws `getShownGradient()`, its
own or else its editor's). The same list again changes nothing, a new list keeps the
buttons (a new count lays out, new gradients mark the bars) and hides the ones past it.
A click (`applyPreset`) copies the preset's stops and interpolation into the gradient:
`gradientChanged()`, `onChanged` once and one discrete edit (the button its part); the
gradient that preset already is, and a disabled or read-only editor (its preset
buttons disabled then, #998), do nothing. `--scenario gradient-editor` clicks the
opaque editor's second preset: one discrete edit, one
`onChanged`, no slot written outside that editor, its preview strip and the button, and
the same preset again nothing.

## The curve editor

`gweni::Curve` (`include/gweni/curve.h`) is a keyframed function curve as a value type
with no control behind it (Unity's AnimationCurve): keys sorted by time (stably, so keys
at one time keep the order they came in), each a value, an in and an out tangent (slopes,
value per unit of time) and a `TangentMode`. Span k, from key k to key k+1, takes its
shape from key k's mode: `Constant` holds key k's value up to key k+1, `Linear` is the
straight line, and `Smooth` and `Free` are the cubic Hermite on key k's out tangent and
key k+1's in tangent. **A key's tangents are always the ones it is drawn with**: a Free
key keeps the ones it is given (its out tangent joined to its in tangent unless
`setBroken`), and after each edit the curve works out every other key's in the edit's
window, a Smooth key's as Catmull-Rom (the slope of the chord between its neighbours,
flat at the ends), a Linear key's as the slopes of the chords to its neighbours (so a
Hermite span runs straight into it) and a Constant key's as 0. Setting a handle on a key
that is not Free makes it Free with the tangents it had (Unity's Auto key dragged).
`evaluate(x)` is the first key's value before it, the last key's from it on, and span
k's value where key k is the last key at or before x. `moveKey` keeps a key's index while
it stays between its neighbours and otherwise passes as few keys as it must, as a
Gradient's stop does. NaN times and values are 0.

**`lastChange()`** is what the last edit changed, as a splice of span indices: the old
spans [first, first+removed) replaced by the new [first, first+inserted), every span
before them and after them (shifted by inserted-removed) drawing as it did. An edit of
keys [lo, hi) can change those keys and the tangents of the keys beside them, so the
spans [lo-2, hi+1); the curve copies the old keys of that window before the edit and
trims, from both ends, the spans that draw as their counterparts did (the same points,
shape and, for a Hermite span of some width, tangents), so a Smooth key's move reports
its two spans and its neighbours' outer ones, a Linear key's its two alone, a mode change
that keeps the shape nothing. The work is the window's, not the curve's: a reorder's
window reaches from the key's old place to its new one. `tessellate(span, segments,
points)` gives a span's points: a Linear span's two, a Constant one's three (the step's
corner between them), a Hermite one's at equal steps of time. `tests/unit/curve.cpp` pins
the model, the splices by hand and over 2000 seeded random edits (every span outside the
splice drawing as before, the splice's ends differing).

`controls::CurveEditor` (`include/gweni/controls/curveEditor.h`) edits one or more curves
the app owns (`addCurve(curve, surface)`, drawn in `CurveCurve<i%4>` by default, x, y and
z of a position). **Composition:** an Owner-placed `internal::CurvePlot` over a footer
row of two `DragNumber`s, the selected key's time and value (mixed, `ValueEditor::setMixed`,
showing "—", and disabled unless one key is selected). The plot holds no child: its keys are not
controls, so N keys cost no tree, no layout and no z. **The view** is an x range and a y
range mapped onto the plot on the CPU (`curveToLocal`, `localToCurve`; x0 at the left,
y1 at the top), the axes zoomed apart (0..10 s against 0..1) with markers and strokes the
same size at any zoom, which is why it is not a ZoomPanel (one zoom for both axes, its
content scaled). The wheel zooms about the cursor (`WheelStep` 1.1 a notch), Ctrl the
time alone, Shift (the canvas's horizontal wheel) the value alone; a middle or right
press, or a left one with Space, is ZoomPanel's pan gesture (`Base::pressGesture`, an
`InputCapture` past `PanThreshold`, a press let go before it replayed to the canvas, so a
right-click reaches the plot); A frames every key and F the selection (Unity's). A view
change only bumps `viewSerial()` and marks the plot: no layout pass.

**Editing**, NodeGraph's rules, from the plot (which a press focuses): a press on a key
selects it alone, Shift adds it, Ctrl toggles it (a key Ctrl takes off is not dragged),
then a drag (`MouseFocus` on the plot, so a double-click still arrives) moves the
selection by the mouse's motion in curve units, Shift keeping to the axis moved most,
keys passing others reordered (the selection, the hover and the drag follow their keys
through each move), Escape putting every key back; a plain click on a key of a selection
makes it the selection. A press on a selected Free key's handle (each `HandleLength` on
screen from its key along its tangent as drawn) sets that tangent from the key to the
mouse, both while joined. A press on empty space is a marquee (the keys it touches, added
with Shift or Ctrl; Escape gives the selection back, and so does anything that ends the
marquee before its release, `curveChanged()`, `clearCurves()`, a disable or a hide, with
no event, as the user's action did not finish; let go where pressed it clears the
selection). A double-click within `CurveHitDistance` of a curve's value at the mouse's
time adds a key there at `evaluate()` (Unity's). Delete removes the selection, the arrows
nudge it a plot unit's worth of time or value (Shift ten), and a right-click on a key
selects it (unless selected) and opens the key menu (Smooth, Linear, Constant, Free,
Broken, Delete, for the selection): a canvas Menu the editor holds by id and sets on the
plot only for a right press on a key, so a right-click elsewhere opens none (disabling
the editor takes it from the plot, which closes it). Hit tests
binary-search each curve's keys by time within the radius, so a hover or a press costs
the keys near it, not the curve's. `onChanged` fires once per key a user's edit changed
(`info.point` the curve and key), `onSelectionChanged` once per user action that changed
the selection; the app's own calls fire nothing, and after editing a curve itself the
app calls `curveChanged()` (`tests/unit/curveEditor.cpp`). If an event handler reports an
app edit, replaces the curves, or calls a user-edit command, the remaining edits in
the outer action stop: the indices they were using may no longer identify the same
keys. Nested user-edit commands use their usual preconditions and end the outer
gesture: `deleteSelection()` and `nudgeSelection()` refuse to edit during a gesture,
so a nested call from a drag ends it without deleting or nudging. Each command advances
the model serial on entry, before taking its own serial snapshot, including commands
that change nothing. A selection change also stops an action iterating the selection
and prevents a press from starting a drag or key menu after its event. An add still
fires its pending selection event if its change handler only reports an app edit with
`curveChanged()`; a handler changing the selection supersedes that pending event.
A drag or a marquee keeps its press in curve units, so a wheel zoom keeps the raw drag
target under the cursor before snapping, and the marquee's corner on its point.
Reordering a dragged key also renumbers the selection saved at its press, so changing
indices alone fires no selection event. During a pan, wheel zoom and hover use the capture's mouse position;
modifier presses during the capture still choose the axis.

**Snapping**, on by default, follows the Sequencer: Alt held or `setSnapping(false)`
turns it off. The pressed key anchors a selected group's motion. Its time snaps to
the time grid's minor ticks and other unselected keys' times, its value to the value
grid's minor ticks, on each unlocked axis. The nearest candidate within `SnapDistance`
(six plot units on screen, independent of the view's zoom) wins. `minorStep(Dim)` uses
`axis::niceStep` for both the grid and snap search, so they stay the same at every view.
The search rounds directly to a visible tick and binary-searches key times in the
radius, excluding all selected keys, without allocating tick lists
(`tests/unit/curveEditorSnap.cpp`). Tangent handles do not snap. Escape restores every
key. Escape, release and interruption clear the guide
(`tests/unit/curveEditorSnapDrag.cpp`).

**The log the renderer reads.** Each curve keeps an ordered log of what changed since its
plot was last drawn (`pendingEdits()`): span splices (`Curve::lastChange()`), key
splices (a move's range, an add, a removal) and look changes (a key's hover, selection,
handles), and an all flag (`pendingAll()`: a new curve, the app's `curveChanged()`, a
log past `MaxPendingEdits`). The renderer replays it, so a frame's work is what changed.

**Drawing.** The textured `CurvePlot` renderer draws the background, a grid of
`drawLine` slots at `axis::niceStep`'s ticks on each axis (minor lines `GridMinGap`
apart, major ones `LabelGapX`/`LabelGapY` apart; `drawGrid` has one spacing for both
axes), a label per major tick, each curve's extensions (flat from the plot's left edge to
its first key and from its last key to the right edge) and spans, one snap guide
(`CurveSnapGuide`, a time or value line), a disc per key
(`CurveKey`, `CurveKeyHover`, `CurveKeySelected`), a selected Free key's two stems and
discs (`CurveTangent`) and the marquee's fill and outline (`CurveMarquee`), all in the
plot's clip box. Live theme edits redraw every layer, including the tick text, through
`ThemeEditor::applyToCanvas(canvas, false)` with no layout pass. Obsolete handle owners
give their sets back before any dirty key takes one, even when the pool is full. A span
is reserved its mode's most segments (16 Hermite, 1 Linear, 2
Constant) and uses as many as its chord on screen asks (`segmentsFor()`), each segment a
`drawLine` with its neighbours along the curve, across spans and the extensions too, cut
to the plot on the CPU first (a cut joint without that neighbour), as a NodeGraph link's.
**The tick labels are text runs of the plot's own skin Control** (`renderText` on text
ids it holds), not Text children, so a zoom or pan that moves and renames them lays
nothing out; each is drawn again only when its string, place or clip changed.

**Slot order and what a change writes.** Slots draw in id order and a partly covered
anti-aliased edge still writes depth, so a slot taken after one in front of it would lose
the pixels under that slot's edge. The lists are taken back to front, the background,
the grid, the marquee's fill, each curve's segments, the guide, each curve's keys, the
handles' stems, their discs, the outline, each with spare hidden slots, and every list is given
back and taken again when one needs more than its spares, a curve comes or goes, the
plot is resized or the app changes a curve (the Chart's rule), so ids follow depth.
Between those, the log is replayed onto the lists: a splice moves the per-span and
per-key slot lists with it (a kept entry keeps its slots, a new one takes spare ones, a
gone one's are hidden and kept spare) and marks what it inserted and the spans beside it,
a look change its key; only what is marked is drawn, each slot only when what it would
hold differs from what it holds. So a key drag writes the segments of the spans its edit
changed, its disc (and its handles) and the guide, a hover the two discs, a click the
discs whose look changed, a settled frame nothing, the same at any key count (`gweni_bench`'s
`curve-key-drag`, scaling=local); a zoom or pan draws every slot of what it reaches again
(linear by design, as a NodeGraph's pan is) with no layout pass; adding or removing a key
within the spares takes and gives no id (`tests/unit/curveEditorRenderer.cpp`). The plot
keeps its scratch lists between frames, so a drag frame allocates a handful of times.
The guide uses one cached slot, one layer in front of all curves and behind the key
discs. On acquisition it shows the nearer snapped axis (time on a tie), keeping that
axis while its target holds. Thus a mouse move keeping the snapped position writes
nothing, even if the other axis's correction becomes nearer. Disabling snapping hides
only the guide; a settled frame writes nothing.

`--scenario curve-editor` holds CurveEditorDemo's key and tangent drag frames to the ids
of what they changed and the drag to no pixel outside the editor, the zoom and the pan to
no layout pass and the plot's ids, and checks the ids an added and deleted key and the
demo give back. It drags x's key past a minor tick and near another curve's off-grid
key time, checks the visible guide, changed-span/disc/guide/field budget and zero writes
while the snap holds, then Alt, the API switch, Shift's lock and Escape. Its GL,
Vulkan and verify-layout variants also click the demo's snapping toggle.
CurveEditorDemo (the shell's "Curve editor", the README gallery) shows a
position's x, y and z curves with every mode among their keys, a broken Free key among
them, a DragNumber's time with the three curves' `evaluate()` there, and the snapping
toggle with its Alt hint.

## The node graph

`controls::NodeGraph` (`include/gweni/controls/nodeGraph.h`) is a node editor's view:
a ZoomPanel holding `Node`s at positions in graph units, `Pin`s on their sides and
`Link`s between pins, over a grid. The app owns the graph's model (types, values,
evaluation, cycles); the widget holds view objects only, each with the app's id and
pointer (`setUserId`, `setUserData`), and nothing in it knows what a pin carries.

- **The pieces.** A graph point is the ZoomPanel's content point: it is drawn at the
  panel's origin plus `pan() + p*zoom()`. The inner panel is placed `GraphExtent`
  (65536) units up and left of the content's origin and is twice that each way, so
  nodes may sit at negative points (`Node::setGraphPosition`, a request on the node,
  `GraphExtent` added). It holds three owner-placed layers, each its whole size, in
  this order of z: the **link layer** (every `Link`, and the marquee's fill first),
  the **node layer** (every `Node`) and the **overlay layer** (the preview of a link
  being dragged out, and the marquee's outline). A `Node` is a title bar
  (`NodeTitleBar`, its title Label, the theme's `NodeTitle` or `setTitleColor`), a
  pin row (two `NodePinColumn`s, inputs down the left and outputs down the right)
  and a body (`getBody()`, which `newChild()` fills with any controls, which work at
  any zoom: the ZoomPanel's job). Its frame, the box its renderer draws
  (`NodeBody`, `NodeSelected` while selected, the title joined to it with the edge
  mask), is its bounds less `PinOverhang` each side, so a pin's marker centred on the
  frame's edge is inside the node: drawn and hit with no clip cutting it. A `Pin` is
  a marker (`PinShape::Circle`, `Square` or `Triangle`, drawIcon kinds 7 and 8,
  filled while connected, a ring otherwise, in `PinIn`/`PinOut` or the app's
  colour) and a name; `getAnchor()` is the marker's centre in graph units. The grid
  is the graph's own drawing, under everything: a backdrop slot (`GraphGrid`) and one
  `drawGrid` slot (style 8), a line every `gridStep()` graph units
  (`GridSpacing` times the least power of `GridMajorEvery` that keeps the lines
  `MinGridGap` apart on screen), every `GridMajorEvery`-th in `GraphGridMajor`, each
  one unit thick on screen at any zoom. One slot, taken when the graph is made,
  however many lines there are: a slot per line was the first way, and lines whose
  slots a zoom took after the nodes' drew after them, losing to the depth the
  nodes' anti-aliased corners wrote (`--scenario hide-show` found it).
- **The link segment model.** A `Link` joins two pins as a polyline
  (`Link::polyline()`, kept until an end, the style or the zoom moves): `Straight`,
  one segment; `Bezier`, a cubic leaving and entering each pin along its side's way
  out, `LinkCurveMin`..`LinkCurveMax` (16..24) segments, one per `LinkCurveStep` (16)
  canvas units of its control polygon on screen; `Orthogonal`, 3 runs between facing
  pins with room, 5 otherwise. It covers its layer and is never laid out: a node
  that moves (its bounds, its pin row's or a pin's, `onBoundsChanged`) marks its
  links, which draw again. The textured renderer follows PlotLines': one `drawLine`
  slot per segment at the link's z, each drawn with its neighbours, so its joints
  are blended once, and only a segment whose endpoints, neighbours, thickness,
  colour or z changed is written. A link takes the most slots its style can draw
  when it is first drawn (24, 5 or 1) and hides the ones it does not use, so a zoom
  that picks another segment count takes no slot after the nodes'.
- **CPU clipping.** A quad with a corner past ±32 K device px is culled whole
  (`cullOutOfRangeQuad`), so a link to a node far off screen would vanish. Before
  `drawLine`, each segment is cut (Liang-Barsky) to the graph's view in graph units,
  a few units wider than the stroke, and a segment wholly outside is hidden; a cut
  joint is drawn without that neighbour. A link to a node 40 000 device px away
  draws its visible part (`tests/unit/nodeGraph.cpp`).
- **Input.** A left press on a title bar drags the selection: an unselected node
  becomes the selection's one node (Shift adds it, Ctrl toggles it), the pressed node
  is brought to the front (its subtree alone takes new z), and every selected node
  moves by the mouse's motion in whole graph units (`setGraphPosition`); a plain click
  on a node of a selection makes it the selection. A left press on a pin is a link
  drag (`Pin::pressGesture`, an `InputCapture`): its preview, a `Link` with a free end
  in the overlay layer, follows the mouse, the wheel still zooms and Escape ends it. A
  left press on empty space (no node, link or pin under it, Space not held) is the
  marquee (`NodeGraph::pressGesture`, another `InputCapture`): from `PanThreshold`
  units on, every move selects the nodes whose frames and the links whose curves
  (`Link::touches`) the rect touches, with the earlier selection kept under Ctrl or
  Shift; a release that never got that far is a click, which clears the selection
  (not under Ctrl or Shift); Escape gives the earlier selection back. Its outline
  (four `drawLine`s, a canvas unit thick) is in the overlay layer and its
  translucent fill in the link layer, under the nodes. It was put there because text
  was drawn after every slot and a translucent box over it hid it; the renderer's
  sorted pass now draws the text behind a translucent slot before it, so a fill over
  the nodes would dim their text, but moving it would change the graph's look and is
  left for later. A
  link is hovered within `Link::HoverDistance` (4) canvas units on screen of its
  curve (`Link::getControlAt`, `distanceTo`) and drawn in `LinkHover`, measured
  from the exact graph point of the tested canvas unit's centre, which
  `NodeGraph::getControlAt` keeps while the hit-test walks (the walk hands its
  children whole graph units, at zoom 4 four canvas units each); a hovered
  pin's marker is a unit larger and lighter. A press focuses the graph (unless a
  control in a body takes the keys), and Delete removes the selection. A right click
  opens the context menu (`setContextMenu`) of the link, node or graph under it, the
  ZoomPanel giving an unmoved right press back as a click; every right press sets
  `getContextMenuPosition()`, and `openContextMenuAt()` opens the graph's at a point.
- **Events and vetoes.** A user's edit is made unless a request handler vetoes it,
  and a done event fires after; what the app does from code fires nothing.
  `onNodesMoved` fires once, on a drag's release, with `getMovedNodes()`.
  A link dropped on a pin it may end on (`canLink`: an Input and an Output of two
  nodes, or `setLinkFilter(from, to)`, the Output first) fires `onLinkRequested`
  (`getRequestedFrom/To`, `vetoLink()`), then `onLinkCreated` with the link; one
  dropped where no node is fires `onLinkDroppedOnEmpty` (`info.point`,
  `getDropPosition`, `getDropPin`) and makes nothing. Delete (`removeSelection`)
  fires `onNodeRemoveRequested` per selected node and `onLinkRemoveRequested` per
  selected link left (`vetoRemove()`), then `onNodeRemoved`, and `onLinkRemoved`
  for each link that went, a node's with it. `onSelectionChanged` fires once per
  user action that changed the selection. Removing a node or pin takes its links,
  and every primitive id comes back. A pin whose node waits to be deleted
  (`removeNode()` took it off, or the app `delayedDelete()`d it) takes no link:
  `canLink` is false and `addLink` null for it, as `getNodes()` leaves the node out,
  so a link made in Delete's own input batch never ends on a dying pin. An app that
  keeps a pin across frames holds its control id and looks it up
  (`Base::getControlById`, null once it is deleted), not a pointer: the demos' kit
  holds the dropped link's pin by id while its Add node menu is open, and since a
  context menu takes no keys, Delete can take the pin's node meanwhile; the pick
  then adds an unlinked node (#742).
- **The z layers and their budget.** Links are numbered before every node and the
  overlay after them, so a node is always over every link. Each control takes its
  `depthLayers()` z values and the canvas spreads them with `Canvas::ZGap` gaps, then
  compacts the gaps as the tree grows: a node of a title, two pins and a Label body
  with its link is 17 controls, about 18 z values, so about 3 600 such nodes fill the
  0..65535 range. Past that the labels clamp and tie, and the graph no longer draws
  in order: hundreds of nodes, the target, fit easily, and `bench_scaling` checks the
  graph scenes at 3 000 rather than 10 000 (`LARGE_N_FOR` in `bench/scaling.cmake`).
- **Cost.** A drag frame of a two-node selection in NodeGraphDemo writes 35
  primitive slots and its 15 runs' glyphs, all the moved nodes' and their links',
  and lays out in one pass entering 28 controls; a hover writes the hovered item's
  slots and the left one's (1 for a pin, 17 for a Bezier link); a marquee frame its
  5 slots and those of the items it (de)selects (`--scenario node-graph`, which
  checks each by id). `graph-drag` and `graph-marquee` are `scaling=local` and do
  the same work at any N; `graph-pan` and `graph-zoom` write every node's slots
  with no layout pass, as a ZoomPanel's pan does. Not local, by the v1 decision of no
  spatial index: a hit-test where no node is under the mouse (a hover or a release
  over empty space) visits every node and link, a marquee move tests every node's
  frame and link's curve on the CPU (with nothing allocated), and every node's
  slots are drawn every frame. The style 8 and icon kind 7/8 branches cost llvmpipe
  about 3 % of a primitive-heavy frame's rasterising, for pixels that draw neither
  (it runs short branches as selects). `tests/unit/nodeGraph.cpp` and `tests/grid.cpp`
  pin the pieces; NodeGraphDemo (ControlTest's `--list` and the README gallery) is
  a small shader-like graph with every link style, pin shape and context menu.

## The inspector

`gweni::tools::Inspector` (`include/gweni/tools/inspector.h`, `source/tools/inspector.cpp`)
is the library's live view of the change tracking: a `WindowControl` an app opens on its
canvas (`Inspector::open`/`close`/`toggle`; the library binds no key, the examples bind
F12). It shows the control tree, the selected control's state and the counters of the
last frame, and over a settled UI it shows 0 slots written, which is true: the frames
after it write nothing, its own slots included (`controltest_inspector`).

**What it shows.** The tree is a `TreeControl` of `InspectorNode`s, one per control
(type, name, id), each node's children made only when it is first opened (a `...`
placeholder shows the toggle until then), so a tree of thousands of controls costs the
rows opened. It is brought in line when its canvas identity changes (including
an embedded ancestor moving between canvases) or `Canvas::treeSerial()` moves,
which every tree-order change Base reports raises (what makes the z renumber run) unless
it happened inside an excluded subtree, so its own nodes do not move it: a level whose
targets differ is made again, the nodes that were open opened again. The selected
control's lines are its type, bounds (logical and on the canvas), z and `depthLayers()`,
overlay z and `overlayLayers()`, its primitive and text ids (`skin::Control::appendIds`,
which a Control taking text ids overrides: the textured `Text`), its pending
`StateChange_*` flags by name, and hidden/visible/disabled/clips. Selecting a control
whose node was never made opens the nodes down to it. Selection also opens an
already populated but collapsed ancestor path and reveals the selected row in the
existing scroller after layout. The counters are
`Canvas::previousFrameStats()`, the last whole frame's `LayoutStats`, `UpdateStats` and
the `ChangeStats` its render phase counted, kept as the next `updateCanvas()` starts,
and the renderer's slots written and uploaded (`renderer::Base::frameStats()`, "not
counted" by default). An `InspectorHighlight` frames the hovered node's control, else
the selected one: four edge slots (a style 4 rect with a transparent fill would write
depth over what it frames), an overlay on the canvas (`Canvas::addOverlay`), moved, and
so drawn, only when its target's rect or visibility changes.

**Inspection geometry.** `Inspector::targetAt(point)` explicitly queries a logical
canvas point after `Canvas::updateCanvas()` has laid out and numbered the controls.
It walks actual children and their clipping and transformed coordinate spaces,
including attached children at their reserved overlay z. Disabled controls and
controls that take no mouse input remain eligible. Inspector windows block targets
beneath their visible bounds; the persistent highlight neither blocks nor becomes a
target. Hidden subtrees and pending deletions are skipped. The canvas's popup order and modal
eligibility apply. This is a bounds query, so transparent pixels and decorative
shapes are not tested. Hidden, clipped and occluded controls remain in the hierarchy.
The cached result uses the process's runtime control id, never a retained target
pointer; these identities do not persist across runs. Geometry/visibility changes,
tree/order changes and explicit resting-pointer invalidation invalidate the cache
without consuming ordinary hover's stale flag. Opening an inspector schedules no
target queries. Repeating an unchanged query visits no geometry nodes, independently
observable through `targetLookupVisits()`.

**Pick control.** The inspector's visible **Pick control** action starts temporary
hover/click picking. The status line explains waiting for activation, a conflicting
input owner, or "Click a control; Escape cancels". Hover frames the eligible application
control with the existing persistent highlight; a left press selects it, opens its
ancestor path and reveals its hierarchy row. Its release is consumed too. A press on
empty space leaves selection unchanged and picking active. Escape cancels without
changing selection. Outside picking, hierarchy hover and row selection work as before.
Internal children (including Text) may be picked; their owning controls are in the
ancestor path. Details remain read-only.

While picking, the inspector subscribes to `Canvas::onUpdateComplete`, after layout
and z numbering, so a resting pointer sees current clipped/transformed geometry.
Its cached query performs no tree walk when the point and revisions are unchanged.
The same subscription resolves a pending row reveal once layout has placed the rows;
it is removed in the next refresh when neither operation is needed. This notification
schedules no frames and installs no canvas polling loop. Embedded inspectors use their
current canvas too; their persistent highlight remains a sibling owned and clipped by
their page, and follows an inspector moved to a new parent.
Selection, hierarchy targets and the highlighted identity use runtime ids, checked
against actual canvas ancestry and queued deletion before following a control.

**Temporary input ownership.** `beginPicking()` requests capture in a later update,
after the activation button/key has been released; `pickingPending()` distinguishes
that wait from `picking()`. Another capture (including DepthView), a live drag, a
finger's gesture or an unfinished application press refuses the request. Only an
activation gesture belonging to the inspector may finish before arming. The canvas's
read-only `inputInProgress()` and `touchInProgress()` queries do not change input
routing or the existing `InputCapture` contract.

`cancelPicking()` and Escape retain selection. Escape also cancels while activation
is pending, including a press and release between updates: the request compares
the canvas's Escape press revision before arming, without taking the unfinished
activation gesture's capture. Hiding, closing, removing or deleting
the inspector also cancels. A drawing-free, excluded capture holder belongs to the
canvas, identified by runtime id rather than a pointer into the inspector. It consumes
buttons, keys and touch contacts begun under picking through their releases, then
clears its own capture and queues its deletion. At that point it restores the last
pointer position and ordinary hover without sending an application mouse-move event,
so the next click also works when the browser sends no intervening move.
Thus deleting the window mid-press
cannot leak a release to an application control. It never clears another owner's
capture; canvas teardown detaches it before deleting children. No picker capture
exists, and no picker target lookup runs, before an explicit request.

**Its own work is not the app's.** It refreshes once a frame, at the start of the update
phase, from an animation of its own, reading the frame before, and sets a label only
when its string changes. Two things keep what it shows the app's alone:
- Its window and its highlight box are `Base::setExcludedFromStats()`. Nothing under a
  flagged root counts in `ChangeStats`, the canvas's `LayoutStats` and `UpdateStats`,
  `measureTextCalls()` or `animsRun`. Neither do the entries of app controls a pass or a
  renumber enters only on the way to a flagged subtree's change: an invalidation or a z
  mark started inside one sets `m_updateLayout`/`m_zDirty` up the chain without
  `m_layoutDirtyCounted`/`m_zDirtyCounted` (`Base::layoutEntryCounted()`), and a pass
  with no counted entry is not counted at all. While no control is flagged none of this
  is looked up (`statsExcluded()` is O(1)), and every count is as it was.
  `tests/unit/statsExclusion.cpp` runs two canvases with the same app tree, one with a
  changing flagged panel on the canvas or inside an app panel, and requires every count
  to be the same on both, frame by frame.
- The slots are counted by the renderer, in `SlotRenderer::flush()`, by comparing slot
  bytes, so no snapshot around its subtree in the walk could separate them. The
  renderer reports which ids it wrote instead (`writtenPrimitiveIds()`, and
  `writtenTextIds()` per text id with its glyph slots, a glyph slot under the text id
  whose run last held it), and the inspector takes out every tool's ids through the
  canvas's one record of them, `Canvas::excludedSlots()` (below). Uploads cannot be told
  apart by id: a frame in which only the tools wrote shows 0 uploads, one in which the
  app wrote shows the frame's whole uploads.

**One record of the tools' slots, per canvas.** With the Inspector and a `StatsOverlay`
both open, a tool that left out only its own ids would count the other's as the app's,
and neither would ever read 0. So the canvas keeps the record (`controls::ExcludedSlots`,
`include/gweni/controls/canvas.h`) and both tools read it through
`tools::appFrameWrites()` (`include/gweni/tools/toolSupport.h`). It is a **snapshot of
who wrote the last flush**, taken as `renderCanvas()` ends, after the renderer's `end()`
(`Canvas::snapshotExcludedSlots()`, `WindowCanvas`'s render too):
- **held**: the ids every `setExcludedFromStats()` subtree on the canvas holds at that
  flush (`Base::statsExcludedRoots()`, each flagged root's subtree walked through
  `skin::Control::appendIds`), sorted, without repeats;
- **gone**: of the held ids of the flush before, those no longer live
  (`isPrimitiveIdLive`, `isTextIdLive`): the tools' slots this flush cleared, however the
  id was given back (a control of a flagged subtree deleted, its skin Control replaced, or
  a skin Control shrinking its own slot list, as a plot's does);
- the live id counts at the flush, so `appPrimitives()`/`appTexts()` are the app's live
  ids then. These two counter reads are made at every flush, a tool on the canvas or not,
  so an overlay opened over a settled app shows the app's ids on its first refresh, which
  runs before any flush has held the overlay.

A slot written in frame N is a tool's iff its id is in held or gone of flush N; every
other slot is the app's. An id a tool gave back that the app took again before the flush
(the id bank hands a freed id out again at once, lowest first, and the Inspector deletes
nodes exactly when the app's tree changes) is live and not held, so it is the app's; a
control a tool owns but has not flagged (a popup it made) is the app's, since only flagged
subtrees are held. The record is not touched between flushes: a flag or tree change counts
from the next flush, the record reads the same however often and in whatever order the
tools read it, and the frame-N writes of a control moved into a tool (or the box flagged)
in update N+1 stay the app's. A tool closed whole still owns the slots the next flush
clears: the snapshot is taken while a flagged root is on the canvas or the last snapshot
held or cleared anything, and with no flagged control on any canvas nothing is walked,
no id's liveness is checked and every counter is as it was. One edge counts the other way: an id a tool gave
back that the app took and gave back again before the same flush is in gone, so that
slot's clear is the tool's.

The overlay's `prim ids` and `text ids` rows are the snapshot's app counts (the live ids
less the held ones, both at the last flush), so they read the same with the Inspector
open as without, and follow a deletion one frame later, which a 250 ms refresh hides. The
canvas's ToolTip box is one of the flagged subtrees while it shows, or last showed, a
tool's tooltip ("The stats overlay"), so a name's tooltip is left out by every tool.
`tests/unit/excludedSlots.cpp` pins the record: a released id kept to the frame after the
flush that cleared it, an id the app takes again, a skin Control's own release, an app
control deleted in a tool's teardown, a tool closed whole, a flag or tree change taking
effect at the next flush, two tools reading one frame and the box as every tool's; and
`--scenario stats-overlay` holds both tools open over the settled Demo ("The stats
overlay").

**Visible application access.** The shared Demo shell has an **Inspector** toggle in
its status bar in native and web windows. The hosted control gallery has an
**Inspector** checkbox in its header even for pages without that shell. F12 remains
an application shortcut. `Inspector::onOpenChangedCaller` sends the canvas and an
open/closed integer for canvas-managed inspectors, including hide, the close button
and direct deletion. Both entry points follow that notification without polling;
embedded inspectors such as InspectorDemo stay owned by their page.

**Open, close, toggle.** `open()` makes the canvas's inspector and its tree at once, so
nodes can be opened and selected straight away; its counter lines are first set by its
first refresh, in the next update phase. `open()` is usually called from a key callback,
between two frames, where `previousFrameStats()` is still frame N-2 while the renderer's
writes are frame N-1's, so a refresh there would show two frames as one. `close()` and
the window's close button hide it and `delayedDelete()` it; from then on `find()` no
longer finds it (`Canvas::isPendingDelete()`, a lookup in the canvas's delayed-delete
set), and `toggle()` is `close()` when `find()` finds one, else `open()`, so a second
toggle in the same frame, or one after the close button, makes a new, shown inspector
instead of showing the doomed one again (#502). The ThemeEditor and the StatsOverlay
`find()` and `toggle()` the same way (`tests/unit/toolToggle.cpp`).

**On a `WindowCanvas` it shows nothing.** The counters are `previousFrameStats()` and
the times `CanvasFrameStats::times`, which `Canvas::updateCanvas()` and
`Canvas::renderCanvas()` record. A `WindowCanvas` runs `Canvas::doThink()` and its own
render instead, so neither is ever filled: there the Inspector's counter lines and the
overlay read `-` and 0. Nothing in the repository uses a `WindowCanvas`.

After an app change it converges in two frames: frame k writes the app's slots; frame
k+1 shows them and writes its own labels' (taken out); frame k+2 shows 0 again and
writes those; frame k+3 changes no string and writes nothing.
`tests/unit/inspector.cpp` pins the tree, details, settling and ids given back on
close. `inspectorPicking.cpp` covers geometry policy, invalidation and lifetime;
`inspectorCapture.cpp` covers activation conflicts and complete gesture draining;
`inspectorInteraction.cpp` connects the visible action to highlight, selection,
row reveal and embedded use. `--scenario inspector` exercises the same workflow
over the whole Demo on GL and Vulkan, including zero slot writes and unchanged
lookup visits while settled. `tests/web/inspector.mjs`, shared by the interactive
and hosted-page harnesses, drives actual browser mouse/key input through the
visible shell and gallery entry points. See `docs/building.md` for focused commands.

## Skin renderers: registration, names and an app's own

The textured skin finds a control's renderer by its type name: `Base::setSkin` asks
`TexturedSkin::getControlRenderer(getTypeName())`, then each parent type's name, and the first
renderer found draws it. The names are in one process-global registry,
`skin::textured::ControlFactory` (`include/gweni/skins/textured/controlRenderer.h`,
`source/skins/textured/controlRenderer.cpp`), filled two ways:

- **Statically.** `ControlRegister<R>`, the base of gweni's own renderers and the demo's,
  registers `R::name` from a static initializer when its object is linked
  (`registerTexturedRenderers()` is the anchor that links `texturedControls.cpp`'s). Static
  initializers run in no order one can rely on, so a second renderer under a taken name is a
  **duplicate**: printed once (`gweni: two renderers named <Name>`), recorded in
  `skin::textured::duplicateRenderers()`, and the first one kept.
- **Explicitly**, from the app's code after every static initializer: `registerRenderer<R>()` adds
  a name (a taken one is a duplicate as above, the same renderer again nothing), and
  `replaceRenderer<R>()` makes `R` the renderer under its name on purpose, gweni's included, the
  last replace winning. Both reference `registerTexturedRenderers()`, so gweni's renderers are
  linked in with the app's. `R` derives from `ControlRenderer<R>`, `ControlRegister`'s base without
  the registration. Each entry records whether it was handed to a control: a replace after that is
  **late** (`lateRendererReplacements()`; the controls made before keep the old renderer), and one
  of a name with no renderer is recorded in `unknownRendererReplacements()`.

A type name is a bare class name (`#THISNAME` in `GWENI_CONTROL_BASE`), so two classes can share
one and so a renderer that `static_cast`s: `property::CheckBox` once reported `CheckBox` and was
drawn, cast, by the CheckBox renderer (#248). `Base::noteTypeIdentity()`, a function-local static
per class (overridden by every `GWENI_CONTROL` class), records each class's type name with its
identity (`getIdentifier()`) the first time a control of it is skinned, one guard test a `setSkin`
after that; a second class under a recorded name is printed once (`gweni: two control types named
<TypeName>`) and listed in `controls::typeNameClashes()`. `GWENI_CONTROL_NAMED` and
`GWENI_CONTROL_INLINE_NAMED(Class, Parent, TypeName)` name a class's type otherwise, as the
property controls are `PropertyBase`, `PropertyText`, `PropertyCheckBox` and `PropertyComboBox`
(drawing nothing, `GWENI_DRAWS_NOTHING`; their old renderers drew them nothing either, so only
their ids changed: a hidden slot each in place of a text id or two hidden slots). ControlTest exits
non-zero on all four lists, so gweni's own tree ships no duplicate and no clash
(`tests/unit/rendererRegistry.cpp`, `tests/unit/typeNameClash.cpp`).

An app's own surfaces and text colours are theme entries too (`skin::textured::addSurface`,
`addTextColor`, `include/gweni/skins/textured/themeEntries.h`): a surface goes into
`tokyonight::surfaceRegistry()` and a text colour is appended to every skin's
`textColorRegistry()` (gweni's own names, built from `builtInTextColors()`, readable with no skin
for the taken-name check), so everything that walks the two registries (the theme loader and its
strict mode, `themeJson()`, `captureTheme()`/`applyTheme()`, the ThemeEditor) takes them with no
change; `setThemeColors()` sets app text colours back to their defaults as it does gweni's. A taken
name (`themeEntryNameClashes()`) gives the existing entry back, and an add after a skin's `init()`
is recorded (`lateThemeEntries()`). `docs/customControls.md` is the app's side;
`tests/package/myGauge.{h,cpp}` is one such control, proven from the installed package and the
vcpkg port (`package_consumer`, `package_consumer_web`, `vcpkg_port`, `vcpkg_port_web`).

## The theme file and strict mode

The textured skin's colours are compiled in (Tokyo Night): the SDF surface fills are
mutable globals in `tokyoNight.h`, named in `tokyonight::surfaceRegistry()`, and the
text colours are set by `TexturedSkin::setThemeColors()`. An optional `"theme"` object
in `DefaultSkin.json` overrides them without recompiling: `"surfaces"` maps a surface
name to any of `top`, `bottom`, `border` (`[r,g,b]` or `[r,g,b,a]`), `radius` and
`borderWidth`, and `"textColors"` maps a name in `TexturedSkin::textColorRegistry()`
(`LabelDefault`, `ButtonNormal`, ... 15 of them; the map points into that skin's
`Colors`) to a colour. `"metrics"` maps a name in `skin::Base::Metrics` to an
integer in logical units: `ScrollBarThickness`, 6-64 (Tokyo Night's compiled value is
12, any other skin's 15), a scroll bar's thickness and the side of its square arrow
buttons, which the bar reads from its skin each time it lays out. A value that is not
valid is reported on one stderr line starting `theme ` and left as it was; the rest
still applies. Anything the file omits keeps its compiled default.

**Strict mode** is for writing a theme: with `"strict": true` in the `"theme"` object,
`loadTheme` first paints every registered surface missing
(`tokyonight::setAllSurfacesMissing()`: `top`/`bottom` `colors::Missing`, `border`
`colors::MissingDark`) and sets every `textColorRegistry()` colour to `colors::Missing`,
then applies the file as usual. So everything the theme has not said yet is magenta,
field by field: a surface entry that gives only `top` and `bottom` keeps a magenta
border. `radius`, `borderWidth` and the `"metrics"` sizes are not colours: strict mode
leaves them at their compiled values or the file's. After
applying it prints one line per kind, names sorted, a surface with none of its colours
set by its bare name and one with some of them as `Name.field` per missing field (here
the shipped theme with `"strict": true` added):

```
theme strict: 314 of 318 surfaces not set: Badge, BreadcrumbItem, BreadcrumbItemDown, ...
theme strict: 175 of 177 text colors not set: AxisTagText, BadgeText, BreadcrumbCurrentText, ...
```

(`theme strict: all 318 surfaces set` for a kind with no gaps, and a single
`theme strict: all 318 surfaces and 177 text colors set` when there are none at all). A
rejected value counts as not set. A surface that is transparent at rest on purpose
(`WindowButton`, `SelectableHover`: a transparent fill hides the slot) is magenta too
until the theme sets it to `[0,0,0,0]`; the theme has not said what it looks like. The
gaps are deliberate, so they are not a failure: `init` stays `true` and a capture exits
0. A `"strict"` that is not a boolean is reported and taken as `false`. The shipped
`DefaultSkin.json` does not set it, and without it nothing changes. Like every theme
value, it paints the process-global surfaces, which a later `init()` does not reset.

## The property grid

`controls::PropertyGrid` (`include/gweni/controls/propertyGrid.h`, with `PropertyGroup`;
the rows and the split in `properties.h`, the editor registry in `propertyEditors.h`) is
an inspector's grid: rows of typed editors, each a real control (decision 5 of #990: a
grid of hundreds of rows is hundreds of controls, the groups not yet expanded holding
none), in groups that fold, nest and build their rows lazily, under one draggable
label/value split, scrolling vertically behind a permanent bar
(`internal::PropertyGridScroll`, which counts that bar in its preferred width) with a
search field above. The textured `PropertyGrid` renderer paints its panel (PanelDark, a
tree's look).

**Rows reach their editors only through `ValueEditor`.** `PropertyRow::setEditor(control)`
takes any control whose `asValueEditor()` is not null and places it in the value column
(Placement::Owner); a control that is none is refused with one stderr line. The row
never names an editor type: `getValueText`/`setValueText` (a set fires the editor's own
change event, never the grid's `onEdit`), the states (`getValueEditor()->setMixed`,
`setReadOnly`, `setInherited`), Copy and Paste all go through it, and the editor's
`onEdit` is re-fired as the row's (`PropertyRow::onEdit`, the row in `info.control`, the
phase in `integer`, the value text in `string`). A legacy `property::Base` is a value
editor too: its value is its text (`getPropertyValue`/`setPropertyValue(text, true)`), and
`property::Base::onPartEdit` forwards its parts' edits (a Text's TextBox, a CheckBox's
box, a ComboBox, a ColorSelector's picker) as its own (`ValueEditor::forward`), so a
legacy row reports Begin, Update and Commit as a typed one does.

**One split for every nesting level.** A row's split owner is the outermost
`Properties` above it (`Properties::getSplitOwner()`; a grid's is its body,
`internal::PropertyGridBody`). The row's label column ends at the owner's split less
the row's x offset inside the owner (summed up the parents in the X arrange, where they
are placed already), so a row indented by its groups' content padding has a shorter
label and its value starts at the same x as every other row's. A nested `Properties`
(a `PropertyTree` category's) places its own bar with no width. The owner's
`setSplitWidth()` and a drag of its bar lay every row under it out again
(`Properties::invalidateRows()`, a walk of the subtree), and a row whose label moves or
changes width marks `StateChange_Background` in that arrange, since its renderer ends
the label column's fill at the label and the row's own bounds stay as they were. The
groups are the owner's children after its bar and would cover it in the hit test, which
walks the children from the last: `Properties::getControlAt` tries the bar first, so it
takes a press over a row of any nesting level. A row asks for the split and
its value column whatever its indent, so a nested row's request plus its parents'
padding is the owner's.

**The editor registry.** `registerPropertyEditor(type, factory)` maps a type name to a
factory `(parent, PropertyEditorHints) -> Base *`; `createPropertyEditor` makes one (null,
making nothing, for an unknown type, and a factory's control that is no value editor is
deleted). The built-ins: `float` and `int` a DragNumber (integer for int) or, with
`PropertyEditorHints::range`, a PropertySlider over it (int: `PropertySlider::setWhole(true)`,
every value the track, the field or a paste gives rounded to the nearest whole one inside
the hard limits and the thumb put there, at any range; its field integer, `%.0f`, the
track notched at each unit up to 100); `bool` a Switch, or with `checkBox` a
CheckBoxWithLabel with its label hidden (a bare CheckBox would be stretched across the
column); `vec2`..`vec4` a VectorField; `color` a ColorEdit (`alpha`); `enum` a
SearchComboBox of `options`; `string` a TextBox whose Escape cancels its edit; `key` a
KeyBindingEditor ("The key binding editor"; `captureMouse` for the mouse buttons too); `path`
a FilePathEditor ("The path field"), its mode and exists-validator from the hints;
`transform` a TransformEditor ("The transform editor"). The app's own types and
replacements go through the same call.

**Groups.** A `PropertyGroup` is a `CollapsiblePanel` whose content holds its rows and
the groups nested in it, docked Top in the order they were added. `setRowBuilder` is the
panel's LazyPage builder (the rows made on the first expand, in that frame);
`setSearchLabels` names the rows it will make, for the search. `setEnableSwitch(true)`
puts a Switch in the header's action row (`CollapsiblePanelHeader::addActionControl`,
`actionRow()`): off (`setGroupEnabled(false)`, or the user's toggle, which alone fires
`onEnabledChanged`), every row under the group, nested groups' included, is disabled
through `PropertyRow::setDisabledByGroup`, kept apart from the row's own
`setDisabled`, and the nested groups' switches are disabled with it. A collapsed group's
rows still count in its width (measured in X as if it were expanded), as a closed
TreeNode's do, so a grid at its preferred width keeps it as groups fold.

**Row actions.** `setDefaultValueText` gives a row a reset, a flat ToolButton (`↺`) at
its right; it keeps its `ResetWidth` room while the row has a default and is shown and
unshown by its opacity (0, taking no mouse, while the value is the default;
`isResetShown()`), never by its visibility, so the edit that moves a value off its
default writes the reset's slots and lays nothing out. It is re-checked after every user
edit and every set through the row (`valueChanged()` after a set made on the editor
directly). Its click is `resetToDefault()`, the default set and a discrete edit
(`ValueEditor::discrete`: Begin, Update, Commit), clearing a mixed state; refused at the
default and on a read-only or disabled editor. `addAction(text, image)` adds the app's
ToolButtons after it. `setOverridden(true)` makes the label bold and shows the textured
`PropertyRow`'s fourth slot, a 2-unit bar down the row's left edge in the
`PropertyOverride` surface (hidden otherwise). The context menu is the split owner's
shared one ("A menu made as it opens"): Copy (`ValueEditor::copyValue`, disabled while
mixed), Paste (`pasteValue`, a user edit; disabled while read-only or disabled) and,
with a default, Reset to default.

**Search.** `setFilter(query)` (the field's text changes call it; from the app it fires
nothing) walks the body: a row shows while its path, its groups' titles and its label
joined by " / ", holds the query with ASCII letters folded; a group shows while a row
under it shows or its own path holds the query (then every row under it does), and a
shown group is forced open. A lazy group not built yet is built to be searched
(`LazyPage::build()`, even while the filter hides it) unless its search labels show
that neither its path nor its path with one of them can match; a group the filter hides
keeps its state. Hiding and showing is by control id: what the app hid stays hidden, and
the filter shows only what it hid. When a filter begins every group's expansion is
recorded, and clearing it gives each group that back. A keystroke hides and shows rows
and groups, one layout pass.

**What a frame costs.** An edit writes its row's slots alone: a DragNumber's same-size
value text lays nothing out and the reset shows by opacity, so the `property-edit` bench
scene (the last of N rows dragged) writes and lays out the same at any N; a row whose
editor's size changes lays out the way up, and the body docks its groups, so that pass
scans them. `--scenario property-grid` holds a drag, a reset, a typed edit, a paste, a
lazy expand and a search to their rows; settled frames write nothing.

**The legacy classes.** `PropertyTree` is a PropertyGrid: `add(text)` makes a
PropertyGroup holding a `Properties` (whose rows share the grid's split and are searched
in place), `find`, `findGroup`, `expandAll` and `collapseAll`. `PropertiesDemo` shows it;
the textured `PropertyTreeNode` renderer and class are gone.

## The theme editor

`gweni::tools::ThemeEditor` (`include/gweni/tools/themeEditor.h`,
`source/tools/themeEditor.cpp`) edits the textured skin's theme live, as imgui's style
editor does: a `WindowControl` an app opens on its canvas (`ThemeEditor::open`/`close`/
`toggle`; the library binds no key, the examples bind F11 and save to and load from
`gweni-theme.json` in the current directory). Its body is a `PropertyGrid`
(`ThemeEditor::grid()`, "The property grid") of `ThemeEditorNode`s, collapsed
`PropertyGroup`s, one per `tokyonight::surfaceRegistry()` surface sorted by name, then
one for the skin's text colours (`TexturedSkin::textColorRegistry()`). A node's rows are
made by its row builder on its first expand, so the collapsed grid is one header per
node, and its search labels are its rows' names, so the grid's search field finds a
surface by its name and a row by its field or text colour name, building only the nodes
the query can match (a query of a field name, `top`, builds them all): a surface's `top`,
`bottom` and `border` (`ThemeColorProperty`, a `ColorEdit` in hex mode with alpha) and
its `radius` and `borderWidth` (`ThemeNumberProperty`, a `DragNumber`, 0-32 in tenths),
and one `ThemeColorProperty` per text colour. Above them are Revert, Load and Save, and
under them a status line saying what the last of those did. With any other skin the
tree is empty and the status line says there is nothing to edit.

**An edit applies at once, and once.** A row's change writes the value (the surface's
field, a process global; the text colour, in the skin's `Colors`) and calls
`ThemeEditor::applyToCanvas()` on the editor's canvas, which:
- gives every `internal::Text` that follows a skin colour its new value
  (`Text::refreshSkinTextColor()`);
- calls every control's `updateColors()`, so a control that picks its text colour for
  its state (a Button, a Selectable, a TextBox's placeholder, the ToolTip box, a
  Slider's value text) reads the skin again;
- marks the whole tree `StateChange_Background|StateChange_Text` once, so every
  renderer paints its surface again on the next frame, and the frame after that writes
  nothing. With a changed metric (a Load or Revert of `ScrollBarThickness`) it lays the
  whole tree out again too.

It runs once per edit, never on a frame without one: a drag on a radius edits once a
frame it moves the value, and a settled editor writes nothing. An edit that sets the
value a field already has redraws nothing. The surfaces are shared by every textured
skin in the process, but only the editor's canvas is redrawn: another canvas shows the
new values as its controls redraw, or at once if the app calls `applyToCanvas()` on it.

**Which Text follows which colour.** `internal::Text` keeps its application source
separate from the colour it currently draws (`internal::TextColorSource`):

- A new Text inherits its control's defaults. For a Label or TextBox this is
  `Colors.Label.Default`; a Selectable uses its current Normal, Hover or Selected
  skin colour. Constructor defaults do not count as application choices.
- `Label::setTextColor(rgba)` stores an explicit RGBA source, including alpha. It is
  explicit even when its value equals a skin colour, and survives theme changes.
- `Label::setSkinTextColor(role)` and `makeColorNormal/Bright/Dark/Highlight()` store
  an explicit skin role. Theme changes update that role's colour; Selectable hover
  and selection keep showing it. Replacing the skin with `Base::setSkin()` also
  refreshes inheriting table cells and thumbnail captions during that update.

`Label::clearTextColor()` removes either application choice and immediately reveals
the current inherited/state colour. `setSkinTextColor(SkinTextColor::None)` retains
its existing, different contract: stop following a role and keep the current colour
as explicit RGBA. `Bullet::clearTextColor()` refreshes its retained circle along
with its caption, so both show the inherited colour.

```cpp
row->setTextColor(Color(230, 90, 100)); // application's status colour
row->setSkinTextColor(controls::internal::SkinTextColor::LabelHighlight); // follows this role
row->clearTextColor(); // current Normal, Hover or Selected colour again
```

Disabled text may temporarily show the control's disabled colour. Source edits
made while disabled remain underneath and appear on re-enabling. Control code uses
`setTextColorFromState(color, force)` to supply a fallback or force a temporary
treatment, without calling the application setter. `setDefaultSkinTextColor(role)`
supplies a constructor's default role without claiming a source. A theme refresh
of Text children preserves the treatment chosen by their parent, and wrapped Text
lines inherit the parent's resolved colour without acquiring application sources.
Resolving to the same colour marks no text change; an actual change marks only
`StateChange_Text` and does no layout work.

`ControlTest --scenario row-text-colours` checks actual table glyphs against
independent Labels in the same positions and fonts with the expected literal
RGBA, over the same current background. Hiding only the original glyph runs keeps
layout and colour sources unchanged; a blank frame proves the references contain
ink. Whole-frame equality therefore accounts for glyph coverage and alpha on
normal, hovered and selected fills. Its source-mode phase checks cell/row clears,
a live role theme edit and
physical-row reuse, and inspects each interaction frame: only the involved rows'
backgrounds and changed-colour text ids may write, with no layout or model binds.
A fully custom row's hover/selection writes no text slots or text changes; settled
frames change no control, write no slot and upload nothing. CTest runs the same
assertions on GL and validated Vulkan (`controltest_row_text_colours`).

Legacy `layout::TableRow::setTextColor()` (also used by ListBox rows) broadcasts an
application RGBA choice into its existing cell Labels. Clear a cell with
`getCellContents(i)->clearTextColor()` or give it a role with `setSkinTextColor()`.
ListBox selection retains its white/black default treatment for inheriting cells;
new, untouched cells keep their Label default until a selection transition. These
state treatments preserve application sources on each cell.

**Revert, Save and Load.** The editor keeps the values it was opened with
(`TexturedSkin::captureTheme()`, a `ThemeValues` of every surface, text colour and
metric by name), and Revert gives them all back (`applyTheme()`), shows them in the made
rows, and redraws. Save is `TexturedSkin::saveThemeFile(getThemePath())`: it writes the
**whole** theme (`themeJson()`), not what differs from the compiled defaults, so loading
it sets every value whatever was set before. Surfaces, text colours and metrics each
sorted by name, one a line, every value as rapidjson's `Writer` writes it (a colour
`[r,g,b]`, `[r,g,b,a]` if not opaque, a whole number as an integer, any other float as
the shortest double that reads back as the same float), so the same theme always gives
the same bytes. Where it goes depends on what is at the path, found with rapidjson's
SAX `Reader` and the stream's offsets:
- a skin config with a `"theme"` object: that object is replaced, its lines indented as
  its `{` is, and every other byte of the file is kept (CRLF files stay CRLF);
- a skin config without one: a `"theme"` member is added after its last member;
- nothing, or a standalone theme file (an object of only `surfaces`, `textColors`,
  `metrics`, `strict` and `_` comments): the theme is the whole file.

The theme's `"_comment"` is kept. A file that does not parse, or whose `"theme"` is not
an object, is left as it was and the save fails with one stderr line. Load is
`TexturedSkin::loadThemeFile()`: a skin config's `"theme"` or a standalone theme, applied
by `loadTheme()`, so what the file does not set keeps its current value; it shows the
loaded values in the rows and redraws if anything changed.

`tests/unit/themeEditor.cpp` pins the nodes and rows, an edit redrawing once, Revert,
Save and Load round trips and the file cases. `--scenario theme` (`controltest_theme`)
changes several surfaces, text colours and the scroll bar thickness under the settled
Demo and applies them live: the frame after the one drawing them writes nothing, and
the pixels are a Demo built under that theme on a new canvas, byte for byte. Then it
saves the theme, gives the defaults back live (the first Demo's pixels again) and loads
the file (the changed values and pixels again). ThemeEditorDemo shows it beside a few
controls, ButtonNormal's top and bottom edited; the first ThemeEditorDemo alive keeps the
theme it found and the last one to go gives it back, so the demos after it draw as
before.

## The stats overlay

`gweni::tools::StatsOverlay` (`include/gweni/tools/statsOverlay.h`,
`source/tools/statsOverlay.cpp`) is the third library tool: a compact, read-only panel
in the canvas's bottom-right corner that shows, live, what the frames cost, so the claim
that a frame costs what changed can be watched holding: hover a row and `rendered` and
`prim slots` blip and drop back to 0 while the frame time stays flat. An app opens it
(`StatsOverlay::open`/`close`/`toggle`/`find`, the Inspector's shape; the library binds
no key, the examples bind F10 and take `--stats-overlay [on|off]`), and the hosted
`demo.html` opens it by default.

**What it shows.** Rows of Labels, each value in a fixed-width right-aligned cell, each
row and column name with a tooltip saying what it shows:
- a time table under a `time (ms)` corner (drawn in the normal text colour, the column
  and row names dim), min, avg and max in ms to one decimal, of `interval` (one
  `updateCanvas()` start to the next), `cpu` (update + render, the flush included),
  `update`, `render` without the flush and `flush`;
- `fps`, the frames of the last second of the canvas's clock that it saw move on, and
  `controls`, the app's controls on the canvas (the tools' excluded subtrees left out);
- `prim ids` and `text ids`, the live primitive and text ids less those every tool on the
  canvas holds, both as the last flush ended (`Canvas::excludedSlots()`, an open
  Inspector's too);
- under "most in one frame", the largest value one frame of the window had of `rendered`
  (`ChangeStats::visited`) and `changed`, layout `passes` and `entered`
  (`LayoutStats::visited`), `z visited`, `anims` run, the app's `prim slots` and
  `glyphs` written, `upload` and `draws` (`renderer::FrameCounts::drawCalls`); the
  upload value carries its unit (`StatsOverlay::bytes()`: bytes below 1000, then kB, MB,
  ... of 1000 with one decimal below 10, truncated as the counts are, so `512B`, `1.2kB`,
  `12kB`, `1.0MB`, never more than 5 characters); the slot and upload rows read `-` with
  a renderer that does not count them;
- two `PlotLines` of the last 60 refreshes (15 s): `cpu ms`, the most cpu time one frame
  of each refresh window took, and `slots / frame`, the most primitive and glyph slots
  one frame of it wrote. A point is its window's **max**, so a one-frame spike shows.

**The windows.** An animation of its own (`tools::RefreshAnimation`, shared with the
Inspector through `include/gweni/tools/toolSupport.h`) runs at the start of every update
phase and gathers the frame before (`Canvas::previousFrameStats()`, whose `times` are
that frame's, and the renderer's `frameStats()`) into the current window. Every
`RefreshSeconds` (250 ms) of the canvas's clock (`platform::getTimeInSeconds()`, wall
time in a window: `steady_clock` from the first read on Linux and Windows (where GWEN's
clock let each read advance at most 0.1 s, so a loop that slept to a deadline woke short
of it), and on Linux it used to be
`clock()`, the process's CPU time over all its threads, and a window rasterising on
llvmpipe's threads read fps 6 at 130 frames a second; `tests/unit/platformClock.cpp`) it
shows that window and starts the next: the time table and the "most in one frame" rows
cover the frames since the last refresh, the plots the last 60 refreshes, fps the last
second. A clock that goes back (a capture installing its stepped clock after the overlay
opened on the platform's) starts the second and the window again; one that stands still
(paused, or a capture's frozen clock) saw no new frame, so a frame keeps a time for fps
only when the clock moved on since the last one kept, at most `MaxFrameClock` (1024) of
them, and once the clock moves again fps comes from the frames it saw. The control count is a
walk of the tree, made on a refresh only when `Canvas::treeSerial()` has moved since the
last one, so it costs O(N) at most four times a second and only after the tree changed;
nothing is kept per control. Hidden (on a hidden page, or closed until its delayed
delete), it neither gathers nor shows; a closed one is not `find()`'s any more
(`Canvas::isPendingDelete()`), so a second `toggle()` in the same frame opens a new one
("The inspector" → "Open, close, toggle"). `open()` gathers nothing: called between two
frames (from a key callback), the canvas's previous frame there is N-2 while the
renderer's writes are N-1's, and the next update phase would gather N-1 again. Its first
gather and refresh are its animation's, in the next update phase, before the layout that
first places it, so the first window shows one frame, N-1, counted once
(`tests/unit/statsOverlay.cpp`). Like the Inspector, it reads `-` and 0 on a
`WindowCanvas`, which never runs `Canvas::updateCanvas()`.

**It settles.** A label is set only when its string changes (`tools::setLabelText`), and
every row and cell has a fixed size, so a refresh changes text and never re-lays the
panel: over a settled app the frames between refreshes write nothing, and a refresh
frame writes only the overlay's own slots, those of the labels whose strings changed and
the plots' moved segments (the plots hold their 60 points from the start, so a push
moves segments and creates none).

**What is excluded and what is not.** As with the Inspector, what it shows is the app's
work: the panel is `Base::setExcludedFromStats()`, so none of its controls, layout
entries, z entries, measures or its animation count in the canvas's counters
(`animsRun` included), and every tool's slots (its own, an open Inspector's) are taken
out of the renderer's `writtenPrimitiveIds()`/`writtenTextIds()` through the canvas's
one record of them (`Canvas::excludedSlots()`, read by `tools::appFrameWrites()`, also
the Inspector's), so `prim slots` and `glyphs` are the app's; uploads cannot be split by
id, so `upload` is the frame's whole uploads in a frame where the app wrote and 0 in
one where only the tools did. Three things cannot be split per control and include the overlay: the
**times** (its gathering every frame and its refreshes every 250 ms are in `update`,
`render` and `flush`), `draws` (its own primitive and text draws), and the `--stats`
keys that are whole-frame renderer counts (`prim_slots_written`, `upload_bytes`,
`draw_calls`, ...). `controltest_stats_overlay` holds Demo's `--stats` lines with
`--stats-overlay` to those without it, all but those renderer keys and
`excluded_changed`.

**Only its names take the mouse.** Each of the 24 name cells (the corner, `min`/`avg`/
`max`, the five time rows, "most in one frame" and the 14 counter names;
`StatsOverlay::nameCells()`) has a tooltip and takes the mouse, for it; the value cells,
the plots, the gaps and the panel take none. `StatsOverlay::getControlAt()` finds the
visible name cell under the point over the cells' fixed rects and returns null anywhere
else, counting no hit-test visit either way, so a hit test there passes through the
panel as if it were not there: the app under a value or a plot keeps its hover and
clicks (and the plots' own hover tooltip never fires). A click on a name does nothing
but what a click on empty canvas does (it closes the open menus and the shown popup,
and takes the keyboard focus away).

A name's tooltip is the canvas's, shown in its one `ToolTip` box like any other, and it
is the overlay's work, not the app's: the rule is the canvas's and general. While the
control the box shows a tooltip for is `statsExcluded()`, the box is
`setExcludedFromStats()` too: `Canvas::showToolTipFor` sets the flag from the owner
before it fills the box in, the flag stays through the hide, and the next show for an
app control clears it, so the frames that show, change and hide a tool's tooltip count
nothing of it and an app's tooltip after it counts as always (straight from a name to
the shell's Stats button, the box is the app's in that frame). A box made for a tool's
tooltip (the first tooltip of the canvas) is flagged before it is attached, and the
canvas's own share of attaching it (`onChildAdded`'s invalidate and the z mark of the
canvas's changed children) is made inside a `controls::ExcludedFromStatsScope`, which
counts the invalidations and z marks made while it is open as a flagged subtree's;
without it the first show counted one layout pass entering the canvas and one z entry.
`Canvas::toolTipShownForId()` keeps the control id of the control the box last showed a
tooltip for, through the hide. While the box is flagged it is one of the canvas's
flagged subtrees, so the canvas's record of the tools' ids (`Canvas::excludedSlots()`,
"The inspector") holds its ids for every tool: the overlay's `prim slots`, `glyphs`,
`prim ids` and `text ids` leave the box out, and so does an open Inspector's `slots
written`. A `setExcludedFromStats()` change on a control on a canvas raises
`Canvas::treeSerial()`, so the overlay's `controls` count follows the box out of and
back into the app; the record takes the flip at the next flush, so the box's writes of
a frame are counted by whose it was as that frame's flush ended. Over a settled app the refresh after
a name's tooltip shows reads 0 rendered, changed, slots, passes and z. The box is the
canvas's last child, after its overlays, so it is numbered and drawn above the panel; it
goes below the name, over the panel, where there is room, and flips above it near the
canvas's bottom (`ToolTip::placement`). It stays the canvas's after the overlay closes:
an overlay opened later is kept before it, which moves its z, so that frame writes the
hidden box's glyphs again.

The panel is owner-placed (`Placement::Owner`) and places itself `Inset` (8) units in from its
parent's bottom-right corner in its own arrange, one axis at a time as a `Popup` does
next to its anchor, so it follows a resize and a scale change. `open()` makes it on the
canvas as a canvas overlay (`Canvas::addOverlay`), numbered above the app; made as any
other control's child (StatsOverlayDemo's page) it is that control's. The panel is the
textured skin's `StatsOverlay` renderer painting the theme surface `StatsOverlay`
(`tokyonight::surfaceRegistry()`, so the ThemeEditor and a theme file's `"surfaces"`
reach it, and strict mode counts it), a dark fill at alpha 0xe0: the app's fills and
text show dimly through it, the renderer's sorted pass drawing the runs behind it
before it ("Translucent slots: the sorted pass"; `--scenario translucency` checks the
Labels under it). Before #685 the app's text under it did not show: every glyph was
drawn after every slot, and the panel's depth rejected it.

**Open and closed: the notification.** `StatsOverlay::onOpenChangedCaller`, a static
`event::Caller`, is called when `open()` makes a canvas's overlay and when `close()`
closes it (so on every real `toggle()`), after `find()` already gives the new answer,
never for an overlay made as another control's child or for an `open()`/`close()` with
nothing to do. The info's `control` is the canvas (Canvas has no `gweni_cast`
identifier: compare the pointer, or `info.control->getCanvas()`), `integer` 1 for open
and 0 for closed, `controlCaller` the overlay. A handler sees every canvas's, so it
compares the canvas; a deleted handler is dropped (`event::Handler`'s destructor takes
itself off every caller). Nothing polls `find()`: a settled frame does no work for it.
The demo shell's **Stats** button is the user: a toggle `Button` docked Right in its
status bar, tooltip "Stats overlay (F10)", whose `onToggleOn`/`onToggleOff` open or
close the overlay only when it is not already so, and which, told of a change (F10,
`--stats-overlay`) or built while one is open (ControlTest opens it before the Demo),
sets its toggle state from `find()`. A click on it then a sync is a no-op, so the
overlay is never opened or closed twice. A click writes the button's slots and the
overlay's only; its layout pass enters the canvas alone, as an F10 open does (the
overlay is a new child of the canvas).

**Keeping clear of a bar: the bottom reserve.** `StatsOverlay::setBottomReserve(canvas,
units)` keeps `units` clear below the canvas's overlay, above its `Inset`: its bottom is
`Inset+units` up from the canvas's. The value is the canvas's, kept in a map keyed by the
canvas pointer together with its control id (ids are never reused), so it survives a
`close()` and the next `open()`, which makes a new overlay, and a canvas made later at a
deleted one's address reads 0; setting 0 erases the entry, and the shell does that when
it goes. Only the canvas's own overlay reads it (StatsOverlayDemo's, on a page, keeps to
its parent's corner), and a change invalidates that overlay alone, owner-placed, so
nothing else re-lays. The shell sets it from its own Y arrange, once its status bar is
placed, to the distance from the canvas's bottom to the bar's top (20 units: the bar
lays out 19 high, its preferred size, not the 22 it requests, inside the shell's 1-unit
padding), so the overlay's bottom is `Inset` above the bar and never covers the Stats
button; the distance is the same at every canvas size and scale, so only the shell's
first pass changes it. For that to take effect in the same pass the overlay must be
arranged after the shell: `Canvas::doThink` keeps the overlays last before the layout as
well as at the z renumber after it (`keepOverlaysLast()`, when the order is dirty), since
a control added after an overlay (ControlTest's Demo, built after `--stats-overlay` opened
it) otherwise comes before it in frame 0's walk. Set from a layout pass, the reserve
invalidates the overlay under a `PlacementScope` (the pass reaches it later and arranges
it with the new value), unless the pass has already arranged it in Y, when it is an
ordinary invalidation and the next pass places it. On the web OpenGLCore exports
`gweni_web_stats_overlay()` (`"overlay=open button=on rect=x,y,w,h"`) for `web_input`'s
`stats` check, which clicks the button in the browser.

**Phase timing in the library.** The times come from `platform::profileTimeMicros()`
(`include/gweni/platforms/platform.h`), steady_clock by default, which
`platform::setProfileClock()` replaces. `Canvas::updateCanvas()` and `renderCanvas()`
record their durations and the frame's start in `CanvasFrameStats::times`
(`controls::FrameTimes`), and `SlotRenderer::flush()` its own in
`FrameStats::flushMicros`, reported as `renderer::FrameCounts::flushMicros`; the render
phase without the flush is `renderMicros - flushMicros`, since `renderCanvas()` calls the
renderer's `end()` itself. The reads change no counter (`tools/bench.sh compare` against
the base shows every counter of every scene unchanged) and cost a fixed amount a frame,
whatever N: under callgrind 108 instructions in `update` and 129 in `render` (`idle` and
`hover-sweep` at N=1000 alike), about 55 per read. `ControlTest --stats` keeps
printing its own `std::chrono` times and `gweni_bench` its `TimedFlush`.

**Captures read a fixed clock.** A ControlTest or OpenGLCore capture (and
`--window-test`) installs `capture::installFixedProfileClock()`, which advances
`FixedProfileStepMicros` (100 µs) per read. The reads a frame makes are fixed, so the
times shown are fixed and nonzero, and a shot of the overlay is the same in every run,
on every backend and in the browser: StatsOverlayDemo is in `--shot-all`,
`controltest_determinism` and the backend and browser-against-native comparisons. Its
`draws` row is the one count that depends on the index chunk size, so
`controltest_index_chunks` leaves StatsOverlayDemo.png out. A capture never shows the
overlay unless `--stats-overlay` or a scenario opens it, so no sample changes. A window
keeps steady_clock.

**In the browser** the profile clock is Emscripten's steady_clock, `performance.now()`,
which Chromium coarsens to about 100 µs on a page that is not cross-origin isolated
(the site sends no COOP/COEP headers), so a settled frame's phases read 0.0 to 0.1 ms
there and only their averages over many frames mean much.

`tests/unit/profileClock.cpp` pins the clock and the times under a fixed one,
`tests/unit/statsOverlay.cpp` the rows, the windows, the settling, the pass-through and
the ids given back on close. `--scenario stats-overlay` (`controltest_stats_overlay`,
`_vulkan`, and `controltest_verify_layout_stats_overlay`) opens it with F10 over the
settled Demo, the clock stepping: frames between refreshes write nothing, a refresh only
the overlay's ids, each refresh shows what the harness counted for the frames of its
window, a hover over the demo list shows on the next refresh and 0 on the one after, a
click through the panel toggles the Button under it, and F10 again gives back every id
it took; then the shell's Stats button follows F10, the overlay sits `Inset` above the
status bar, right-aligned and clear of the button, and a click, F10, F10 and a click
keep the button on exactly while it is open, each telling the handlers once, each click
frame writing only the button's and the overlay's slots and laying out the canvas alone,
and the overlay giving its ids back; and with the Inspector open too (F12), each tool
shows exactly the app's slots (a frame only a tool wrote in, the other opening, closing
or giving ids back, reads 0), the overlay's ids row is the same as without the
Inspector, a hover shows in both and then 0, and closing both gives every id back.

## The depth view

`gweni::tools::DepthView` (`include/gweni/tools/depthView.h`,
`source/tools/depthView.cpp`) draws a canvas's UI in 3D, each slot at the depth of its
`Vertex::z`, through a camera that orbits, pans and dollies round it. The depth
counts shown layers, not raw labels: a label no shown slot uses takes none (the layer
table, below), so the page on show is the most of the stack and not a sliver at the
back of hidden pages and `Canvas::ZGap` gaps; L shows the raw labels. The depth
buffer is gweni's draw order (gapped z labels, glyph *i* of a run at
`z+(i+1)/(glyphs+1)`, overlays at `getZIndex()+1`, a caret at `getOverlayZIndex()`), so
a z that is wrong (a child sharing its parent's depth, a layer a skin Control did not
report through `depthLayers()`, a popup numbered under something) shows as a stack out
of order instead of only as its symptom. It is also the retained model at work: the
camera spins while the renderer writes and uploads nothing. The examples bind F9 and
take `--depth-view [on|off]` (so `?depth-view` on a web page); the library binds no key.

**The renderer hook.** `SlotRenderer::setViewTransform(const float[16])` (column-major,
glm's layout, so glm stays out of `slotRenderer.h`) and `clearViewTransform()`. Both
backends' projection becomes `ortho * T` (`viewProjection()` in `openglCore.cpp` and
`vulkan.cpp`): `T` maps the view's own space (device px, y down, z a z index) into
itself, projectively, so a camera is built in pixels and the existing ortho turns its
output into clip space. The backend rebuilds the matrix in its `viewTransformChanged()`
hook and at `setViewRect`, never per frame, and nothing of the mirrors changes, so a
frame after a camera move writes no slot and uploads no byte. Unset, the projection is
the ortho alone, as before. Neither backend culls faces (GL never enables
`GL_CULL_FACE`; Vulkan's pipelines are `VK_CULL_MODE_NONE`), so a turned view shows the
UI's back.

**`w` is not 1 any more.** Two places assumed it, and both now divide by it, the same
arithmetic exactly when it is 1 (so `docs_samples` and `backend_pixels` are
byte-identical):
- the line style's half-layer-behind depth (`primitive.vert.glsl`):
  `vBehindDepth = behind.z/behind.w*0.5 + 0.5`;
- Vulkan's `CLIP_SPACE_TO_API` (`Vulkan/primitive.vert`, `text.vert`), which maps GL's
  clip-space z to Vulkan's: `z*0.5 + w*0.5`, [-w, w] to [0, w]. With `z*0.5 + 0.5` a
  nearer layer's depth after the divide passes 1 and it is clipped away
  (`tests/viewTransform.cpp` fails on it).

Nothing else depends on the orthographic projection: the SDF anti-aliasing is
`dFdx/dFdy` of `vLocal`, text's of the atlas coordinates, depth is `gl_FragCoord.z`, and
clipping compares the interpolated pre-transform pixel position (`vPixel`) with the
slot's clip box, so a clipped slot is clipped in its own plane however it is seen. One
thing is a little off when the view is turned: `vBehindDepth` is a `flat` varying, so a
line's partly covered pixel lerps its own depth towards the half-layer-behind depth of
the segment's provoking vertex, not of its own point, and along a segment that runs in
depth that rim depth is off by up to the segment's depth change. Only the order of a
polyline's anti-aliased rims against what lies at nearly their depth can change, which
a debug view can live with (a line sits at z+1 over its frame).

**The layer table: depth by shown layer.** A matrix maps z linearly, so it cannot drop
the empty runs of labels; the renderer does. `SlotRenderer::setLayerTable(true)` keeps
`T[z]`, for each of the 65 536 labels, the number of labels below z that a shown slot
uses (a primitive slot that can show, `m_visibleSlots`: styled, with area, not
clip-culled; a text run whose `drawnRange()` is not empty, at `runZ(zIndex)`), label 0
always counted, so a shown label is layer 1 up and layer 0 stays the depth-clear plane,
which the `LESS` test rejects in either view. Turning it on counts every label of the
mirror once; from then on each flush counts again only what changed, the slots in
`updateSlotVisibility` (called for every dirty slot and every cull flip) and the runs in
`markTextDrawList` (every change of a run's hidden, culled, glyph count, level or z goes
through it), each slot's and run's counted label kept in a side array that exists only
while it is on (no field on `TextRun`). Only a flush in which some label's count went
from or to 0 builds the prefix sums again, above the lowest such label, uploads the rows
of the 256x256 R16UI table from the first that changed (`FrameStats::layerUploadCalls`,
`layerUploadBytes`, never in `uploadCalls`/`uploadBytes`, on the `GWENI_UPLOAD_STATS`
line) and calls the listener (`setLayerTableListener`) before its draws. A label whose
count goes to 0 keeps its layer for `layerHoldSeconds()` (`kLayerHoldSeconds`, 1 s of
`platform::getTimeInSeconds()`, stepped in a capture), checked in each flush, and one used
again meanwhile never leaves it: a focused TextBox's or CodeEditor's caret is drawn at a
label of its own and hidden on every blink-off, and without the hold every layer in front
of it moved one spacing twice a second. A label let go after the hold leaves at the first
flush past it (a flush comes only with work, so a settled window may keep it longer).
`setLayerRemap(true)` makes both vertex bodies put each z through it before the view
transform (`shownLayerZ()` in `primitive.vert.glsl` and `text.vert.glsl`, under the
prologue's `LAYER_REMAP` and `LAYER_FETCH`): `T[floor z]` plus z's fraction of the way to
`T[floor z+1]`, so glyph i of a run, at its label plus `(i+1)/(glyphs+1)`, stays between
its run's layer and the next. The line style's behind depth is half a *shown* layer
behind, the remapped z less 0.5, not the remap of `z - 0.5`, which lands on z's own layer
whenever label `z-1` is unused and would let a polyline's later segment fail against an
earlier one's rim. Off, nothing reads the table and the arithmetic is the front view's
(`docs_samples` byte for byte). The order of the layers is the labels', so the draw order
and occlusion are the front view's. On the Demo shell at 1024x768 the shown page takes
0.668 of the 320 shown layers' depth, against 0.508 of the raw labels' (`--scenario
depth-view` requires 0.6); the shell builds only the pages it has shown ("The demo
shell's lazy pages"), so its labels are mostly the page's. With `--eager-pages`, every
page built and the other 84 hidden, it was 0.668 of 320 shown layers against 0.047 of
the raw labels', and counting clip-culled slots as shown (the demo list's entries
scrolled out of view) would have taken it to 0.590.

**The input: a canvas capture, not an overlay control.** A covering control would change
the UI it shows: adding it moves `treeSerial` and renumbers z, taking the mouse un-hovers
the control under it, and taking the keyboard focus ends a caret's blink and commits a
half-typed `ColorEdit` or `DragNumber`. Instead `Canvas::setInputCapture(InputCapture *)`:
while one is set, each of the canvas's `input*` calls (move, button, wheel,
`inputModifierKey`'s keys, characters, the cursor leaving) hands the event to it
(`controls::InputCapture`, `canvas.h`) and returns, so nothing is hit-tested and
`input::`'s state (the hover, the focus, the mouse position, the keys held) stays as it
was. One pointer test per event, none per frame. The UI keeps running: animations, the
caret blink, a tooltip's delay. When the capture goes the canvas has the mouse position
it had, and the next real move hit-tests from there, and a hover made stale by content
moving under the mouse (`Canvas::takeHoverStale`) waits for that too. A key or a
mouse button the canvas has down when the capture is set does not stay down there: no
key repeats while a capture is set (`input::onCanvasThink`), and the release of a key
`input::` has down, or of a left or right button it has down, goes up on the canvas as
well as to the capture, so a held Backspace does not go on deleting once the view is
closed, and a held press (a Button, a slider's thumb, a Window's title bar) ends where
the canvas has the mouse, its mouse focus let go: a Button held under it is clicked, as
a release there would click it. A key or button pressed while the capture is set was
never down on the canvas, so its release after the capture is gone goes nowhere. A canvas deleted with a capture set tells it (`captureCanvasDeleted`). The apps'
F9-F12 are handled in their `app::Window`'s `keyFirst` hook (`capture::toolKey`) before the canvas, so the other tools still
toggle while the view is open. The web reaches the canvas through `input::GLFW3` as
native does, so it needs nothing of its own.

**The tool.** A plain object, not a control: `DepthView::open(canvas, renderer)` (the
canvas skin's renderer by default; a `dynamic_cast` to `SlotRenderer`, and on any other
one line on stderr and nothing opened), `close`, `toggle`, `find`, and
`onOpenChangedCaller`, called after each open and close with the canvas and 1 or 0 (for
a toggle button kept in step; not for a view whose canvas is deleted under it). One
renderer draws one canvas's view at a time. It sets the canvas's `needsRedraw()` on each
camera move, for a loop that waits for one. The camera is built from the renderer's view
rect, so an app calls `DepthView::viewChanged(canvas)` after a resize
(`app::fitCanvasToWindow` does).
The demo shell's **Depth** toggle (`Demo::depthButton()`, left of Stats in its status
bar) is such a button: a click opens the view on the skin's renderer, and it follows
F9, Escape and `--depth-view` through `onOpenChangedCaller` (and `find()` when the
shell is built with the view open). The view takes the mouse, so a click on the button
while it is open does nothing; Escape or F9 leaves.

**The camera** (`DepthView::Camera`), in the view's device px with x right, y down and z
towards the camera:
- the model: the canvas centre on z 0 at the origin, each shown layer `zSpacing` px
  towards the camera; by default (`defaultZSpacing()`) the highest shown layer
  (`highestZ()`, the renderer's `shownLayerCount()` less 1) half the view's width in
  front (the reset spacing; the spacing itself is a factor of it, below). With raw labels (L, `setRawLabels`) the
  renderer draws z as it is, each label `zSpacing` px apart, its gaps and hidden pages as
  they are, and `highestZ()` is the canvas's highest z (`Canvas::highestZIndex()`, the
  last renumber's); switching keeps the spacing factor, so spacing times `highestZ()`,
  the stack's depth, is kept and the front layer stays where it is;
- turned by `yaw` (about the vertical axis) then `pitch` (clamped to ±90°) round that
  centre, and panned across the view;
- perspective: a camera `distance` focal lengths from z 0, the focal length
  `FocalViews` (4) times the view's longer side. A point at depth d from it is drawn at
  `c + (x, y)*focal/d`, so the plane `distance - 1` focal lengths in front of z 0 is
  drawn exactly as in the front view, a nearer layer larger and a farther one smaller;
  orthographic: every layer at the perspective's z 0 size, `1/distance` times the front
  view's;
- at reset (`resetCamera()`) the camera is straight on, in perspective, with the default
  spacing, at `distance = 1 + zSpacing*high/focal` (`high` the highest z, at least 1,
  both from the helpers `apply()` takes them from, so they cannot drift apart): the
  highest z, the frontmost layer, is drawn exactly as in the front view, and every layer
  behind it smaller about the view's centre, z 0 at `focal/(focal + zSpacing*high)` of
  its size (0.889 on a landscape view, where the highest z is half a width in front and
  the focal length four widths; nearer 1 on a portrait one). Each layer is inside the
  front view's rect scaled about its centre, so the whole canvas is on the view whatever
  it holds and wherever (`tests/unit/depthView.cpp`, on a landscape and a portrait
  view). Orthographic draws every layer at that z 0 size, so P at reset does not move
  the back plane. A spacing changed after a reset keeps the front layer where it is (the
  spacing, below), so the picture stays on the view; R puts the spacing back at x1;
- the z index out is fitted to the scene: everything is within the radius of the view's
  half-diagonal and its highest z from the centre, so perspective maps the nearest and
  farthest distances that radius allows to `kMaxZIndex` and 0 (`a + b/d`, which as
  `Z = w*(a + b/d)` is linear in the point), and orthographic maps the radius linearly;
  a 24-bit depth buffer has 256 steps a z index out, so two layers of the Demo shell at
  its default spacing (1.6 px, 0.015 px a raw label) are thousands of steps apart.

The mouse and the keys: left-drag orbits (0.4° a unit), right- or middle-drag pans by
the mouse's device px, the wheel and W/S dolly (0.85 a notch, away from the user is in),
the arrows and A/D move the camera 24 units, P switches perspective and orthographic, +
and - and Alt+wheel space the layers 1.25 times further or closer a press or a notch
(the spacing, below), L switches between shown layers
(the default) and raw labels, R resets (straight on, perspective, the default spacing,
the highest layer at its front-view size) and Escape closes it, as F9 does in the
examples. The view opens at reset. A camera at reset, until the next `setCamera()` (a
key, a drag, the wheel), is fitted again in each flush whose shown layers changed (a
tooltip shown, a page switched): the table's listener (`DepthView::layersChanged`)
rebuilds the transform there, before the draws and with no redraw, so that frame draws
with it; a camera the user moved keeps itself, its spacing factor (so the stack's depth
and the front layer's place) included, `zSpacing` following the new layer count, and
gets a depth range covering the new stack. `viewChanged()` after a resize fits a camera
at reset to the new view, and a moved one keeps its factor as well.

**The spacing.** `zSpacing` is held as a factor of the reset spacing,
`spacingFactor()` (1 at reset), in `MinSpacingFactor`..`MaxSpacingFactor`, x0.1 to x20,
clamped in factor space, so both ends are reached exactly and a step past one does
nothing. The stack's depth is the factor times half the view's width whatever the
layers or raw labels, so it is what is kept as they change (with raw labels the
canvas's highest z, which a renumber moves, is followed in the next flush whose shown
layers changed: `followRawHighestZ()`; a renumber no such flush follows, hidden
controls added, keeps the spacing drawn, and the factor is worked out again from it
before the next camera change acts, `syncRawFactor()`, so the slider reads what is drawn
and `+` and `-` always move the layers apart and together; a factor worked out past
an end stays there until a spacing is set, a step further past it doing nothing). A fixed range in px could
not do it: a page with few shown layers (ButtonDemo) has a reset spacing of tens of px
and the Demo shell's raw labels a hundredth of one. `setSpacingFactor(f)` and
`stepSpacing(n)` (`f` times `ZSpacingStep` to the power n) move the spacing and keep the
**front layer where it is drawn**: its centre, the stack's depth along the turned
model's z axis, is held in place in the camera's space, the pan taking up what the
depth's change moves across the view and, in perspective, `distance` what it moves
along it. Straight on that is `distance` gaining the depth's gain in focal lengths,
`Δs*high/focal`, so the stack deepens away from the camera instead of growing into it
from z 0, where the shell's chrome, numbered last, passed the camera after a few
presses; turned, a distance alone would keep the front layer's depth but slide it off
the view, as the orbit's pivot is z 0. In orthographic `distance` is only the zoom and
stays. Looking straight on, the front layer stays drawn at its front-view size and the
whole canvas on the view across the range, and turned, in either projection, its
corners stay where they were drawn (`tests/unit/depthView.cpp`, on 3 and 600 layers).
The front layer is the end of the stack nearer the camera: seen from behind
(`cos(yaw)*cos(pitch) < 0`, yaw being unbounded), that is z 0, the orbit's pivot,
which the spacing does not move, so there the spacing alone changes, with no pan or
distance; holding the highest layer there would pull the camera into the stack (at yaw
180, `+` to x20 met `MinDistance` and the highest layer moved 130 px).
`distance` is clamped to `MinDistance` from the back plane and to `MaxDistance` (20)
plus the stack's depth, from the front layer, so x20 is reached after a dolly out too. + and
- step it once, and a vertical wheel notch (60 units, `input::GLFW3::processScroll`)
with Alt down once (a horizontal wheel with Alt does nothing, so a trackpad swipe's
sideways part does not space), a trackpad's fraction of a notch in proportion (`pow(ZSpacingStep,
delta/60)`); the plain wheel dollies. Alt is the canvas's `keys::Alt`, which
`input::GLFW3` sends before every key event (`syncModifiers`) and the canvas hands to
the capture (`captureKey`, press and release); the mouse leaving the canvas lets it go,
and so does a lost window focus (`GLFW3::processFocus` releases every key through
`inputModifierKey`, which reaches the capture). A view opened with Alt already down reads
it from `input::isKeyDown(keys::Alt)` and its release reaches the view and the canvas
both. `onSpacingChangedCaller` is called with the canvas on every change of the factor,
on every reset (R and the open) whether it changed or not; a change of the layers or the
view keeps the factor and calls nothing.

The hosted pages (`demo.html`, `controltest.html`, "The hosted site" in AGENTS.md) have a
"Z spacing" range input in their header: the factor on a log scale, x0.1 to x20, set
through both apps' `gweni_web_depth_view_spacing(factor)` export (a factor above 0 sets
it, anything else only reads; "view=open factor=<f>" or "view=closed factor=0"),
disabled while the view is closed and moved to what the view reports, both through
`capture::tellPageOfDepthView` (`Module.gweniDepthViewChanged(open)` and
`Module.gweniDepthViewSpacingChanged(factor)`, each if the page set it). In the browser
emscripten-glfw's wheel listener prevents the page's default on the canvas, so Alt+wheel
neither scrolls nor zooms the page, and Chromium gives it no other meaning (`site.mjs`
requires the Alt+wheel event's `defaultPrevented`, read by a bubble-phase listener on
`window`; `scrollY` and `visualViewport.scale` could not show it, an app page being
`overflow: hidden` and headless Chromium keeping the scale at 1 even for Ctrl+wheel). Two risks no test here can reach, the
container having Chromium and no window manager: some Linux window managers take
Alt+wheel for themselves (xfwm4 zooms the desktop with it), and Firefox shows its menu
bar when Alt is pressed and released alone. + and - work in both cases.

**`--depth-view`** opens it once the first frame has numbered the z labels
(`capture::openDepthViewOnce`, after each `updateCanvas()` in the apps' loops), before
that frame's render, so the mirror is still empty: the table counts nothing yet, and the
camera at reset is fitted to the first table that render's flush builds. Raw labels (L)
show what the numbering does: the demo shell built with `--eager-pages` numbers every
page, the hidden ones too, so its highest z is about 35 000 to 50 000 and the page shown
sits near the back while the demo list and the status bar, numbered after the pages,
stand near the camera.

**Its cost.** Off, a flush tests one pointer (the table's), the vertex stages one
uniform or push-constant switch, and nothing is allocated (`tools/bench.sh compare`
moves no counter). On, a camera move is a matrix built on the CPU and handed to the
backend; the frame after it, like the frames opening and closing the view and pressing
L, enters no control, writes and uploads no slot, lays out nothing and renumbers no z.
The table costs a count per changed slot and run, and a 128 KiB upload as the view opens
and again only when the set of shown labels changes (`layer:` in the scenario's line).

**Backends.** The table is a 256x256 integer texture read with `texelFetch` at
`(z & 255, z >> 8)` in the vertex stage: on GL on a unit of its own
(`OpenGLCore::LayerTableUnit`, after the image pages, saved with the app's state), bound
as each program's draws begin whether the remap reads it or not (0 while there is none:
the programs' unsigned sampler there is active either way, and WebGL 2 refuses a draw
while an app's texture of another format is on that unit), and each program's
`layerRemap` uniform sent as its draws begin, only when it changed;
on Vulkan binding 2 of both set layouts (`VK_SHADER_STAGE_VERTEX_BIT`), uploaded like the
clip-box tables through the frame's transfer commands (the image barriers take the
vertex stage), `layerRemap` in both push blocks, and while there is no table the binding
holds the path's clip-box table, a uint texture nothing reads with the remap off. GL and
Vulkan draw the same picture for the same camera, held to
`backend_pixels`' bound (max |Δ| 1, 0.001 % of the pixels of a turned perspective shot);
desktop GL and GLES byte for byte. WebGL 2 (ANGLE's SwiftShader) differs from native
along the edges of turned quads and glyphs (up to 64 levels on 0.17 % of ButtonDemo's
pixels; interiors equal): the two rasterisers place a sub-pixel edge differently, which
the axis-aligned front view never shows, so the web's comparisons are not run on it.

`tests/viewTransform.cpp` pins the hook on every backend (the identity and none draw the
front view uploading nothing, a whole-pixel translation moves every pixel by exactly
that much, a view from behind is mirrored with the far layer in front, a perspective
camera draws its reference layer as the front view and a nearer one larger and in
front, overlapping slots at gapped labels draw the front view byte for byte with the
remap on, and under a shear draw what their shown layers draw with it off),
`tests/unit/layerTable.cpp` the table, `tests/unit/inputCapture.cpp` the capture and
`tests/unit/depthView.cpp` the tool on a `MirrorOnlyRenderer` (a hidden subtree of 1, 10
or 1000 controls takes no depth and leaves the reset camera as it is; a view opened
before the first frame fits it). `--scenario depth-view` (`controltest_depth_view`, `_vulkan`,
through `tests/depthView.cmake`, which runs it twice and requires byte-identical PNGs,
and `controltest_verify_layout_depth_view`) opens it with F9 on ButtonDemo, the clock
frozen and the mouse resting on "Toggle Me", sets a turned perspective camera, moves it
with a left-drag, the wheel, Left, P and +, clicks on the toggle and closes it with F9:
every one of those frames enters no control, changes, writes and uploads nothing, lays
out nothing, renumbers no z and hit-tests nothing, the click presses nothing, the
hover, focus, tree serial and live ids are kept, and the frame after the close is the
one before the open, byte for byte; L and L again are two more such frames, the stack's
depth kept; the table is uploaded in the open frame alone; on ButtonDemo and on the
demo shell the spacing is swept (+ to x20 and once past it, Alt+wheel notches, a half
one among them, to x0.1 and once past it, Alt up and a plain notch in and out), every
frame of it idle, the front layer drawn where it was (within 0.05 device px, turned
and orthographic on ButtonDemo) and both ends reached exactly; and on the demo shell at 1024x768 the shown page takes at least 0.6 of the
shown layers at reset.
`backend_pixels` holds its shots on Vulkan to GL's.

## The URL, history, links and storage (`platform.h`)

An app reached through deep links (`/app/tasks/42?view=backlog`) keeps its state in
the URL, opens external links in a new tab, keeps a draft across a reload and shows
times in the user's zone. `gweni::platform` has a small set of functions for that, the
same on every target: the browser's own behaviour in a page, a native equivalent or an
in-process stand-in elsewhere, so the app is written once. Fetch and WebSocket stay the
app's (Emscripten's own APIs), and nothing here needs ASYNCIFY or another main loop.

- **The URL helpers** (`source/platforms/url.cpp`, plain string functions): `Url {path,
  query, hash}` with `parseUrl`/`formatUrl` (split at the first `?` and `#`, nothing
  decoded), `parseQuery`/`buildQuery` (`+` a space, `%XX` a byte, so UTF-8 comes back as
  it went; a key with an empty value is written alone, so `?stats-overlay` stays a flag),
  `splitPath`/`joinPath` (each segment decoded or encoded on its own, so `%2F` is a `/`
  inside its segment; an empty segment and a trailing `/` are kept). There is no router:
  the app matches `splitPath(parseUrl(currentUrl()).path)` itself.
- **Three forms, no resolver.** `pushUrl`/`replaceUrl` take `/path[?query][#hash]` (all
  three parts replaced), `?query[#hash]` (the path kept) and `#hash` (the path and query
  kept), and refuse anything else with `false` and one stderr line: a relative path
  (`tasks/42`), a scheme or a host (`https://...`, `//host/x`), a `.` or `..` segment
  (encoded or not), and a character a browser would percent-encode itself in that part
  (a space, a control or non-ASCII byte, `"`, `<` and `>` anywhere; `\`, `^`, `{`, `|`,
  `}` in the path; a backquote in the path or hash; a `'` in the query: Chromium's sets,
  measured byte by byte through `location` by `tests/webPlatform.cpp`). So what
  `currentUrl()` gives is never refused in the part it came from: the demo copies the
  hash it keeps as it is, and `#a|b` in the address bar stays pushable. One function, `detail::resolveUrlTarget`
  (`source/platforms/urlTarget.h`), turns the argument into the whole new path, query and
  hash on every target, and the web hands that to `history.pushState`/`replaceState`
  made absolute against `location.href`. With no relative resolution anywhere, the
  in-process history and the browser cannot disagree, a page's `<base href>` cannot
  change what a push means, and `currentUrl()` gives back exactly what was pushed (no
  character in it is one the browser rewrites).
- **Back and forward.** `historyBack()`/`historyForward()` move the history and
  `setUrlChangedHandler(fn)` is told the new URL; the app's own push or replace is never
  delivered. On the web they are `history.back()`/`forward()` and a `popstate` listener
  (installed with the first handler, removed with an empty one and when the runtime
  exits) that calls the exported `gweni_platform_url_changed`. A DOM event is a task of
  its own, outside the main loop's frame, as input is, so the handler runs between frames
  and never inside the render walk; `history.back()` is asynchronous, so it runs on a
  later task, and it also runs for the browser's own buttons and a hash edited in the
  address bar. Elsewhere the history is an **in-process stack** starting at `/`: a push
  drops the entries forward of the current one, and back and forward call the handler
  inside the call. A desktop app given a deep link on its command line passes it to
  `replaceUrl` at start-up; there is no other way to set it.
- **Opening a link.** `openUrl` takes `http` and `https` with a host and `mailto` with an
  address, and refuses every other scheme (`javascript:`, `file:`, `data:`, ...), a space
  or a control character, with one stderr line. On the web it is `window.open(url,
  '_blank', 'noopener,noreferrer')`; with `noopener` it returns null whether a popup
  blocker stopped it or not, so a blocked tab cannot be told apart and `openUrl` does not
  claim to. A link opened from a click or a key works: emscripten-glfw delivers input
  inside the DOM event, which carries the user's activation. One opened from a timer or a
  fetch callback may be blocked. On Linux it is `xdg-open` (`open` on macOS,
  `ShellExecute` on Windows), started through fork and exec with the URL as its one
  argument, never through a shell, in a grandchild the app never reaps; a failed exec
  comes back through a close-on-exec pipe, so `openUrl` returns false when there is no
  opener. `setOpenUrlHandler` replaces the opener (after the checks), for tests.
- **Storage.** `storageGet`/`storageSet`/`storageRemove`/`storageKeys` keep UTF-8 strings,
  every key under `setStoragePrefix`'s prefix (on every target), so apps sharing a store
  do not collide. On the web the store is `localStorage` (a write over the quota returns
  false with the old value kept). Elsewhere it is the JSON object in the file
  `setStorageFile` names, loaded whole when it is set and written whole on every change:
  into a temporary file beside it, flushed, then renamed over it, so the file is the old
  one or the new one and never part of either; a `storageSet` of the value already
  there, or a `storageRemove` of a key not there, writes nothing. It is not a database: two instances on one
  file each write what they hold, and the last one wins. With no file the values are in
  memory, and the first use says so on stderr once per process.
- **Names.** `timeZoneName()` is the IANA zone (`Intl.DateTimeFormat().resolvedOptions()
  .timeZone` on the web; elsewhere `TZ`, or the zoneinfo file `/etc/localtime` links to,
  or `/etc/timezone` where `/etc/localtime` is a copy and not a link, `UTC` with no
  `/etc/localtime`, empty where none of them names it), `localeName()` the BCP 47 locale
  (`navigator.language`; elsewhere `LC_ALL` or `LANG` without its codeset, so
  `en_US.UTF-8` is `en-US`, and `en-US` for `C`). Under
  Emscripten `localtime_r` already uses the browser's offset, so a name is all an app
  needs to label its times; there is no zone database or date formatting here.
- **Under node** (the web tree's `unit:` tests) there is no `window`: every function keeps
  to the in-process version, so `tests/unit/browserPlatform.cpp` runs there unchanged,
  and `tests/webPlatform.cpp` pins the browser's in `gweni_unittests.html`.
- **No window title.** The app owns the GLFW window on both targets and
  `glfwSetWindowTitle` sets `document.title` in emscripten-glfw, so the library, which
  owns no window and links no GLFW, has no title call.

**A page that keeps its state in the query** sets `Module.gweniQueryArgs = false` beside
`Module.gweniDefaultArgs` (`examples/openglcore/web/pre.js`): main then gets the default
arguments alone, instead of every query key as `--key value`, which ControlTest and
OpenGLCore would refuse, and the app reads `currentUrl()` itself. `pre.js` never reads
the path.

**A page served at every path** (the orchestrator serves its frontend at every
`/app/...`) must load its script absolutely (`src="/app/OpenGLCore.js"`) or set `<base
href>`: a relative `src` at `/app/tasks/42` loads `/app/tasks/OpenGLCore.js`, and
Emscripten finds the `.wasm` and `.data` next to the script (`scriptDirectory`), so the
script tag is the one URL that matters. gweni's own pages (`shell.html`,
`tools/site/*.html`) are served from a directory and stay relative; `web_navigation`
serves `OpenGLCore.html` at every `/app/` path with `<base href="/">` put in its head.

**The demo shell** uses the query alone, since GitHub Pages cannot serve every path.
`Demo::setPageShownHandler` reports each page shown and whether the user picked it from
the list or the app showed it (`showDemo`). OpenGLCore's window (never a capture, so
what a capture draws never depends on an earlier run) pushes `?demo=<Name>` for a pick,
keeping the query's other keys, and replaces the URL for a page it showed itself
(`--demo`, the stored page, back or forward) or one picked while it is already shown, so
restoring a page never grows the history and Back always shows another page; the hash
is kept as `currentUrl()` gave it; its URL-changed handler shows the page the URL names (the start page if none).
It stores the page last shown (`localStorage` under `gweni-demo/` on the web,
`$XDG_STATE_HOME/gweni/OpenGLCore.json`, or `~/.local/state/gweni/...`, elsewhere, so a
desktop run prints nothing) and shows it at start-up when `--demo` names none, and titles
the window `gweni — <Name>`. With neither, the page the shell is built showing (its
first, `Demo::shownDemo()`) is the page shown: titled and stored at once, so a pick of it
replaces, with the URL left bare, which already names the start page. The status bar's "gweni on GitHub" link opens
`Demo::LinkUrl` with `openUrl`. `web_navigation` (`tests/web/navigation.mjs`) checks all
of it in Chromium on `OpenGLCore.html` and `demo.html`.

## The clipboard (`platform.h`)

`platform::getClipboardText()` and `setClipboardText()` are an in-process buffer
unless the app installs a backend for the system's clipboard. A window's app does; a
capture, a test and the bench do not, so what they paste never depends on the host.

- **The backend.** `platform::setClipboardBackend(get, set, request)` replaces the
  buffer: `get` and `set` answer `getClipboardText()` and `setClipboardText()`, and
  `request`, if given, answers `requestClipboardText(reply)`, holding the reply and
  calling it whenever the text arrives. An empty function keeps the buffer for that
  call, and all three empty give the in-process clipboard back (a test that installs
  a fake one does that on its way out: the state is process-global). With no backend,
  or one without `request`, `requestClipboardText` answers inside the call, so a
  scripted Ctrl+V still pastes in its keystroke.
- **A paste is a request.** `TextBox::onPaste` and `CodeEditor::onPaste` ask
  `requestClipboardText` and insert the text when it comes, as one paste step. The
  reply holds the control's id, not a pointer: `controls::Base::getControlById(id)`
  finds the live control, or null once it is deleted (`~Base` clears its entry, and
  ids are never handed out again), so an answer for a box deleted meanwhile does
  nothing. Copy and cut call `setClipboardText`, which is also what a Copy button calls
  (TextBoxDemo has one): on the web from an input handler, whose user activation the
  browser's write needs.
- **Who installs it.** `input::GLFW3::useSystemClipboard(window)` (a header compiled
  into the app; the library does not link GLFW) installs GLFW's
  (`glfwGetClipboardString`, `glfwSetClipboardString`; an empty or non-text clipboard
  pastes nothing, without a GLFW error line), and null gives the buffer back, before
  the window is destroyed. The examples call it for the interactive window only:
  `GlDevice::open` for a shown GL window and the Vulkan window
  (`app::DeviceOptions::systemClipboard`, which ControlTest's `--window-test`
  turns off), undone by `destroyContext`. Another `input::GLFW3` app calls it once with
  its window. On X11 the text is the `CLIPBOARD` selection: after a copy the window owns
  it and serves other clients from `glfwPollEvents()`, which the window loop runs, and
  loses it when it closes (the X11 rule). `clipboard_x11` (`tests/clipboardX11.cmake`)
  holds both directions to another X client, `gweni_test_clipboard`
  (`tests/x11/testClipboard.cpp`), with ControlTest's `--clipboard-test`, a script in a
  shown GL window under Xvfb, and `--wait-clipboard-change`, which polls the window
  until the other client has taken the selection.
- **In a browser page** `useSystemClipboard` calls `platform::useBrowserClipboard(true)`
  (`crossPlatform.cpp`'s `EM_JS` glue), so the interactive page has the browser's
  clipboard and a headless page capture keeps the buffer. emscripten-glfw's own would
  not do: its `glfwGetClipboardString` gives the text of the last paste event, and
  gweni's Ctrl+V runs on keydown, before the browser fires that keystroke's paste, so it
  would paste the clipboard as it was before; and its copy listener, finding no DOM
  selection, writes `' '`. So gweni listens to `copy`, `cut` and `paste` itself, on
  `window` in the capture phase, before emscripten-glfw's listeners on `document`, which
  never see an event gweni takes (`stopImmediatePropagation`). emscripten-glfw leaves
  Ctrl+C, X and V to the browser (no `preventDefault`), so the event follows gweni's
  keydown in the same task:
  - a copy or cut: `setClipboardText` records the text, and the event writes it
    (`clipboardData.setData`, `preventDefault`). It also calls
    `navigator.clipboard.writeText`, which is the write for a copy no event follows (a
    button's click); in a keystroke both write the same text. A copy with nothing
    recorded (no selection in the box) leaves the clipboard as it is;
  - a paste: `requestClipboardText` holds the reply, and the paste event answers it with
    the clipboard's text at that moment, before the next frame. With no paste event (a
    paste from a click), a task later it reads `navigator.clipboard.readText()` if the
    page may, and otherwise pastes nothing;
  - a copy or paste for another element of the page (a text field, a selection of the
    page's own text with the focus off the canvas) is left to the browser.

  `getClipboardText()` there is the text last copied or pasted in the page.
  `Module.gweniClipboard` keeps `writes` (the copy and cut events gweni wrote in) and
  `answers` (how each paste was answered: `paste`, `readText` or `none`), which
  `web_input`'s clipboard check reads: headless Chromium fires a native paste event for
  Playwright's Ctrl+V. Cmd+C/V on a Mac reach no accelerator yet (gweni's are
  Ctrl-only, #658).
- **Ctrl+letter runs once.** emscripten-glfw also sends Ctrl+letter's letter as a char
  event, right after its key event (native GLFW sends none), and
  `Canvas::inputCharacter` ran the accelerator a second time, so on the web every
  Ctrl+letter accelerator ran twice (a paste pasted twice, Ctrl+Z undid two steps).
  `input::GLFW3::processCharEvent` drops a char that follows a Ctrl+letter press
  (`tests/unit/clipboardBackend.cpp`).

## The edit lifecycle

Every value editor reports the user's edits apart from the app's own sets
(`include/gweni/controls/valueEditor.h`, #991). It holds a `controls::ValueEditor`, a plain
object, and returns it from the virtual `Base::asValueEditor()` (null for every other
control), so code that edits values without knowing their types (copy and paste, and later a
property grid or a table's cell editing) reaches every editor the same way, with no
`dynamic_cast` and no second control base. It holds:

- `onEdit`, fired with `EditPhase::Begin`, `Update`, `Commit` or `Cancel` in
  `event::Info::integer`, the part edited in `info.control` (a composite's field, stop, box
  or thumb; the editor itself when it has no parts) and the editor in `info.controlCaller`;
- `valueText()` and `setValueText(text)`: the value through the editor's own format and
  parse (a parser goes through the editor's own setter, so its change event fires as for
  any set; text that is no value changes nothing and returns false);
- `isEditing()` and `editPart()`, whether an edit is in progress and on what.

**The rules.** An edit is a Begin, one Update per real change of the value, then a Commit or a
Cancel; before a Cancel the editor has put the value from the Begin back, and that restore
fires its change event as any change does.
- A **drag** begins on its first motion (a press with no motion is no edit), commits on the
  release (or whatever else ends it: a disable, a hide, the app's own change of what it
  drags) and cancels on Escape: a DragNumber's, a Slider's or a RangeSlider's thumb, a
  Knob's, a GradientEditor's stop, a CurveEditor's key or tangent, the HSV picker's box and
  hue strip. Escape goes to the keyboard focus, which the press gives (a Slider, the HSV
  picker's `ColorLerpBox` and `ColorSlider` take it now, with no Tab stop for the last two),
  and inside a Popup the focus is offered it first, so a drag's Escape cancels the drag and
  leaves the popup open (#672).
- **Typed entry** begins as it opens (DragNumber's and Knob's box, typing into a TextBox, a
  DateEdit or a TimeEdit), commits on Return or a lost focus and cancels on Escape. Typed
  entry committed with the text it opened with keeps the value unrounded (#721). A
  TextBox's Escape is **opt-in** (`TextBox::setEscapeCancelsEdit(true)`): a plain box still
  passes Escape on (a prompt dialog's cancel), and its Return press still goes on up to the
  parents (a dialog's default button), its release committing. `onLostFocusCaller` fires
  before the lost focus's commit, so a handler's work on the value (a ColorEdit's clamp) is
  inside the edit. A DateEdit's and a TimeEdit's edits are the value's, not the text's
  (`SectionedEdit`): typing that leaves the text unlike the value begins one, the text read
  on Return, a lost focus or a step commits it (an Update when the value changed) or, when
  it is no value, cancels it.
- A **key step**, a **paste** and a **discrete pick** (a Switch, a MultiStateButton's cycle, a check, a segment, a combo
  option, a calendar day, an A/P, a GradientEditor's nudge, delete or added stop, a
  CurveEditor's arrows, Delete, double-click add or key-menu entry) are Begin, Update and
  Commit in one call (`ValueEditor::discrete()`), after the change; a pick that changes
  nothing (one turned back by its own change handler, a step at a limit) is no edit.
- A **composite** reports one lifecycle on the outer editor, the part in `info.control`:
  VectorField's components, CheckBoxWithLabel's box, ColorEdit's fields and picker, the HSV
  picker's box, strip and number fields, ColorPicker's sliders and fields, GradientEditor's
  handles, ColorEdit and position field, CurveEditor's plot and fields.
  `ValueEditor::forward(info, part)` passes a part's edit on, an Update only when the
  composite's `valueText()` moved (a hue dragged over a grey changes no colour and reports
  nothing); a part's discrete edit fires its Begin after its change (`inDiscrete()`), and
  forward reports its Update all the same; `changed(part)` is the composite's own change
  inside an edit (ColorEdit's clamp of "300" to 255 as its field loses the focus).
- **No setter fires `onEdit`**, `setValueText()` included. The change events stay as they
  were (Qt's `valueChanged` beside `editingFinished`): `CheckBox::setChecked` and
  `Switch::setOn` take a `doEvents` (default true, as they always fired), and
  `property::CheckBox::setPropertyValue(v, false)` now honours its flag. So an app tells its
  own changes from the user's by listening to `onEdit`.

**Modifiers.** Shift is coarse (ten times) and Alt fine (a tenth), on drags and key steps, on
every editor: DragNumber, Slider (a key step a hundredth of the range or a notch), RangeSlider,
NumericUpDown (Shift ten), the Knob (whose Shift was fine before this) and the CurveEditor's
arrows (a plot unit). GradientEditor's handle nudge is 0.01, 0.1 with Shift and 0.001
with Alt.

**Copy and paste.** On a focused editor Ctrl+C copies `valueText()` and Ctrl+V pastes it
(`ValueEditor::addClipboardAccelerators`, which deletes a Ctrl+C or Ctrl+V caller already
there, a TextBox's own, before it puts its own in, with the control's `AccelOnlyFocus()`
true, since the accelerator walk reaches every control): a numeric editor's text at full precision
(`ValueEditor::numberText`), a check's or a switch's "1" or "0" (`boolText`, `parseBool`), a
colour's "#RRGGBBAA", a gradient's stops, a curve editor's keys a line a curve, a date's ISO
form. A paste is one discrete edit, and the user's change: it fires the change event a user's
change fires, where the parser's setter fires none too (`ValueEditor::isPasting()`: a
RangeSlider's, a SearchComboBox's, the HSV picker's, a DateEdit's and TimeEdit's), so a
ColorEdit follows a paste on its open picker. A disabled editor, or a disabled part, takes no
paste, though it may keep the focus. Text that does not parse, or the value already shown,
changes nothing and fires nothing (blank text, an empty clipboard, is no value, so a CurveEditor
keeps its keys, except where empty is a value: the TextBox family's value is its text, so blank
text empties the box; a multi-select SearchComboBox, and SegmentedButtons in `Multi` mode or
with `setAllowNone(true)`, take it as nothing selected; and a DateEdit or TimeEdit with
`setAllowEmpty(true)` takes it as its empty value); an answer that comes after its editor was
deleted does nothing (the editor looked up again by its id). The parts take them where the focus is: a
RangeSlider's thumbs, a VectorField's fields (each its own component), a ColorEdit's swatch
(which a press now focuses), a segment, a CheckBoxWithLabel's box, the HSV picker's box
and hue strip, a GradientEditor's handles, a CurveEditor's plot. A focused ColorPicker
copies and pastes its colour too. The HSV picker's box and strip copy and paste the colour,
with the focused part in the paste's events; ColorPicker's sliders keep their channel
clipboard, and text fields retain TextBox's selection clipboard. SearchComboBox custom
values accepted on Return, a lost focus or the Add row are discrete edits too.

EditLifecycleDemo (ControlTest's `--list`, not the shell) logs each editor's phases; the
`knob`, `range-slider`, `gradient-editor`, `curve-editor`, `date-time`, `segmented`, `switch`
and `interaction` (DragNumber, VectorField) scenarios each end with an Escape round trip that
gives back the frame from before the press byte for byte (a pick's press let go off it after
Escape is no edit), and `tests/unit/editLifecycle.cpp` is the table of every editor.

## Editor states

`ValueEditor` holds three states an app sets on any editor (#998): `setMixed` (a property
inspector over objects whose values differ), `setReadOnly` (a locked value) and `setInherited`
(a value from a parent or a prefab), each read back with `isMixed()`, `isReadOnly()`,
`isInherited()`. The setters fire no `onEdit` and no change event, and the same state again does
nothing; each change calls the editor's state handler (`ValueEditor::setStateHandler`), which maps
it onto the editor's own look.

**Mixed** shows `ValueEditor::MixedText` (an em dash) or an indeterminate look, and no value:
`valueText()` is empty and `copyValue()` copies nothing. The app's sets meanwhile keep it and set
the value beneath (its change event fires as ever, but for the `TextBox` family's, below). A user's edit gives it a value and clears it in
that edit's own lifecycle, with an Update even when the value beneath stays (the shown value
changed): a drag or a key step starts at the value beneath (the editor's value, which starts in its
range), typed entry opens empty (committed untouched, it stays mixed), and a paste clears it after
the parser's set. Escape cancelling a drag puts the mixed state back with the value. So far:

- `DragNumber` (its old `setBlank` folded in; a CurveEditor's footer fields are mixed with no one
  key selected) and `Knob` show the dash, the Knob drawing no value arc or indicator.
- `Slider` hides its thumb's slot (the thumb still takes the mouse) and shows the dash as its value
  text; its typed entry (a double-click or a Ctrl+click) opens empty.
- `PropertySlider` is mixed on both its parts: an edit of either clears the row's (the other part
  shown with the value beneath), and one that leaves its part mixed (cancelled, or the field's
  typed entry committed untouched) makes the row mixed again; read-only and inherited reach both
  parts. A composite clears its own mixed before it forwards its part's Begin
  (`ValueEditor::forward(info, part, unmixed)`), so its part's first Update is reported even when
  the value stays the one beneath (a typed 50 over the 50 beneath), as a standalone editor's is.
- `VectorField` is mixed as a whole when every component is: the row's `setMixed` sets every
  component (and one added later), `setComponentMixed(i, on)` one, a component's edit clears that
  one alone, and a paste into the row gives every component its value; with only some components
  mixed the row is not, but is `isPartlyMixed()` (`ValueEditor::setPartlyMixed`), so its
  `setMixed(false)` still clears them.
- `CheckBox` draws a dash (a 2-unit bar half the box wide, the `CheckMixed` surface, `Muted`
  while disabled) in the tick's slot, whatever it holds beneath; a click (on the box, its row's
  label, Space) checks it and clears mixed, one discrete edit even when it was checked beneath. A
  `CheckBoxWithLabel`'s row and box are mixed together (the row's `setMixed` sets the box's, the
  box's edit clears the row's).
- `Switch` puts its thumb at the track's centre (`thumbTarget()`, the thumb sliding there as it
  does to an end) on the off look; `setOn()` beneath moves no thumb, and a click, Space or Return
  turns it on and clears mixed, one discrete edit, the thumb sliding from the centre.
- The `TextBox` family shows no text and the dash as its hint (shown focused too, the app's own
  hint kept beneath and back once cleared); the app's `setText` sets the text beneath (`getText()`
  is "" meanwhile), clearing the undo history when it changes it, as unmixed, and fires no `onTextChanged`, the shown text staying "" (the one change event a
  set beneath does not fire), the app's clear shows it again, the user's first change of the text
  (`setEditedText`: typing, a delete, its own paste) clears it keeping what was typed, so typed entry
  starts empty, a `pasteValue()` (Ctrl+V on a composite's field) firing `onTextChanged` once as
  unmixed, even of the text beneath, and Escape cancelling that edit (`setEscapeCancelsEdit`) makes it mixed again with
  the text beneath kept. Mixed, the box takes no undo or redo (Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z do
  nothing): the history is the text beneath's, which is not shown, and the app's clear gives the
  text and its history back. The user's edit that clears it drops that history first, so its own
  step is the first and an undo past it gives back the "" it replaced, never the text beneath or
  an earlier text of it; it clears the box's own mixed before its Begin, so a composite's field
  (a ColorEdit's) drops its history too, though the composite answers that Begin by clearing its
  parts' mixed the app's way. `NumericUpDown` is one, its `getIntValue()` the value beneath, a button or
  key step starting from it. A `PasswordTextBox` keeps its mask: mixed's own text changes go through
  the virtual `setMixedShownText()`, and its `setText` sends the app's password beneath.
- `ComboBox` shows the dash, `selectItem()` moving the selection beneath; a pick, or Up or Down (from
  the first or last item, the item beneath itself), clears it, one discrete edit.
  `SearchComboBox` shows the dash (in its field when filterable) and, in multi-select, hides its
  chips, which take no room; a user's pick clears it before its event (`callEvent`), one discrete
  edit even of the option beneath. The field holding what `showSelection()` gave it
  (`fieldValueText()`: the dash while mixed) is no typed text, so a free-text box's focus pass or
  Return commits no "—" and Escape goes on to its parents. Typed text that is taken is the user's
  edit too, one discrete edit that clears mixed: an option's label (the option beneath included, as
  a pick of it) and an accepted custom value (the Add row, Return, a focus pass), which the box
  then shows, a multi-select's custom value picked beneath included.
- `ColorEdit` gives its swatch a neutral fill (`ColorButton::setMixed`, the `ColorSwatchMixed`
  surface, its tooltip the dash) and every field the TextBox's mixed look; a user's edit of a field
  or the picker clears every part at its Begin, the colour beneath shown and the edit going on from
  there (its Update reported even when the colour stays the one beneath, as `PropertySlider`'s),
  and its Cancel makes it mixed again with the colour beneath.

`ColorEdit::setDisabled` disables its swatch, labels and fields (#724), those of a new mode too; the
picker closes with its disabled anchor and opens on none (the popup's rule).

**Read-only** keeps the editor showing its value and taking the focus, a selection and Ctrl+C,
but no drag, key step, typed entry, pick, toggle or paste (`pasteValue`), so it fires no `onEdit`.
An edit in progress as it is set ends keeping what it did (a drag commits, typed entry not yet
applied is cancelled, a TextBox's open typing step commits). Each editor guards its own input:

- `DragNumber`, `Knob` and `RangeSlider` (`takesEdits()`: neither disabled nor read-only) take no
  drag, step or typed entry, a DragNumber's and a Knob's cursor the arrow meanwhile; a `Slider`'s
  thumb and track take no press (the press still focuses it), its keys step nothing and neither a
  double-click nor a Ctrl+click opens its typed entry; `VectorField`, `PropertySlider`,
  `HSVColorPicker` and `ColorPicker` set it on their parts
  (`ValueEditor::setPartsState`, every editor under the composite), a colour box or hue strip
  moving nothing on a press or a drag, and ending one held as it is set (committed, so Escape
  after it puts nothing back).
- The `TextBox` family's read-only is `setEditable(false)`: either sets the other. `NumericUpDown`'s
  buttons and keys step nothing; a `DateEdit`'s and `TimeEdit`'s value editor (`SectionedEdit`'s
  own) maps onto the same `setEditable`, so a DateEdit's calendar button is disabled too; typed text
  not yet read when it is set is reverted and the value's edit cancelled, so a lost focus after it
  takes nothing.
- `CheckBox`, `CheckBoxWithLabel` (its box with it) and `Switch` take no toggle;
  `MultiStateButton` takes no cycle, still taking the focus and Ctrl+C;
  `SegmentedButtons`' keys move the focus alone and a segment's press selects nothing.
- `ComboBox` opens no list (an open one closes) and its keys pick nothing; `SearchComboBox` opens no
  list, picks nothing, its field takes no typing and its chips show no x (a chip without its
  remove button is narrower, so that lays the box out once).
- `ColorEdit`'s fields are read-only and its swatch opens no picker (an open one closes);
  `GradientEditor`'s handles take the focus (selecting their stop) but no drag, nudge, delete or add,
  its colour and position fields read-only; `CurveEditor` still zooms, pans and selects (a click, a
  marquee), but drags, adds, nudges and deletes no key and opens no key menu, its footer fields
  read-only.

`tests/unit/editorStates.cpp` tries every kind of edit on each editor read-only (nothing changes,
no `onEdit`, Ctrl+C copies its value) and then writable (the same attempts edit it).

**Inherited** (a value taken from a parent or a prefab) edits as ever and is drawn in its family's
inherited look, one theme entry per family, added to the registries as every surface and text
colour is: a dimmer text colour, `TextBoxInheritedText` (the TextBox family, NumericUpDown,
DateEdit, TimeEdit, a ColorEdit's and an HSVColorPicker's fields, a SearchComboBox's field),
`DragNumberInheritedText` (DragNumber, a VectorField's components, a GradientEditor's position
field and a CurveEditor's footer fields), `KnobInheritedText` (the Knob's value text),
`SliderInheritedText` (a Slider's and a RangeSlider's value texts) and `ComboBoxInheritedText`
(ComboBox and SearchComboBox), or a surface for an editor whose value is a look, its value's
indicator only: `CheckInherited` (a CheckBox's tick or dash, a CheckBoxWithLabel's with its
box), `SwitchInherited` (a Switch's track while on and at rest) and `SegmentInherited` (a selected
segment at rest). A composite sets it on its parts (`ValueEditor::setPartsState`, which read-only
uses too). The text colours are applied in each control's `updateColors()` (so a theme edit reaches
them), a change rewriting the glyph colours alone and laying nothing out; the surfaces are read by
the renderer, a change writing the control's slot alone; clearing it gives the earlier look back
(`tests/unit/editorStates.cpp`).

EditorStatesDemo (`examples/demo/editorStates.{h,cpp}`, ControlTest's `--list`, not the shell) is a
grid of a row per editor (DragNumber, Slider with its value text, Knob, NumericUpDown,
VectorField, CheckBoxWithLabel, Switch, ComboBox, SearchComboBox, ColorEdit in its hex mode and
TextBox) and a column per state: as it is, mixed, read-only, inherited and disabled, each row's
editors holding one value. `ControlTest --scenario editor-states` (`controltest_editor_states`,
its `_vulkan` twin and `controltest_verify_layout_editor_states`, at 900x520) sets and clears each
state on the first column's editors: each frame writes the editor's ids alone (those the state
made, a mixed TextBox's hint, included) and changes no pixel outside it, lays out at most one pass
entering no more than four a control of its subtree and its way up where the shown text changes
width (mixed: the dash; 16 entries for a DragNumber, four each for its Text, itself, the demo and
the canvas) and none
elsewhere (read-only, inherited, disabled, and a CheckBox's and a Switch's mixed look), fires no
`onEdit`, and the clear gives the frame before the set back. Read-only, a click, a drag, the keys,
typing and a paste change nothing and fire no `onEdit`, the press focuses the editor (a CheckBox
takes none) and Ctrl+C copies its value; mixed, the first user edit (a drag, a click, a key step,
typing or a paste) clears it with one Begin, Update(s), Commit, a DragNumber's and a Knob's drag
going on from the value beneath.

## The raw key path

A terminal (#945) needs every key as a keyboard names it: F1..F12, Insert, the
keypad, Ctrl+C, Ctrl+letter and Alt+letter, with their modifiers, pressed,
repeated and let go. gweni's own key path cannot give that: its `keys::` set
holds the 20 keys its controls act on (Return to PageDown, F4, and F2 for a
DataTable's cell editor), a
Ctrl+letter reaches the canvas only as an accelerator character, and a
character with Ctrl held is dropped. The raw key path is a second way in,
offered first, that only a control which asks for it sees, so nothing changes
for any other (`tests/unit/rawKeyPath.cpp`, `tests/unit/rawKeys.cpp`).

**The key set** is `rawkeys::` (`include/gweni/platforms/inputEvent.h`): every
key GLFW names but F13..F25, the left and right modifiers apart, with
`rawkeys::name()` the names ControlTest's `--key` and `app::Headless::key()`
take for them (`f1`, `insert`, `kp-5`, `left-bracket`, `right-control`, ...;
`source/app/keys.cpp`). It is a set of its own rather than more `keys::`
codes: `Base::onKeyPress` (which hands an unhandled key to the parent), the
held-key state and its repeats and `InputCapture::captureKey` all run on
`keys::`, and a letter or F1 there would reach every control. A letter or
digit is the key at that place on a US layout, as GLFW's key codes are, so a
Ctrl+letter is named by the key's position; what a key types comes as
characters, in the layout's letters.

**What a control opts into.** `Base::wantsRawKeys()` returns true (it is false by
default), and `Base::onRawKey(const RawKeyEvent &)` gets the key, the
`rawkeys::Mod*` bits (Shift, Control, Alt, Super) and the action, `Press`,
`Repeat` or `Release`. A press it returns true for is taken; one it returns
false for goes on the usual way. That return is the control's key filter: a
terminal gives back Ctrl+Shift+P, and the canvas's command palette
accelerator runs.

**The order a key takes:**
1. The app's tool keys first: `app::Window`'s `keyFirst` hook runs before the
   GLFW translator, and in ControlTest and OpenGLCore `capture::toolKey` takes
   F9..F12 there (the depth view, the stats overlay, the theme editor, the
   inspector).
2. `input::GLFW3::processKeyEvent` syncs the modifiers, then offers the key
   raw (`IInputEvent::inputRawKey`, `Canvas::inputRawKey`).
3. A press the control takes goes no further: no accelerator, no `keys::` code,
   no `onKeyPress`. A modifier key goes on the usual way too, so the held
   state that `input::isShiftDown()` and the rest read stays right for
   everyone.
4. A key not taken goes as it always has: a Ctrl+letter to the accelerators
   (`input::handleAccelerator`), then the `keys::` code to the focus's
   `onKeyPress`, and what it types to `onChar`.

**Who is offered a raw key.** `Canvas::inputRawKey` offers a press only to a
keyboard focus that:
- is on that canvas and `visible()`;
- is allowed by the modal stack (`modalAllows`);
- says `wantsRawKeys()`.

It offers nothing while an input capture holds the keyboard: the depth view
gets its keys as `keys::`, as before. An Escape the canvas spends on its own
is not offered either: one that cancels a live drag, or one that closes the
shown popup while the focus is outside it (a context menu included), goes the
usual way. With the focus inside the shown popup the control is offered
Escape first, as a focus there is offered it on the usual path.

**Repeats and releases.** gweni repeats a taken key itself, on the canvas
clock, with the `keys::` delay and rate (`input::onCanvasThink`), so a
capture's repeats are as deterministic as its presses; the OS's are dropped.
`Canvas::nextWorkTime()` wakes for them (`input::nextKeyRepeatTime`).
- A repeat goes to the press's control only while that control has the focus,
  with the modifiers held then (`input::heldRawModifiers()`).
- Those modifiers are the keyboard's, as the translator tells them before
  each key and button event (`IInputEvent::inputHeldModifiers`, from GLFW's
  mods, a modifier key's own bit kept while its other side is held):
  Ctrl with Alt, Super, and a modifier held across a change of focus. The
  `keys::` state, which `isShiftDown()` and `isControlDown()` read, lets
  Control go under Alt (the AltGr rule) and a held key go once the focus
  moves; it is read only when no translator tells them.
- A press that is not offered (the focus does not ask, a capture, an Escape
  the canvas spends) ends an earlier hold of that key whose release was lost,
  so its control does not repeat it once focused again.
- A modifier key is not repeated.
- The release goes to the press's control, held by id, wherever the focus is
  by then. A deleted control's release goes nowhere.
- The window losing its focus releases every raw key held
  (`GLFW3::processFocus`).

**Text, and a chord typed once.** What a pressed key types still comes to
`onChar` as text, so a layout and an input method work as for any control:
the terminal sends a plain key's text, not its raw press. After a press taken
with Ctrl or Alt held, the characters that key types while it is held are
dropped, its OS repeats included. In a page emscripten-glfw sends every
keydown's `key` as a character whatever the modifiers (its letter after
Ctrl+L once ran a Ctrl+L accelerator again); natively, GLFW on X11 and
Windows types nothing while Ctrl or Alt is held (AltGr apart), but on macOS
it types Option's character. So a press of Option+key taken drops what
Option types (`@` on a German layout): a control that wants it (a terminal
not using Option as Meta) returns false for that press, and the character
comes to `onChar`. Ctrl and Alt held together type, since that is AltGr on
Windows (`syncModifiers`).

**The mouse.** These are open to every control, and do nothing for one that
does not use them (`tests/unit/mouseInput.cpp`):
- `Base::onMouseClickMiddle(x, y, down)` gets the middle button's press and
  release. The press focuses and touches the control, as a left one does, and
  `input::isMiddleMouseDown()` is true between them.
- A control holding the mouse focus from its press (`MouseFocus`) gets that
  button's release off it, for all three buttons.
- `input::mouseClickCount()` is a press's place in its run of clicks: the same
  button at the same point, each within the double-click time of the press
  before it, so a triple-click reads 3. The double-click hooks keep their own
  rule, measured from the run's first press.
- A button's or the wheel's hook reads the modifiers held through
  `input::heldRawModifiers()` and `input::isAltDown()`. A button event's own
  GLFW mods are what `heldRawModifiers()` reads from it on (they are not
  synced into the `keys::` state), and Shift+wheel is still the horizontal
  wheel.
- While a control's `Base::takesRightPress()` is true, a right press on it or
  on a descendant opens no context menu, its own or an ancestor's, and still
  reaches its `onMouseClickRight`. A terminal reporting the mouse to its
  program takes it while Shift is up. A finger's long press still opens the
  menu.

**In a browser.** emscripten-glfw calls `preventDefault()` on every keydown it
handles over the canvas but Ctrl+C, Ctrl+V and Ctrl+X (Cmd on Apple), which it
leaves to the browser (`GetPlatformBrowserKeyCallback`, the `contrib.glfw3`
port's `emscripten_glfw3.h`). gweni sets no callback of its own, so for every
control alike:
- F1..F12 and Ctrl+R, Ctrl+L, Ctrl+F, Ctrl+S and Ctrl+P reach the canvas, and
  the browser neither reloads, finds, saves nor prints.
- Ctrl+C and Ctrl+V keep their defaults, so the copy and paste events the
  clipboard path reads still come ("The clipboard"). So do Ctrl+Shift+C and
  Ctrl+Shift+V (Chrome opens its inspector on Ctrl+Shift+C; a page that wants
  that key must prevent it itself).
- Ctrl+W, Ctrl+T and Ctrl+N never reach a page: the browser keeps them, as it
  does from xterm.js.

`web_input`'s `rawinput` check holds this on RawInputDemo's pad and on its
TextBox, which does not ask for raw keys.

**RawInputDemo** (ControlTest's `--list`, not the shell, `examples/demo/rawInput.{h,cpp}`) is a pad that asks for
raw keys and takes the right press. Its text is the last press as `--key`
names it ("f1", "ctrl+c", "middle x1"), so `--expect-text` reads it, and a
log under it shows its last 8 events. A TextBox beside it does not ask, for
comparison. `controltest_raw_input` (and `_vulkan`) scripts it with `--key
f1`, `ctrl+c`, `ctrl+shift+c`, `alt+x`, `insert`, `kp-5`, `--click-middle` and
`--click-right` under `--verify-layout`, `--verify-idle` and
`--require-one-pass`, and types into the TextBox as before.

## The key binding editor

`controls::KeyBindingEditor` (`include/gweni/controls/keyBindingEditor.h`, #1009) is the field
an editor's preferences rebind a shortcut with. It is built on the raw key path above, and
holds a plain value.

**The value.** `gweni::KeyBinding` (`include/gweni/keyBinding.h`) is the modifiers
(`rawkeys::Mod*` bits, `ModMask`'s four alone) with one raw key, or one mouse button
(`KeyBinding::Mouse`: Left, Right, Middle), or nothing (None). `ofKey(key, mods)` refuses a
modifier key, Unknown and a key out of range (None), so a capture can never bind Shift
alone. One chord, never a sequence (Ctrl+K Ctrl+S). Its text is the modifiers in the order
Ctrl, Shift, Alt, Super, whatever order they were held in, then the key as its
`rawkeys::name()` with each `-`-separated word capitalised, or the button, joined by `+`:
"Ctrl+Shift+P", "F5", "Alt+Left-Bracket", "Kp-Enter", "Ctrl+Left mouse", "None".
`fromText()` reads it back in any case, spaces round the parts, with the aliases Control,
Cmd, Command, Meta, Win, Enter and Esc and a key's raw name ("left-bracket"), and refuses
empty text, an unknown key, a modifier as the key and a part before the last that is no
modifier. A key's part is a name because `+` is always a joint: the key `+` is `Kp-Add`
or `Equal` with Shift, as on a keyboard. `tests/unit/keyBinding.cpp` round-trips every key
with each of the 16 modifier sets, and every button.

**The field.** A TextBox made not editable in its constructor, so it has the validation
line and the TextBox look and takes no typing, composition or platform keyboard. It
draws no caret: `TextBox::showsCaret()` (true for every other box) is false, read by the
textured renderer's caret slot and by `onKeyboardFocus()`, which starts no blink, so a
focused field runs no animation and writes nothing while it waits. Its text is the
binding's name, `ValueEditor::MixedText` while mixed, or `CaptureText` ("Press a key…")
while it captures, set through `TextBox::setText(text, false)`.

**A capture.** A left press, Return's press or Space's press starts one (`startCapture()`;
not while read-only or disabled). While it lasts `wantsRawKeys()` is true, so every key
comes to `onRawKey()` first: a modifier key is given back (the usual path keeps the held
state), Escape cancels (so Escape alone is never bound), and any other press completes it
as `KeyBinding::ofKey(key, event.mods)`; the press is taken, so it reaches no accelerator,
and the character it would type is consumed by `onChar()`. Return's and Space's
releases come the usual way (only a taken press is held raw) and are the field's, so
Return's press starts a capture and does not reach a dialog's default button. A lost
focus cancels too (`onLostKeyboardFocus()`). The app's tool keys come before the canvas
altogether: OpenGLCore and ControlTest give F9..F12 to `capture::toolKey` (app::Window's
`keyFirst`) before `input::GLFW3` sees them, so a capturing field never gets them
(`controltest_key_binding`'s `tool_key_first` opens the stats overlay with F10 mid-capture).
Outside a capture Backspace and Delete clear the binding to None. The keys a TextBox moves
its caret with (Left, Right, Home, End) and Ctrl+A do nothing.

**The mouse.** With `setCaptureMouse(true)` a capture is completed by the middle button,
the right one, and the left one only with a modifier held (`input::heldRawModifiers()`,
which the button event's own modifiers set); a plain left press keeps it capturing, so the
click that started it, or the next one, binds nothing. `takesRightPress()` is true while
it captures, so the canvas opens no context menu for the right press. The canvas asks it
after the press has been delivered, when that press has already ended the capture, so the
field also keeps taking the right press that completed one until its release
(`m_rightPressTaken`).

**Changes and conflicts.** `setBinding()` fires nothing and ends a capture under way. A
user's change (a capture of another binding, a clear, a paste) fires `onBindingChanged`,
then one discrete `onEdit` (Begin, Update, Commit), unless the handler turned it back
(`setBinding()` of the binding before, the way an app refuses it), which is no edit; a
capture of the binding it holds fires nothing. `setDisabled(true)` cancels a capture under
way, so a disabled field binds nothing. The conflict check (`setConflictCheck(binding -> message)`) is asked after
every change of the binding, the app's or the user's, and when it is set; its message goes
on the validation line (`setError`; empty clears it). The binding is kept whatever it
says: what a conflict means is the app's (refuse it, swap the two, unbind the other).
`checkConflict()` asks again, for a field whose conflict another field's change ended. A
message set the first time reserves the line's room and grows the box, so a form of
fields that can conflict calls `setReserveMessageLine(true)` on each, and a message then
lays out the field alone.

**Its value editor** is its own `ValueEditor`, not the box's: `valueText()` is `toText()`,
the parser `fromText()` (a paste firing `onBindingChanged`, `ValueEditor::isPasting()`),
Ctrl+C and Ctrl+V on the focused field (`AccelOnlyFocus()`). Its states: read-only takes
the focus and Ctrl+C, starts no capture (one under way is cancelled) and clears nothing;
mixed shows the dash, a cancelled capture leaving it mixed and a completed one or a clear
giving it its value in that discrete edit (even the binding beneath); inherited sets the
box's own editor's inherited state, its `TextBoxInheritedText` colour. The box's own
editor stays read-only (not editable) throughout. `tests/unit/keyBindingEditor.cpp` holds
the rules.

**In a property grid** the registry's `key` type is a KeyBindingEditor
(`PropertyEditorHints::captureMouse`), its row's value text the binding's name.

**KeyBindingDemo** (ControlTest's `--list`, not the shell, `examples/demo/keyBinding.{h,cpp}`)
has five commands' fields (Pan view's capturing the mouse) and a PropertyGrid's `key` row,
conflict-checked against each other. A binding two of them hold is an error on the field
that took it later ("Already bound to Save", each field stamped as it takes its binding),
not on both, so showing or clearing a conflict writes that one field, and every field
reserves its message line. `controltest_key_binding` (and `_vulkan`, and
`controltest_verify_layout_key_binding`) runs `--scenario key-binding` on it: captures of
Ctrl+Shift+P, F5 and the middle button, Escape, a lost focus, Backspace, a conflict shown
and cleared and the grid's row, each input's frame writing the field's ids alone and
changing no pixel outside it, and 3 s of a capturing field on a running clock writing
nothing.

## Touch and the input method

A phone drives a page with a finger and a soft keyboard. Both go into the canvas
through platform-neutral calls (`IInputEvent::inputTouch` and
`inputCompositionUpdate`/`Commit`/`Cancel`, `include/gweni/platforms/inputEvent.h`),
tested natively on the stepped clock (`tests/unit/touchInput.cpp`,
`tests/unit/textBoxComposition.cpp`, ControlTest's `--scenario touch` and
`--scenario ime`); the page only feeds them (`web_touch`, `tests/web/touch.mjs`).
Native touchscreens have no feeder yet: desktop GLFW has no touch API.

### Touch gestures (`Canvas::inputTouch`)

- **One finger.** `inputTouch(id, phase, x, y)` (logical units, fractions kept;
  `TouchPhase::Down`, `Move`, `Up`, `Cancel`) tracks the first finger down until its up
  or cancel, and takes and ignores every other finger's events meanwhile. An
  `InputCapture` set at the down (the depth view) gets the finger instead
  (`InputCapture::captureTouch`, ignoring by default).
- **A drag a control keeps.** On the down the canvas hit-tests the point. If the
  control there or an ancestor says `Base::keepsTouchDrag()`, the finger is a
  left-button mouse drag: a move to the point and a press, its moves, a release where
  it lifts, so the control's own drag and its `pressGesture()` run as for the mouse.
  Those that do: every `Dragger` (a Slider's thumb, a Window's title bar, a splitter, a
  scroll bar's thumb, a Resizer), `DragNumber`, `Knob`, the colour picker's boxes and
  strips, `GradientEditor`'s strip and handles, `internal::NodeTitleBar`, `Pin`, and a
  `TextBox` only while it has the keyboard focus (a drag in a focused box selects; over
  an unfocused one it scrolls what holds it). A disabled one keeps none, so a finger
  on a disabled slider in a list scrolls the list. Nor does the finger that stops a
  fling: it is the scroller's even over a control that keeps the drag, so stopping a
  list or a NodeGraph on a slider, a node's title bar or a pin presses, selects and
  moves nothing there, and a drag from it pans on.
- **Tap, pan, fling, long press.** Otherwise the canvas's `internal::TouchGesture`
  (`source/controls/touchGesture.cpp`) takes the canvas's input until the lift:
  - a lift within `Canvas::TouchSlop` (8 units) of the down is a **tap**: a move to the
    down point, a left press and release there, in the lift's frame (so a tap shows
    no pressed look while the finger is down);
  - a finger moved `TouchSlop` or more **pans**: per axis, the nearest control under
    the down point whose `Base::touchPan(delta)` moves along it, latched until the
    lift (so a horizontal ScrollControl inside a vertical one each take their own
    axis). `touchPan` returns what it moved: a `ScrollControl` moves its offsets in
    whole units and stops at its range's ends (`VirtualList`, `DataTable`'s virtual
    body and `LogView`, which detaches as a wheel up does, inherit it, so a pan over
    100 000 items binds only the rows coming into view), a `ZoomPanel` (so a
    `NodeGraph`) its pan; the gesture keeps what was not moved under one of the
    control's own units, so a slow drag adds up, and drops what a control refused at
    its range's end (a whole unit of its own or more), so a list dragged past its top
    and back follows the finger at once, and a flick back flings. An axis is offered
    to a control only once a whole unit of its own has gathered (a ScrollControl's
    unit inside a ZoomPanel at 1.25 is 1.25 canvas units), so a fraction never hands
    the axis past a list to the panel holding it. A pan delivers no press, so a drag
    that starts on a button scrolls and fires nothing, and a pan frame costs what a
    wheel step to the same offset costs;
  - lifted while moving, a pan **flings**: the finger's speed over its last
    `FlingWindowSeconds` (0.1 s), counted from the furthest point before it last
    turned back `TouchSlop` or more along an axis (so a flick back after a drag the
    other way flings the new way, while a finger rolling back a unit or two as it
    lifts, or wobbling sideways, turns nothing), from `MinFlingSpeed` (50 units/s) up to
    `MaxFlingSpeed` per axis, falling by e every `FlingTimeConstant` (0.5 s, a phone's
    usual deceleration) on the canvas clock, one `anim::` animation per flinging control
    calling its `touchPan`, each axis stopping under `StopFlingSpeed` (10 units/s) or at
    its range's end, so a settled UI runs nothing; the next finger down anywhere on the
    canvas stops every fling and is no tap, and what the fling still had is kept: a
    flick from that finger that lifts within `FlingCarrySeconds` (0.5 s) going the same
    way along an axis of the same control flings at its own speed plus that (to
    `MaxFlingSpeed`), so flick after flick speeds down long content, while a finger held
    longer or turned the other way starts from its own speed;
  - held still within the slop for `LongPressSeconds` (0.5 s, a canvas timer) it is a
    **long press**: the context menu of the control under it
    (`Canvas::contextMenuOwnerFor`) opens at the finger (`showContextMenu`, placed by
    `Menu::placement`), and the lift does nothing more. It never goes through a right
    press, which a ZoomPanel takes for a pan. `Base::contextMenuOpening(at)`, called on
    the owner and its ancestors by `showContextMenu` whichever way the menu opens, is
    where a `NodeGraph` sets `getContextMenuPosition()`, so a long press and a right
    press give the same point.
- **No hover from a finger.** Every touch ends with `inputMouseLeave()`, so nothing
  stays hovered after a lift and no tooltip's delay starts from one.
- **No keyboard either.** The gesture holds the canvas's pointer input only: a key, a
  typed character and an input method's composition go past it (`Canvas::keyboardCaptured()`
  is false for it) to the accelerators and the keyboard focus as with no finger down,
  a held key repeating there (`input::onCanvasThink`, `nextKeyRepeatTime`), so a thumb
  resting on the screen, or a long press's wait, loses nothing a keyboard types, and
  Escape closes a long press's menu with the finger still down. Any other
  input capture (the depth view, a `Pin`'s link drag) takes the keyboard too.

### The input method (`TextBox`)

- **The composition.** `TextBox::setComposition(text, caret)` shows an input method's
  composing text in place of the selection, or at the caret, with the caret `caret`
  bytes into it and an underline under exactly its glyphs
  (`getCompositionBounds()`; the textured skin's fourth TextBox primitive, taken the
  first time one is drawn, at the text's z as the selection is). It is not in
  `getText()`, not on the undo stack and fires no `onTextChanged`.
  `commitComposition(text)` leaves the text, caret, undo step and events that typing
  the text leaves; `cancelComposition()`, Escape and an empty update give back the
  text, caret and selection it began from. A key, a character, a caret move, Ctrl+A,
  an edit, an undo or the focus leaving commits what is pending first; the app's
  `setText()` drops it. Only a key's press commits it: a modifier (Shift, Ctrl, Alt,
  Command), a release and a held modifier's repeat (`inputHandler`'s) leave it be. A composition
  the box ends for a reason of its own, not the input method's (all those but a
  commit, a cancel or an empty update from `onComposition*`), also calls
  `platform::endTextComposition()`, so the platform's input method drops its
  composition too and does not carry the word on into the next field or the new caret
  (a phone's keyboard composes every word; `setTextCompositionEndHandler` replaces it
  for a test). A `PasswordTextBox` shows none and types the commit
  (`TextBox::allowsComposition()`), and a box made not editable takes none, commits
  what was pending as it is made so, and gives the keyboard up. A `TextBox` deleted
  with the focus mid-composition ends the platform's too, or the word would carry on
  into the box that takes the focus next.
  `Canvas::inputComposition*` hands them to the keyboard-focused control
  (`Base::onCompositionUpdate`/`Commit`/`Cancel`), past a finger's touch gesture,
  which takes no keyboard (another input capture gets a commit as characters
  and nothing of the rest): a control that takes no composition
  (a `CodeEditor`, a plain control) gets a commit as typed characters.
- **A word composing for a control that shows none.** A phone's keyboard composes
  every word and commits it only when the word ends, so the last word typed into a
  `PasswordTextBox` or a `CodeEditor` before a tap on Log in or Save would be lost:
  the focus moves to the button, and the browser's `compositionend`, which comes in
  the microtask after the field's blur, finds no text control to type into. The
  canvas therefore keeps the last update the focus refused (`onCompositionUpdate`
  returned false), cleared by a commit, a cancel or an update it took, and as the
  focus leaves that control (`Base::focus()` of another, before its
  `onLostKeyboardFocus`, and `unfocus()`, before the focus moves) commits it into it
  (`onCompositionCommit`, typing) and ends the platform's composition
  (`Canvas::commitHeldComposition`), so the late `compositionend` is dropped. A press
  (`Canvas::inputMouseButton`, a tap's replayed one included) commits it too, before
  it is delivered, so the word goes in where it was typed and not at the caret the
  press moves to. A control deleted with the focus only ends the platform's. The
  canvas holds the control by its id, not a pointer: a focused control detached or
  moved to another canvas keeps the focus and may be deleted where this canvas never
  hears of it, so a press looks it up (`Base::getControlById`) and drops the word if
  it is gone or off the canvas, ending the platform's composition, so the page's field
  does not go on composing it into the next focus. A `SectionedEdit` (`DateEdit`, `TimeEdit`) reads its
  text as the focus leaves, so it commits the composition first
  (`TextBox::commitCompositionOnFocusLoss`): "2:30 " typed and "pm" composing is
  2:30 PM (`tests/unit/textBoxComposition.cpp`, `timeEdit.cpp`,
  `codeEditorTextInput.cpp`; `web_touch`'s `password`).
- **Asking for the keyboard.** A text control calls
  `platform::setTextInputRect(active, caretDeviceRect, kind)` as it gains and loses the
  keyboard focus and as its caret moves (`TextBox::reportTextInput`,
  `CodeEditor::reportTextInput`; a read-only editor and a box that is not editable
  never ask), the caret in device px of the framebuffer (`Base::localRectToDevice`:
  both corners through any zoom it is in and the canvas's scale). It is not sent
  again when the box moves with its caret still (a scroll of what holds it), only
  when the caret moves in the box or the focus comes. `kind` is
  `TextInputKind::Password` for a `PasswordTextBox` (`TextBox::takesPassword()`),
  `Text` otherwise. Natively it does nothing (`setTextInputHandler` replaces it for a
  test); in a page it focuses or blurs the hidden textarea below, or for a password a
  hidden `<input type=password>`.

### The page side (`platform::useBrowserInput`)

`input::GLFW3::useBrowserInput(true)`, called by OpenGLCore's and ControlTest's
windows after `initialize(canvas)`, installs `platform::BrowserInput` (touch,
character, key tap and composition functions onto the translator's `processTouch`,
`processTypedCharacter`, `processKeyTap` and the canvas's composition calls); in a
page `source/platforms/crossPlatform.cpp` (`gweni_js_input_listen`) then adds, in
`Module.gweniInput` (with counts a test reads: the textarea's focuses and blurs and
the touches handed on):

- **Touch listeners** on `window`, in the capture phase and not passive, which stop
  every touch event there, so none reaches emscripten-glfw's canvas and document
  listeners (its one-finger left-button mouse, which never sent a cursor-leave), and
  hand those that start on the canvas to `gweni_platform_touch` in CSS px from the
  canvas's top-left (GLFW's window coordinates, mapped to logical units as the mouse
  is), preventing their defaults (the browser's scrolling, zooming and compatibility
  mouse events). A touch elsewhere keeps its defaults, so the page's own links and
  checkboxes still get their clicks, but no touch listener of the embedding page
  below `window` runs (the trade-off of keeping them from emscripten-glfw's document
  listeners); a page that needs its own listens on `window` in the capture phase,
  added before the app starts. The canvas gets `touch-action: none`, as the
  pages' CSS also says. No Pointer Events: cancelling a `pointerdown` does not stop
  the touch events emscripten-glfw listens to.
- **A hidden textarea** (transparent, 16 px so iOS does not zoom into it,
  `autocapitalize`, `autocorrect` and `autocomplete` off, no pointer events) that
  `setTextInputRect` moves to the caret (so an input method's candidate window stands
  there) and focuses synchronously, inside the input call, so inside the tap's own
  `touchend` (or the click's) task: iOS opens a keyboard only from a user gesture's
  task. Going inactive blurs it once the task's calls are done, so a focus moving from
  one box to another does not close and reopen a phone's keyboard. Its `input` event
  of type `insertCompositionText` is a composition update (the caret from its
  selection), `compositionend` a commit (or, empty, a cancel), its `beforeinput`
  `insertText` the characters no keydown delivered (a phone keyboard, an input
  method's predictions), `deleteContentBackward`/`Forward` and the line breaks a key
  tap of Backspace, Delete and Return; it is emptied after each, so it never holds
  text. `platform::endTextComposition()` (`gweni_js_text_input_end`) ends its
  composition when gweni has ended its own: it is blurred, emptied and focused again
  in that task (a blur is what finishes a composition in every browser and tells the
  input method; emptied first, Chromium drops it silently; focused again at once, a
  phone keeps its keyboard up), and the `compositionend` that gives, and anything of
  that composition still to come, is dropped up to the next `compositionstart`.
  `web_touch` holds it: "hel" composing in one box and a tap on another commits it to
  the first, the textarea's composition ends and the next word is a composition of
  its own in the second box.
- **A hidden password field** (`Module.gweniInput.password`, an `<input
  type=password>` styled and listened to as the textarea is, `autocomplete`
  `new-password`) takes the textarea's place while a `PasswordTextBox` has the
  focus (`TextInputKind::Password`; `gweniInput.current` is the one in use). A
  phone's keyboard types a password a character at a time, without composing, and
  neither shows it in its suggestion strip nor learns it; a desktop browser turns its
  input method off there. Moving between the two inside one tap keeps a phone's
  keyboard up, as a move between two boxes does. `web_touch`'s `password` taps the
  box (the password field focused), composes "secret" through CDP and taps Copy: the
  box holds "secret".
- **A key guard** on `window`, in the capture phase: an input method's keystrokes
  (keyCode 229, `"Process"`, `"Unidentified"`, any `isComposing`) never reach
  emscripten-glfw, whose Backspace would delete from the box while the composition
  deletes from itself, and while the textarea has the focus a keydown that types one
  code point without Ctrl or Meta has its default prevented, so the textarea never
  types what emscripten-glfw's keydown already typed. A keyup whose keydown went
  through goes through too (by `code`), so a Shift pressed before a composition and
  let go during it is not left held in emscripten-glfw and gweni. Desktop typing
  therefore still comes through keydown as before. Ctrl and Meta keys are left alone: the clipboard
  rides on the copy, cut and paste events that follow them, and the clipboard's
  listeners count the textarea as gweni's.
- **emscripten-glfw's focus test**: its `Context::onKeyDown` drops every key while an
  element other than the canvas has the focus, so `GLFW3.isAnyElementFocused` is
  wrapped not to count the textarea. That is a port internal: without it the page
  says so in one stderr line, and `web_touch`'s desktop check and `web_input`'s typing
  checks fail.
- **The canvas taking the focus back**: emscripten-glfw focuses the canvas on every
  mousedown, and a click on the focused box that moves no caret asks for nothing
  again, so while text input is active the canvas's `focus` gives the textarea the
  focus back (in a microtask); otherwise a desktop input method would compose with no
  field. `web_touch`'s desktop check clicks the box twice and composes "ka" in it.

`Dead` keys are left to emscripten-glfw: Chromium on Linux and Windows sends the
composed character on the next keydown, and where a browser composes it instead
(macOS) the composition path takes it. Out of scope so far: pinch zoom, multi-finger
scroll, touch selection handles, a pressed look during a tap, edge overscroll.

## Images from memory: the loaders, ImagePanel's modes, the image grid

An app whose images come over the network (the dashboard's attachments and
galleries, fetched as full-size bytes) has no file for them, so `IResourceLoader`
loads them from memory too (#606). `SlotRenderer` is the loader that implements it;
the base class fails these loads (`ErrorBadData`), so another loader still builds.

- `loadTexture(texture, bytes, size, maxSize)`: a PNG or JPEG, the format found from
  its first bytes (`imglib::detectFormat`: the PNG signature, or `FF D8 FF`), never
  from a name. `loadTexturePixels(texture, width, height, stride, rgba, maxSize)`:
  rows of RGBA8 texels `stride` bytes apart (the padding not copied). A file load
  (`loadTexture(texture)`, by name) reads the file and takes the bytes path with no
  max size, so a file and its bytes load the same.
- **The limits, from the header.** `imglib::probeImage` reads the width and height
  from a PNG's IHDR or a JPEG's first frame header, decoding and allocating nothing.
  An image over `SlotRenderer::kMaxImagePixels` (64 megapixels), or with no max size
  and a side over `kMaxImageSide` (2048, the largest image page), fails before any
  pixel buffer is allocated. The decoders also take the limit (`maxPixels`) against
  the image as they would decode it, so a header the probe misread cannot allocate
  past it either.
- **Kept at a max size.** `maxSize` is the longest side kept, in image px (0: as it
  is). The image is reduced through its own mip chain (`imageMipLevel`, the level
  `imageMipChain` makes) to the largest level that fits, each level freeing the one
  above it, and only that level and the ones below it are uploaded: 4000x3000 at
  512 keeps 500x375. A JPEG decodes straight at 1/2, 1/4 or 1/8 (libjpeg's
  `scale_denom`) while that still holds the side kept, so its full size is never
  allocated (4000x3000 at 512 decodes at 1000x750, `lastDecodedSize()`); a PNG
  decodes whole and its full buffer is gone before the load returns. The full bytes
  are not kept, so a new canvas scale does not decode again. Grey and grey-with-alpha
  images become RGBA.
- **Failures.** Bad, truncated or unknown bytes, a corrupt header and bad pixels are
  `ErrorBadData` with one log line (`Texture <what>: <source>`), the texture unloaded,
  so it draws the missing image. imglib's buffer loaders print nothing of their own
  (libpng's errors and warnings and libjpeg's messages are dropped) and fail on
  libjpeg's premature-end warning rather than decoding grey rows;
  `tests/unit/imageBuffer.cpp` changes every byte of a PNG and a JPEG in turn, and
  every prefix of them, and none aborts or reads past its buffer (the ASAN tree).
- `loadedTextureCount()` is the loads not freed yet, the leak check of every image
  test; a texture is its `dataIndex` (the old name-keyed map is gone, since an image
  from memory has no name).

**ImagePanel** draws one image from a file (`setImage`), bytes (`setImageData`) or
pixels (`setImagePixels`), each with the loaders' `maxSize`; `clearImage()` frees it.
Every set frees the image before it, and setting the same name, bytes or pixels and
max size again (an FNV-1a hash of them) marks nothing. A panel with no image (nothing
set, or cleared, `isEmpty()`) hides its slot and draws nothing; only an image that
failed to load (`failedToLoad()`) draws the missing image over its bounds. A new image
on a shown panel writes its one slot at most: the image takes the layer the old one
gave back, so a same-size replacement's slot can keep its bytes, only the page's
texels changing. It still takes its primitive id on its first render, empty or not,
so an image set later keeps its slot after its parent's.

`setScaleMode` places the image in the render bounds (`ImagePanel::placeImage`, a
rect in whole units and the UVs): `Stretch` fills them, `Fit` is the largest rect of
the image's aspect ratio inside them, centred, `Fill` covers them, centred, and `None`
is the image at one image px a logical unit (it grows with the canvas scale), centred.
`Fill` and `None` are cut to the bounds through the UVs, not through a clip, so the
slot never draws outside its control. `translate()` snaps the rect's edges as any
rect's, so a mode looks the same at scale 1, 1.5 and 2 (`tests/imagePanel.cpp`).
`setStretch(true)` is `Stretch` and `false` is `None` (which used to draw from the
top-left at the natural size, past small bounds).

**layout::Tile** sizes itself now: its preferred height is the shown children's rows
at the width its X arrange gave it (`columns()`, the wrap `arrange` does) times the
tile height, and its padding, so a `ScrollControl` around it (docked Top, a stable
gutter, as for `layout::Flow`) scrolls to its last row, and a cell added or a resize
lays out in one pass (`tests/unit/tileLayout.cpp`).

**ImageGridDemo** (ControlTest's `--list`, not the shell: its bad-data cell logs a
line, and the shell must not) is 12 images from PNG and JPEG bytes in the binary
(`examples/demo/imageGridImages.inc`, drawn by `tools/gen_image_grid_images.py`),
fitted in captioned cells of a Tile in a ScrollControl and kept at twice the cell's
width, an empty cell and one given bytes that are no image; Replace swaps the first
cell's image and back, Free clears the second's and loads it again.
`controltest_image_grid` (`--scenario image-grid`) holds each click to its button and
cell (slots and pixels) and the live image count to what it should be. On the web,
ControlTest exports `gweni_web_set_image(cell, ptr, len)`, which gives a cell of the
window's grid the bytes a page `fetch()`ed and copied into a `Module._malloc` buffer
(the pages export `_malloc`, `_free` and `HEAPU8`); `web_input`'s image check fetches
a PNG served beside the page that way and finds it in the cell.

## The thumbnail grid

`controls::ThumbnailGrid` (`controls/thumbnailGrid.h`, #1007) is an asset browser's
grid of equal cells over an item count, the 2D sibling of the virtual list: a
`ScrollControl` with virtual content (`setVirtualContentHeight`) and a pool of cells,
so 100 000 items cost the controls, ids and textures of the cells on screen.

**Geometry.** The columns are as many cells of `setCellSize`'s width as fit the inner
panel's width with `setGap` between them and around them (at least one), centred: the
spare width is split each side. Item i is in row `i/columns`, column `i%columns`, at
`gap + row*(cellHeight+gap) - offset` in the viewport; the content is
`gap + rows*(cellHeight+gap)` high (0 with no items). The vertical bar always shows
(`setAutoHideBars(false)`, disabled while everything fits), so the width the columns
are counted from never depends on the content's height and a layout is one pass; the
grid does not scroll sideways (a viewport narrower than a cell holds one column, cut).
`scrollToItem` shows the item's row with the gaps above and below it (so the first
row scrolls to 0 and the last to the end), resolved by the next layout; for an item
already so in view, with no layout pending, it asks for nothing.

**The pool.** `contentsPlaced` (the Y arrange, after `placeContents`) takes
`ceil(viewport/pitch)+1` rows of cells, enough for any offset, and works as the
virtual list's does: a cell still showing an item in view keeps it unbound, the items
that came into view go to the free cells and are bound (`setCellBinder(cell, index)`;
a factory, `setCellFactory`, for cells of the app's own), the rest are hidden, and a
frame where the pool's size changes deletes the cells the items do not reach and
appends fresh ones. A new column count keeps the top row's first item at the top (as
far into its row as before) unless the user scrolled since the last layout; the
content height, the bar and the offset are set in that pass, as the variable-height
virtual list sets them. So a one-row scroll binds that row's cells alone, and a resize
that changes the columns binds the cells that took another item, in one pass. A cell
given another item gives up its press and focus, and moved cells hit-test the hover
again (`Canvas::hoverMayHaveMoved`).

**The cell.** `ThumbnailCell` is a `Selectable` (its hover, press and selected looks;
it never selects itself) holding an `ImagePanel` in `Fit` above a one-line caption
`Label` (`setText`), an `internal::ThumbnailPlaceholder` in the image's place, and a
`Badge` on the image's top-right corner made on the first `setBadgeCount` that is not
0 (attached `Badge::DotSize` inside it, so the cell does not cut it). Its press goes
to `cellPressed`, its double-click to `cellActivated`.

The drawn caption inherits the cell's RGBA, skin role or current Selectable state
colour. A source assigned directly to `getLabel()` takes precedence over the cell;
clearing the caption reveals the cell's latest source, and clearing the cell restores
state colours without removing a direct caption choice. Disabled styling temporarily
covers both sources. In a pooled grid's binder, assign or clear every per-item source
the binder owns on each bind: `cell->clearTextColor()` and, if the binder styles the
caption directly, `cell->getLabel()->clearTextColor()` before applying the new item's
choices. A shared factory style may deliberately remain. Selection is applied before
the binder; interaction alone never binds the cell again.

**Images.** `setImageResolver(index -> std::shared_ptr<ImageHandle>)` is asked for an
item's handle as a cell comes into view to show it (`getImageHandle(index)` resolves
or reads the cache, for a factory's cell). The handles are cached for the rows in view
and `setImageCacheRows` (2) rows each side; each layout trims the rest, so the cache
holds a bounded number of handles at any count, and a scroll back within the cache
rows asks nothing again (`refresh()`, `refreshItem()` and a new resolver drop
handles). A `ThumbnailCell` watches its handle (`ImageHandle::Watch`): with bytes it
gives the `ImagePanel` them (`setImageData`, kept at `setImageMaxSize`, 256 image px)
when it is given the handle and again on each change of its serial (a serial counts one
handle's changes, so another item's filled handle is always loaded); without (nothing
known, a size, failed) the image is cleared and the placeholder shows. The placeholder
is a look of its renderer
(`setShown`: its one slot, the `ThumbnailPlaceholder` surface, drawn or hidden), not
its hidden flag, so an image arriving writes slots and lays nothing out. A hidden spare
cell holds no handle, so the loaded textures are exactly the cells on screen with
bytes, at any item count.

**Selection.** An `ItemSelection` keyed by the app's ids (`setItemKeys`, the index by
default; with index keys a shrinking count drops the keys past it) in row-major item
order, drawn on whichever cell shows the item (a `Selectable` cell set from the set
before the binder runs). A press selects and focuses the grid, Ctrl toggles, Shift
selects the range from the anchor (Ctrl+Shift adds it); `onSelectionChange` fires
once per user change, `setSelectedKeys` and `deselectKey` fire nothing. The grid
holds the keyboard focus and one Tab stop (its cells neither): Left and Right move an
item, Up and Down a row in the column, PageUp and PageDown the rows the viewport shows
whole (a move down past the end lands in the focus's column of the last row, or on its
last item when that row is short of it), Home and End the ends, Shift extending, the
focus scrolled into view; Ctrl+A selects every item in Multiple (`AccelOnlyFocus`).
Return on the focused grid and a cell's double-click fire `onItemActivated`.

**The demo and its proof.** ThumbnailGridDemo (the shell's "Thumbnail grid", the README
gallery) holds 10 000 assets in multiple selection, each image a 64x48 PNG drawn from
its index (a stored PNG the demo writes itself) and filled 6 to 29 frames' worth of the
canvas clock after the grid asks for it, by one `Canvas::after` timer at the earliest
due time, so a frozen clock delivers nothing and an idle window sleeps until the next
is due; every seventh item is badged, and a label says the selection and the item last
opened. `controltest_thumbnail_grid` (and `_vulkan`, and
`controltest_verify_layout_thumbnail_grid`) runs `--scenario thumbnail-grid` on it at
1 000 and 100 000 items, its delivery paused and delivered by hand; its comment in
`controltest.cpp` lists the checks. `gweni_bench`'s `thumb-scroll` scrolls an
800x600 grid of N cells a row a frame, `scaling=local`. The unit tests are
`tests/unit/thumbnailGrid*.cpp` (the pool and geometry, the images, the selection).

## The terminal emulator

`gweni::terminal` (`include/gweni/terminal/`, `source/terminal/`) is a VT/xterm emulator
with no control and no renderer, for the Terminal control of #945. It depends on
`gweni/text/cells.h` alone, and it behaves as xterm.js does, cell by cell: the files
are ports of xterm.js 6.0.0 (`EscapeSequenceParser`, `InputHandler`, `Buffer`,
`BufferLine`, `CircularList`, `CharsetService`, `OscLinkService`, `Keyboard.ts` and
`CoreMouseService`, MIT, their notice in each file). Each edge case is decided the way
xterm.js's own arithmetic decides it, and a pinned `@xterm/headless` holds it to that
(below).

**The model.** `Emulator` (`emulator.h`) is a `Parser` feeding a `Screen`:
- `feed(bytes)` takes any split of the bytes: a UTF-8 character, an escape sequence or
  an OSC string may be cut anywhere.
- `reset()`, and `reset(rows, cols)` for a stream that starts with "the screen so far",
  are a fresh emulator at that size. They keep the palette and the title and bell
  handlers.
- `resize(rows, cols)` follows xterm.js's `Buffer.resize` with reflow off. Rows
  shrinking above the cursor go into the scrollback; rows growing take lines back from
  it while the cursor is at the bottom. Cells a narrower width hides are kept and shown
  again by a wider one.
- `line(index)` reads a line out, the scrollback's first and then the screen's, as
  `CellView`s: text, width, fg and bg (default, 16, 256 or RGB), flags, underline style
  and OSC 8 link. `cursor()`, `modes()`, `title()`, `bellCount()` and `linkUri()` read
  the rest of the state.
- `takeReplies()` empties the reply queue, `setTitleHandler`/`setBellHandler` are the
  events, and `setPalette` gives the colours the OSC 4/10/11/12 queries are answered
  from.
- `takeLineEdits(edits)` hands a viewer the active list's edits since its last call, as
  xterm.js's `CircularList` reports them to its markers (`LineEdit`: the top lines
  trimmed by the scrollback's cap, a full list's scroll or ED 3, and the lines IL, DL,
  SU, SD and a region's scroll delete and insert), plus RI's and a region's
  element shifts, which xterm.js's markers do not hear, so the links do not move. It
  returns false when the list was replaced (a new emulator, a resize, RIS, the other
  buffer made active, or more than `Screen::MaxLineEdits` edits). A full-screen
  scroll into a scrollback with room reports nothing: the list grows at its end.
  `controls::Terminal` replays them as its list's `removeItems`/`insertItems`, so a
  row whose line only moved is not bound again (`tests/unit/terminalLineEdits.cpp`).

The parser is the DEC ANSI state machine as xterm.js's transition table has it, with
its parameter limits:
- 32 parameters and 32 sub-parameters, each value capped at 2^31 - 1;
- C1 controls read as codepoints;
- OSC and DCS payloads capped at 10 000 000 UTF-16 units;
- a UTF-8 decoder kept across calls.

A cell keeps xterm.js's encoding: content is the codepoint, the combined flag and the
width, and fg and bg hold the colour mode, the colour and the flag bits, with the
extended underline style, underline colour and link id beside them. So `Line::cell`
past either end reads xterm.js's typed-array zero, and a write there does nothing.
Lines are indexed as xterm.js indexes its one list, `ybase + y`, where ybase is the
scrollback's length.

Widths are `text::cellCount`'s, and a combining mark joins the cell before it. Nothing
is clustered, as in xterm.js without its graphemes addon.

The encoders (`input.h`) are pure functions over the module's own key enum, whose
values are the DOM keyCodes `Keyboard.ts` switches on:
- `encodeKey`, equal to xterm.js's `_keyDown` on 2 796 cases;
- `encodeMouse` and `MouseEncoder` (which keeps the last report, so a repeated move is
  not sent again), equal to `CoreMouseService` on 6 000 events;
- `encodePaste`, which strips an embedded `ESC[201~` where xterm.js 6.0.0 leaves it in;
- `encodeFocus`.

**The serials.** Every line carries a change serial, a stamp from one process-wide
counter (`Line::serial()`, `Emulator::lineSerial(index)`). A line takes a new stamp
whenever its cells or its wrapped flag change, since every write goes through
`Line::setCell` and its siblings. A line that moves keeps its stamp, into the scrollback
too (`CompressedLine` keeps it). Two lines that differ never share one. So the control
compares each shown row's serial with the one it drew and rebuilds only the rows whose
serial moved. A scroll gives every row on screen another line, hence another serial, but
the lines themselves are not rewritten (`tests/unit/terminalSerials.cpp`).

**The scrollback** is a `std::deque<CompressedLine>` per buffer, capped at the
emulator's `scrollback` (default `Emulator::DefaultScrollback`, 10 000). A plain cell
array would be 24 MB at 10 000 x 200 columns.

A `CompressedLine` is the line's UTF-8 text plus runs of cells with equal attributes:
- Null runs: unprinted cells, which take no text;
- Plain runs: one codepoint of width 1 a cell;
- Wide runs: one codepoint of width 2 for each pair of cells;
- Raw runs: anything else, a combined cell or a zero-width one, its content word and
  text length kept beside the text.

A 200-cell line of plain text is under 400 bytes against a `Line`'s 4 000
(`tests/unit/terminalScrollback.cpp`). It reads back with `expand()` cell for cell, with
its wrapped flag and serial. ED 1 clearing a scrollback line's wrapped flag sets it in
place, and a write of cells into one (DECALN past a full list, a wide character carried
from a one-row region at the top) expands it and stores it again.

Each buffer keeps xterm.js's `lines.maxLength`: rows plus the scrollback option for the
normal buffer. The alternate buffer's is the rows it was last cleared at, never lowered
while it is unused, so an alternate screen entered after the rows shrank keeps that
many lines above it, as xterm.js's does.

OSC 8 links live as `OscLinkService` keeps them, by markers on the lines they were
printed on:
- the list's inserts, deletes and trims move the markers;
- ED's line reset and an alternate-screen clear dispose of them;
- a link whose markers are all gone has no URI any more.

**The parity harness** (`tests/terminal/`). `gweni_terminal_dump` (`dump.cpp`) reads a
stream file. The format is in `stream.mjs`: a size, then `chunk <n>` records each of
which is one `feed()`, `checkpoint`, `resize` and `reset`. The dump writes each
checkpoint as one line of JSON holding:
- every line's wrapped flag and every cell's text, width, fg, bg, flags and link;
- the cursor's position, visibility, shape and blink;
- the active buffer, the title, the bell count, the modes, the scrollback length and
  the replies.

`--split N` feeds every chunk N bytes at a time. `--width-table` prints `cellCount`'s
runs of codepoints whose width is not 1. `--throughput S <stream>...` runs each stream
again and again for S seconds without writing checkpoints, and prints its parse rate.
In the web tree the same exe is `gweni_terminal_dump.js` (NODERAWFS), run through node.

`xtermParity.mjs` feeds the same chunks to the pinned `@xterm/headless` and diffs the
two at every checkpoint. The version is the Dockerfile's `XTERM_VERSION`, with
`@xterm/xterm` at the same version; without the package the run fails with one line.

To compare the grids, it registers the dump's width table as an xterm.js unicode
provider, so the widths are equal by construction. It turns xterm.js's reflow off
(`Buffer._isReflowEnabled`) and its logging off. It reads the internals it names in its
header: the underline bits of `_ext`, `_oscLinkService`, `coreService`'s cursor state,
`coreMouseService`, and `_inputHandler.onColor`, whose queries headless does not
answer. The colour replies come from a port of the browser `Terminal`'s
`_handleColorEvent`, checked against `@xterm/xterm` in a Playwright page.

It treats a dump that crashes, fails or runs over a minute as a difference, and it
lists the accepted divergences, each with its reason:
- reflow on resize;
- xterm.js losing a UTF-8 character split after a 0x80 continuation byte (it is written
  whole characters);
- xterm.js throwing on ED 1 at the bottom row with no scrollback;
- an alternate buffer grown past its stale capacity, which xterm.js leaves a line
  shorter than its screen;
- wide characters at the margin with wraparound off, where xterm.js's grid depends on
  where its writes end.

Two tests run it, and each has a web twin (label `web`, on the wasm dump):
- **`terminal_xterm_parity`** (`parity.mjs`) makes its streams when it runs:
  - real programs in a 24 x 80 pty (`ptyStreams.py`): `less -R` over a coloured file, a
    scripted `bash` session, and Python curses screens like htop's and vim's, the
    latter again on a terminfo with no `csr`, so ncurses moves lines with IL and DL;
  - synthetic streams in Ink's and crossterm/ratatui's patterns (`syntheticStreams.mjs`),
    written from their sources: start-up queries, 2026 brackets, a live region erased
    and rewritten, ED 3, history inserted through a scroll region, an alternate-screen
    frame and a stream that starts with a reset to a size.

  Each is compared in its chunks and with the dump fed a byte at a time.
- **`terminal_xterm_fuzz`** (`fuzz.mjs`) makes one stream per seed (1-300 in ctest,
  1-150 on the web) from a grammar covering every sequence family, with wide
  characters, combining marks, stray bytes and random chunk splits, on screens of 1-8
  rows and 2-24 columns with resizes and resets between segments. It compares each in
  its chunks and fed a byte at a time. A seed that stops xterm.js's run on an accepted
  divergence is made again with what reached it left out.

  A failing stream is saved and shrunk to the shortest stream that still differs:
  - the shortest prefix of its records and of the last chunk;
  - its chunks merged;
  - records and byte ranges dropped while it still differs.

  Run by hand as `node tests/terminal/fuzz.mjs --dump <dump> --out <dir> --seeds
  1-20000`, it found three bugs. A count of 2^31 made CHT loop that many times and
  overflowed a cursor move, and DECALN missed xterm.js's index wrap over a full list.
  A DCH deleting one cell too many is shrunk from its seed to 11 bytes.

Parse throughput (release trees, `--throughput 2`, one emulator per run, so a short
stream counts its construction too): natively about 105-140 MB/s on streams of 0.7-1 MB
(Ink, crossterm/ratatui, `less`), and 40-60 MB/s on the 1-3 KB ones. The `-Oz` wasm
build under node does 33-70 MB/s on the long streams and 7-9 MB/s on the short ones.

## The terminal

`controls::Terminal` (`include/gweni/controls/terminal.h`, #948) draws a
`terminal::Emulator` (above) in gweni. It is a fixed-height `VirtualList` with one item a
line, in `Emulator::line()`'s order: the scrollback first, oldest first, then the screen.
Its rows are a pool of `internal::TerminalRow`s.

**The grid** is the viewport in mono cells: `cols = floor((w - 2*TextInset) / cell)` and
`rows = floor(h / lineHeight)`. The cell is read once per font, text layout and scale, as
the `CodeEditor` reads it. The vertical bar always shows, disabled while the lines fit,
so a filling scrollback never changes the columns. `contentsPlaced` works the grid out
from the final viewport and resizes the emulator before the rows are placed, then places
the contents again at the new line count. `onResize` fires from the next update phase,
so the app's handler never runs inside a layout pass. `reset(rows, cols)` to a size the
grid is not takes the grid's at once and fires it there.

**Output.** `feed()` parses at once. The emulator's line edits (`takeLineEdits`) are
replayed as the list's `removeItems`/`insertItems`, and the list's count is then matched
at its end. Every pooled row whose line's serial moved since it was bound is bound again
(`refreshItem`), and no other. So a row whose line only moved keeps it unbound, 1 000
feeds between two frames are one layout pass, and a repaint of what the screen already
shows binds nothing.

Following is `setStickToEnd`. A wheel notch, a bar move or a finger scrolling up stops
it, and scrolling back to the end follows again. A view scrolled up stays on its lines
while output arrives, because the cap's trims are `removeItems(0, k)`
(`tests/unit/terminalControl.cpp`).

**A row** (`TerminalRow::bind`) keeps its line as runs, marking itself only when they
change (Text for the text runs, Background for the rest):
- a text run per face (regular, bold, italic, bold italic) from its first glyph cell to
  its last, the cells between that are of another face, blank or hidden filled with
  spaces. The mono face lays each codepoint in whole cells, so the run's glyphs land on
  its columns;
- the foreground colours other than the default as colour spans over each run;
- a run of cells per background other than the default;
- a run of cells per underline (double too), strikethrough or overline, in the cells'
  foreground colour.

The textured `TerminalRow` renderer draws:
- a slot per background run at the row's z;
- the text runs at z+2 (z+1 is the selection's);
- a rule slot (icon kind 6) per line at z+3. A double underline is two lines. The
  curly, dotted and dashed underline styles are drawn single.

Each slot and run is drawn again only when what it holds changed, so a row bound to a
line with the same runs writes nothing. The textured `Terminal` renderer draws the
default background over the control, and the cursor and its glyph at the overlay z, in
front of every row.

**A cell's colours** (`Terminal::cellColors`):
1. The foreground and background are resolved from the default, the emulator's 256
   colours (the palette's 16, the cube and the greys, as OSC 4, 10 and 11 left them) or
   RGB.
2. Bold makes the eight normal ANSI colours their bright ones, as xterm.js's
   `drawBoldTextInBrightColors` does.
3. Inverse swaps the foreground and the background.
4. Dim mixes the foreground halfway to the cell's background, opaque. Alpha was the other
   choice, but a glyph's colour spans take no alpha, and an opaque run stays out of the
   sorted pass.
5. Hidden draws no glyph (and no rule), only the background.

**The palette** (`TerminalPalette`) holds:
- the default foreground and background;
- the cursor and the glyph under a block cursor;
- the selection;
- the 16 ANSI colours.

It is the skin's `Colors.Terminal` (the theme's `Terminal*` text colours, Tokyo Night's
terminal palette in the textured skin, xterm.js's defaults in the base skin) unless
`setPalette()` gave the control its own; `clearPalette()` goes back to the skin's. A
theme edit reaches it through `updateColors()`. They are text colours, not surfaces,
because the control itself needs every one of them: for inverse, for dim, for the cursor
and for the emulator's colour replies, and a control cannot read a skin's surfaces. A new
palette is set on the emulator (`Emulator::setPalette`, so OSC 4/10/11/12 queries are
answered from it and what the program had set is dropped), and every row on screen is
bound again.

**The cursor** (`TerminalCursorLook`) is drawn at its cell, one column or a wide
character's two:
- **focused**, a block in the cursor colour with the cell's glyph over it in the cursor
  text colour, or a bar at the cell's left, or an underline at its bottom, each one unit
  thick;
- **unfocused**, a hollow block: the cell's own background and glyph inside a one-unit
  border of the cursor colour.

The shape and blink are `setCursorStyle()`'s (a steady block by default, as xterm.js's
options default to) until the program sets them: DECSCUSR the shape and blink, mode 12
the blink (`Cursor::shapeSet`, `blinkSet`). DECTCEM hides the cursor, and so does its
line not being wholly in the viewport.

The blink is an `internal::CaretBlink`, registered only while the cursor is focused, shown
and blinking. A move holds the cursor lit. A blink edge marks `StateChange_Caret`, which
redraws the cursor's slot and its glyph alone (`tests/unit/terminalLook.cpp`).

**The keys** come through the raw key path ("The raw key path"): the terminal asks for
raw keys (`wantsRawKeys()`), and `onRawKey` sends each press and repeat through
`terminal::encodeKey`, which is xterm.js's `Keyboard.ts`, with DECCKM from the emulator.
So Ctrl+C is ^C whether or not anything is selected, Shift+Enter is a CR, and Alt+x is
ESC x. A raw key's modifiers map onto the encoder's (Super is its Meta). The encoder
reads a chord's text (Ctrl+Shift+- is ^_) off a US layout, since the raw path drops the
character a chord types.
- A plain key is taken but sends nothing itself: its text comes as the characters it
  types (`onChar`, UTF-8 in the layout's), so it is sent once. An input method's commit
  is typed the same way.
- Ctrl+Shift+V and Shift+Insert paste through `platform::requestClipboardText`, the
  terminal looked up again by id when the text comes. `paste()` sends it through
  `terminal::encodePaste`: line ends as CR, bracketed under mode 2004.
- Shift+PageUp and Shift+PageDown scroll the view a screen less a line and send nothing.
- A chord the encoder sends nothing for (Ctrl+Shift+P, a Super chord) is given back, so
  a canvas accelerator gets it. So is every key `setKeyFilter()`'s filter refuses.
- The apps' tool keys (F9..F12, `capture::toolKey`) are taken before the canvas, in a
  window and in a script, so they never reach the terminal.

What the user sends (keys, characters, pastes, the wheel below) brings the view back to
the end, as xterm.js's `scrollOnUserInput` does, and holds the cursor lit. Mode 1004's
focus reports (`terminal::encodeFocus`) and the replies to queries are not user input
and leave the view where it is.

**The wheel** scrolls the scrollback. In the alternate screen, which has none, a program
with no mouse reporting gets the wheel as the cursor keys instead, `WheelLines` (3) of
them a notch, a part notch counted until it makes a line. Under mouse reporting the wheel
is reported as buttons 64 and 65 (#948's mouse step).

**The selection** is the terminal's, as a Linux terminal's, its ends cell edges on
`Emulator::line()`'s indexes, so it lives with the lines and not the pooled rows.
- A left press and drag selects characters between the nearest cell edges.
- A double-click selects a word: a run of cells that are neither blank nor one of
  `WordSeparators` (xterm.js's default separators), or the one separator cell clicked.
- A triple-click selects the logical line, with the rows it wraps over. A drag after
  either goes on by words or lines from that unit.
- A Shift+press extends the selection from its start, and a press with no drag clears it.

The emulator's line edits move the ends with their lines (`shiftSelection`): a trim and an
insert above it shift them. A delete of one of its lines, and a list replaced (a resize, a
reset, a buffer switch), clear it. A row is told the columns its line has selected as it is
bound and when the selection changes (`TerminalRow::setSelection`, marking Background only
on a change). The textured `TerminalRow` draws them as one rect at z+1, over the
backgrounds and behind the glyphs, in a slot taken the first time the row has a selection
and hidden while it has none. So a drag writes the selection slots of the rows it covers
and nothing else.

`getSelectedText()` drops a line's trailing blanks unless the line wraps into the next, and
joins lines with `\n` except where one wraps. The clipboard:
- Ctrl+Shift+C copies through `platform::setClipboardText`. Ctrl+C stays ^C.
- The release makes the selection the terminal's own primary, and with `setCopyOnSelect`
  (off by default) the clipboard too.
- A middle press pastes the primary (`pastePrimary()`), reading no clipboard.
- The right press's menu, made once, has Copy (disabled while there is no selection) and
  Paste, the way to the clipboard where a browser keeps Ctrl+Shift+C
  (`tests/unit/terminalSelection.cpp`).

**The mouse.** While the program asks for reports (`isMouseReporting()`: modes 9, 1000, 1002
and 1003, encoded as 1006 and 1016 say) and Shift is not held, the terminal reports the mouse
and does not select. Reports go through `terminal::MouseEncoder`, which drops a move that
repeats the last report:
- the three buttons' presses and releases. A press holds the mouse focus, so its release is
  reported even off the control;
- the moves the protocol wants: a drag's under 1002, every move under 1003;
- the wheel, a report a notch, part notches added up until they make one.

The cell is the viewport's, counted from 0, and the modifiers are the ones held
(`input::heldRawModifiers()`). These reports are not user input: the view stays where it is.
While reporting, `takesRightPress()` is true, so a right press goes to the program and opens no
menu. With Shift held, the mouse is the terminal's own again: selection, the menu and the
wheel's scroll.

**Links (OSC 8).** Each row keeps the link ids its line's cells hold (`TerminalRow::getLinks`).
A move over a link sets `getHoveredLink()` and the cursor `cursor::Finger` (`cursor::Beam`
otherwise). Only the pooled rows that hold the old or the new link are bound again, so their
underline rule comes or goes and nothing else is written. A press and release on the same link
with nothing selected fire `onLinkClicked` with its URI (`Emulator::linkUri`). A drag selects
instead, and gweni opens nothing.

**The input method.** A composition (`onCompositionUpdate`) is drawn in the cursor's place:
the look's `composing` rect covers its cells from the cursor's, in the default background, its
text over it in the default foreground. It reuses the cursor's slot and glyph run, adds an
underline slot at the overlay z+1 (the Terminal renderer's third slot; `overlayLayers()` is 2),
and does not blink. Nothing is sent until the composition is committed, as UTF-8 through
`onInput`, or cancelled. While the terminal has the focus, `platform::setTextInputRect()` is
told the cursor's cell in device px whenever that cell moves. It is let go when the focus
leaves and when the terminal is deleted (`tests/unit/terminalReporting.cpp`).

**Synchronized output** (mode 2026): while the program has the mode set, `feed()` parses
and replies but draws nothing. The line edits wait in the emulator, the cursor keeps its
look and no row is bound, so the frames in between write nothing. Resetting the mode
draws what came. A canvas timer (`Canvas::after`) gives the hold `SyncHoldSeconds` (1 s)
at most. Past that, what came is drawn, and output draws as it comes until the program
resets the mode, so a program that never resets it is not frozen. A row the list binds
during a hold (a scroll by the user) for a line the list has not been told of is bound
empty (`tests/unit/terminalInput.cpp`).

**On the device grid.** A background run and the selection are rects of the grid's cells,
`columnX(c)` from the row's x, each edge snapped as `translate()` snaps one. A text run's glyphs are
placed differently: at the run's origin, snapped, plus each glyph's pen scaled and rounded on its
own (`measuredPenShifts`), relative to the origin, so that a moved run is translated whole. Two
roundings do not add up to one: at 1.25 or 1.5, a run starting at a column whose device x is
fractional put the cells after it a pixel off the rects. So the textured `TerminalRow` renderer
starts each run at the nearest column at or left of its first glyph whose device x is whole, up
to 7 columns, the columns added blanks (`wholePixelLead`; they may lie left of the first column,
since blanks draw nothing). From a whole-pixel origin the two roundings agree on every cell while
the cell is a whole number of canvas units (the mono face's advance at its size, a coverage
font's whole-pixel pens). Where the face is SDF (the 11 px mono face at a scale of 1.64 or more,
18 device px) the pens are not rounded, so the cells are at fractional device px and a rect is
their nearest whole-pixel edge, half a pixel off at most; at a scale with no whole column within
7 (1.1) the run starts where it is. `--scenario terminal` scans it at 1, 1.25 and 1.5
(`cells_glyphs`, `cells_background`, `cells_selection`).

**What a frame costs.** `gweni_bench`'s `terminal-redraw`, `terminal-flood` and
`terminal-scroll` (scaling=local, so `bench_scaling` holds every work counter of a frame
with 10 000 scrollback lines to what it is with 1 000) are an 800x420 terminal (a 30-odd by
110-odd grid) whose scrollback is filled to its cap of N lines. Measured in the release tree
(60 frames, the median of three runs under `render` and `quiet`, N 1000): rewriting 8 rows
costs 20 µs of parse (input), 40 µs of update, 105 µs of render and 480 µs of flush; a
one-line scroll 1, 17, 44 and 540 µs; and a flood frame of 48 coloured lines (4.3 KB, the
screen scrolled by more than its height, every row bound again, the cap dropping 48) 110,
150, 425 and 570 µs, so parse and draw run at about 3.4 MB/s, where parsing alone, 39 MB/s
here, is #947's 40-60 MB/s for short streams. llvmpipe rasterises about 1 ms more in each
(`gpu_us`, the CPU's, not a GPU's). The target this sets: a flood frame of that size parses
and draws in under 2 ms of a 16.7 ms frame, so the control takes 260 KB/s of output at 60
frames a second on the screen it draws, and its cost follows the bytes and the rows on
screen, never the scrollback.

**What it is held to.** `ControlTest --scenario terminal --require-one-pass` (`controltest_terminal`,
its `_vulkan`, `_scale125` and `_scale150` variants, `controltest_verify_layout_terminal` and
`controltest_verify_idle_terminal`; the function's comment lists the checks) holds the change
tracking: one row changed binds and writes that row alone, an unchanged repaint writes nothing,
1 000 feeds are one frame binding one row, mode 2026 draws nothing until its reset or its second,
a one-line scroll writes within the shown rows, output scrolled up at the cap moves nothing,
`onResize` fires on a grid change only, a blink edge writes the cursor's slots alone, and every
settled frame writes nothing and runs no animation.

**TerminalDemo** (`examples/demo/terminal.{h,cpp}`, the shell's "Terminal", the README
gallery) plays a script written from code: a list of steps, each a time from the start
and what it writes, worked out from the terminal's grid at the time it is due (a TUI's
panel is drawn at the screen's size, as a program reads `TIOCGWINSZ`). An animation writes
the steps due by the canvas clock and waits for the next one's time
(`Animation::nextThinkTime`), so a stepped capture plays the same frames every run and a
frozen one shows the first. The script starts at the terminal's first layout, not at the
demo's construction: the terminal does not reflow, so lines written before it has its grid
would stay wrapped at the emulator's first 80 columns. The time the demo is hidden is not
the script's (`onVisibleChanged`), and a hidden demo's animation waits for ever. The
script:
- a shell session, a listing and a git log already on screen, then a test run whose
  progress line is redrawn in place (`\r` and EL) and a line with two OSC 8 links;
- `gweni-top`, a panel of box characters on the alternate screen, written whole three
  more times as a TUI repaints, only its changed lines drawing anew;
- an agent's session: a welcome box, tool calls under ⏺ with ⎿ results, a diff with
  coloured backgrounds, and a live region (a spinner line, a blank line, an input box and
  its status line with ⏵⏵ and ⧉) that is erased from its first line (cursor up, `\r`, ED)
  and written again ten times a second, then replaced by the result, a line with ✅, and
  the box alone, the cursor left in it.

Its bar has a palette picker (the theme's, Solarized Dark and xterm's own, through
`setPalette()`/`clearPalette()`), Replay (`reset()` and the script from its start), and a
label naming the last link clicked, which it opens with `platform::openUrl()`.

**A program in the terminal.** `ControlTest --control TerminalDemo --terminal-cmd "<cmd>"`
(`examples/openglcore/terminalPty.{h,cpp}`, in the examples only: the library has no pty)
stops the script and runs `/bin/sh -c <cmd>` in a POSIX pseudo-terminal (`forkpty`) of the
terminal's grid, `TERM=xterm-256color`. A reader thread polls the master side and posts
what it reads to the canvas (`Canvas::postHandle()`), so each chunk is fed in the next
update phase, looked up by the terminal's control id; the program's end is fed as one
dimmed line with its status. The terminal's `onInput` is written to the master and its
`onResize` sets the pty's size (`TIOCSWINSZ`, so the program gets `SIGWINCH`). In a window
the terminal has the focus, so `bash`, `less` or an agent's CLI runs as in any terminal. A
capture waits for the program to end (10 s at most) and prints the screen's rows; a
script waits, before its first step and after each, until the program has written nothing
for 0.3 s, so a `--type` and a `--key` reach it as a user's would. Deleting the helper
hangs the program up (`SIGHUP`, then `SIGKILL`) and joins the reader
(`tests/terminalPty.cmake`, `controltest_terminal_pty`).

**In a page.** The Terminal is the same control in a browser, with the browser's own rules
on its keys and clipboard:
- Its keys come by the raw key path, so emscripten-glfw prevents every keydown's default
  but Ctrl+C, V and X's: F1..F12 and Ctrl+R, L, F, S and P are the terminal's, and Ctrl+W,
  T and N never reach the page (the browser keeps them, as from xterm.js). F9..F12 are
  ControlTest's and OpenGLCore's tools before the terminal.
- Focused, it asks for the page's hidden text field at the cursor's cell
  (`platform::setTextInputRect`), where an input method composes; its composition is the
  terminal's (`onCompositionUpdate`), sent only when committed.
- Ctrl+Shift+C fires no copy event, so the copy is `navigator.clipboard.writeText` from the
  keydown's own handler (`platform::setClipboardText` in a page). Ctrl+Shift+V's default
  is left alone, so the browser's paste event answers it. A middle click pastes the
  primary, which is the terminal's own and needs no clipboard-read permission.
- Chrome on a desktop may keep Ctrl+Shift+C for its inspector before the page sees it,
  which no headless run can show. Where it does, the right-click menu's Copy is the way to
  the clipboard.

`web_input`'s `terminal` check drives TerminalDemo in ControlTest.html through those paths.
Its `xterm` check loads the pinned `@xterm/xterm` into the same page and presses the same
76 keys and chords into both, in the normal and the application cursor and keypad modes,
and every key's bytes are the same. The keypad's digits are left out: Playwright's layout
has NumLock off, where the browser names Numpad0 "Insert" and xterm.js sends Insert's
bytes, while the raw key path carries no NumLock state, so the Terminal sees kp-0 with no
character and sends nothing. A NumLock-on keypad types its digits in both.

## Missing resources: degraded, not fatal

The library reports a resource it cannot load and goes on drawing; it never exits.

- **Skin config** (`DefaultSkin.json` missing, a directory, unreadable, not parsing,
  or not a JSON object): `TexturedSkin::init` prints one line naming it and returns
  `false` with the skin usable: every registered surface `colors::Missing` (magenta,
  `colors::MissingDark` borders, `tokyonight::setAllSurfacesMissing()`), the text
  colours at their compiled defaults so labels stay readable. The canvas clear colour
  the examples take from `tokyonight::Canvas.top` is magenta too. The config is read
  in binary to its end (not sized by `ftell`), so CRLF line endings, which a CRT's text
  mode would shorten, and a file with no size (a FIFO) load as any other.
- **Atlas texture** (`textureFileName`): reported and `init` returns `false`, but the
  rest of the config, the theme included, applies. A texture that cannot be drawn is
  `drawMissingImage`, the same magenta.
- **Font**: `SlotRenderer::loadFont` draws a missing or unreadable face in the built-in
  OpenSans and returns `Font::Status::LoadedFallback` (see "A missing face is drawn in a
  built-in font"); only if that fails too is the text drawn as nothing.
- **Mono and chain faces** (the config's `"monoFont"` and `"fontFallback"` faces): a
  file the config names that is not there prints one line naming the path, once per
  file however many roles name it (`Mono font
  file not found: <path> (using OpenSans)`, `Glyph fallback font file not found:
  <path>`) and `init` returns `false`. A missing mono face is replaced by the default
  font's face (`getDefaultMonoFont()` keeps its size), a missing chain face is left out
  of the chain ("Font fallback").

What to do about it is the application's choice. The examples (`OpenGLCore`,
`ControlTest`) keep going: `app::resourcePaths()` reports a missing resource
directory and returns the paths anyway, and a `false` from `init` or a default font
that is not `Loaded` (`app::loadDefaultFont` returns the status) only marks the run
degraded. A window keeps running and exits as usual. A capture writes what it drew and
`capture::exitStatus` turns its exit status into `capture::ExitDegraded` (2), after one
`<exe>: resources incomplete, exiting 2` line, so a script notices; a failure (1) wins
over it. `gweni_bench` stops with 1 instead, since a degraded frame measures nothing
worth having.

## Current state vs. goals

What exists today (the foundation) and what's still aspirational:

**Implemented**
- Decoupled core ↔ renderer via `renderer::Base`; OpenGLCore is the only backend, the
  GL implementation of `SlotRenderer`'s hooks.
  `StubRenderer` (`tests/unit/headlessFixture.h`) is a second implementation, compiled
  in every build with tests on (the default), so the interface stays implementable
  outside OpenGL.
- Two-phase `updateCanvas` / `renderCanvas` split.
- State-change tracking; unchanged controls emit no renderer calls, and the render
  walk skips every subtree with nothing pending in it, so a settled frame visits no
  control (`ChangeStats::visited`).
- Persistent primitive-id-indexed CPU vertex buffers in OpenGLCore, drawn in chunks
  over one static 16-bit quad index buffer; per-control
  primitive ownership via `skin::Control`.
- **Incremental GPU upload.** `SlotRenderer::flush()` tracks which primitive slots were
  written and uploads only those, coalesced into contiguous `glBufferSubData` ranges;
  when nothing changed it skips the transfer and just draws the buffer already on the
  device. The buffers grow geometrically (`uploadDirty`): when the mirror outgrows a
  vertex buffer it is re-allocated (`glBufferData` with no data, so its name and the
  chunks' vertex arrays stay) at 1.5 times the mirror in whole slots, and the mirror
  sent once with `glBufferSubData`; the clip-box textures likewise, by rows, above.
  That one frame is a regrow (`FrameStats::bufferRegrows`, `buffer_regrows=` in
  `gweni_bench` and `ControlTest --stats`), so a mirror growing by a slot a frame
  regrows O(log n) times over n frames. Every other frame sends the dirty slots and
  the slots the mirror gained since the last upload, never the slack past the mirror,
  which nothing draws. The draws are each chunk's runs of slots that can show, and skip
  a chunk with none ("Only the slots that can show are drawn" above,
  `FrameStats::primitiveSlotsDrawn`, `primitiveRanges`). Before (#323) a buffer grew to exactly the mirror, and growing
  by one slot sent all of it: typing a character into `gweni_bench`'s `type`
  TextBoxMultiline sent 1.29 MB a frame at N=1000 and 12.7 MB at 10 000; now 15.9 KB
  at both, with no regrow in its measured frames.
  The glyph mirror grows by slots a run takes past its end. `allocateTextRun` gives a
  run its slots best fit from the free blocks, split to what it needs, or past the end
  of the in-use ones when none fits. A first layout gets exactly its glyphs, since most
  strings never change length; a run that outgrew its slots (a line typed into) gets
  slack, a quarter more rounded up to `kTextRunSlackGranule` (8) slots, kept when a
  free block is split, so the next characters fit where it lands and it moves O(log n)
  times growing to n glyphs. The tail past its glyphs is in no draw list. Without
  the slack the typed line freed its slots and found nothing big enough (its own hole
  was a slot short), so it moved to the end and the mirror grew by a glyph per
  keystroke. A slot is marked dirty only when its bytes actually
  change, so a control that redraws itself identically (the skin re-emits unchanged
  controls every frame) costs nothing. `GWENI_UPLOAD_STATS=1` prints the per-frame
  upload call/byte counts (the clip-box textures' row uploads included).
- **Font atlas upload follows lazy glyph rasterisation.** `loadFont()` allocates the
  atlas texture and marks the whole atlas, with the printable-ASCII cache in it, as the
  dirty band, so the next `flush()` uploads it once and counts it like any other atlas
  upload; any other glyph is rasterised into
  the CPU atlas later, by `measureText` (logic phase) or `renderText`. The vendored
  freetype-gl carries a gweni patch for this (and another, `texture_font_t::sdf_spread`,
  for the SDF glyphs): `texture_atlas_t` has a dirty row band
  (`dirty_y0`/`dirty_y1`, half-open) that `texture_atlas_set_region` widens and
  `texture_atlas_clear` sets to the whole atlas. `flush()` uploads each font's band as
  full-width rows with one `glTexSubImage2D` and empties it. Glyphs are packed in
  shelves, so a few new glyphs make a band of a few rows, and many scattered ones grow it
  to the whole atlas. Counted separately from the buffer uploads, as
  `FrameStats::atlasUploadCalls`/`atlasUploadBytes`.
- **Text-path diagnostics.** `GWENI_TEXT_DEBUG=<substring>` (empty matches everything)
  makes `measureText` print each glyph's pen, the resolved
  `texture_glyph_t` metrics and the size it returns, and `renderText` dump the
  `m_textVertexes` slots it wrote for each matching string, with each slot's index
  chunk and whether its font's draw list draws it. Off unless
  the variable is set; it is verbose (tens of lines per string).
- **Clipping.** Each control with `shouldClip()` (the default) narrows the clip region
  for its children: the render drain (`Base::drainRenderQueue`, "renderCanvas()") calls
  `addClipRegion` with its bounds at its absolute origin, which intersects them with the
  parent's region, as it rebuilds a queued control's state down its ancestor chain. A control's own
  `render()` runs before that, so it is clipped by its parent's region and its children by
  its own; `renderOver()`/`renderFocus()` get the parent's region back. A control that
  returns false (`TabStrip`, `TabButton`, `Text`, whose children are its own wrapped
  lines, and `Label`, which gives every child a rect instead) hands its children its
  parent's region. A control can also narrow one child's
  region to a rect of its own (`Base::getChildClipRect(child)`, none by default): a
  Label gives its bounds, and its Text the bounds widened by its ink margin while the
  Text fits ("Ink past the pens: the Label's clip margin"); a
  ScrollControl gives its viewport for its inner panel, so content scrolled partly out of
  view is cut at the viewport and never draws in the padding and margin band around it,
  while its bars keep their own bounds. Hit-testing (`getControlAt`) skips a child outside
  that rect the same way, so a click in the band over a row scrolled out of view does not
  reach the row. OpenGLCore stamps the region into every
  slot drawn under it and the shaders discard outside it (see "Clip boxes" above). A
  region only changes when an ancestor's bounds or a `getChildClipRect` rect do (its owner
  marks what is under a rect it changed), and `onBoundsChanged` marks the whole
  subtree (`StateChange_Geometry`) when the children's region can have changed, so a moved
  ScrollControl panel or a dragged Window re-stamps exactly its own subtree and an
  unchanged box costs no upload. A move always marks it (every absolute position changed).
  A new size at the same origin marks it only when the control has child clip rects
  (`Base::hasChildClipRects()`: ScrollControl, TabControl, DataTableHeader, whose rects
  follow their size), or clips and its region, its bounds within its parent's region, is
  not the one it had (`Base::childRegionChanged`, which narrows the region up the chain by
  the drain's rule, `shouldClip` and `getChildClipRect`, an axis at a time, stopping once
  both sizes give the same region);
  otherwise only the control is marked, and whatever its arrange moves is marked by its
  own `setBounds`. So an overflowing ScrollControl or ListBox, wherever it is scrolled
  (its inner panel keeps its origin, issue #512), given one more item marks that item, the inner panel and the thumb (4 and 6 controls, 64 and 96 before), and an
  overflowing DataTable's column drag leaves the cells before the column unmarked; a
  Window resized inside the canvas, or a CrossSplitter's clipping panel resized, still
  marks its subtree, since its edge moves inside its parent's region and every slot under
  it gets a new box. Nothing may read an ancestor's size at render time outside layout,
  or it would miss that mark (`base.h`, `childRegionChanged`; `tests/unit/sizeChangeMarks.cpp`,
  issue #511). A new viewport
  that does not move the inner panel is marked by `ScrollControl::placeContents` itself: a
  larger bottom padding over taller content, which changes neither bounds, and a bar
  showing or hiding, where the panel resized at the same origin measures its region against
  the new viewport alone and so does not mark its content. An intersection
  with no overlap is an empty rect (never a negative size) and the walk goes on into it:
  dirty children are drawn again with the empty box, so nothing stale stays on screen
  (and, drawn wholly outside their box, they are left out of the draws: "What lies
  wholly outside its clip box is not drawn").
  Clean, fully clipped subtrees are skipped like any clean subtree, not culled, and a
  dirty one is still walked. `ControlTest --scenario clip` (ctest `controltest_clip`)
  checks it on the pixels: content overflowing a ScrollControl and a Window dragged past
  each edge of its parent leave everything outside unchanged, and moved right out they
  leave nothing behind. `GWENI_CLIP_DEBUG=<inset px>` insets every box, to check it on
  screen.
- Window resize (`renderer->setViewRect()` + `canvas->setSize()`), see
  `examples/openglcore/openglcore.cpp`.
- **A resize round trip comes back to the same frame, laid out in one pass.**
  `ControlTest --scenario resize` shoots a control at 640x480, 1024x768 and 640x480
  again, then on a canvas built directly at 640x480, and requires the listings, the
  renderer mirror (per primitive and text id) and the pixels of the 640x480 shots to
  match. `--require-one-pass` fails any frame whose layout took more than one pass
  or that laid out again in the render phase ([layout.md](layout.md)). ctest runs
  both for every demo: `controltest_resize`, `controltest_resize_each`,
  `controltest_one_pass_each`, and `controltest_teardown` with `--require-one-pass`.
- **The update phase visits only what changed.** No control `think()`s, the z indices
  are renumbered only on a frame after the tree order changed
  (`Canvas::zOrderDirty()`), and the animations are only the active ones, each run
  by its own control's canvas (`anim::think(canvas)`), so a settled frame enters no
  control in `updateCanvas()` and runs no animation either (`UpdateStats::zVisited`,
  `UpdateStats::animsRun`, see "updateCanvas()").
- **A settled window sleeps.** `Canvas::nextWorkTime()` says when a canvas next has
  work, and the example windows' loop (`input::GlfwLoop`) draws only then, waiting for
  events, posts from other threads and timers in between, natively and in the browser
  (`window_idle`, `web_input`; see "Threads, posts and the idle loop").

**Not yet done (the performance goal)**
- **Clipping leftovers.** A fully clipped subtree with changes in it is still walked and
  its primitives still written (with an empty box); they are left out of the draws
  (#570), but a quad or text run only partly outside its box is drawn whole and its
  outside fragments discarded by the shader. Clipping is rectangular only: a rounded
  parent does not cut its children at its corners.
- **Cache-to-texture** (`ICacheToTexture`) and free-slot compaction/defragmentation of
  the primitive buffers are stubbed. Without compaction the mirror and buffers keep
  their peak size, and a hidden or released slot is still drawn where its gap is merged
  into a chunk's ranges: a 1-slot gap, or the smallest gaps of a chunk with more than
  16 runs ("Only the slots that can show are drawn"). The web draws a chunk's ranges
  as a loop of `glDrawElements` (no `WEBGL_multi_draw`); if a measurement there shows
  the loop costs something, multi-draw or a tighter cap for the web is the next step.
  Ids are not contiguous per subtree, so a page's slots interleave with others' and
  make more runs than the page has controls.

**Vulkan (#368)**
- `renderer::Vulkan` ("renderer::Vulkan (headless)" above) implements the hooks with
  device-local vertex buffers indexed by primitive id, the dirty ranges pushed through a
  staging buffer per frame in flight, and command buffers recording one draw per chunk.
  It draws every primitive style and every text mode headless, and runs every GPU unit
  case but the `gl_only` ones; the apps' `--renderer` (#373), the cross-backend checks
  (#374) and a window (#375) are still to come.

See also [layout.md](layout.md) for the docking/layout system, and the skin/primitive
registration notes in `source/skins/textured/`.

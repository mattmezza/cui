# Textarea reflow after sibling width allocation

## Current paths

| Path | Width and timing | Ownership |
| --- | --- | --- |
| Styled Textarea with an explicit width or a resolvable column | Input reduces synchronously. On a pointer resize batch it uses the last painted rows. The presentation then wraps at the current width. | The app owns the edit model, state and line workspace. The viewport bounds destination lives through frame completion. |
| Styled Textarea with width allocated by a later sibling | Clay computes the field width in the current frame. Styled Textarea measures its lines against the previous viewport or the default estimate. The computed viewport requests another frame. | The bindings and the Styled event facade use this same path. |
| Base Textarea and Editor | Base takes the caller's viewport. Editor has its own composition, gutters and row painting. | These entry points preserve their current timing and may adopt shared geometry independently. |

The existing flexible-row regression in `tests/unit/test_textarea.c` measures a
300-pixel row with a fixed-width sibling submitted after a growing Textarea.
At the wider sidebar size the field has 132 pixels for text. It still uses
232 pixels for wrapping until the next frame.

## Direction

Separate visual-row construction from edit-model inspection and mutation.
Keep one line algorithm for wrapping, grapheme boundaries, hard breaks,
token boundaries, folds and reused prefixes. Start by extracting that
computation and verifying that existing geometry and legacy event traces
remain unchanged.

For a first same-frame presentation slice, use the private Core hook that
runs after horizontal sizing and before height propagation. Core already
uses it to project Input scrolling. Explore the fixed-height, wrapping
Textarea first. Resolve row geometry from an owned snapshot captured
after synchronous input. Translate component paint from the resolved
viewport and preserve painter order and clipping. Reuse the existing
prepaint command path where it meets context-text, geometry and command
capacity requirements. Auto-grow can subsequently feed its resolved height
into vertical propagation at the same phase; it needs separate checks for
inner and outer scroll constraints and following siblings.

Keep input and callbacks in submission. Pointer hit-testing and navigation
during the transition continue to use the layout from the last presented
frame. Copy the bytes and scalar style, selection and composition inputs
needed for deferred work. The callback, app theme, temporary options and
edit buffer are not retained across the call. If a later variant needs to
borrow more caller state through end_frame, specify that on an opt-in API
before changing any lifetime contract. Frame-owned snapshots and row and
command budgets must stay bounded. Keep the existing settling path until
the new geometry, scroll state and paint can be committed together.
Inspect styled text, active preedit, folds, inert and layout-only scopes,
and failure recovery before promising coverage for each path.

The explicit pane declarations remain useful when an application also needs
the allocated width during child submission. Replaying application
composition after layout can repeat events and mutations. A prepaint-only
rewrap can fix visible lines but cannot alone update surrounding height
or agree with caret and scroll state. A global second input pass would
change dispatch timing.

## Core measurement slice

A named fixed-height box can register an internal height measurement for
its width after Clay finishes horizontal allocation. Vertical layout sees
the measured height before propagating ancestor sizes or positioning later
siblings. Registration copies a bounded measurement record to the frame
arena. The positive seed height supplies a lower bound to the submitted
tree. Returning a height below that seed, a height above one million
logical units or any nonfinite height fails the frame. A width of zero is
valid and the measurement decides how to handle it.

The private callback receives the copied record and the current width. It
can measure text but cannot submit boxes, consume input, or dispatch events.
Repeated layout passes at the same width reuse the resolved height. The
initial primitive measures a single flow box. Textarea needs a subsequent
projection step to keep its editable viewport, row paint, scrolling and IME
position consistent. This slice introduces no public API or Textarea
behavior change.

## Styled Textarea integration slice

Add `cui_textarea_reflow_v1` as an opt-in C facade with the existing
aggregate change handler. The additional lifetime is explicit. Keep the
state and line array exclusively available through `cui_end_frame`. Paint
uses frame-owned text and scalar options captured at submission. The edit
model and handler remain synchronous.

Use this path for growing, wrapping Styled Textareas whose parent width
is unresolved at submission. The first slice requires an explicitly hidden
overlay scrollbar and regular unfolded edit content. The legacy path covers
visible bars, no-wrap, folds, token content, layout-only submission and
oversized viewports. Native wheel, touch, keyboard and accessibility events
keep their existing reducer. Preedit uses the same copied display string
and row algorithm as committed text.

Register the outer height measurement with a minimum row height. Paint from
the final clipped viewport and publish its row, scroll and IME geometry
in the same frame. Preserve the existing caret visibility schedule and
use the previously painted rows during an ordered pointer resize batch.
Change callbacks run inside the call, before layout. Deferred geometry
failures are reported at frame completion. The legacy entry points and
retained and foreign-language callers keep their current lifetime and
result behavior. The retained bridge now uses the facade automatically
for eligible growing fields. The default theme policy, which draws no
overlay, also qualifies alongside explicitly hidden scrollbars. A follow-up
uses the existing scrollbar reducer against the previous track and projects
visible and auto-hide tracks during the text height measurement. The final
track and thumb use the ordinary layout, paint and semantic paths. Tall
viewports use the bounded prepaint commands left after fixed reservations.
The renderer charges for the visible rows and their clip commands as they
are emitted. No-wrap resolves the horizontal range and both tracks in the same
measurement, leaving a clear shared corner. Existing row measurements supply
height without traversing the full document on width-only changes. The frame
copies the visible rows and the full paragraphs they need for shaping.
The resolved-width pass now uses the ordinary row builder with frame-owned
fold ranges and a snapshot of token endpoints for wrapped text. With no
wrap, the projection keeps the rows measured during submission. Active
preedit keeps its existing plain, unfolded projection. A later change to
the live annotations does not alter this frame.
See the [retained Textarea guide](../TEXTAREA.md#reflow-a-retained-textarea).

In a definite retained Column, an auto-growing Textarea above a filling
viewport can be a direct child or live in nested content-sized Rows and
Columns. When the Row can compute each growing child's width before
submission, the editor receives its exact share. The bridge measures fixed
content up front and reads the editor's submitted height after input. It
recomputes a Row's maximum or a Column's sum before submitting the filling
viewport and leaves interaction in declaration order. A fixed or auto-growing
trailing Textarea can reserve its committed height before the pane is
submitted. Auto-grow counts at most the visible row cap using the styled
editor's wrap and typography rules. It needs no additional line workspace and
leaves the last painted rows available for input. Responsive groups use the
current width allocations and axis. Skipped zero-width panes contribute
neither height nor a gap.

A trailing auto-growing editor can change height during its input reducer
after an earlier filling viewport has selected visible rows and computed
its scroll range. A retained Scrollable in an ordinary definite Column
uses an in-flow grow shell around a percentage-height clip. Its content
keeps the declared minimum height. After the Column allocates height around
the edited rows, Core commits the clip, offsets, tracks and semantic range
together. For horizontal or two-axis scrolling, the clip and bottom lane
share that allocation. A side lane keeps its width through a height change.
The bridge reduces input in declaration order and amends the queued vertical
scroll Change with the resolved offset. If that Scrollable, TextView or
VirtualList was omitted in the previous frame, pending input can justify
a provisional viewport even when the estimate is zero. The viewport has no
old targets. It appears only if the final height gives it room.
[Scrollable example](../SCROLL.md#resize-a-reading-pane-when-an-editor-grows)

Retained TextView also uses the projected clip. It submits a bounded interval
of rows for the largest viewport the Column can allocate. The top of the
interval accounts for a larger viewport clamping the offset back from the end.
Final clipping limits both paint and link targets. Wrapped-table TextViews in
this retained path have no application action slots. The editor and document
reduce input once, in their existing order.
[TextView example](../TEXT_VIEW.md#keep-a-document-aligned-with-a-growing-reply)

A vertical retained VirtualList submits the keyed window for the largest
possible height around the reduced scroll offset, using a local origin for
row coordinates. During layout, Core uses the final height and clamped
offset to keep only the rows in the normal visible window plus overscan.
Only that window contributes row bounds, paint, hit regions and semantics.
Core publishes the clamped offset and viewport together. A wheel delta
released by a nested control can still schedule a fresh virtual window
after submission, as in an ordinary VirtualList. A horizontal retained
VirtualList selects the window from the definite width before layout and
positions mounted Items relative to the reduced horizontal offset. Their
height grows with the final clip and the scroll track follows below them.
The usual Change reports the active axis in either orientation.
[VirtualList setup](../VIRTUAL_LIST.md#fit-the-viewport-to-a-retained-pane)

A filling retained DataTable allocates its body from the final height after
subtracting the grouped headings, horizontal scrollbar and summary footer.
It keeps the vertical gutter stable when a scrollbar is configured and
uses the resolved row interval to publish scroll range, append demand and
sparse window demand. The table reduces input once in submission. A body
smaller than one logical pixel retires table targets and pending demand and
keeps its offset for the next visible frame.
[DataTable setup](../TABLE.md#fit-a-retained-datatable-to-a-responsive-pane)

Retained Tree bounds its submitted rows using the Column's maximum viewport.
The final height clamps that window, updates the scrollbar and the tree's
scroll range, and applies a resolved Item reveal to the mounted row span.
Programmatic reveals keep their usual priority before input reduction. A
collapse preserves the offset and leaves queued reveals for the next visible
layout.
[Tree setup](../TREE.md#fit-the-file-tree-to-its-pane)

Retained MessageScroller uses cached heights or estimates to select a bounded
window. For a filling viewport, input uses the last resolved height. Core
places the clipped rows, scrollbar and bottom overlay using the final viewport
and the mounted rows' current heights. Following tracks the tail. Reading
history anchors to the same row and clamps its within-row offset when it
shrinks. The measured heights enter the model after successful layout. The
bridge publishes a changed final offset and following state after child
events and before later sibling events. A collapsed pane keeps its previous
scroll position and emits no scroll notice.
[Conversation setup](../MESSAGE.md#fit-a-conversation-beside-a-reading-pane)

The retained Sidebar grows inside the Column and allocates its body between
the pinned regions after layout. It mounts a window of entries using the
Column height as a bound, reduces input against the previous painted body,
and projects the scroll range and scrollbar from the resolved height. A newly
visible scrollbar publishes numeric accessibility actions on that frame.
Zero body height preserves the offset and ends a scrollbar drag. Zero rail
height omits the entire Sidebar and closes its descendant overlays. When the
committed editor height already leaves zero space, input from the previous
Sidebar scope is discarded before composing a potential reopen.
[Sidebar setup](../SIDEBAR.md#fit-a-rail-above-a-growing-editor)

A filling retained Settings pane uses the current Column allocation.
The compact stack caps the percentage assigned to navigation before
allocating the rest to its page. On wide layouts the splitter and both
panes share the allocated height. The page scroller fits below its
current wrapped heading. Virtual groups mount a bounded interval that
covers changes to the viewport and end clamp. If the whole pane loses its
height, its targets and popup paint are omitted. The bridge closes the
popups and retains the values. If the committed editor height already
leaves zero space, input from the previous Settings scope is discarded.
[Settings setup](../SETTINGS.md#keep-preferences-aligned-with-a-growing-notes-field)

The retained horizontal Resizable uses its allocated cross size for the
split, the attached pane bodies and the divider. A single supported fill
viewport can grow below an Item title and beside fixed siblings, directly
or through a plain Column. The last allocation seeds input and visibility
estimates. Layout resolves the current scroll bounds without another
submission. A collapsed split omits descendant boxes and detached paint
roots during layout, then retires divider capture and opened popup models.
An unsupported child can use a follow-up frame once the allocation changes.
[Resizable setup](../RESIZABLE.md#resize-a-split-above-a-growing-editor)

A filling retained Row projects its final inner height to side-by-side
viewport slots. Each slot uses the component's explicit width or a share
known before submission. Inside a nested ordinary Column, a single filling
viewport can resize above or below measurable fixed siblings. The growing
container clips at its outer allocation and lets the inner layout shrink
the viewport around fixed children. This keeps bounds, scroll geometry and
pinned actions on the same frame when the trailing editor changes height.
A collapsed Row removes its targets and discards queued input from its
previous scope when the allocation is already zero during submission.
[Side-by-side panes](../RESPONSIVE_LAYOUT.md#fit-side-by-side-panes-above-a-growing-editor)

A filling responsive group with a definite width resolves its row or stack
before submitting panes. In a row, each filling pane uses the inner height.
In a stack, filling pane Columns expand equally after the sized siblings
and gaps. Each fitted pane uses the final height for viewports and pinned
content, and retires its own interaction targets and popups on collapse.
[Stacking workspace](../RESPONSIVE_LAYOUT.md#stack-a-filling-workspace-above-a-growing-editor)

A retained Dock with definite width uses the allocated height for tab
groups and horizontal and vertical splits. Resize input still runs during
submission. The Dock copies the accepted split ratios or slot sizes and
minimums into bounded frame storage. Once each vertical split has its final
height, layout uses the Dock model's sizing rules to place the panes and
publish their divider ranges. This pass uses only the copied values and
leaves the serialized model untouched. The same height reserves the title
and capped toolbar and clips the panel body. Core omits zero-height regions
and their detached popup paint. The bridge closes their popup models and
preserves panel state.
[Dock and editor layout](../DOCK.md#keep-a-dock-above-a-growing-editor)

An ordinary definite Column can give multiple supported filling panes their
final shared height. The entire set participates in Core's in-flow allocation,
so no fill pane reserves an estimated fixed height ahead of another. This also
applies within a filling Column that receives its own final height from a
parent. If a filling sibling cannot use the in-flow path, that Column falls
back to the existing estimated-height composition. The retained regression
checks a TextView and VirtualList in direct and nested layouts, with both list axes.
[Stacked panes](../RESPONSIVE_LAYOUT.md#fit-stacked-panes-above-a-growing-editor)

A parent-sized vertical SliderModel supplies a growing root and fractional
track, fill and thumb boxes to the same pass. The bridge snapshots the
slider's owned reducer and motion state in frame storage. Pointer input
still uses the previous painted track. If Core omits the projected boxes,
the bridge restores that slider's state and drops its unpublished requests
for the current frame. Copied records from earlier frames and other sliders
keep their order. The first visible frame after omission uses the existing
gesture cancellation path. Fixed-length sliders use their ordinary path.
[Vertical fader](../BRIDGE_SLIDER_MODEL.md#fit-a-fader-above-a-growing-editor)

Unsupported compositions request another frame when the committed editor
height differs from the reservation.

The existing Core scroll-body constraint is a reference for this order.
Its V2 API allocates height from completed intrinsic peers and a footer,
then clamps offsets and projects scrollbar geometry before publishing the
frame. It uses the stored layout tree without replaying input.
[Scroll-body contract](../SCROLL_LAYOUT.md)

## Acceptance

Use independently computed width and line-count oracles on an initial
frame and on consecutive grow and shrink frames. Compare painted row
slices, selection, caret, IME geometry, and clipping to the new width.
Exercise a pointer-then-text batch at the old rows and verify one
synchronous edit notice. Test a later sibling with intrinsic content,
vertical scroll clamping, overflow and capacity fallback. Auto-grow
must position the following sibling in that same frame. Add a headless
browser resize witness for the changed gallery path. Existing immediate,
retained and host input behavior stays under regression coverage.

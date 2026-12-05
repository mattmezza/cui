# Resizable panels

This module follows the frozen GPUI Kit 0.7.1 Resizable group, panel, state and
handle sources. Base owns sizing and interaction; components paint the theme's
hairline and engagement indicator. It uses portable C11 and caller-owned bounded
storage, with no platform types or allocation during layout/drag.

```c
cui_resizable_slot slots[3];
cui_resizable_state state;
cui_resizable_state_init(&state, slots, 3); /* once, outside rendering */
cui_resizable_panel panels[] = {
    {.id = 101, .has_initial_size = true, .initial_size = 240,
     .content = sidebar, .content_user = app},
    {.id = 102, .content = main_content, .content_user = app},
};
cui_resizable_options options = cui_resizable_options_default();
options.now_seconds = now_seconds; /* monotonic host time */
options.reduced_motion = reduced_motion;
/* Between begin_frame/end_frame, inside a sized parent: */
cui_resizable(ui, 100, &theme, &state, panels, 2, options);
```

`disabled` freezes handle input while panel content remains usable. Whole-subtree
inert presentation can be selected through the normal group box option.

The state and slots must remain valid through `cui_end_frame`, which writes
retained group/panel bounds. Capacity is fixed on initialization, at most 1024.
Configure core `max_elements`, command and frame capacities for the composed
content as well: slot capacity does not reserve renderer/layout capacity. Slot
fields and measured bounds are exposed for inspection, not arbitrary mutation.
Reusing a state for unrelated simultaneously rendered groups is unsupported.

Horizontal is the default sizing axis; Vertical stacks panes. `extent` sets the
size along that axis, and `cross_size` sets the other dimension, matching the
source group's cross-axis `size` option. Zero selects automatic parent sizing;
box fixed-zero flags permit explicit collapsed dimensions. Group/panel box styles
permit padding, colors and borders, while group direction/gap and panel axis
size/min/max stay managed. Group padding reduces the extent available to panels.
Panel padding insets callback content within the declared pane size, including
at the minimum. Both accept asymmetric `custom_padding`. The divider is centered
on the pane seam independently of padding. Panel callbacks may compose further
Resizable groups with distinct IDs and states.
IDs are stable and unique across the UI; reserve the IDs returned by
`cui_resizable_handle_id` for this group.

Default ranges are 100 pixels to the largest float. Explicit initial preferences
are used when a stable panel ID first appears; otherwise remaining space is shared
by flexible panes. When the container's size depends on other layout, automatic
layout starts from the measured first-frame pane bounds. Later container resizing
preserves proportions subject to constraints. Both axes support nested groups and
full-cross-axis handle bands.
`hidden` removes a pane's body and adjoining handle while retaining its slot for
later reuse. Visible neighbors receive its available space.

## Fit a split to the current container

For a horizontal split in a Column with a known width, leave `extent` at zero.
CUI uses that Column's current inner width and honors the split's
`box.max_width` in grow mode. A percentage-width split uses that fraction of
the Column's current inner width. Pane sizes and the divider update in the same
frame. In a Row with width shared among siblings, pass the split's assigned
width as `extent`. For vertical splits, pass `extent` when the current height
matters before layout.

```c
cui_begin_box(ui, workspace_id, (cui_box){.width = workspace_width, .padding = 12});
cui_resizable_options options = cui_resizable_options_default();
options.cross_size = 280;
cui_resizable(ui, split_id, &theme, &state, panels, 2, options);
cui_end_box(ui);
```

A panel callback laid out as a Column can use `width = -1` on Textarea or
TextView to wrap at the current pane width after panel padding. A nested
vertical split in that callback can leave `cross_size` at zero to use the
same width. This works on the first frame and when dragging the outer divider.
Enable **Nested editor / console** in the gallery for copyable C.

### Fill a retained workspace

Put a retained horizontal Resizable between a toolbar Row and a footer Row in
the root Column. The Resizable's Item children are its panes. Configure the
three nodes after creating them.

```c
cui_bridge_set_visual_size(app, toolbar, -1, 44);
cui_bridge_set_visual_size(app, split, -1, -1);
cui_bridge_set_visual_size(app, footer, -1, 34);
```

The split gets the current space left after the fixed Rows, padding and gaps.
You can also place it in a height-filling Row. It uses the Row's inner height
and its share of the available width, so a fixed-width navigation pane can
sit beside it.

Use a positive height to reserve a fixed strip, for example
`cui_bridge_set_visual_size(app, split, -1, 280)`. Zero or unresolved fill uses
420 logical pixels for width and 160 for height. A definite allocation of
zero on either axis hides the split and ends its drag at the last applied sizes.
The existing Item change events still report pane-size changes, including
changes when a window resize redistributes the widths.

Set a pane's document or scrolling viewport to height `-1` as well. The
pane deducts its wrapped Item title and fixed siblings before assigning the
remaining height. A height-filling Column inside the Item can group its own
header, viewport and footer.

Set [text defaults](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)
on a surrounding Row or Column to share a face, size, line height and
foreground with the built-in Item title. When the title wraps during resize
or a divider drag, the viewport gets its remaining height in that frame.

```c
/* report is a TextView in the Resizable's detail Item. */
cui_bridge_set_visual_size(app, report, -1, -1);
cui_bridge_set_visual_size(app, report_status, -1, 24);
```

The title and viewport reflow together at the current pane width. When only
the title and fixed content fit, the viewport is omitted. A TextView keeps
its selection and can retain its reading position when it returns.

### Resize a split above a growing editor

Put one height-filling Resizable before an auto-growing Textarea in an
ordinary definite retained Column. The split, both panes and the divider
take the new height on the frame that the editor changes. Fixed Rows can
frame the workspace.

```c
cui_bridge_set_visual_size(app, split, -1, -1);
const cui_bridge_textarea_layout_v1 notes_layout = {
    .struct_size = sizeof notes_layout,
    .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
    .width = -1,
    .min_rows = 1,
    .max_rows = 6,
    .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
};
cui_bridge_textarea_configure_layout_v1(app, notes, &notes_layout);
cui_bridge_set_visual_size(app, page_actions, -1, 32);
```

Each Item can keep one filling TextView above a fixed report status row.
Put these two nodes directly in the Item or group them in a plain Column
with width and height `-1`. The document, pinned row and clipped content
use the resolved pane height. A document can keep its scroll offset and
selection through resize. If the whole split loses its height, an active
divider drag ends and open descendant popups close. The split retains its
pane widths for the next visible frame.

Pane layouts with multiple filling children or viewports that require
their height during submission can settle on a follow-up frame.
[Textarea layout](TEXTAREA.md#reflow-a-retained-textarea)

## Model and divider interaction

`cui_resizable_sync` is the pure model entry point. It validates declarations before
mutation, preserves state through stable-ID reorder/replacement, and reports
`CAPACITY`, `INVALID` or `INFEASIBLE`. Infeasible minima deliberately overflow;
insufficient maxima deliberately leave unused space. Sizes still respect declared
ranges; `fit_constraints` exposes whether the full extent can be filled. This is
an improvement over the frozen source's unconstrained proportional scaling and
recipient growth beyond its maximum. Core clipping is a caller policy.

Dragging expands the preceding pane by borrowing from subsequent visible panes
in order. Shrinking can cascade into earlier panes at their minima and distributes
freed space to subsequent panes subject to maxima. Pointer capture continues when
the pointer leaves the nine-pixel band; a hard constraint remains fixed until the
pointer returns past that constraint. An unconsumed primary release completes
the drag via `state.on_resize`. If a host consumes a matching release before
submission, or the handle loses pointer capture, the drag ends at the last
applied size without completion. Escape, cancellation, disabling and removing
the handle also end ownership without completion. The observer and userdata
are borrowed and called synchronously. Keep the state, storage and declarations
alive while rendering.

`cui_resizable_resize_panel` uses the same redistribution rules and emits a
completion even when a valid request is constrained to the existing size. The last
visible pane is driven through its previous sibling. Invalid indices/values are
no-ops. `insert`, `remove`, `reset` and `clear` provide explicit lifecycle operations;
keep the next rendered panel declarations in agreement with the state. Reset
preserves size and the currently declared ranges while clearing motion and active
ownership; it does not invalidate a collapsed pane's legal zero minimum. Lifecycle operations do not emit completed user-resize events.

`save` writes sizes in current stable-ID order; store matching IDs alongside them
in application preferences. `restore` validates the whole vector, applies current
constraints/proportions and emits one completion. This is a portable snapshot
boundary, not an implicit filesystem or JSON service.

Pane IDs have passive Group semantics, with an optional `accessibility_label`.
Handles are focusable Separators with the controlled pane ID, logical position,
reachable range, visual divider orientation and resize cursor hint. Position is
the sum of visible pane sizes before the divider, in logical pixels. A resize
can move several panes. The reported limits account for the space that can
actually transfer between them under their current constraints. Read
`state.slots[index].size` when you need one pane's size. Two-pane groups report
the same position as the leading pane's size.

Styled groups refresh earlier dividers after a later divider adjusts their
panes. When laying out several Base handles yourself, call
`cui_base_resize_handle_refresh_semantics` on earlier submitted handles after
all input reductions that could affect them. The refresh reads the slot model.
It updates the semantic position and limits without invoking callbacks.

Core supplies native and browser cursor hints. Horizontal handles accept Left/Right;
Vertical handles accept Up/Down. The step defaults to ten pixels; Shift multiplies
it by ten. Home collapses preceding panes as far as constraints permit; End grows
the controlled pane as far as it can borrow. These keyboard alternatives are a C
accessibility improvement: the frozen source implements pointer resizing only.
`cui_base_resize_handle` submits semantics and consumes actual targeted events
without painting; applications draw its band at the same ID.

The styled divider is a one-pixel theme border line. Its three-pixel rounded pill
has idle/hovered/pressed/dragging lengths 0/20/28/44 and opacities 0/.35/.6/.9.
Supply monotonic `now_seconds`. The persistent indicator retargets from its current
sample, including fade-out,
and requests frames only during motion. Defaults match the source's 120ms
cubic Bézier (.2,0,0,1). `duration_seconds` and `reduced_motion` are explicit host
options because C Theme currently has no shared fast-duration/easing tokens.
Use the constructor for source defaults; zero-initialized options select immediate
motion. `appearance` may replace the paint and can decline to retain the default;
its band uses -1 for a cross dimension that fills the current parent. It does not
replace hit testing, cursor, constraints or ownership.

`cui_resize_handle_rectangles` exposes source nine-pixel straddling and five-pixel
leading/trailing bands with exact outermost-pixel seams. The reusable
`cui_resize_handle_appearance` paints inside an application-owned open band. Unlike
the source's deferred hugging-edge pill, this helper respects ancestor clipping;
a host that needs the outer overhang may compose its own overlay appearance.
Clipping a following panel also clips its straddling handle, as the frozen source's
panel-style warning describes. Do not set panel clipping when that outside half
must remain grabbable; group/ancestor clipping safely constrains the whole layout.

Tracked boundaries: shared theme motion tokens and arbitrary native GPUI drag
payload objects are not built-ins here. Applications retain state and provide
content/callbacks; durable preference storage is host-owned. This implementation
provides substantive sizing, composition, painting and real input, not a claim of
complete native API equivalence.

The gallery demonstrates a small workspace with selectable files, a read-only code preview, contrasting pane backgrounds and live pane dimensions. Drag the divider or focus it and press arrow keys; the browser checks both the retained sizes and the visible pane widths/positions. The vertical mode demonstrates the same model with pane heights.

The focused browser tests verify repeated release/regrab, DPR 1/2 desktop and
390 px touch dragging, keyboard sizing and responsive clamps. See
[the browser audit](RESIZABLE_BROWSER_REAUDIT.md). A pane already at its
minimum or maximum cannot move farther in that direction. Keep the sum of
visible minima at or below the available extent and the sum of maxima at or
above it so the group can provide the requested resizing range. The gallery
uses a responsive maximum for its flexible editor pane.

The native SDL_Renderer regression (`tests/integration/test_sdl_resizable.c`)
passes window-addressed mouse, key and finger events through SDL on private
X11. It presents a software-rendered frame at each step and checks both pane
bounds and the submitted fills in that frame. It covers both axes, drag
capture beyond the hit band, min/max clamping, release and regrab in the
opposite direction, keyboard sizing, and one callback per completed resize.
The `sdl_resizable_workspace` case renders a padded workspace with a header,
file control, editable Notes field, and footer. It changes the host size while
the divider is held, drags to the Notes pane's minimum, and changes the size
again with Notes focused. It checks the reflow, caret bounds, and actual edit
from a queued SDL text event.
Physical touch devices, other window systems, and hardware-renderer paths
remain open.

Select **Nested editor / console** in the gallery for a horizontal explorer/workspace split containing an independent vertical code/console split. Each group retains its own state, slots and IDs. The inner cross size uses the outer pane size after outer input reduction, so horizontal resizing updates both inner widths in the same frame. The existing two-pane example remains the default. Switching mode clears both models; the vertical-layout toggle applies only to the default example. The copied C example initializes both states once and documents the borrowed theme/content lifetimes. Both local and whole-preview disabled controls explicitly disable both groups.

## Observe divider changes and commits

Use `cui_resizable_observe` for a styled group or
`cui_base_resize_handle_observe` for a custom divider. Pass a
`cui_resize_handler` each time you submit it. Keep the handler's userdata
valid through that call. Copy the record with a structure assignment if
you need it later.

```c
#include "cui/cui_resizable.h"

typedef struct {
    cui_resize_event latest;
    bool save_pending;
} split_feedback;

static void track_split(void *user, const cui_resize_event *event) {
    split_feedback *feedback = user;
    feedback->latest = *event;
    if (event->metadata.kind == CUI_COMPONENT_EVENT_COMMIT)
        feedback->save_pending = true;
}

cui_resizable_error draw_split(cui_context *ui, cui_id group, const cui_theme *theme,
                               cui_resizable_state *state, const cui_resizable_panel *panes,
                               size_t count, cui_resizable_options options,
                               split_feedback *feedback) {
    return cui_resizable_observe(ui, group, theme, state, panes, count, options,
                                (cui_resize_handler){track_split, feedback});
}
```

Keep the slot model alive through frame completion. After the frame, use
`cui_resizable_save` when `save_pending` is set and clear the flag after saving.
Pair each saved size with its pane ID if pane order can change. The WASM
gallery's nested example copies the latest event for each group and displays
live movement and completed resizing with its input source.

- `CHANGE` reports an applied resize sample and copies the previous and
  current divider offsets. Each offset sums the visible panes before the
  divider in logical pixels from the first pane. Constrained no-op samples
  produce no `CHANGE`.
- `COMMIT` reports a matching primary release, accepted resize key or
  accepted assistive Set Value request, even at a constraint. It carries
  the final offset and `has_previous_position = false`. A key or assistive
  request that changes the divider delivers
  `CHANGE` then `COMMIT` with the same frame and event index.
- At completion, the legacy `on_resize` callback runs at its usual point
  before both records for that input. Records are prepared before the old
  callback. A group delivers events before pane content, in visible
  divider order. Each divider processes its inputs in frame order.
- The event includes both neighbor IDs, the axis and actual normalized
  pointer or keyboard fields. The metadata's activation flag indicates
  whether Core supplied an accepted activation snapshot. A pointer move
  can carry pointer evidence without that flag. Accessibility focus can
  route keyboard input to a divider. Direct assistive adjustment has its own
  accessibility source and keeps focus in place.
- The observer leaves input consumption to the host. The reducer skips events
  already consumed before submission. Cancel keeps any already applied move
  and skips completion. Disabled, inert
  and omitted dividers emit no typed events. Fitting to the container,
  explicit pane resize and restore, and removal use their original APIs.
  The old Base result aggregates frame changes and never replays callbacks.

A handler can copy the event, read the model or update unrelated application
state. Active model/slot mutation, recursive composition, ending the frame and
context destruction are unsupported inside either handler. Perform panel
removal or teardown after the frame. Retained C and language builders omit
the immediate C observer.

## Set a divider position with assistive technology

An enabled Base or Styled C divider accepts Set Value through the optional
[Linux AccessKit numeric adapter](NATIVE_ACCESSIBILITY.md#resizable-divider-values).
The input is an absolute position in logical pixels from the start of visible
panes. Valid finite requests clamp to the current reachable range and retain
fractional positions. When the divider is at a limit, an accepted no-op
still delivers Commit. A request cannot take over a live pointer drag.
The divider must still control the same pane on the same axis when Core
dispatches the action. Automatic sizing waits for the first measured frame.
Browser assistive technology can read the position and use the focused
divider's keyboard controls. The gallery does not expose a browser Set Value
bridge for the separator.

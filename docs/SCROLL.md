# Scrollable content

`cui_scrollable_begin`/`cui_scrollable_end` wrap caller content in a fixed-size clipped viewport with application-owned horizontal/vertical offsets. Content dimensions are explicit by default; the kit clamps offsets, translates children with fractional precision, and draws optional themed scrollbars. `cui_base_scrollable` performs the same reductions and semantic submission without drawing. Negative or nonfinite sizes use documented defaults (320×240 viewport, 10-pixel bars, 48-pixel wheel steps); axes not enabled remain at zero.

Wheel events route to the innermost eligible clipped semantic scroll region under the pointer. Initial routing uses the preceding frame's geometry and offsets. Higher interactive portals and unrelated modal scopes block background scrolling. A child may explicitly defer an unconsumed scroll to an eligible layout ancestor with `cui_defer_scroll_event`.

Prefer `cui_scrollable_end_ex` with mutable state. It handles deferred events after children and updates the current frame's viewport offset and scrollbar paint. Each Scrollable considers a wheel event once at its routed target. If it reaches an edge and cannot hand the event off, it leaves the event unconsumed even if a later event moves the pane off the edge. A successful handoff lets the ancestor consider the same event during finish. The const-state `cui_scrollable_end` is paint-only. Custom base compositions can call `cui_base_scrollable_finish` and `cui_set_box_scroll_offset` after children.

`hide_scrollbars` keeps the full viewport available without drawing tracks. `axis_lock` routes each event by its dominant axis (ties are vertical). `trap_horizontal` consumes horizontal-dominant movement even at the horizontal boundary, matching embedded table masks. Optional `gesture_lock` retains the initial precise-scroll axis across frames by stable semantic ID: a 28 ms quiet interval or an explicit gesture boundary starts a new gesture; a sufficiently strong perpendicular turn releases the lock. Ordinary line wheels remain unchanged. The persistent lock is disabled on WebAssembly to match the pinned upstream behavior. Routing filters only eligible, visible owners and supplies the filtered event to child/parent reducers consistently. Removing or disabling the owner clears its retained state.

## Scroll a pane with the keyboard

Use `cui_scrollable_begin_keyboard_v1` from `cui/cui_scroll_events.h` for a
standalone pane that users should reach with Tab. The pane has a themed focus
outline while focused from the keyboard. This works with hidden bars.

```c
cui_scroll_options options = {.width = 320, .height = 160, .content_height = 440,
                              .vertical = true, .hide_scrollbars = true};
if (cui_scrollable_begin_keyboard_v1(ui, pane_id, theme, &app->scroll, options, NULL)) {
    render_page(ui, app);
    cui_scrollable_end_ex(ui, pane_id, theme, &app->scroll, options);
}
```

Arrows move by `wheel_step` on their own axis. Page Up and Page Down move by
one viewport. Home and End go to an edge. Page and edge keys use the vertical
axis when it overflows, otherwise they use the horizontal axis. The pane
consumes a key if it moves. Controls inside the pane keep keys targeted at them.
Disabled panes and panes without overflow leave the Tab order. Existing begin
APIs keep their previous Tab behavior.

For a drawing-free layout, use `cui_base_scrollable_keyboard_v1` and the usual
Base finish. Either entry point accepts an optional [event scope](SCROLL_EVENTS.md)
for a single final-offset Change. In retained C,
`cui_bridge_scrollable_set_keyboard_v1(app, pane, 1)` enables the same interaction.
The retained value and Change continue to describe Y. The C entry points are
available directly. Higher-level language builders do not have a keyboard setter.

## Adjust a scrollbar with assistive technology

An enabled scrollbar using the shared Base reducer accepts typed position
requests for its own axis in logical pixels. Its range is zero to the current
content extent minus the viewport extent. Increment and decrement use
`wheel_step`, which defaults to 48 logical pixels. CUI clamps a requested
position and leaves focus, pointer capture and activation unchanged. A hidden,
disabled or non-overflowing bar cannot be adjusted this way.

Linux AT-SPI can read the range and set the position through the optional SDL
accessibility adapter. Retained Scrollable reports a vertical move through its
existing offset and Change event. Use `cui_bridge_set_disabled` on the viewport
to suspend scrolling while keeping its offset. In the WASM gallery, the
accessible scrollbar supports keyboard movement and reports the position.
For custom hosts, see [the C numeric input contract](CORE_NUMERIC_ACCESSIBILITY.md).

Scrollbars expose their controlled value, range, orientation and related content. Arrow keys step, PageUp/PageDown move one viewport, and Home/End select an endpoint. Clicking a track pages toward the click; captured thumb dragging preserves the initial grab offset across frames. Secondary-button events do not change primary dragging. Disabled scrolling preserves the caller's current offsets after clamping; callers independently control the disabled state of their children.

`tests/unit/test_scroll.c` exercises both axes, wheel routing, translated row geometry and clipped hits, scrollbar keyboard and captured dragging, semantics, all four themes, invalid offsets and small content. A separate base-only executable links only core and the scroll reducer. Bare layout fixtures emit their own clip commands; a behavior-only frame proves the reducer paints nothing. Core tests independently cover nested boundary routing and higher-portal blocking.

Inertial scrolling, physical touch and accessibility acceptance, fractional DPI
pixel snapping and exhaustive upstream integration remain open. Existing virtual
tree and table models can supply content dimensions and visible ranges.

The browser gallery forwards pixel wheel deltas as precise CUI scroll events for Scrollable, Sidebar and VirtualList. Fractional deltas retain their distance rather than being multiplied by the widget's discrete wheel step. Native hosts can opt into the same contract with `cui_event.scroll_precise = true`; discrete wheel events continue to use the configured step. Sidebar's absolute content position follows its scroll model, while the scrollbar stays anchored in the viewport.

Set `auto_measure_content` to measure ordinary laid-out children on enabled axes
whose `content_width`/`content_height` is omitted (nonpositive or nonfinite).
Explicit positive finite dimensions take precedence, including virtual content.
The container retains the FIT content box extent through its stable owner ID and
uses the preceding frame's layout for ranges, clamping, and scrollbar geometry.
The first frame has zero range; additions, removals, and wrapped text changes
update the range on the following frame. Width stays constrained to the viewport
when only vertical measurement is enabled, so wrapped text contributes its laid-out
height. Enable horizontal measurement for content that should fit its natural
width. Out-of-flow absolute boxes and portals do not enlarge the FIT extent.
The drawing-free base API continues to require explicit content dimensions.

For low-level C compositions that need intrinsic first-frame sizing and current
clamping, see [Core scroll-layout constraints](SCROLL_LAYOUT.md).

## Keep a control visible during reflow

In immediate C, pair `cui_scrollable_begin` with
`cui_scrollable_end_reveal_y` in a vertical-only, auto-measured Scrollable
with no explicit content height. Pass the ID of a mounted child you want to
reveal. This uses its current position and height, and keeps the smallest
vertical offset that shows it. An oversized target aligns at the top.
In a nested clip, the outer pane reveals the child's visible portion or its
inner viewport. It leaves the nested offset to that pane.

```c
if (cui_scrollable_begin(ui, pane_id, theme, &app->scroll, scroll_options)) {
    render_page(ui, app);
    cui_id target = focus_changed || layout_changed ? focused_control : 0;
    cui_scrollable_end_reveal_y(ui, pane_id, theme, &app->scroll, scroll_options, target);
}
```

Pass zero when the app has no reveal request, so manual scrolling persists.
A nonzero request for an omitted child clamps the offset to the current
content range. Current-frame reveals require a fixed-height viewport and a
content tree that meets the [standalone clamp rules](SCROLL_LAYOUT.md).
Keep the scroll state writable through `cui_end_frame`. The completed pane
geometry and its scroll semantics reflect the new offset. Scroll inputs,
scrollbar paint and thumb geometry still use the preceding content extent.
The host should honor redraw requests so the bar catches up. This C request
has no callback or retained-builder equivalent.

## Reveal a child with assistive technology

Linux SDL apps using the optional AccessKit provider accept AT-SPI Component
ScrollTo on a mounted child of a styled Scrollable. This includes retained C
and works with hidden scrollbars. ScrollTo can choose the nearest position,
an edge or a corner. Scrollable adjusts its enabled axes, including enclosing
styled panes when the child is nested. Focus and activation are independent.

An immediate C host can request the same action between frames, using the
child's ID from the last completed semantic tree.

```c
bool reveal_scrollable_child(cui_context *ui, cui_id child) {
    return cui_accessibility_action_supported(ui, child, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW) &&
           cui_queue_accessibility_scroll_into_view_v1(ui, child, CUI_ACCESSIBILITY_SCROLL_NEAREST);
}
```

Core revalidates the child, modal scope and clipping against the completed
action frame before scheduling a move. The next frame applies the move before
the pane renders. A custom host that sleeps when idle must honor
the immediate flag from `cui_get_redraw_schedule`. The existing scroll Change result and retained Change
notification report the applied offset. See the
[Core action contract](ACCESSIBILITY_ACTIONS.md#scroll-into-view).

## Fit an immediate C viewport to its column

Call `cui_scrollable_fit_width` inside a definite unclipped Column before starting the
viewport. The helper uses the current inner width after the column's padding.
Prepare a fresh options value each frame and pass the resolved options to both
the begin and end calls.

```c
#include "cui/cui_components.h"
#include "cui/cui_scroll.h"

void activity_panel(cui_context *ui, cui_id pane, cui_id viewport,
                    const cui_theme *theme, cui_scroll_state *scroll, float width) {
    cui_begin_box(ui, pane, (cui_box){.width = width, .fixed_width = true, .padding = 12});
    cui_scroll_options options = {
        .width = 200, .height = 112, .content_height = 360, .vertical = true,
    };
    if (cui_scrollable_fit_width(ui, scroll, &options) &&
        cui_scrollable_begin(ui, viewport, theme, scroll, options)) {
        for (unsigned i = 0; i < 12; ++i)
            cui_label(ui, theme, cui_string("Workspace activity"));
        cui_scrollable_end_ex(ui, viewport, theme, scroll, options);
    }
    cui_end_box(ui);
}
```

If the Row or Column allocation is unresolved, `options.width` supplies the
fallback. At a definite zero inner width the helper returns `false` and ends
scrollbar drags. Scroll offsets stay available for the next visible frame.
The helper also works before `cui_scrollable_begin_events`. Pair that call
with `cui_scrollable_end_events` and the same resolved options. Content sizes
keep the explicit or preceding-frame rules described above. Use the existing
fixed-width entry point directly when the viewport should have an authored width.

## Choose scroll axes in retained C

A retained `CUI_BRIDGE_SCROLLABLE` defaults to vertical scrolling. Use the
axis flags to scroll horizontally or on both axes. For a Table with a
240-logical-pixel minimum grid, set a narrower viewport and provide the full
content extent.

```c
require(cui_bridge_set_visual_size(app, viewport, 180, 110));
require(cui_bridge_scrollable_set_axes_v1(app, viewport,
    CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1));
require(cui_bridge_set_scroll_extent(app, viewport, 240, 100));
```

Mount the [minimum-preserving Table](TABLE.md#resolve-a-shared-column-grid)
under the viewport. Update the content extent when the layout changes.
Combine the horizontal and vertical flags to enable both axes. Pass zero to
restore the vertical default. Disabling an axis resets its offset. The
existing retained Change record and numeric value continue to report
vertical movement. When horizontal scrolling is enabled, the authored
content width can be up to 65,536 logical pixels. The height limit is 32,768.

## Fit a retained viewport to the current width

Pass width `-1` to fill a definite Column or share a definite Row. For
example, put a reading pane and an activity viewport in the same Row.

```c
require(cui_bridge_set_gap(app, row, 12));
require(cui_bridge_set_visual_size(app, document, -1, 128));
require(cui_bridge_set_visual_size(app, activity, -1, 112));
require(cui_bridge_set_scroll_extent(app, activity, 0, 480));
```

Here `document` is a TextView and `activity` is a Scrollable. Give the Row a
definite width, such as the window width or a width allocated by a responsive
pane. Mount the activity content under its Scrollable. In fill mode, a zero
content width tracks the visible interior after scrollbar gutters, so children
can wrap to it as the window resizes. A positive content width stays explicit
and can scroll on the horizontal axis. Zero content height also uses the
visible interior. Set a positive content height to make taller content scroll.

Fixed-width Scrollables reserve their authored widths before growing siblings
wrap. Width zero restores the default 200 logical pixels, which is also used
when the fill width is unresolved. Height zero uses 100. When a resolved
width reaches zero, the viewport is omitted and active scrollbar drags end.
Scroll offsets are kept and clamped to the visible range when it returns.

## Fill the height of a retained workspace

In a native window with a fixed toolbar and status bar, use a growing Row
between them. Put a Scrollable and a VirtualList in that Row. Both can
fill its current height and share its width.

```c
/* Direct root Column children: toolbar, workspace (Row), status_bar. */
require(cui_bridge_set_gap(app, root, 8));
require(cui_bridge_set_visual_size(app, toolbar, -1, 44));
require(cui_bridge_set_visual_size(app, workspace, -1, -1));
require(cui_bridge_set_visual_size(app, status_bar, -1, 32));
require(cui_bridge_set_gap(app, workspace, 12));
require(cui_bridge_set_visual_size(app, activity, -1, -1)); /* Scrollable */
require(cui_bridge_set_visual_size(app, inbox, -1, -1));    /* VirtualList */
require(cui_bridge_set_scroll_extent(app, activity, 0, 640));
```

A definite workspace Column divides the remaining height among its growing
children after gaps and fixed heights. The viewport, clipping, scrollbar
range and virtual rows use the current allocation on the resize step. The
height limit is the allocated space. A positive authored content height
gives Scrollable a scroll range when it exceeds the inner viewport. With
height fill and a zero content height, the content extent follows the visible
interior. VirtualList calculates its range from its item extents.

At zero allocated height, the viewport and its scrollbars leave the frame.
Their offsets are kept and clamped when space returns. When height is
unresolved, Scrollable uses 100 logical pixels and VirtualList uses 160.
Use a definite parent and fixed-height siblings to make the fill allocation
available on the resize step.

### Resize a reading pane when an editor grows

Place a single Scrollable with height `-1` in a definite retained
Column. It can fill the width with `-1`, use the default width with `0`, or
take a positive width. Put a content-sized Textarea below it. The editor
can sit in an ordinary nested Row or Column of definite width.

```c
/* workspace is a definite Column with children reading, reply and footer. */
require(cui_bridge_set_gap(app, workspace, 8));
require(cui_bridge_set_visual_size(app, reading, -1, -1)); /* Scrollable */
require(cui_bridge_set_scroll_extent(app, reading, 0, 900));
require(cui_bridge_textarea_configure_layout_v1(app, reply,
    &(cui_bridge_textarea_layout_v1){
        .struct_size = sizeof(cui_bridge_textarea_layout_v1),
        .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
        .width = -1,
        .min_rows = 1,
        .max_rows = 6,
        .flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1,
    }));
require(cui_bridge_set_visual_size(app, footer, -1, 32));
```

Added or removed editor rows recalculate the clip, scrollbar and scroll
range on the edit frame. The same sizing works with
[horizontal or two-axis scrolling](#choose-scroll-axes-in-retained-c)
when you supply the corresponding content extents. The bottom scrollbar moves
with the viewport. A visible side scrollbar reserves a lane based on the pane's
width. Changing the pane's height keeps the same wrapping width. The two
lanes meet at an empty corner. A hidden scrollbar reserves no space.

Scroll input uses the submitted estimate and the last presented targets. The
bridge preserves event order and publishes the final clamped vertical offset
on the pane's Change. A vertical offset changed by layout alone also queues
one Change.
A pane that collapses during layout withdraws its scrollbar and in-flow
controls from the interaction tree and preserves its stored offset for restore.
If the pane was already collapsed, it can reopen on the same frame that
deleting editor rows frees space. You can also use a single filling
TextView for the reading pane. [TextView reply composer](TEXT_VIEW.md#keep-a-document-aligned-with-a-growing-reply)

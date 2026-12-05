# VirtualList model and styled adapter

`cui_virtual.h` remains a standalone C11 variable-height model: compile
`src/base/cui_virtual.c` with the C runtime and math library, without Core, Scroll,
Theme, or a renderer. It stores stable keys and heights, supports keyed rebuilds,
retains measurements by key, and uses prefix sums for offsets, visible ranges,
height updates, and anchor capture/restore. Duplicate keys and invalid heights
reject atomic rebuilds. Memory is proportional to the configured model capacity;
virtualization bounds rendered rows, not model memory.

`cui_virtual_scroll_to` calculates Top, Center, Bottom, or Nearest placement for
an item and clamps to the content bounds. Invalid arguments preserve the output.
For a horizontal widget, Top/Bottom mean left/right. An oversized item uses its
start edge for Nearest. Apply the returned value to the widget's main scroll
coordinate. The model uses double precision; the existing UI scroll state uses
float coordinates, so very large scroll offsets lose subpixel resolution.

Include `cui_virtual_scroll.h` for the optional interaction and styled adapter.
Compile `src/base/cui_virtual_scroll.c` with Core, the virtual model, and base
Scroll. It resolves the model's main content extent, delegates wheel gestures
and scrollbar behavior to existing scroll infrastructure, and adds keyboard
scrolling for the focusable owner: Home/End, PageUp/PageDown, and main-axis arrows.
Compile `src/components/cui_virtual.c` with the styled Scroll component for
`cui_virtual_list_draw`. These dependencies are explicit; the model-only source
retains its previous independent linkage.

```c
cui_virtual_widget_state state = {0}; /* Persistent, caller-owned. */
cui_virtual_widget_options options = {
    .scroll = {.width = 320, .height = 240, .wheel_step = 48},
    .overscan = 2,
};
/* Inside a frame; model and theme are borrowed. */
cui_virtual_widget_result result = cui_virtual_list_draw(
    ui, list_id, theme, model, &state, options, render_item, user);
```

The item callback receives its index, stable key, wrapper ID, and exact logical
size. It runs only for the model window, including explicit overscan. Content is
placed inside a fixed-size clipped wrapper; callback content does not change the
model height. Include desired inter-row spacing in the model extents, since the
scroll option's gap must be zero. Keep keys and heights unchanged during a draw;
measure or update them before the next frame. No per-frame allocation occurs in
the adapter. Model storage and host row resources remain caller-controlled.

By default the adapter is vertical. Set `options.horizontal = true` to interpret
model heights as horizontal item widths. Vertical lists can enable cross-axis
horizontal scrolling through `scroll.horizontal` and `scroll.content_width`;
horizontal lists can enable vertical scrolling through `scroll.vertical` and
`scroll.content_height`. The main extent always comes from the model. Scrollbar
visibility, wheel step, axis locking, and precise gesture locking use the existing
Scroll options. Zero dimensions retain Scroll's 320 by 240 defaults. Invalid
options, a nonzero gap, or main totals beyond one quarter of the float range
reject before callbacks and scroll-state mutation.

Rows use IDs derived from the list root and the stable key, so reordering does
not change their identities. Use distinct child IDs inside callbacks; do not
submit another painted wrapper with the supplied row ID. The scroll owner has
focusable group semantics, and rows have passive list-item semantics with parent,
position, and total count. Overscan rows are also represented. These are partial
virtual children, not a fully materialized accessibility tree. Set
`no_item_semantics` when the host supplies its own row semantics. Selection,
row activation, focus retention for offscreen controls, and domain labels belong
to the host. Keyboard scrolling does not intercept keys targeted at row controls.

Rows are positioned using model offset minus scroll in double precision before
converting to local float coordinates. This avoids large spacer elements and
cancellation of small row differences at large global offsets. Precise wheel
input retains fractional scroll amounts within the float state's resolution.
When a nested child defers a wheel event after row callbacks ran, the adapter
updates this frame's translation, sets `window_pending`, and invalidates the UI.
The next frame renders the new window. `result.view` describes the callbacks that
ran, including overscan; `state.scroll` holds the final scroll position.

## Reveal a mounted row with assistive technology

With the optional Linux accessibility provider, AT-SPI Component ScrollTo can
reveal a mounted row or control inside it, including a row mounted for overscan
and lists with hidden scrollbars. In the retained bridge, a row's text supplies
its accessible name. The action supports both orientations and leaves focus
and selection alone. It reports movement through the usual scroll result or
retained Change notification.

An immediate C host can use a stable row key between frames.

```c
bool reveal_mounted_row(cui_context *ui, cui_id list, uint64_t key) {
    cui_id row = cui_virtual_item_id(list, key);
    return cui_accessibility_action_supported(ui, row, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW) &&
           cui_queue_accessibility_scroll_into_view_v1(ui, row, CUI_ACCESSIBILITY_SCROLL_NEAREST);
}
```

Core checks that the row still participates in the action frame and schedules
the scroll for the next render. Honor the immediate redraw request from
`cui_get_redraw_schedule` in a custom event loop. The next render calculates
its row window from the updated offset. Rows outside the mounted window still
need a model-based seek from the application. See the
[Core action contract](ACCESSIBILITY_ACTIONS.md#scroll-into-view).

## Preserve position during live updates

For a vertical list, capture the first visible item before changing the model,
then restore its position before drawing the next frame. This example assumes
the list has completed a frame and keeps the same viewport height.

```c
cui_virtual_anchor anchor = cui_virtual_capture_anchor(list, state.scroll.y);
if (cui_virtual_rebuild(list, next_keys, NULL, next_count) == CUI_VIRTUAL_OK) {
    size_t index;
    if (anchor.valid && !cui_virtual_index(list, anchor.key, &index))
        anchor.within = 0;
    state.scroll.y = (float)cui_virtual_restore_anchor(list, anchor,
                                                       state.last_viewport.height);
}
```

Use the same capture and restore around `cui_virtual_set_height` when updating
row measurements. For horizontal lists use `state.scroll.x` and the viewport
width. A failed update leaves the model and scroll position intact. When the
viewport size changes, supply the new extent along the scroll axis.

The **Live inbox** gallery example uses variable heights and retains the visible
item and its partial-row offset when you prepend a message or resize the row
above it. Removing the first visible item clears its saved offset so its
successor starts at the top, subject to end-of-list clamping. This C workflow
uses the existing model helpers.

### Live updates in the retained C bridge

Create a `CUI_BRIDGE_VIRTUAL_LIST` with direct `CUI_BRIDGE_ITEM` children.
`cui_bridge_virtual_list_set_rows_v1` atomically replaces their order and
main-axis extents. Pass each current child once in display order. An extent of
zero uses 32 logical pixels. The bridge copies the array. A malformed or stale
handle, duplicate item, invalid extent or mismatched count leaves the previous
order and extents intact. Use the existing node APIs to change membership
between steps. The projection covers up to 64 retained items.

Lists start vertical. Call
`cui_bridge_virtual_list_set_axis_v1(app, list, CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL)`
to make each extent a width. Change back with
`CUI_BRIDGE_VIRTUAL_LIST_VERTICAL`. An axis switch keeps the same numeric
scroll offset, subject to clamping against the new viewport. Scroll values,
change events and item handles keep their existing forms. Use the immediate C
model for larger lists, cross-axis scrolling or a host measurement callback.

#### Fit the viewport to a retained pane

Call `cui_bridge_set_visual_size(app, inbox, -1, 160)` to fit the list to a
definite Column or to its share of a definite Row. For example, give a
VirtualList and a neighboring TextView width `-1` and set a gap on their Row.
Both panes receive their current width in the same step as a window resize.
The list's main axis still controls whether its item extents are heights or
widths. Set height `-1` as well to fill a definite Row or share
the remaining height of a definite Column. The list calculates the visible
items and scrollbar on the resize step.
[Fit a scrolling workspace](SCROLL.md#fill-the-height-of-a-retained-workspace)

The built-in Item caption inherits the surrounding Row or Column's
[text defaults](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c).
For example, mount an inbox in its own Column and apply this scope.

```c
const cui_bridge_text_defaults_v2 inbox_type = {
    .struct_size = sizeof inbox_type,
    .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
    .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 16,
    .line_height = 22,
};
cui_bridge_set_text_defaults_v2(app, inbox_column, &inbox_type);
```

The Item extent still comes from the row model. Allocate enough height for
wrapped captions in a vertical list. In a horizontal list the extent remains
the Item's width. Changing the text defaults alone keeps the model and scroll
anchor in place.

For an inbox with a reply composer below it, make the vertical VirtualList
the only height-filling child of an ordinary Column with a definite height.
Set the list to `-1, -1` and put an auto-growing Textarea after it. The
list reallocates its viewport, rows and scrollbar in the same frame as a
reply edit. If the new space clamps the scroll offset, read the resolved
value from the regular retained Change event or `cui_bridge_get_value`.
The mounted row window keeps its usual one-item overscan and supports
accessibility reveal there. A list that was already collapsed can reopen
on the edit frame when deleting rows frees space.
[Set up the composer](TEXTAREA.md#reflow-a-retained-textarea)

For a clip timeline, give the same layout a horizontal VirtualList.

```c
cui_bridge_set_visual_size(app, timeline, -1, -1);
cui_bridge_virtual_list_set_axis_v1(app, timeline, CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL);
```

The current width selects the mounted Items. Their heights and the bottom
scrollbar follow the final height on the edit frame. Item extents remain
widths. A hidden scrollbar returns its lane to the cards. The list can
share its height with a TextView in a [stacked workspace](RESPONSIVE_LAYOUT.md#fit-stacked-panes-above-a-growing-editor).
In a clipped enclosing pane, assistive technology can reveal mounted Items
that are still at least partially visible.

A positive width fixes the list's width. Width zero or unresolved fill uses
300 logical pixels. Height zero or unresolved fill uses 160. At a definite
zero allocation on either axis, the list omits its viewport and ends any
scrollbar drag. The previous scroll offset and anchor remain available when
the list returns, subject to the new scroll range.

#### Update rows and keep the anchor

```c
#include <cui/cui_bridge.h>

/* The existing list contains exactly these three children. The newly created
 * Item is placed before the two previous ones, with its own extent. */
cui_bridge_status update_inbox(cui_bridge_app *app, cui_bridge_node inbox,
                               cui_bridge_node new_message, cui_bridge_node first,
                               cui_bridge_node second) {
    const cui_bridge_virtual_list_row_v1 rows[] = {
        {new_message, 48}, {first, 56}, {second, 32}
    };
    return cui_bridge_virtual_list_set_rows_v1(app, inbox, sizeof rows[0], rows, 3);
}
```

Call `cui_bridge_virtual_list_preserve_anchor_v1(app, inbox, 1)` when creating
the list. After its first layout, subsequent row edits retain the first visible
Item and the number of pixels scrolled inside it, clamped to the item and new
viewport. If that Item is removed, the next surviving Item in the previous
order starts at the leading edge. If none follows, the nearest previous
survivor is used. When every previous Item has gone, the list starts at its
beginning.
An explicit `cui_bridge_set_value` before the next step takes precedence.
Query `cui_bridge_get_value` for the resolved offset after the step.
Restoration itself is silent. Wheel and keyboard scrolling keep their queued
change behavior, including when they occur in the same step as an edit.
Turning preservation off keeps the numeric scroll offset, subject to clamping.

The runnable C example offers a vertical inbox and a horizontal clip
timeline. Each wires buttons to prepend and resize items. With a portable
bridge build, the example drives those buttons headlessly and checks that
the same item stays visible at the same offset.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON -DCUI_BUILD_NATIVE=OFF
cmake --build build --target bridge_virtual_inbox_example
./build/bridge_virtual_inbox_example
./build/bridge_virtual_inbox_example --horizontal
```

To open an actual window, build with an SDL-enabled C bridge and pass the path
to a TrueType font after any `--horizontal` flag. [C example](../bindings/bridge/examples/virtual_inbox.c) ·
[Native bridge prerequisites](BINDING_BUILDERS.md)

### Live updates from the language builders

Run the projection between frames, including from an ordinary queued Button
callback. Check the provider before enabling edit controls or offering a
horizontal layout. The axis and live-row APIs have separate capability probes.
Alpha.14 supports live rows in the vertical layout. Keep the default axis on
providers that lack the axis setter. Providers without the live-row API use
the default 32-pixel extent.

| Language | Probe | Set anchoring and order | Change membership after mount |
| --- | --- | --- | --- |
| Python | `app.supports_virtual_list_rows()` | `inbox.preserve_virtual_list_anchor()`, `inbox.set_virtual_list_rows([(item, extent), ...])` | `inbox.append_virtual_list_item(item)`, `inbox.remove_virtual_list_item(item)` |
| JavaScript / TypeScript | `app.supportsVirtualListRows()` | `inbox.preserveVirtualListAnchor()`, `inbox.setVirtualListRows([{item, extent}, ...])` | `inbox.appendVirtualListItem(item)`, `inbox.removeVirtualListItem(item)` |
| Go | `app.SupportsVirtualListRows()` | `inbox.PreserveVirtualListAnchor(true)`, `inbox.SetVirtualListRows(rows)` with `[]cui.VirtualListRow` | `inbox.AppendVirtualListItem(key, label)`, `item.Remove()` |
| Rust | `app.supports_virtual_list_rows()` | `app.preserve_virtual_list_anchor(inbox, true)`, `app.set_virtual_list_rows(inbox, &rows)` with `VirtualListRow` values | `app.child(inbox, Kind::Item, key)`, `app.remove(item)` |

| Language | Probe axis support | Select horizontal layout |
| --- | --- | --- |
| Python | `app.supports_virtual_list_axis()` | `timeline.virtual_list_axis("horizontal")` |
| JavaScript / TypeScript | `app.supportsVirtualListAxis()` | `timeline.setVirtualListAxis("horizontal")` |
| Go | `app.SupportsVirtualListAxis()` | `timeline.VirtualListAxis(cui.VirtualListHorizontal)` |
| Rust | `app.supports_virtual_list_axis()` | `app.virtual_list_axis(timeline, VirtualListAxis::Horizontal)?` |

Keep a row array in the application. To prepend, create an Item with a unique
key, add that Item at index zero in your array and submit the full projection.
Paths for app-owned Items with child controls still use the host's original
tree construction. Live Python and JavaScript/TypeScript append helpers and
Go's text helper append a leaf Item. An invalid projection leaves the last
admitted order and extents intact. Membership edits are separate operations.
After the next layout, query the current offset or row bounds using the same
handles.

These examples open the same kind of inbox and exercise prepend and resize
through actual button callbacks. With no font they run a headless check. First
build the [Python bridge and Node addon](BINDING_BUILDERS.md). For Go and Rust
the commands use the bundled portable bridge. The TypeScript command requires
Node with built-in type stripping. Paths below start at the checkout root.

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/virtual_list_inbox.py
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/node/examples/virtual-list-inbox.cjs
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/typescript/examples/virtual_list_inbox.ts
(cd bindings/go && go run ./examples/virtual_list_inbox)
cargo run --offline --locked --manifest-path bindings/rust/Cargo.toml --example virtual_list_inbox
```

For a native window, use an SDL-enabled provider and supply a TrueType font.
Pass `--font /absolute/path/to/font.ttf` in Python. JavaScript and TypeScript
accept the path as their first argument. In Go, add `--font /absolute/path/to/font.ttf` and use
`go run -tags cui_native` with [the native SDK prerequisites](GO_BUILDERS.md).
In Rust, add `--features native` before `-- /absolute/path/to/font.ttf` with
[the native SDK prerequisites](RUST_BUILDERS.md). An SDL-enabled shared bridge
also works with either compiled binding. See the runnable examples for loop
and callback ownership. [Python](../bindings/python/examples/virtual_list_inbox.py) ·
[JavaScript](../bindings/node/examples/virtual-list-inbox.cjs) ·
[TypeScript](../bindings/typescript/examples/virtual_list_inbox.ts) ·
[Go](../bindings/go/examples/virtual_list_inbox/main.go) ·
[Rust](../bindings/rust/examples/virtual_list_inbox.rs)

Verified scope: both orientations, variable extents, keyed reorder identity,
visible-window callback bounds, overscan, cross-axis scroll, precise wheel motion,
owner and scrollbar keyboard scrolling, disabled behavior, invalid-input state
preservation, empty models, nested deferred scroll translation, large local row
positions, and software clipping. The frozen GPUI Kit reference also supports
intrinsic cross-axis measurement, sizing behaviors, deferred scroll strategies,
and richer scroll-handle integration. CUI requires precomputed main extents;
selected-row intrinsic measurement and Auto/Infer sizing are described below.
It does not automatically measure render callbacks or guarantee focus restoration
for virtualized children.
This adapter is a tested vertical slice, not a claim of full VirtualList parity.

Intrinsic cross sizing and Infer sizing
-------------------------------------

The frozen GPUI implementation measures one selected row, rather than every
row, to obtain the cross extent. The styled CUI adapter now supports this via
`options.measure`: a host callback receives the clamped `measure_index`, stable
key, and previous vertical viewport width (zero means unconstrained). Horizontal
measurement is unconstrained. It returns an intrinsic `cui_size`; the model
continues to own every main-axis item extent. Empty lists skip measurement.
Explicit content cross dimensions override the measured cross dimension.
Measurement runs once each styled draw, before any scroll state mutation.
Failure or nonfinite/negative measured dimensions rejects that draw. Hosts must
keep model keys/heights unchanged during measurement as during rendering.

`CUI_VIRTUAL_SIZE_INFER` resolves each viewport dimension from explicit scroll
width/height, then `available`, then intrinsic content extent. An otherwise empty
axis uses a one-pixel minimum because the scroll API reserves zero for its
legacy default. `CUI_VIRTUAL_SIZE_AUTO` remains the zero/default behavior with
320 by 240 fallback dimensions. The drawing-free reducer can use Infer with
explicit content cross dimensions; it does not invoke host measurement. This is
explicit host measurement, not automatic offscreen measurement of render rows.
The adapter does not reproduce the upstream horizontal Infer implementation's
use of known width when resolving height: explicit width and height remain
independent.

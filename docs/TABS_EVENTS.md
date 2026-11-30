# Tabs aggregate selection observers

Include `cui/cui_tabs_events.h` for `cui_base_tabs_events` and `cui_tabs_events`.
They add an optional applied selection CHANGE observer to existing Base/Styled
Tabs, preserving the old APIs, options, bool results, input handling and painting.

```c
static void tab_changed(void *user, const cui_tabs_selection_change *event) {
    app_state *app = user;
    app->last_tab = event->value; /* unrelated application state */
}
cui_tabs_event_result result = cui_tabs_events(
    ui, container_id, &theme, items, count, &selected, options,
    render_panel, panel_user, (cui_tabs_handler){tab_changed, app});
```

The Base variant draws nothing and takes an explicit nonzero compound `target`
before the item array; Styled uses its nonzero container ID. These IDs identify
the aggregate event, not an invented activating tab. Null context, zero target or
null selected storage reject before calling the legacy reducer. Other legacy
validation and maintenance remain unchanged. `result.changed` is the exact old
bool, which is not a successful-admission/submission signal.

At most one callback runs after Base finishes its selection and semantic/roving
focus finalization, before Styled reveal/animation updates, paint, render slots
and panel callback. The selected pointer has already been written. A missing
observer still permits legacy writes and has zero callback count; its unused user
pointer is ignored. Reading either result field does not dispatch again.

Payload `previous` and `value` are stable selected IDs. All payload fields are
pointer-free and may be copied. Metadata has CHANGE, the compound target, UNKNOWN
source and HAS_FRAME with the actual active frame sequence. There is no event
index, activation or reason: overflow MenuTree reduction and direct tab navigation
are separate passes, so a final selection cannot honestly identify one input.

This is an explicit aggregation exception. Multiple transitions coalesce; if the
final ID equals the initial ID, there is no callback. Selecting the same tab,
manual focus-only navigation, opening/closing overflow, scrolling and reorder
requests do not by themselves report selection CHANGE. Existing drag request
fields remain separate and the caller still applies reordering after the frame.
The observer cannot reject selection that has already been applied.

An accessibility Activate action selects the exact enabled tab ID in either
activation mode. It leaves the keyboard focus where it is. Accessibility Focus
moves the roving cursor without changing the selected panel. The active modal
scope and item availability still apply. With `reveal_selected` enabled,
Styled Tabs scrolls a newly selected tab into view even when it was outside
the visible strip. The aggregate observer keeps its existing frame-only
metadata.

No callbacks are delivered outside an active painted submission, from layout-only
work or when globally disabled. The wrapper still calls the legacy Base reducer
for its normal maintenance, including disabled drag cleanup and empty overflow
cleanup. Inert/modal/consumed-input behavior remains Core's routing behavior;
there is no new readonly/inert policy and no synthesized input for maintenance.
Invalid or disabled selected IDs remain caller-owned as before; no repaired value
or synthetic change is introduced.

Observer/user are borrowed during submission. Keep selection, item arrays, labels,
state, theme, render/panel users and overflow scratch alive and unchanged. Do not
mutate/free active resources, destroy the context or recursively submit UI from the
observer. Set unrelated flags to request omission/removal after the outer call;
wait through frame/render consumption before teardown. The indicator's measured
bounds and other retained state keep their existing longer lifetimes. Omission
does not dispatch cancellation of retained work. Render/panel callbacks retain
legacy order; their own arbitrary model mutations are not Tabs reducer events.

`tests/unit/test_tabs_events.c` compares old/new selection, focus, panel choice,
semantics and draw commands. It covers queued pointer/key selection, same-tab
silence, multiple/net-zero transitions, manual navigation, absent observer,
callback-before-panel order, consumed input, disabled/inert/layout-only work,
invalid selected IDs, copied payload lifetime, deferred omission, overflow
selection, real reorder-request silence, and disabled/empty Base maintenance.
## Keyboard and pointer reorder requests

Use `cui_base_tabs_reorder_events_v1` or `cui_tabs_reorder_events_v1` in
immediate C. Each returns the ordinary aggregate selection result and a
copied optional move. Supply `options.drag` for pointer capture as well.

```c
cui_tabs_reorder_result_v1 result = cui_tabs_reorder_events_v1(
    ui, container_id, &theme, items, count, &selected, options,
    render_panel, panel_user, (cui_tabs_handler){tab_changed, app});
if (result.reorder.moved)
    app->pending_tab_move = result.reorder;
```

Alt+Shift+Left or Right requests a one-slot move of the focused tab. Use
Up or Down for a vertical strip. A fresh eligible chord is consumed even at
an endpoint, where no move exists. Repeats, IME and preferred character-input
events remain available to the input path and leave the strip's state alone.
The host decides how to handle platform defaults. Disabled tabs occupy slots
in the order. The move and its acceptance leave the selected ID and focus
attached to their original tabs.

At most one move is returned. The last eligible keydown or pointer drop
wins in input order. Each request carries its actual source and frame index
without an activation snapshot. Apply the stable ID move after rendering or
discard it to reject. Zero `before` appends. Read the combined result once
even when pointer drag state is supplied. Legacy entry points still report
pointer requests in their drag state. Retained C enables keyboard and drag
independently and copies requests into the existing FIFO after any selection.
A bounded Styled or retained strip updates its offset and insertion preview
while an active pointer drag rests near an edge. Only the observed pointer
release can propose a move. [Set up a bounded drag](CHOICE.md#tab-drag-reorder-requests)
[Retained and gallery examples](CHOICE.md#reorder-retained-tabs-from-a-workspace)

Legacy `test_choice.c` remains required. Native tests run through the private
display wrapper. Headless Chromium verifies the gallery's semantic actions
and offscreen-tab reveal. A private Linux AT-SPI session verifies manual focus
and activation. Retained builders share the renderer and selection queue.
Integration of the native adapter into retained apps and physical screen-reader
checks remain open.

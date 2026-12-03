# Tree applied selection events

Include `cui/cui_tree_events.h`. `cui_tree_reduce_events`, `cui_base_tree_events`
and `cui_tree_events` add synchronous selection observers to the corresponding
legacy calls. They edit the same caller-owned selected key. A missing observer
still permits editing; its user pointer is ignored. No request/rejection API is
implied. Required pointers and nonzero compound ID are checked before admission;
invalid arguments return `result.error = CUI_TREE_INVALID` without legacy work.
`cui_tree_present_events` uses the same observer timing and then runs the
[passive row composition](TREE.md#compose-a-file-tree-row) with the final state.

```c
static void selection_changed(void *user, const cui_tree_selection_change *change) {
    bool *needs_save = user; /* unrelated application state */
    *needs_save = true;
    /* Copy *change here to retain it after this callback. */
}
/* During UI submission, with existing caller-owned model/state/selected: */
/* cui_tree_events(ui, id, theme, model, &state, &selected, options,
       (cui_tree_handler){.on_selection_change = selection_changed, .user = &needs_save}); */
```

Each different selected-key write emits one CHANGE immediately after the write.
A→B→A emits two callbacks even when legacy `result.selection_changed` is false.
`selection_count` counts actual observer calls, saturating at SIZE_MAX with
`count_overflow`; `result` preserves every legacy aggregate field. Already-selected
row invocation emits no selection CHANGE. Manual selection suppresses navigation
writes but retains existing row-invocation selection. Cursor repair, scrolling,
search timeout and programmatic model edits do not emit selection events.

Payload `previous`/`value` are stable keys; `node_index` is the current affected
model slot, not stable across reorder and not an input index. `event.target` is the
compound ID. Genuine accepted activation snapshots are copied when available and
retain their original row/toggle `activation.target`. Normal Tree reduction runs
before current-frame semantic submission, so snapshots need not be available:
fallback carries only proven active frame, actual event index and known event-type
source. Typeahead TEXT has UNKNOWN source; no keyboard device is inferred. Presence
flags are authoritative. No observer runs for disabled/passive/layout-only work.

Notifications precede existing later cursor/focus/scroll/semantic/paint work:
row selection notifies before cursor assignment; navigation notifies after cursor
assignment but before focus. Do not assume operation-final state or semantics in
an observer. Reducers, consume order, visible-row layout and paint run once.

Callbacks, user and payload pointer are borrowed during the call. Payload values
are pointer-free and copyable. Never mutate/rebuild/free active model/nodes/labels,
expanded array, selected key, state, input or context, or recursively submit UI
from an observer. Unrelated app flags may change. Defer structural changes,
omission and teardown until outer return plus renderer consumption. Nodes/expanded
arrays remain borrowed until next successful model rebuild; model must be explicitly
destroyed. Omission does not reset it. The retained C and language binding
projection is documented
with the shared notification queue. [Retained Tree changes](BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion)

## Expansion

Set `handler.on_expansion_change` to receive `cui_tree_expansion_change` with key,
current model index and applied `previous`/`expanded` bools. `expansion_count` counts
actual calls. Repeated toggle or Left/Right input preserves each actual transition;
leaf/no-op requests are silent. Programmatic `cui_tree_set_expanded`, direct external
edits and rebuilds are outside these UI observers.

The callback follows the setter's rebuild attempt. On a valid unchanged borrowed
model, visible mappings already match the new bool; existing later cursor, focus,
consume and semantic submission have not moved. Capture key/index values rather
than pointers into the model's alternating mapping banks. The legacy setter writes
the bool before rebuilding and does not roll it back on rebuild failure: a real
bool difference is still notified while the old aggregate result remains unchanged.
Do not assume updated mappings on failure. Existing valid-data/lifetime preconditions
still apply; observer callbacks cannot edit the borrowed model or expanded array.
Toggle-origin activation evidence, when available, retains its toggle ID; Left/Right
navigation has actual keyboard/index evidence without manufactured activation.

## Request row context actions

Use `cui_tree_present_interactions` for a styled Tree or
`cui_tree_reduce_interactions` before custom layout and `cui_tree_submit`.
Both opt into row context requests and expose the existing observers through
`cui_tree_interaction_handler.events`.

Tree recognizes a secondary pointer press, the Menu key, and Shift+F10.
The pointer targets the routed row, including its branch control. The keyboard
targets the focused row and follows navigation earlier in the same frame. SDL3
and the WASM host translate both shortcuts. Repeat, IME composition and
preferred character input suppress the shortcuts. Disabled or inert rows,
clipped pointer targets and events already consumed elsewhere emit no request.

`on_context_request` runs synchronously at the corresponding input index. Its
pointer-free payload can be copied. `context_count` and `last_context` also work
without a callback. Metadata reports REQUEST and the source, frame and event
index. Pointer fields preserve the input sample, and keyboard fields preserve
the actual key and modifiers. The context request leaves selection, expansion,
focus and cursor alone. Tree consumes an admitted press whether the application
uses the request or ignores it. The host still owns system and browser menus.

Open a separate menu after Tree submission. Retain its `cui_menu_tree_state`
and the target node key. `anchor` is either a point at the press or a row
rectangle from the last completed layout. `has_anchor` can be false after
navigation exposes a previously unpainted row. An application can use the Tree
or its actions button as a fallback anchor.

```c
cui_tree_interaction_result result = cui_tree_present_interactions(
    ui, tree_id, theme, model, state, selected, options, presentation,
    (cui_tree_interaction_handler){0});
if (result.context_count) {
    menu_key = result.last_context.node_key;
    cui_rect anchor = result.last_context.has_anchor ? result.last_context.anchor
                                                     : cui_bounds(ui, tree_id);
    cui_context_menu_open(ui, &file_menu, cui_focused(ui), anchor);
}
```

Reduce and paint the open menu with `cui_base_menu_tree` and
`cui_menu_popup_paint`. Resolve the target by its stable key when executing an
action if the model can change while the menu is open. The Tree gallery's
copyable C example includes this menu composition. Its File actions button
opens the same commands for the selected entry via touch or assistive technology.
Retained C can opt into queued requests with the wide collection poll.
The language builders and long-press gestures remain open.
[Retained context requests](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-context-requests)

## Row activation

Set `handler.on_activate` for `cui_tree_activation`. Each existing row-invocation
branch emits ACTIVATE after selected/cursor/legacy `activated` are assigned,
including an already-selected row. Any selection CHANGE precedes it and shares the
same frozen originating evidence. `activation_count` records actual callback count;
legacy `result.activated` still retains only the last key. A toggle expands without
invoking the row; navigation, search, repair and scrolling do not invent invocation.
Missing activation observer preserves the old action/result. All counts independently
saturate at SIZE_MAX and share `count_overflow`.

### Targeted accessibility actions

Resolve a row with `cui_tree_row_id` or a branch's Expand/Collapse button with
`cui_tree_toggle_id`. Check `cui_accessibility_action_supported` against the
completed frame before queuing an action. Focus moves the Tree cursor and
reveals the focused row if it was published through overscan. It emits no
selection or invocation. Activation selects and invokes the requested row,
including in manual-selection mode. It preserves keyboard focus. The branch
button only changes expansion and transfers focus to its parent row. A row
hidden by a collapse earlier in the same frame no longer accepts activation.

Base and styled Tree retain reduce-before-submit timing. Their callbacks
provide accessibility source and frame/index evidence without manufacturing
an activation snapshot. Custom submit-before-reduce scenes can also read Core
accepted activation snapshots. Retained Tree exposes the same source through
its existing selection, expansion and opt-in activation payloads. Headless
Chromium exercises the gallery mirror, and the opt-in Linux SDL shared provider
has independent X11 AT-SPI coverage for retained row Click and both expansion
directions. Branch rows publish their final expansion state, including branches
opened by filtering. Leaves omit that state. [Native disclosure verification](NATIVE_ACCESSIBILITY.md#disclosure-controls)

Move, rename, context-menu, async-load and rejectable expansion are separate
owner operations. The retained C [subtree move](TREE.md#move-a-retained-c-subtree)
changes the hierarchy between steps with no interaction notification. The C
bridge and language builders report net selection and expansion changes.
Immediate C exposes per-transition callbacks. Retained C can opt into
queued row activation. [Retained activation](BRIDGE_VALUE_NOTIFICATIONS.md#tree-row-activation)

ScrollTo can reveal a mounted row or branch button without emitting these
Tree events. [Tree ScrollTo](TREE.md#reveal-a-mounted-item-with-assistive-technology)

## Observe selection membership

Pass `cui_tree_multi_handler.on_membership_change` to
`cui_tree_reduce_multi` or `cui_tree_present_multi`. The callback sees the
committed key, current source index, previous membership, new membership
and available input evidence. It runs after the set is updated and before
`on_activate` for the same row invocation. Copy the pointer-free record
during the callback if you need it later. Callbacks borrow userdata for
submission. Defer changes to the active model, selection or backing array
until after the outer call, and defer teardown until rendering is complete.

`membership_changes` counts applied transitions whether or not you use a
callback. Two invocations that restore the initial state count as two
transitions. The single-key selection fields under `interactions.events`
remain zero. When the bounded set is full, an insertion leaves the set
unchanged, reports `selection_capacity_reached` and still yields the row
invocation. Neither the return value nor a programmatic change replays a
callback. Choose one path for each application side effect.

Accessibility Focus moves focus. Activate on a published row toggles
membership. Branch activation and context requests keep their own events.
Set `skip_context_requests` on the handler if the owner handles context
input separately. The gallery exposes the multiselectable Tree and selected
row states.
[Set ownership and example](TREE.md#select-multiple-rows)
[Retained C records](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-membership-changes)

## Design checkpoint for pointer drop requests

| Path | State and current results | Dispatch and lifetime |
| --- | --- | --- |
| Immediate single selection | The application owns the model, expansion, selection and view state. Legacy results report net selection, applied expansion and last activation. The typed entry points add per-input observers and optionally summarize context requests. | Reduction processes input in order before publishing new row semantics. Borrowed callbacks see applied writes immediately and receive copyable records. Structure edits wait until submission and rendering finish. |
| Immediate multiple selection | The application also owns the bounded membership set. Frame results count applied deltas and report capacity rejection. | Membership notifications precede activation. Context handling remains optional. |
| Retained | The bridge owns Item handles, row storage and the topology. Between steps, C can atomically move an Item by handle. | The queue exposes typed activation and context observations. Structural moves are explicit mutations between steps. |
| Python, JavaScript, TypeScript, Go and Rust | Builders keep their documented constructor and selection support. | This slice adds no drop gesture or retained queue payload to the bindings. |

Add an opt-in immediate single-selection path that shares the existing reducer
with activation and context requests. A caller-owned, zero-initialized workspace
holds one pending gesture, the source's stable key, one destination preview and
pointer identity. A primary press on an enabled row arms it, and an eight
logical pixel move starts it. Mouse and pen use the row capture. With explicit
touch opt-in, row drags take priority over touch panning in this mode. Ordinary
taps, branch disclosure and assistive technology keep their existing behavior.
Applications can provide the same move command through a menu or button.

Use prior completed, clipped row bounds to resolve the actual pointer coordinates
behind capture. A leaf splits into halves, and a branch splits into thirds to
offer Before, Into and After. Reject the source itself, descendants, disabled
and occluded rows. Release produces a typed request with stable source and
anchor keys, actual release evidence and frame/index. There is no accepted
activation snapshot on a drop. Escape, host cancellation and contact loss
terminate the gesture. A handled drag release suppresses pending activation
and consumes input independently of the application accepting the move.
A drop request cannot edit the borrowed hierarchy. The application copies
the payload and applies a validated move after the frame. The aggregate
counts requests without replay and also works with an absent callback.

No general input dispatcher or new accessibility role is needed. A separate
drag-handle semantic was considered. Core's current pointer-activation
metadata would give that handle an accessibility Activate action with no
equivalent operation. Row gesture opt-in preserves the established semantics
and gives the owner an explicit choice about touch panning. Reusing the
programmatic move in the reducer would change state ownership and timing.
Unconditionally adding fields to existing by-value public structs would
change their ABI.

The independent first slice adds immediate C requests and a styled preview,
along with headless gesture and compatibility checks. Retained queueing and
compound placement validation belong after the immediate behavior is verified.
Cross-tree drag, edge auto-scroll, long-press-to-drag and a keyboard-specific
drag protocol are outside this first slice.

## Request a drop on a Tree row

Opt in with `cui_tree_present_with_drop` and one zero-initialized
`cui_tree_drop_state` per Tree. Dragging shows the proposed
edge or containing branch. A primary mouse or pen press on an enabled row
starts a drag after eight logical pixels of movement. Set `.touch = true`
only for views where touch should drag rows. Leave it false to preserve
touch panning. A short tap still activates the row. Branch buttons, scrolling
outside the drag, and keyboard and accessibility activation still work.

```c
/* Persist drag alongside tree_state. Pass it on each submission. */
cui_tree_drop_result result = cui_tree_present_with_drop(
    ui, tree_id, theme, model, &tree_state, &selected, options,
    (cui_tree_presentation){0}, (cui_tree_interaction_handler){0},
    (cui_tree_drop_options){.state = &drag, .touch = reorder_mode});
if (result.drop_count)
    pending_move = result.last_drop.target;
```

Resolve both stable keys in your current data before applying a move. Validate
placement and app permissions. Rebuild between frames, after rendering has
consumed the previous draw list. Select **Reorder files** in the live Tree
gallery for a sibling-list example. Its Move up and Move down buttons use
the same app operation and work through keyboard and accessibility activation.
Enable **Select multiple files** to drag a selection as a block. The gallery
moves a block only when its captured row belongs to that selection. Its
**Move selection to end** button applies the same ordering.

The `on_request` callback, if supplied, sees every admitted release before
semantic submission. The callback and `user` are borrowed. The complete
record is pointer-free and can be copied. The frame aggregate counts all
requests and keeps the last one, even without a callback. Choose a single
path for each application side effect. The request includes actual press
and release coordinates, modifiers, click counts and contact/device IDs,
along with the release frame and input index. The gesture produces no row
activation or selection change. A release can be consumed even if the
application ignores the request. Escape, host cancel and multi-touch handoff
cancel the drag. Rows hidden by clipping, covered by another interactive
surface, disabled, or within the source subtree cannot receive a drop.

Hold the pointer near the top or bottom edge of the visible viewport to scroll
while dragging. The source can scroll out of view. Moving back to the center,
leaving the viewport, or reaching its scroll limit stops edge scrolling. A
host should pass elapsed frame time and honor the redraw schedule during a
drag so a stationary pointer can keep scrolling. The preview refreshes when
scrolling comes to rest. A release uses its own coordinates against the
last completed layout. With explicit row heights, each row's actual painted
height determines its placement zones.

For a custom Base layout, call `cui_tree_reduce_with_drop` before
`cui_tree_submit`, then call `cui_tree_submit_drop_targets` to publish the
cursor and opt into touch drag priority. Place rows under the clipped viewport
box using the Tree ID and apply the updated scroll offset in the layout. Read
`drag.preview` for custom painting when its anchor is nonzero. Reinitialize the workspace before using
it with a different context. For multiple selection, use `cui_tree_present_multi_with_drop` or
`cui_tree_reduce_multi_with_drop` with `cui_tree_submit_multi`. The request
names only the captured row and leaves all membership intact. The returned
`multi` field contains the usual membership and interaction results. Retained C
can opt into [queued drop requests](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-drop-requests).
Retained C owners can use the
[batch move operation](TREE.md#move-selected-subtrees-together-in-retained-c)
when accepting a proposal. Retained C Trees in an opt-in group also offer
[cross-Tree transfer requests](BRIDGE_VALUE_NOTIFICATIONS.md#retained-tree-transfer-requests).
Each request names one captured Item. A public immediate cross-model drag
API and language binding support remain open.

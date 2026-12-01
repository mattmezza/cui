# Command observers

Include `cui/cui_command_events.h`. The additive `cui_command_rebuild_events`,
`cui_command_select_events`, `cui_command_move_events` and
`cui_command_confirm_events` accept the existing arguments, an explicit nonzero
metadata target after state, and a `cui_command_event_handler`. Existing functions
and public layouts remain unchanged. Base and Styled submission are available; foreign bindings remain separate work.

```c
static void confirmed(void *user, const cui_command_activation *event) {
    cui_command_index *saved = user;
    *saved = event->value; /* Copy the confirmed path, not later selected state. */
}
/* state/options/selected_path are application-owned. */
/* cui_command_confirm_events(state, 90, options,
 *     (cui_command_event_handler){.on_activate=confirmed,.user=&selected_path}); */
```

`result.control` is the exact legacy bool result: false can mean no change or
invalid input, and does not imply rollback. Zero target rejects before any reducer
work. Counts record actual synchronous observer calls, saturating with
`count_overflow`; absent callbacks ignore user and preserve reducer behavior.
Base metadata is PROGRAMMATIC with the supplied target, without invented context,
frame, index or activation evidence, even when the application calls it in a UI
frame. Section/row indices are operation-time paths, not stable item IDs.

Selection CHANGE follows each successful select/move transition or changed-query
rebuild that installs a different eligible path. `has_previous` establishes whether
`previous` exists. Rebuilds with `query_changed=false` remain silent even if model
replacement removes/changes selection. Selection loss emits no new event.
Explicit Base `query_changed=true` can notify on initialization, unlike Styled's
initial false flag; it need not mean different query bytes. Direct select/move
retain the legacy policy of ignoring options.disabled/loading. Confirm respects
options/item disabled, but loading and missing action/hooks do not suppress it.

Rebuild installs state and freezes all selected-path snapshots, then invokes the
new query observer **before either legacy hook**. When all are eligible the order
is new query → old select → new selection → old query. The old hooks retain their
relative order and timing. Query observation requires changed && searchable and
borrows the original untrimmed raw query view only during callback. This explicit
ordering exception lets old select/query hooks replace/reallocate query storage
without adding a dangling-view read afterward. The old select hook retains only
its pre-existing obligation to preserve the view for old on_query when installed.
No allocation, workspace or hidden query snapshot is added. To retain text use
`cui_component_event_copy_utf8` with explicit bound/storage and check its status;
a struct copy does not own text.

Other new observers follow the old hook. Select freezes paths before legacy code
can redirect state. Confirm snapshots actual selected row and legacy confirm/user,
then runs action → captured old confirm → new activation. Action-induced selection
changes do not rewrite the confirmed path. Same-item/repeated confirmations remain
separate ACTIVATE calls. No callback rejects an operation, changes consumption or
introduces commit/submit semantics.

Handlers/user borrow through the outer call. Selection/activation payloads are
pointer-free copies, safe to retain beyond resource teardown. New handlers may
copy facts or set unrelated application flags; they must not mutate/rebind active
state/editor/model/resources, recurse into the same operation, destroy resources
or unwind across C. Legacy mutations retain their existing timing. Defer removal
and teardown until the outer operation and any renderer consumption complete.
Missing callbacks do not make controls read-only. Clearing selection remains the
existing silent helper. Styled behavior is specified below; Base always remains contextless.

## Styled submission and causes

`cui_command_events(ui, id, theme, state, entries, count, options, handler)`
returns the same typed result with the legacy Styled bool in `control` and counts
across all operations actually observed during that call. No final-state replay,
extra model interaction or allocation is added. A later false return retains
successful earlier query/selection notifications, including before invalid custom
geometry. The same early-query exception and callback lifetime rules apply.

The leading rebuild detects an externally edited query by the existing hash. It
is PROGRAMMATIC with no invented frame/input evidence, including under disabled,
inert/layout-only ancestry or loading. Initial/unchanged rebuild remains silent.
An aggregate query-input change reports UNKNOWN with the proven active frame,
without picking a text event/index; Escape query-clear has its actual keyboard
frame/index/source. Hover selection is aggregate and may be stationary: it reports
UNKNOWN/frame-only, not a fabricated pointer event. No per-edit query claim.

A row's activation evidence is captured after its current semantic interaction,
before hover-selection or custom content/binding/old callbacks can consume input
or redirect state. One genuine accepted activation supplies its exact snapshot;
multiple/missing evidence reports frame-only UNKNOWN. Shared event target is the
Command root; the snapshot keeps its actual row target. Confirm snapshots the
actual selected path at confirm entry, including legacy redirects. If it differs
from the clicked row, the copied clicked-row activation snapshot is omitted;
known causal input index/source remains. Action changes after confirm entry do
not rewrite that identity. Keyboard loop observations have actual frame/index/
KEYBOARD evidence, without inventing accepted activation for a query-editor target.

`on_cancel(user, const cui_command_cancel_request *)` reports REQUEST to dismiss
the host, not completed dismissal. It runs after legacy on_cancel, or independently
when only the new observer is installed, on the same eligible empty-query Escape
branch. `cancel_request_count` counts actual observer calls. No additional consume,
invalidation, overlay close or veto is introduced. Nonempty searchable Escape
still clears/rebuilds query rather than requesting cancellation.

UI observations require a nonzero ordinary active frame; inert/layout-only,
measurement and out-of-frame work emit no new UI callbacks. Legacy callback and
mutation rules remain unchanged. Disabled suppresses UI interaction; loading is
busy presentation and does not suppress existing nonempty-row confirmation.
No submission emits nothing and registers no callback. Command rows retain OPTION with the existing pointer_activatable detail; actual
accessibility FOCUS and ACTIVATE are supported without a role remap. This does not
claim broader foreign/platform accessibility parity. Custom content, matching and binding
callbacks remain separate APIs.

## Retained Command

The retained C bridge queues existing edits, selection and Item confirmations
after submission. Grouped palettes report the actual nested action handle.
Retained C can also opt into empty-query cancel requests through the wide
collection poll. The application decides how to dismiss the host after
draining that request. Existing Command value polls keep their known reasons.
[Retained Command notifications](BRIDGE_VALUE_NOTIFICATIONS.md#command-query-selection-and-activation)
· [Retained Dialog example](COMMAND.md#handle-escape-in-a-retained-command-dialog)

When a retained Item has an action ID, the bridge attaches it to the same
Click. The `CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2` view copies that ID,
the historical palette handle and available input evidence. The payload
fits the existing notification layout and the wide poll continues to drain the
same FIFO. Query, selection and cancel records keep their existing tags.
With the ordinary `CUI_BRIDGE_VALUE_COMMAND_V1` view an action still appears
as a typed Item activation. Unnegotiated polls get their usual Click.

Configuration borrows the key span only during the setter. Rebinding or
clearing the Item after a step leaves an already queued ID intact. The queue
still skips events from removed generational Item handles and preserves a
record across a poll-buffer capacity retry. A full queue reports capacity
during step. Dispatch application effects after step. This API stores
no application callback or userdata.

Retained C presentation changes preserve the existing FIFO. Without local
filtering, the editor still reports queries and keeps its existing query-driven
selection rules. Without the editor, owner writes to the hidden query are
silent, and Escape can request cancellation even while the stored query is
nonempty. A configuration-only selection reconciliation is silent. Input
addressed to the outgoing palette route cannot confirm or request cancellation
through its replacement. See the [retained presentation guide](COMMAND.md#choose-a-quick-action-or-app-filtered-palette-in-retained-c).

Retained result separators affect layout only. They register no option or
focus target and emit no notification on creation or removal. They do not
change historical action IDs or the source positions of Items.
[Separator guide](COMMAND.md#divide-retained-command-results)

Retained C apps can request a silent highlight or request focus on the next
composition. Query notifications keep the result observed during query
reconciliation. Read the applied highlight after the step. Focus publication
happens after current input and layout, so the request never reroutes already
queued input or issues a synthetic activation. Child controls and the ordinary
Command activation queue retain their existing timing.
[Highlight and focus](COMMAND.md#set-the-highlight-and-focus-in-retained-c)

## Hosted action dispatch

`cui_command_with_actions_v1` and `cui_command_confirm_with_actions_v1` accept
a `cui_command_action_host_v1` borrowed for that call. Both `identify` and
`dispatch` are required to enable it. An item's existing `action` and `binding`
keep priority. For other items `identify` returns a nonzero application action
ID or zero to leave the item without a hosted action. It can run independently
for painting and confirmation. Keep the mapping stable throughout the call
and keep identification and keymap lookup read-only.

Dispatch receives the actual confirmed path, stable action ID and the same
metadata as the typed activation observer. It fires at the action boundary,
then legacy `on_confirm` and the typed activation observer run in their usual
order. Each record is pointer-free and may be copied by value. The callback
and its userdata are borrowed, and `activation_count` counts only the typed
observer calls. Dispatch changes neither event consumption nor application
acceptance. Repeated confirmations, pointer coalescence and loading follow the
ordinary Command rules. A disabled item or palette, inert interaction or an
omitted palette dispatches no work. The app can enqueue a copy and run it after
frame completion. The retained C action ID is available from the post-step
queue. Language builders continue to use Item handles on that queue.

### Guard confirmation with owner lifetime

Use `cui_command_with_actions_v2` in Styled C or
`cui_command_confirm_with_actions_v2` in Base C with
`cui_command_action_host_v2`. Supply the optional read-only
`owner_is_current` predicate. It borrows `actions.user`. The usual action
identity, dispatch and shortcut fields live under `actions`.

- Disabled items and controls follow the regular admission checks. For an
  eligible item a false predicate skips dispatch and both confirmation
  callbacks. An enabled item with no executable action still confirms when
  its owner is current. Live identification can return zero when an action
  is unregistered.
- When an explicit item action or a hosted action runs, CUI rechecks the owner.
  A retired owner skips legacy confirmation and typed activation. When the
  check passes, CUI calls legacy confirmation then the typed observer, as one
  admitted pair. A close requested by the legacy confirmation keeps that
  confirmation's typed record. Each subsequent confirmation checks again.
- The Base `control` result is false for an owner already retired. It is true
  when the action ran and retired the owner. Styled `control` continues to mean
  successful submission. `activation_count` covers only delivered typed
  callbacks. Selection, query, cancel, input consumption and focus routing keep
  their existing rules.
- Use a live generation or close flag so the predicate can remain read-only.
  Keep the host, entries, editor and callback data alive throughout the call.
  Schedule UI teardown outside submission. A null predicate gives V1 behavior.

Retained C consumers validate their owner or action generation when they drain
the existing copied queue. Its historical activation keeps the captured ID.
The immediate owner predicate is available in C.
[Example](COMMAND.md#retire-an-action-owner)

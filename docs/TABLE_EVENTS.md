# DataTable transitions

Include `cui/cui_table_events.h`. The additive `cui_table_reduce_events`,
`cui_base_data_table_events` and `cui_data_table_events` take a `cui_table_event_handler`
and return unchanged legacy `control`, validity/submission flags and actual
`selection_count`, `sort_count`, `column_width_count`, `column_move_count`,
`activation_count` and `context_request_count`
(saturating with `count_overflow`). A missing callback ignores user and preserves
reduction, including multi-selection behavior.

Each applied sort key/direction transition notifies inside reduction, before
final semantics and every Styled render callback. Three cycles can return to the
entry state while producing three typed events and preserving the legacy
`sort_changed` flag. Both legacy ascending-first and source descending-first
cycles remain unchanged. This changes sort state only; caller rows are not sorted.
Earlier successful notifications remain delivered if later input fails.

The pointer-free payload preserves exact native `cui_id` keys and direction
values. Shared CHANGE metadata has the table root target and genuine current
frame/index/source; HAS_ACTIVATION is present only when a real snapshot exists.
Do not assume final semantics, geometry or paint are available during callbacks.
Disabled/loading/inert/layout-only paths preserve legacy bookkeeping without
sort callbacks. No new consumed-event filtering is applied.

Handler/user are borrowed synchronously. Copy payloads/change unrelated application
state, but do not mutate/rebind the model, rows, columns, state or workspace;
recurse; destroy storage/context; or unwind foreign exceptions during callbacks.
Defer model edits/removal/teardown until outer submission and renderer consumption
finish. Existing render/label callback arguments and virtual-window timing remain
unchanged. New facades require a nonzero root ID; legacy APIs remain unchanged.

Single selection emits `cui_table_selection_change` for each actual primary
row/column pair transition, with the effective operation mode. Navigation in
manual mode does not select; activation may still select. Same-pair activation
emits no CHANGE, while A->B->A emits twice even though the legacy final
`selection_changed` is false. Escape clearing is observed. Row-header operations
can apply ROW selection while also producing the old mode-request result; the
callback precedes later result bookkeeping and does not reject that selection.
A column activation can emit selection then sort in the existing write order.
Selection-disabled/nonselectable policies do not disable independent sorting.

A non-NULL `on_selection` with `multiple_selection=true` returns `valid=false`,
`control.error=CUI_TABLE_INVALID` before reduction, state/column mutation or paint.
There is no silent primary-only multi observation. Nil selection/sort-only handlers
still support legacy multi reduction, including accepted progress before errors.
The separate set-observation API below supports complete multi selection. Column
movement, resize, action, context and row-mode requests are covered below.
V2 completion observers report final ranges and load-more requests. The retained
bridge has its own copied post-step notifications and paging API.


## Multi-selection snapshots

Use `cui_table_reduce_set_events`, `cui_base_data_table_set_events` or
`cui_data_table_set_events` with `cui_table_set_event_handler` and
`cui_table_selection_workspace`. The handler supports selection, sort, column-width and column-move callbacks;
its selection callback receives `cui_table_selection_set_change`, not the scalar
payload. Its return is `cui_table_set_event_result`: `events` contains the same
legacy result and actual callback counts as above, and `preflight` distinguishes
workspace/argument failure from a later legacy capacity error. This requires
`multiple_selection=true` when `on_selection` is non-NULL. Scalar facades keep
their existing explicit multi-observer rejection.

```c
cui_table_selection before[32], after[32]; /* Each >= state.selection_capacity. */
cui_table_selection_workspace scratch = {before, after, 32};
cui_table_set_event_handler handler = {
    .on_selection = on_set_change, .on_sort = on_sort_change, .user = application
};
cui_table_set_event_result result = cui_base_data_table_set_events(
    ui, table_id, model, &state, options, scratch, handler);
/* Keep scratch and all owner resources alive until this call completes. */
```

Each actual selection operation snapshots the multiset and primary pair before
and after the old mutation. Payload `previous`/`value` spans are sorted by exact
unsigned `(row,column)` keys; duplicates retain multiplicity. Storage-order-only
changes do not notify; primary-only changes do. Ctrl toggles, range replacement,
row-header mode and Escape follow their existing policies. Repeated/net-zero
transitions notify separately; rejected operations with no change do not. Earlier
notifications survive a later capacity error, while old flags/errors remain
unchanged. Callbacks run before final semantics and Styled rendering. No per-item
delta or transaction rollback is provided.

Both scratch arrays have `capacity` writable entries; capacity must be at least
`state.selection_capacity` and at most 4096. Zero capacity permits NULL arrays.
An iterative heapsort canonicalizes only scratch: O(n log n) observation time,
O(1) auxiliary storage and exactly two caller buffers, with no allocation or
owner-array sorting. This does not change the complexity of legacy range selection.
Spans are borrowed **only during the callback** and reused at the next operation;
copy entries into application-owned storage to retain them. Copying the payload
struct alone does not retain the text-free spans. Handler/user borrow synchronously.
No mutation of active owner/model/scratch, recursion, destruction or foreign unwind
is supported; defer edits and teardown until submission/render consumption finish.

Preflight checks all arguments/counts/extents/alignment before any bookkeeping,
input consumption, callbacks or painting. Full declared scratch ranges must be
disjoint from each other, state, its full selection buffer, model object and bound
row/column descriptor arrays. Invalid arguments/extents take precedence over short
capacity, then overlap. Failure returns `events.valid=false`, no submitted/counts,
`events.control.error=CUI_TABLE_INVALID` and INVALID, WORKSPACE_CAPACITY or OVERLAP
in `preflight`, leaving owner/columns/scratch/input consumption unchanged. Success
sets `preflight=OK`, including a subsequent operation's CUI_TABLE_CAPACITY error.
Scratch allocations must additionally be exclusive of context/internal allocations,
label/string/group bytes, userdata and other resources: opaque aliases, dangling
pointers and actual allocation lengths cannot be universally checked. They remain
caller preconditions, not a runtime memory-safety guarantee.

A NULL selection callback ignores workspace entirely, preserves single/multi
legacy reduction and still supports optional sort observation; unused userdata is
ignored. Passive/disabled/loading behavior and bridge omissions above also apply.


## Column width and movement

Both scalar and set handlers add optional `on_column_width` and `on_column_move`.
Use designated initializers for these unreleased structs and rebuild clients when
updating the header. Legacy state/options/result layouts and entrypoints are
unchanged. The shared result adds saturating `column_width_count` and
`column_move_count`, with the existing `count_overflow` flag.

`cui_table_column_width_change` copies `{event, column, previous_width, width}`
with exact float widths after the old helper's clamps. It observes each successful
pointer-move resize or grip Left/Right key resize. Repeated clamped no-ops do not
notify. `cui_table_column_move_change` copies `{event, column, previous_index,
index}` after a successful Ctrl+Left/Right header reorder or actual pointer drop.
Indices are operation-time array positions; the stable exact `cui_id` identifies
the column after subsequent moves. Both payloads are pointer-free. Capture facts
inside the callback or copy the struct for later use.

Notifications run immediately after the successful helper mutation, before later
gesture cleanup, semantics and Styled paint. A drop callback still sees the active
drag state; it must not mutate it. Event metadata is frozen before descriptor
movement, uses the table root target and genuine triggering frame/index/source;
a pointer-move resize has pointer provenance without inventing an activation.
Callback order follows the reducer's existing operation order, including repeated
changes and cycles returning to the entry width/order. No extra consumed-event
filtering, focus changes or legacy result-flag reinterpretation is added.

Programmatic `cui_table_resize`/`cui_table_move_column` calls stay silent. Fixed
regions, immovable/disabled columns, finite/clamped widths, >4px drag threshold,
passive/layout-only/loading and missing callback behavior remain unchanged.
A below-threshold header gesture may still sort as an ordinary click; an actual
drag suppresses that click. Cancel/Escape ends the existing gesture without
rolling back an already-applied resize; no begin/commit/cancel event is invented.
Handlers/user remain borrowed, and the mutation/reentrancy/teardown restrictions
above apply. Base only submits semantics, so pointer routing requires actual
caller-provided geometry (the tests prime with Styled geometry). No new dispatch
or GPU validation is implied. For the copied C bridge view and source key
rules, see [retained column geometry](BRIDGE_COMPONENTS.md#resize-and-reorder-retained-datatable-columns-in-c).


## Activation and context requests

Both scalar and set handlers add optional `on_activate` and `on_context_request`.
`activation_count` and `context_request_count` count actual synchronous calls,
saturating with `count_overflow`. Missing callbacks ignore unused userdata and
preserve all legacy writes. Set facades with no set-selection callback need no
workspace to observe these actions; existing preflight rules remain unchanged.

`cui_table_activation` copies ACTIVATE metadata, `area`, `row` and `column` for
each accepted cell or row-header activation. CELL uses both effective cursor keys;
ROW_HEADER always has column=0. A repeated same-item action still activates even
when selection is unchanged, nonselectable, selection-disabled or rejected for
capacity. It does not imply selection applied/committed. Header sorting remains
covered by sort/selection events; no generic header action is added.

Facts and metadata freeze before selection observers run. Notification follows
that branch's selection attempt/CHANGE and legacy activated-field writes, before
later mode-request bookkeeping, focus/reveal work and final semantics/paint.
Keyboard facts use the effective cursor, which can differ from the original
routed child after earlier navigation. The old result remains a last-write
aggregate: row-header activation writes only activated_row, so activated_column
can carry from an earlier cell action. Typed ROW_HEADER payloads explicitly use
column=0 without altering that legacy behavior.

`cui_table_context_request` copies REQUEST metadata, `area`, `row` and `column`
for each eligible secondary POINTER_DOWN on a cell, row header or column header.
COLUMN_HEADER uses row=0, ROW_HEADER column=0. It notifies immediately after the
old context fields are written, before subsequent cursor/selection handling.
The context item need not be selected. A request neither selects it nor opens a
popup, and has no rejection return. Disabled row/column and global/passive policies
keep their existing distinctions; nonselectable alone does not suppress context.

Metadata has the table root target and genuine frame/index/source. Secondary
press is POINTER source without fabricated activation evidence. HAS_ACTIVATION
is present only when the existing accepted-activation snapshot API supplies it;
absence does not invalidate an accepted raw Table action. Callback facts survive
the selection observer consuming the interaction currently being reduced.

Both payloads are pointer-free and copyable beyond the callback/frame/context.
Handler/user and active resources retain the borrowed lifetimes and mutation/
reentrancy/destruction restrictions above. Record intent and defer teardown.
These entry points also report viewport and paging aggregates in `control`.
The bridge offers separate copied queue records for opted-in cell, column and row
header interactions.
[Retained DataTable](BRIDGE_COMPONENTS.md#observe-each-datatable-interaction-in-c)

## Observe visible ranges and paging requests

Use `cui_table_reduce_events_v2` for a drawing-free reducer,
`cui_base_data_table_events_v2` for default semantics, or
`cui_data_table_events_v2` for a styled table. The styled entry point accepts
optional `cui_data_table_parts_v1` before the existing label and render callbacks.
The two V2 completion callbacks share `interactions.user` with input observers.
Use `interactions.on_selection` for scalar changes, or `on_selection_set` and
`selection_workspace` for exact multi-selection changes. The same preflight
rules apply to the workspace. Released handler and result layouts are unchanged.

```c
#include <cui/cui_table_events.h>

typedef struct {
    bool pending;
    cui_table_load_more_request next;
} paging_state;

static void queue_page(void *user, const cui_table_load_more_request *request) {
    paging_state *state = user;
    if (!state->pending) {
        state->next = *request;
        state->pending = true;
    }
}

cui_table_event_result_v2 draw_paged_table(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_table_model *model,
    cui_table_state *state, cui_table_options options, bool more_rows,
    paging_state *paging) {
    options.load_more = more_rows;
    options.load_more_threshold = 2;
    return cui_data_table_events_v2(ui, id, theme, model, state, options,
        NULL, NULL, NULL, NULL, (cui_table_event_handler_v2){
            .interactions.user = paging,
            .on_load_more = queue_page,
        });
}
```

`on_visible_range_change` reports a CHANGE when the logical row window or the
scrolling column window changes, including first submission. It reports both
half-open ranges and their change flags, without overscan. `fixed_columns`
counts the pinned prefix separately. A pixel offset change within the same
ranges does not trigger a callback. Logical row indices apply to dense and
windowed data, including unloaded positions. A disabled or loading table still
computes a logical range. Those indices can describe rows currently represented
by placeholders.

`on_load_more` reports a REQUEST only when dense paging is enabled, the active
submission reaches the configured threshold, and the table is enabled and ready.
The request copies the final visible row window and current row count. Leaving
the threshold, changing the row count, or submitting with load-more disabled
rearms the existing latch. Use the window API to fetch missing ranges for a
sparse model. Keep an app-owned in-flight record for deduplication, cancellation
and stale responses. Start work outside submission and apply a confirmed result
on the UI thread before the next draw. The Paged inbox uses this callback to
schedule an offline timer. [Paging guide](TABLE.md#request-another-page)

Each callback can run once per active submission. Input observers run first,
then the final range CHANGE and load-more REQUEST, before semantics and paint.
A frame may contain several input events that yield one range observation.
Metadata includes the table ID and genuine frame sequence. Index, source and
activation are absent because geometry can combine input, a resize and a model
update. There is no veto return. Delivery does not consume input or prevent a
platform default. Both payloads copy by value and allocate no memory.

Omitted tables emit nothing. Inert and layout-only passes preserve the history
of opted-in completion observers for the next active submission. The range
result remains readable during those passes. A passive pass with an opted-in
load-more callback leaves its request flag clear. With nil completion callbacks,
the original bookkeeping applies. `visible_range_notified` and
`load_more_notified` record delivery. `events.control` also reports the aggregates.
Use one path for each side effect. Reading the result never causes delivery.
Handler/user and model resources follow the same lifetimes and mutation rules as
other table observers. Retained C and the five language builders keep their
existing copied paging snapshots and do not expose these synchronous callbacks.

## Input inside a retained keyed body cell

A retained cell Input owns its draft and uses the regular Input notification
path. It can opt into copied Submit records, one for each eligible Enter. A
single Change follows the field's submission when it applied edits. Both
address the Input handle, which maps to its current table, original row key
and source column. They leave table selection and sort state alone. Loading,
missing rows and a clipped edit box suspend submission and preserve the
draft. [Retained Input cells](BRIDGE_COMPONENTS.md#edit-a-keyed-datatable-cell-in-c)

## Row-mode intent requests

Both handler types accept `on_mode_request(user, const cui_table_mode_request *)`;
`mode_request_count` counts actual synchronous calls, saturating with
`count_overflow`. The pointer-free REQUEST contains `current` (the submitted
options selection mode), `requested` (ROW), effective `row`, and `reason`
(`CUI_TABLE_MODE_FROM_ACTIVATION` or `CUI_TABLE_MODE_FROM_NAVIGATION`).

Row-header activation runs selection CHANGE, ACTIVATE, legacy mode-request flag
writes, then mode REQUEST. Automatic row-header navigation runs selection CHANGE,
flag writes, REQUEST, then the existing focus/reveal work. Facts and real input
evidence freeze before the first selection observer. Requests survive failed or
unchanged selection, including repeated HOME and already-ROW intents. This is
notification of existing intent: no options mutation, veto, commit or rollback.
Manual navigation and disabled row selection do not request mode; manual
activation retains the legacy request behavior. Disabled/loading/inert/layout-only
paths remain unchanged. Missing callbacks ignore user; a set facade with no
selection observer ignores its workspace even with a mode observer installed.
Retained C keeps mode application-owned. In Cell and Column modes its numbered
row headers still activate and request context, while selection stays in the
current mode. The synchronous mode observer belongs to immediate C.

Callbacks run before paint and may copy facts or update unrelated state. Do not
mutate active options/owner/model/workspace, recurse, destroy resources or unwind
across C. Defer teardown until submission and renderer consumption finish.
Viewport/load remain result-only completion observations.

## Targeted accessibility actions

Between frames, a host can queue Focus or Activate using the stable IDs from
`cui_table_header_id`, `cui_table_row_header_id` and `cui_table_cell_id`. Query
`cui_accessibility_action_supported` against the completed snapshot first.
Focus sets the appropriate navigation cursor and reveals the target. Row
headers are pinned, so their focus only adjusts vertical scroll. Focus emits
no selection, sort, activation or mode request. Activate uses the supplied ID
and preserves focus. Mounted overscan items are eligible.

- A data cell or row header follows the ordinary selection and activation order.
  Existing selection restrictions still apply. A row header follows the existing
  row-mode request policy.
- A column header can activate if it is sortable or eligible for column
  selection. If both apply, selection runs before sort. The sort cycle changes
  the requested sort state. The application still owns data ordering.
- Passive group headers and the static Table composition provide structural
  semantics. Resize grips keep their existing keyboard and pointer actions.

The reducer skips accessibility actions consumed before submission, and checks
the current model, viewport and interaction scope. Disabled, loading, inert and
layout-only submissions do not apply them. Typed immediate C notifications
report the accessibility source and frame-local index. The WASM gallery forwards
the actions by ID. With exact capture enabled, the optional Linux retained
provider reports the same source on its per-input records. The standard
aggregate sort and selection records also remain available.
The Linux AccessKit adapter exposes the visible sorted heading's description
and sends a polite announcement for published sort changes.
[Native sort announcements](NATIVE_ACCESSIBILITY.md#datatable-sort-announcements)
[Retained C inbox](BRIDGE_COMPONENTS.md#observe-each-datatable-interaction-in-c) ·
[Retained Python inbox](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-datatable-interactions) ·
[Retained JavaScript and TypeScript inbox](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-datatable-interactions) ·
[Retained Go inbox](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-datatable-interactions) ·
[Retained Rust inbox](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-datatable-interactions)

Retained C can own the selection set and copy each before and after set into
its existing notification queue. Use the collection poll for these records.
The immediate API still accepts caller-owned state and scratch.
[Retained C multi-selection](BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c) ·
[Retained Python multi-selection](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#select-and-archive-several-datatable-rows) ·
[JavaScript and TypeScript multi-selection](BRIDGE_VALUE_NOTIFICATIONS_JS.md#select-and-archive-several-datatable-rows) ·
[Go multi-selection](BRIDGE_VALUE_NOTIFICATIONS_GO.md#select-and-archive-several-datatable-rows) ·
[Rust multi-selection](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#select-and-archive-several-datatable-rows)

### Reveal a mounted cell without focusing it

Styled DataTable supports the shared ScrollTo action. Use the stable cell ID
from the completed semantic tree.

```c
cui_id cell = cui_table_cell_id(table_id, row_key, column_key);
if (cui_accessibility_action_supported(ui, cell, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW))
    cui_queue_accessibility_scroll_into_view_v1(ui, cell,
                                                CUI_ACCESSIBILITY_SCROLL_NEAREST);
```

Core uses the completed action frame's layout to plan the reveal. The next
DataTable submission applies the offset before selecting its visible row and
column windows. The scrollable column suffix moves horizontally. The body
moves vertically and keeps pinned columns and the row-header band fixed
horizontally. Column and group headings reveal along the horizontal axis.
Hidden scrollbar tracks still allow the action.

The request leaves focus, selection and sort decisions alone. The existing
visible-window result reflects a crossing of row or column boundaries.
Disabled, loading, or unmounted targets cannot receive the action. The table
applies the normal focus rules if an already-focused row leaves the mounted
window. Base-only tables with a custom presenter and unloaded or unmounted
virtual rows have no DataTable ScrollTo path.

The optional Linux adapter routes AT-SPI ScrollTo to the same action in
immediate and retained native C. Headless tests cover pinned geometry and
the retained adapter. Browser assistive ScrollTo remains open.
[Core ScrollTo contract](ACCESSIBILITY_ACTIONS.md#scroll-into-view) ·
[Native verification](NATIVE_ACCESSIBILITY.md#datatable-scroll-to)

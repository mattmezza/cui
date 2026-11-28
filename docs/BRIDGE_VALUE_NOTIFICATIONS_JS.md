# JavaScript and TypeScript owning value notifications

`App.poll_value_notification_v1(): ValueNotificationV1 | undefined` is an explicit,
manual drain of the **same queue** used by `poll_notification_v1()`, legacy dispatch,
`step()` and `run()`. Use `step_only()` when the caller owns draining.
Each poll consumes one record from the queue.

```js
const c = require('@cui/native');
const app = new c.App();
try {
  app.mount(c.column().children(c.input('name', '')));
  app.step_only(); // call after each host input/frame as appropriate
  let event;
  while ((event = app.poll_value_notification_v1()) !== undefined) {
    if (event.kind === 'text-change') console.log(event.text);
    if (event.kind === 'scalar-change') console.log(event.value);
    if (event.kind === 'selection-change') console.log(event.selectedHandle);
  }
} finally { app.dispose(); }
```

The new union extends the existing notification alternatives with:

| Kind | Owning payload |
| --- | --- |
| `scalar-change` | `value: number`, the captured C binary64 value |
| `text-change` | `text: string`, copied UTF-8 |
| `selection-change` | frozen `selectedHandle: {slot, generation}`, optional `selectedNode` |

See [the C allowlist](BRIDGE_VALUE_NOTIFICATIONS.md) for the exact four scalar,
four plain text and five selection producers. Combobox, menu and other unsupported
producers retain complete `legacy` snapshots; no JSON is parsed. NumberInput retains
its double precision; Slider/Rating cannot recover precision already lost in their
float models. There is no secure-text configuration or inferred redaction in this
bridge API. This is not uniform component-event-facade coverage.

Records, legacy snapshots and handle objects are frozen. Strings/numeric values and
handles survive later mutation, queue reuse and app disposal. `node`/`selectedNode`
are optional live JS object references resolved by the complete slot/generation;
these references are not immutable model snapshots. Removed historical selections
retain their copied handles without resolving a replacement generation. Handles and
indices are exact uint32 Numbers; every frame is an exact uint64 **BigInt**, including
values above 2^53. JSON serialization requires an explicit BigInt conversion policy.

The production addon resolves the new C exports optionally, verifies V1 size/version,
and requests only advertised known bits SCALAR/TEXT/SELECTION. Unknown capability bits
are ignored. Missing addon method, missing native exports, or no known categories
throw without falling back to another drain. Older native libraries remain usable
through existing APIs. A missing/mismatched capability is checked before polling.

Storage starts at 4097 bytes, with one strictly growing retry capped at 1 MiB including
NUL. Invalid/non-growing/repeated/over-limit capacity responses throw; capacity failure
does not consume the live record. A successful native poll consumes before validation:
malformed tags/kinds, frame/legacy mismatches, flags, scalar values, selection handles,
UTF-8 or termination cause a protocol error and cannot roll that record back. No
unavailable source, activation or input-index evidence is fabricated.

## Handle applied numeric changes

Register `on_scalar_change(callback)` on Slider, NumberInput, Rating or
Pagination to receive a frozen `ScalarChangeNotificationV1` through `step()`
or `run()`. A function callback receives the live owner as both `this` and
`event.node`. Read the captured value from `event.value`. An edit captures the
frame as a BigInt. A NumberInput reset from Settings between frames has
`hasFrame: false` and `frame: 0n`.

After building the Node addon, run the order preview from the repository root.
It updates a total, confidence rating and page using the applied change handlers.
Both commands run headlessly. Pass a font path as the first argument to run the
native UI with an SDL-enabled addon. Running TypeScript directly requires Node
with type stripping. [Node addon build](BINDING_BUILDERS.md#javascript-and-typescript-build-and-launch)

```sh
node bindings/node/examples/scalar-callbacks.cjs
node bindings/typescript/examples/scalar_callbacks.ts
```

Use `app.supports_scalar_change_callbacks()` to check both the addon and its C
provider. Register before mounting or on an existing live field. The handler
takes precedence over `on_change` for that record. Pass `null` to resume
ordinary Change. The last removal drops the scalar callback category at the
next drain. If a callback registers the first scalar handler, it starts at the
next drain. Changes to an active category's handlers take effect on later
records as they are delivered. A manual poll consumes the same record without
dispatching it. Choose one path for each side effect.

Handlers run synchronously after step and observe an applied value. Value
setters and the controlled SliderModel use their existing APIs. Numeric
snapshots retain their values and metadata after removal or disposal.
Scalar-only dispatch uses the ordinary 4097-byte text buffer. A capacity
failure leaves the record queued for a manual poll.
[JavaScript example](../bindings/node/examples/scalar-callbacks.cjs) ·
[TypeScript example](../bindings/typescript/examples/scalar_callbacks.ts)

## Handle applied text changes

Register `on_text_change(callback)` on Input, Textarea, Editor or InputGroup to
receive a frozen `TextChangeNotificationV1` during dispatch after step. A
regular function receives the live owner as both `this` and `event.node`.
`event.text` owns up to 4096 UTF-8 bytes from the producer. Each field
submission can combine multiple edits into one final snapshot. A Settings
Input reset uses the existing Change record, including when the restored text
matches the stored value. A reset between frames has `hasFrame: false` and
`frame: 0n`.

```javascript
const {App, column, input, label} = require('./bindings/node/index.cjs');
const app = new App();
try {
  const title = input('title').placeholder('Release title');
  const preview = label('Untitled release');
  const refresh = event => preview.label(event.text || 'Untitled release');
  if (app.supports_text_change_callbacks()) title.on_text_change(refresh);
  else title.on_change(refresh);
  app.mount(column().children(title, preview));
  app.step();
} finally {
  app.dispose();
}
```

The capability probe checks both the addon and the C provider. Register a
handler before mounting or on a live field. Pass `null` to restore
ordinary Change. Each record goes to its typed handler when the category was
active at dispatch entry and the owner still has a handler. Enabling the
first handler for a category during dispatch takes effect at the next drain.
Manual polling consumes the same record without invoking a handler. Handle
each side effect through one path.

The captured text survives later model writes, owner removal and app disposal.
Direct text setters remain silent. For a separate snapshot at each eligible
Enter, use [Submit](INPUT_SUBMIT.md), which keeps its own keyboard evidence
and delivery order.

Run the release draft from the repository root with a built addon. Both
examples use all four text controls to update a rendered summary. They run
headlessly by default. Pass a font path to use the native SDL window with
an SDL-enabled addon. Running TypeScript directly requires Node with type
stripping.

```sh
export CUI_NODE_ADDON="$PWD/build-node/cui.node"
node bindings/node/examples/text-callbacks.cjs
node bindings/typescript/examples/text_callbacks.ts
```

[Node addon build](BINDING_BUILDERS.md#javascript-and-typescript-build-and-launch) ·
[JavaScript source](../bindings/node/examples/text-callbacks.cjs) ·
[TypeScript source](../bindings/typescript/examples/text_callbacks.ts)

## Handle applied selection

Register `on_selection_change` on a RadioGroup, Tabs, Select, List or Stepper
to receive a frozen `SelectionChangeNotificationV1` after step. Probe
`app.supports_selection_change_callbacks()` before registering a handler when
the app may load an older addon or bridge. Use ordinary `on_change` as a
fallback.

```js
const {App, column, item, label, radio_group} = require('@cui/native');
const app = new App();
try {
  const staging = item('staging', 'Staging');
  const production = item('production', 'Production');
  const summary = label('Deploy to staging');
  const environment = radio_group('environment').children(staging, production).select(staging);
  const show = selected => summary.label(selected ? 'Deploy to production' : 'Deploy to staging');
  if (app.supports_selection_change_callbacks()) {
    environment.on_selection_change(event => show(event.selectedNode === production));
  } else {
    environment.on_change(() => show(environment.selected() === production));
  }
  app.mount(column().children(environment, summary)).step();
} finally {
  app.dispose();
}
```

The handler runs synchronously after step, with the live owner as both
`this` and `event.node`. It replaces ordinary Change for the same record.
Pass `null` to restore ordinary Change. Dispatch takes its category mask at
entry and checks the current owner handler at delivery. A newly enabled
category takes effect on the next drain. Programmatic selection setters
are silent. List can report the same Item on repeated activation, and
Select can suppress a submission that returns to the starting selection.

`selectedHandle` preserves the Item's slot and generation. `selectedNode`
resolves that exact pair while the Item is mounted and is `undefined` if it
has been removed. The copied handle survives later frames and app disposal.
The frame field is a `bigint` and the event carries no input source or reason.
Owner removal and app shutdown release the handler. A capacity error leaves
the record available for a manual poll. Manual polling consumes the same
record without invoking a callback. Use one delivery path for each side effect.

The deployment review updates a summary from RadioGroup, Select and Stepper.
Run either example from the repository root with a built addon. The default
run is headless. Pass a font path to use an SDL-enabled addon to open the app
window. Running the TypeScript source directly requires Node with type stripping.

```sh
export CUI_NODE_ADDON="$PWD/build-node/cui.node"
node bindings/node/examples/selection-callbacks.cjs
node bindings/typescript/examples/selection_callbacks.ts
```

[Node addon build](BINDING_BUILDERS.md#javascript-and-typescript-build-and-launch) ·
[JavaScript source](../bindings/node/examples/selection-callbacks.cjs) ·
[TypeScript source](../bindings/typescript/examples/selection_callbacks.ts)

## Named Dialog action activations

Check `app.supports_dialog_action_notifications()` before opting in with
`app.poll_dialog_action_notification_v1()`. It returns one copied
`ValueNotificationV1 | DialogActionNotificationV1` record or `undefined` when
the queue is empty. The capability requires a matching addon, V1 wire layout
and advertised Dialog action category. Unavailable calls fail before consuming
a record. The manual poll enables the new category and the supported scalar,
text and selection categories. The value poll and Attachment component poll
keep their original result types and project named Footer Buttons as ordinary
activations.

A `kind: 'dialog-action'` record carries `role` (`confirm`, `cancel` or
`close`), frozen `dialogHandle` and optional live `dialog`. Its `node` is the
activating Button. `source` and `eventIndex` are separately optional, and zero
is a valid index. Exact copied frame and handle data survive app disposal.
The close result is delivered separately. [Runnable reports examples](DIALOG_COMPOSITION.md#read-named-footer-actions-in-javascript-and-typescript)

Use `step_only()` with the manual poll. All reads consume one shared FIFO.
For callback dispatch, register `on_dialog_action` on the named Footer Button.
It takes precedence over `on_click` for that activation.

The Node fixture drives actual pointer and keyboard input, multiple activations,
disabled Footer and removal. The Linux protocol fixture checks isolated wire
conversion and validation, including optional source and index independently.
Configure with `-DCUI_NODE_DIALOG_ACTION_LEGACY_LIBRARY=/path/to/libcui_bridge.so`
to include the compatibility case with an actual older composed Dialog
provider. The focused Node CTest set is `^node_dialog_action_notifications`.

## Built-in Dialog close causes

Use `app.supports_dialog_close_notifications()` to check the addon, V1
layout and advertised close category. After `step_only()`, call
`app.poll_dialog_notification_v1()` for one immutable
`DialogCloseNotificationV1`, named Footer action, or ordinary value record.
An empty queue returns `undefined`. The poll requests the named action
category when available. A missing capability fails before consuming an event.

A `dialog-close` has a typed `cause` (`confirm`, `cancel`, `close-icon`,
`escape`, `outside-press` or `request`), the existing `result`, and optionally
a live owner in `node`. The copied frame is an exact `bigint`. Optional
`source` and `eventIndex` can be absent independently. Owner closes after
named Footer activation still use the ordinary `surface-close` view.
[Runnable Reports workspace](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-javascript-and-typescript)

Register `on_close_notification` to handle either close variant through
`step()` or `run()`. Pass `null` to restore `on_close`. The typed handler and
manual poll use identical copied payloads and share one queue.
[Typed callback examples](DIALOG_COMPOSITION.md#use-typed-callbacks-in-javascript-and-typescript)

The headless Node suite checks real keyboard and pointer dismissal,
programmatic requests, named action order and callback delivery. It also
validates type narrowing, optional fields and malformed records. Run
`^node_dialog_close_notifications` after building `cui_node_bindings` and, on
Linux, `cui_node_dialog_close_provider`. Set
`-DCUI_NODE_DIALOG_CLOSE_LEGACY_LIBRARY=/path/to/libcui_bridge.so` to include a
real provider with named actions and without built-in close evidence.

## Accordion and Collapsible expansion

`app.supports_disclosure_change_notifications()` probes the addon and bridge
before registering an Accordion or Collapsible owner handler with
`on_disclosure_change`. The typed snapshot carries the affected Item or
Collapsible, the owner, previous and final expanded values, and available
input evidence. The interaction poll returns the same `'disclosure-change'`
variant when advertised. [JavaScript and TypeScript examples](DISCLOSURE_EVENTS.md#handle-expansion-in-javascript-and-typescript)

## Handle DataTable interactions

After checking `app.supports_data_table_interactions()`, provide a matrix and
register `table.on_data_table_interaction(handler)`. This enables capture for
the table. The handler runs after the step during `app.step()` or after paint
during `app.run()`. The receiver and `event.node` are the originating DataTable.

```typescript
import {data_table} from '@cui/native';

const inbox = data_table('inbox')
  .table_data(['Subject'], [['Design feedback']], [80])
  .on_data_table_interaction(function (event) {
    switch (event.reason) {
      case 'activate':
        console.log('Open message', event.rowKey);
        break;
      case 'context':
        console.log('Context request', event.area, event.rowKey, event.column);
        break;
    }
  });
```

TypeScript narrows `DataTableInteractionNotificationV1` by `reason`.
Selection and sort have phase `'change'` and carry the previous and applied
values. Cell invocation has phase `'activate'`, including repeat invocations.
A secondary press has phase `'request'` and identifies a cell or column header.
Columns are one-based. A zero column or row key denotes absence. Frozen
records include optional `source` and `eventIndex`, and an exact `bigint` frame.
An owning app decides whether to sort its data or show a context menu.

For manual polling, call `table.capture_data_table_interactions()`, submit
with `app.step_only()`, and drain `app.poll_interaction_notification_v1()`.
Clearing the handler with `null` leaves capture enabled for manual polling.
Passing `false` to the capture method stops future exact records. Matrix
replacement preserves capture. Existing `on_change` callbacks keep receiving
selection and sort summaries. Choose one observation path for each side effect.
Ordinary polls skip exact records while draining the shared FIFO.
[Capacity and compatibility](BRIDGE_COMPONENTS.md#observe-each-datatable-interaction-in-c)

The [runnable inbox](../bindings/node/examples/data-table-interactions.cjs)
sorts keyed messages and displays the activated subject or context target.
Run it headlessly from the standalone Node build.

```sh
cmake -S bindings/node -B build-node -DCUI_BUILD_NATIVE=OFF
cmake --build build-node --target cui_node_bindings
node bindings/node/examples/data-table-interactions.cjs
```

To open the interactive window, configure with `-DCUI_BUILD_NATIVE=ON` and
pass a font path to the example. See the platform dependencies in the
[native binding guide](BINDING_NATIVE_RUN.md).

```sh
node bindings/node/examples/data-table-interactions.cjs /path/to/Inter-Regular.ttf
```

## Resize and reorder DataTable columns

Set one layout per source column after setting the matrix. TypeScript
narrows the frozen column record by `reason`. The inbox example updates a
status label in its after-step handler.

```typescript
inbox.configure_table_columns([
  {width: 220, minimum: 120, maximum: 360, resizable: true, movable: true},
]).on_data_table_column_event(event => {
  if (event.reason === 'width') console.log('Column width', event.column, event.width);
  else console.log('Column position', event.column, event.index);
});
```

Use `app.supports_data_table_columns()` to check layout and readback.
`app.supports_data_table_column_events()` checks the independent capture
and decode capability. Read `inbox.table_column_layout(0)` after mounting.
It exposes the applied `layout` and zero-based `displayIndex`. The event's
`column` is the stable one-based source key. Same-column-count keyed
refreshes preserve width and order. Pass `null` to the layout setter to
restore defaults. Layout setters are silent.

For manual polling, enable `capture_data_table_column_events()`, call
`app.step_only()`, and read `app.poll_interaction_notification_v1()`.
The column events share the queue with source selection, sort and cell
events. Clearing the handler with `null` leaves capture enabled. Passing
`false` to the capture method stops future records.
[C layout and queue contract](BRIDGE_COMPONENTS.md#resize-and-reorder-retained-datatable-columns-in-c)

## Pin DataTable columns

Pin a leading prefix in display order. The rest of the table scrolls
horizontally. Same-count keyed refreshes preserve the pins. A positional
replacement or changed column count clears them.

```javascript
const inbox = data_table('inbox')
  .table_data(['Subject', 'Status'], [['Release notes', 'Ready']], [101])
  .visual_size(168, 160);
if (app.supports_data_table_column_pinning()) inbox.pin_table_columns(1);
app.mount(column().children(inbox)).step_only();
```

Use `inbox.table_pinned_column_count()` after mounting. The same methods
and numeric count are available in TypeScript. Pass zero to unpin.

[Pinning and viewport behavior](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c)

## Show DataTable loading

On a DataTable with a bound matrix, call `table.table_loading()` before mounting
or between steps. `app.supports_data_table_loading()` checks the optional
provider API. Apply an accepted completion on the UI thread in JavaScript or
TypeScript.

```js
table.table_data(['Subject', 'Status'], [['Release notes', 'Ready']], [11])
  .table_loading(false);
```

The flag survives data replacement and pauses paging while set. [Loading and paging contract](BRIDGE_COMPONENTS.md#show-a-retained-datatable-loading-state)

## Enable DataTable row headers

Enable the numbered leading band on a bound matrix. The bound callback
receives a frozen record after step. TypeScript narrows the record by
`reason`.

```typescript
if (app.supports_data_table_row_headers() && app.supports_data_table_row_header_events()) {
  inbox.configure_table_row_headers(true, 48).on_data_table_row_header_event(event => {
    if (event.reason === 'activate') console.log('Open row', event.rowKey);
    else console.log('Show row menu', event.rowKey);
  });
}
```

Omit the width or pass zero for the default 40 logical pixels. Read
`table_row_header_bounds(rowKey)` after a completed step for the mounted
rectangle. Keyed refreshes preserve the setting. Row mode enables header
selection. Cell and Column modes keep the app's existing selection policy.

Use `capture_data_table_row_header_events()` and
`app.poll_interaction_notification_v1()` for manual draining after
`app.step_only()`. Passing `null` to the handler setter keeps capture enabled.
Pass `false` to the capture method to stop future records. The runnable inbox
shows stable-key invocation and uses the same band to select a range in
`--multi` mode. [Node inbox](../bindings/node/examples/data-table-interactions.cjs)

## Select and archive several DataTable rows

Supply stable row keys, choose a selection mode, and configure a positive
capacity. Read or replace the live set independently of notification capture.

```typescript
import {data_table, label} from '@cui/native';

const status = label('Choose messages');
const inbox = data_table('inbox')
  .table_data(['Subject'], [['Design feedback'], ['Release notes']], [31, 80])
  .selection_mode('row')
  .configure_table_multi_selection(32)
  .replace_table_selection_set([{rowKey: 31, column: 0}])
  .on_data_table_selection_set(event => {
    status.label(`${event.value.length} messages selected`);
  });
```

Probe `app.supports_data_table_multi_selection()` for state management and
`app.supports_data_table_selection_set_events()` for exact observation. Row
pairs use `column: 0`. Column pairs use `rowKey: 0` and a one-based source
column. Cell pairs have both fields set. `inbox.table_selection_set()` returns
a frozen copy in unspecified order. `replace_table_selection_set` is silent
and makes the last pair the anchor for the next range. Pass an empty array
to clear the set or configure capacity zero to return to single selection.
A keyed refresh with the same column count keeps surviving pairs.

Event snapshots contain frozen `previous` and `value` pairs in source-key
order, the `previousPrimary` and `primary` pairs, and input source and
event index when available. Ctrl or Command toggles a pair and Shift extends a
range. For manual delivery use `capture_data_table_selection_sets()`,
`app.step_only()`, and `app.poll_interaction_notification_v1()`. The
callback and poll consume the same queue. Clear a callback with `null` and
pass `false` to the capture method to stop creating new exact records.

After building the Node addon, run the inbox headlessly. Add a font path
to open the native example on an SDL-enabled provider.

```sh
node bindings/node/examples/data-table-interactions.cjs --multi
```

[Runnable inbox](../bindings/node/examples/data-table-interactions.cjs) ·
[C selection and queue contract](BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c)

## Validation and reproduction

`bindings/node/test/value-notifications-v1.test.cjs` uses actual queued input for
NumberInput, Input and RadioGroup, old/new FIFO, setter silence, payload copies and
removed/reused selection generations. Run it again with `CUI_EXPECT_OLD=1` and an
addon linked to an actual initial-V1 library to prove unavailable value polling does
not drain its queued text. Legacy notification/binding/component tests also pass.

The separate Linux interposition fixture is **synthetic protocol evidence**, not UI
input. It checks unknown capability filtering, partial exports, layout failure,
malformed kind/tag/flags/UTF-8/NUL, retry limits, an 8192-byte copy and uint64 extremes.
The Node CMake project registers the real-queue and Linux protocol cases:

```sh
cmake -S bindings/node -B build-node -DCUI_BUILD_NATIVE=OFF
cmake --build build-node --target cui_node_bindings cui_value_notification_fixture
python scripts/test_local.py --build-dir build-node -R '^node_value_notifications'
```

To include actual old-library and missing-symbol cases, configure with
`-DCUI_NODE_VALUE_OLD_LIBRARY=/absolute/path/to/older/libcui_bridge.so` and also
build `cui_node_old_value_bindings` and `cui_value_notification_missing_fixture`.
These cases are not registered without an explicitly supplied old library.
The synthetic provider is test-only and never adds hooks to the production addon.

For an external compatibility harness, compile the addon and fixture manually:

```sh
# Set bridge_dir to the directory containing the desired libcui_bridge.so.
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -fPIC -shared \
  -Iinclude -I/usr/include/node bindings/node/addon.c \
  -L"$bridge_dir" -lcui_bridge -Wl,-rpath,"$bridge_dir" -o "$build_dir/cui.node"
cc -std=c11 -Wall -Wextra -Wpedantic -Werror -fPIC -shared -Iinclude \
  bindings/node/test/value-notifications-provider.c -o "$build_dir/provider.so"
# Compile again with -DCUI_VALUE_FIXTURE_MISSING for the partial-export case.
```

Register Node invocations in an external CTest harness with `CUI_NODE_ADDON` selecting
the addon. For each protocol mode set `LD_PRELOAD` to the fixture and
`CUI_VALUE_FIXTURE` to `edges`, `capacity`, `size`, `unavailable`, `missing`, `limit`,
`zero`, `repeat`, `tag`, `kind`, `utf8`, `nul` or `flags`; run
`value-notifications-protocol.test.cjs` in a fresh process. The `missing` fixture must
use the missing-export build and an actual older bridge library, so the real library
cannot supply the omitted symbol. Run native CTest only through
`python scripts/test_local.py --build-dir "$build_dir"` (private Xvfb).

Both old and new type fixtures compile with pinned TypeScript 5.8.3:

```sh
npm exec --yes --package typescript@5.8.3 -- tsc --noEmit --strict \
  --target ES2022 --module NodeNext --moduleResolution NodeNext \
  bindings/node/test/notifications-v1.types.ts \
  bindings/node/test/value-notifications-v1.types.ts
```

Go/Rust value wrappers and generated package/SDK publication are separate integration
work. Generated `index.d.cts` continues to re-export the canonical TypeScript file.

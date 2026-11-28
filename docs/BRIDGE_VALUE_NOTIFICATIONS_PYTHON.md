# Python owning bridge value notifications

`App.poll_value_notifications_v1()` is an explicit manual drain of the [C value notification queue](BRIDGE_VALUE_NOTIFICATIONS.md). It yields frozen owning values without invoking callbacks. Existing `poll_notifications_v1()`, `poll_events()`, `step()`, `run()` and `dispatch()` retain their behavior. All poll/dispatch paths consume successive records from the **same queue**; they do not broadcast copies.

```python
from cui_bridge import (
    App, column, input, TextChangeNotificationV1,
    ScalarChangeNotificationV1, SelectionChangeNotificationV1,
)

with App() as app:
    field = input("message", "")
    app.mount(column().children(field))
    app.step()  # submit; Python dispatch remains explicit
    # After later input/steps, own the queue drain:
    for event in app.poll_value_notifications_v1():
        if isinstance(event, TextChangeNotificationV1):
            print(event.text)
        elif isinstance(event, ScalarChangeNotificationV1):
            print(event.value)
        elif isinstance(event, SelectionChangeNotificationV1):
            print(event.selected_handle)
```

The additive `ValueNotificationV1` type includes the existing notification classes and three new frozen dataclasses. Shared fields remain `handle`, optional origin `node`, exact integer `frame_sequence`, `has_frame`, `node_kind` and frozen complete `legacy` snapshot.

| New class / `kind` | Owning fields | C allowlist |
| --- | --- | --- |
| `ScalarChangeNotificationV1` / `scalar-change` | `value: float`, copied binary64 | Slider, NumberInput, Rating, Pagination. Float-based controls retain their actual float precision; NumberInput retains stored double. |
| `TextChangeNotificationV1` / `text-change` | `text: str`, copied and decoded UTF-8 | Plain Input, Textarea, Editor, InputGroup only. |
| `SelectionChangeNotificationV1` / `selection-change` | `selected_handle: tuple[int,int]`, optional `selected_node` | RadioGroup, Tabs, Select, List, Stepper only. |

Selection handles retain full uint32 slot/generation identity, including a stale historical selection. `selected_node` is resolved only by that exact pair from the current Python registry; slot reuse cannot resolve to another generation. It is a live Widget reference, not independent node ownership, and can later become disposed. The handle, scalar, text and complete legacy snapshot remain usable after later frames and app destruction. Frozen records do not freeze referenced Widgets. Python currently has no public per-node remove API; the stale-generation test explicitly uses the C fixture boundary and updates the test registry.

Existing activation, boolean, table, surface-close and Legacy classes are also returned by the new method. Combobox query/selection, Menu/Dropdown commands and unaudited families retain Legacy records. Typed values reflect existing aggregate enqueue behavior, not direct C's per-event facade semantics or new submit/commit events. The C allowlist and its secure-text limitations remain authoritative: the bridge exposes plain edit text and does not inherit direct C Input facade password redaction. The typed callbacks below observe existing applied changes.

## Negotiation, errors and lifetime

The generator resolves optional V1 size/version and value-category/poll symbols before reading any queue record. It requests only the intersection of compiled-known SCALAR/TEXT/SELECTION bits and the library's advertised bits; unknown advertised bits are never enabled. An older library lacking symbols, or a library advertising no known value category, raises an explicit `BridgeError` without draining through an old poll. Existing old APIs remain usable. A native V1 layout/version mismatch likewise fails before polling. Existing `poll_notifications_v1()` continues receiving newly captured values as complete Legacy snapshots from the old C symbol.

Text starts with4097 bytes including NUL and retries once for a strictly larger requested capacity, at most1MiB including NUL. Oversized, zero/non-increasing or repeated capacity responses raise `BridgeError`; no truncation occurs. C CAPACITY leaves the live record queued; allocation failures propagate. Invalid size/version/flags/frame presence, inconsistent legacy metadata, missing NUL/invalid UTF-8, unsupported tag/kind/category or malformed typed values raise protocol errors. A decode error follows a successful consuming C poll and does not restore that record. No fallback or replay is attempted.

Payloads are notifications of applied bridge behavior. Reading a record does not invoke its Widget callback. `dispatch()` consumes only the records still queued and selects one handler for each record. The borrowed C text is copied into Python strings before yielding; result reads do not reference a mutable C text buffer.

## Handle applied numeric changes

Use `on_scalar_change` on Slider, NumberInput, Rating or Pagination to
receive a frozen `ScalarChangeNotificationV1` during `dispatch()` after
`step()`. The record owns the applied `value` and its captured metadata.
Float-based controls retain their native precision. NumberInput keeps its
stored double. The callback runs once for each aggregate Change queued by
the existing reducer and provides no per-edit or gesture phase information.

```python
from cui_bridge import App, column, label, number_input

with App() as app:
    summary = label("2 items")
    quantity = number_input("quantity", "Quantity").range(1, 100).value(2)
    quantity.on_scalar_change(lambda event: summary.label(f"{event.value:g} items"))
    app.mount(column().children(quantity, summary))
    app.step()
    # After later input and step(), dispatch delivers the applied value.
    app.dispatch()
```

Call `app.supports_scalar_change_callbacks()` to check the provider.
Registration on a mounted widget and mounting a preconfigured handler
require the SCALAR capability. Older providers can still dispatch ordinary
`on_change`. A registered handler receives each matching record in place of
ordinary Change. Pass `None` to restore ordinary Change on later records.
The category set is chosen at the start of dispatch. If a callback enables
a previously inactive category, the next dispatch uses it.

Keep side effects in one path. Manual polling consumes a record from the
same queue without invoking its handler. Value setters are silent. A Settings
page reset can enqueue a change for a NumberInput restored to its default.
A reset invoked between frames reports `has_frame=False`.
Handlers are released when cleared, when their widget is removed or when
the app closes. A saved snapshot keeps its copied value after removal or
close. The handler observes a value that has already changed. SliderModel
uses its own controlled request and receipt API.
[SliderModel guide](PYTHON_SLIDER_MODEL.md)

The numeric path keeps the ordinary 4097-byte bound during dispatch.
Manual polling can retry an oversized record within its documented limit.
Run the order preview with the bridge library configured for your Python
environment. Omitting the font exercises its controls headlessly. Passing
a font opens a native SDL window.

```sh
PYTHONPATH=bindings/python python bindings/python/examples/scalar_callbacks.py
PYTHONPATH=bindings/python python bindings/python/examples/scalar_callbacks.py /path/to/font.ttf
```

[Python bridge setup](BINDING_BUILDERS.md#python-build-and-launch) ·
[Order preview source](../bindings/python/examples/scalar_callbacks.py)

## Handle applied text changes

Use `on_text_change` on Input, Textarea, Editor or InputGroup to receive a
frozen `TextChangeNotificationV1` during dispatch after step. Its `text`
contains the final plain text for that submission. The same step can contain
multiple edits. A Settings Input field also reports its existing reset record.
A reset between frames has `has_frame=False`, and repeated resets can report
the same text. Direct text setters are silent.

```python
from cui_bridge import App, column, input, label

with App() as app:
    summary = label("Untitled release")
    title = input("title").placeholder("Release title")
    if app.supports_text_change_callbacks():
        title.on_text_change(lambda event: summary.label(event.text or "Untitled release"))
    else:
        title.on_change(lambda event: summary.label(event.text or "Untitled release"))
    app.mount(column().children(title, summary))
    app.step()
    # In an app loop, dispatch after each subsequent step.
    app.dispatch()
```

A typed handler takes the place of ordinary Change for its record. Pass
`None` to restore ordinary Change on subsequent records. Dispatch captures the
enabled categories at entry. Enabling a previously inactive category takes
effect on the next dispatch. Manual polling consumes the same record without
invoking any callback. Handle each side effect through one path.

The text is an owned Python string of up to 4096 UTF-8 bytes, including multiline
newlines where applicable. It remains available after removal or app shutdown.
The referenced widget follows normal widget lifetime. The callback observes
an applied value. Use [Submit](INPUT_SUBMIT.md) for each eligible Enter and
its captured keyboard evidence, including when Enter and edits share a step.

The release draft builds all four text controls and updates a summary from
their callbacks. Run it from the repository root with a configured bridge.
Pass a font to use the native SDL window, or run without one for the headless
input and preview checks.

```sh
PYTHONPATH=bindings/python python bindings/python/examples/text_callbacks.py
PYTHONPATH=bindings/python python bindings/python/examples/text_callbacks.py /path/to/font.ttf
```

[Python bridge setup](BINDING_BUILDERS.md#python-build-and-launch) ·
[Release draft source](../bindings/python/examples/text_callbacks.py)

## Handle applied selection

Register `on_selection_change` on a RadioGroup, Tabs, Select, List or Stepper
to receive a frozen `SelectionChangeNotificationV1` during dispatch after
step. Check `app.supports_selection_change_callbacks()` before registering
a handler if your app may load an older provider. Ordinary `on_change`
works on those providers.

```python
from cui_bridge import App, column, item, label, radio_group

with App() as app:
    staging = item("staging", "Staging")
    production = item("production", "Production")
    summary = label("Deploy to staging")
    environment = radio_group("environment").children(staging, production).select(staging)
    if app.supports_selection_change_callbacks():
        environment.on_selection_change(
            lambda event: summary.label("Deploy to production" if event.selected_node is production
                                        else "Deploy to staging"))
    app.mount(column().children(environment, summary))
    app.step()
    # After later input and step(), dispatch refreshes the summary.
    app.dispatch()
```

Pass `None` to restore ordinary Change on subsequent records. Dispatch
captures enabled categories at entry. A newly enabled category takes
effect on the next dispatch. The handler observes already applied state.
List can report the same Item again when the user activates it. One Select
submission that returns to its initial Item can be silent. Programmatic
selection setters are silent.

`selected_handle` preserves the captured slot and generation. `selected_node`
is the same live Item when it can still be resolved. A historical handle stays
available after removal even if `selected_node` is absent. Removal and app
shutdown release registered handlers. Manual polling consumes the same
record without invoking a callback. Use one delivery path for each side effect.

The deployment review uses RadioGroup, Select and Stepper to update its
summary. Run it from the repository root with a configured bridge. The
first command verifies the summary headlessly. The second opens an SDL window.

```sh
PYTHONPATH=bindings/python python bindings/python/examples/selection_callbacks.py
PYTHONPATH=bindings/python python bindings/python/examples/selection_callbacks.py /path/to/font.ttf
```

[Python bridge setup](BINDING_BUILDERS.md#python-build-and-launch) ·
[Deployment review source](../bindings/python/examples/selection_callbacks.py)

## Named Dialog action activations

`App.supports_dialog_action_notifications()` checks for the optional
`DIALOG_ACTION` category and matching V1 layout. On providers that support it,
`App.poll_dialog_action_notifications_v1()` enables that category together with
the advertised scalar, text and selection categories. It yields the usual
`ValueNotificationV1` members plus
`DialogActionNotificationV1` (`kind="dialog-action"`). An unavailable
category raises before polling, leaving pending records available to the
ordinary path.

Each frozen action record contains the activating Button handle, the full
`dialog_handle`, the optional live `dialog` reference, and the copied
`role` (`confirm`, `cancel` or `close`). `source` is `pointer`, `keyboard`,
`accessibility` or `None`. `event_index` is optional and can be zero. The
following Surface CLOSE carries the outcome. This poll also keeps the ordinary
Surface projection for built-in dismissals.

Use this poll in a manual frame loop or register the Button's
`on_dialog_action` handler for post-step dispatch. Existing value and initial
V1 polls still see the Button as an ordinary activation. All paths drain one
FIFO. The [composition guide](DIALOG_COMPOSITION.md#use-typed-callbacks-in-python)
shows the callback example. The
[headless fixture](../bindings/python/test_dialog_action_notifications.py)
exercises repeated actions, keyboard, removal and an older provider when
configured with `CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY`.

## Built-in Dialog close causes

`App.supports_dialog_close_notifications()` checks for the opt-in
`DIALOG_CLOSE` category and the V1 layout. After stepping, use
`App.poll_dialog_notifications_v1()` to read frozen
`DialogCloseNotificationV1` records. The poll also enables advertised
named Footer activations and ordinary value categories.

A `dialog-close` record carries the copied owner handle, frame, result and
`DialogCloseCause`. The optional `node` can resolve to a live owner.
`source` and `event_index` are independently optional. A programmatic
request carries neither. An unavailable category raises before the poll
consumes any event. Register `on_close_notification` for this typed close or a
generic `SurfaceCloseNotificationV1` in post-step dispatch. Use ordinary
`on_close` to keep the legacy `Event`. See the
[Reports workspace example](DIALOG_COMPOSITION.md#use-typed-callbacks-in-python).

The [headless fixture](../bindings/python/test_dialog_close_notifications.py)
exercises Escape, outside press, programmatic requests, named Footer ordering,
unchanged callbacks and synthetic protocol validation. Set
`CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY` to a pre-cause provider that supports named
actions to exercise live compatibility.

## Accordion and Collapsible expansion

`App.supports_disclosure_change_notifications()` checks the DISCLOSURE
category and V1 layout. An Accordion or Collapsible can register
`on_disclosure_change`. The handler receives an owned
`DisclosureChangeNotificationV1` with the retained owner, affected node,
previous and final expanded values, and available input evidence. The
same record is available in `poll_interaction_notifications_v1()`.
[Expansion handler and runnable example](DISCLOSURE_EVENTS.md#handle-expansion-in-python)

## Handle DataTable interactions

Use a bridge with `app.supports_data_table_interactions()` and provide a matrix
with column headers. Register `table.on_data_table_interaction(handler)` to
enable capture and receive each record after `app.step()` when `app.dispatch()`
drains the queue. The native `app.run()` loop dispatches after painting.

```python
from cui_bridge import DataTableActivationNotificationV1, data_table

def open_message(event):
    if isinstance(event, DataTableActivationNotificationV1):
        print("Open message", event.row_key)

messages = (
    data_table("inbox")
    .table_data(["Subject"], [["Design feedback"]], row_keys=[80])
    .on_data_table_interaction(open_message)
)
```

| Record | Meaning |
| --- | --- |
| `DataTableSelectionNotificationV1` | Previous and applied row key and column, with the selection mode. |
| `DataTableSortNotificationV1` | Previous and applied column and direction. The app owns the row order. |
| `DataTableActivationNotificationV1` | Invoked cell, including repeat invocation of the same cell. |
| `DataTableContextRequestV1` | A secondary press on a cell or column header. The app can open a context menu. |

Columns are one-based. Row key or column zero denotes absence. The frozen
records retain their copied values, optional input source and frame-local event
index after later updates. They carry a `reason` and a `phase` of `change`,
`activate` or `request`.

For manual polling, call `table.capture_data_table_interactions()` and drain
`app.poll_interaction_notifications_v1()` after step. Setting the handler to
`None` leaves capture enabled for manual polling. Pass `False` to the capture
method to stop future records. Successful matrix replacement preserves capture.
Existing `on_change` handlers still receive selection and sort summaries.
Use one path for each side effect. The typed poll exposes both views, and
ordinary polls skip the exact records while draining the same queue.
The [C queue contract](BRIDGE_COMPONENTS.md#observe-each-datatable-interaction-in-c)
covers capacity limits. A context request does not veto any applied change.

The [runnable inbox](../bindings/bridge/examples/data_table_interactions.py)
sorts the matrix using stable keys and shows the activated subject or context
target. Run the sample headlessly from a configured build.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target cui_bridge
python scripts/test_local.py --build-dir build -- -R '^bridge_python_data_table_interactions'
```

For a native SDL-enabled build, run the same example with a TrueType font path.
This opens an interactive application window.

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/bridge/examples/data_table_interactions.py --font /path/to/Inter-Regular.ttf
```

## Resize and reorder DataTable columns

Configure columns in source order after setting the matrix. The inbox
example shows the new width or position in a live status label.

```python
from cui_bridge import DataTableColumnLayout, DataTableColumnWidthNotificationV1

def column_change(event):
    if isinstance(event, DataTableColumnWidthNotificationV1):
        print("Column width", event.column, event.width)
    else:
        print("Column position", event.column, event.index)

messages.configure_table_columns([
    DataTableColumnLayout(220, minimum=120, maximum=360, resizable=True, movable=True),
]).on_data_table_column_event(column_change)
```

`app.supports_data_table_columns()` checks layout and readback.
`app.supports_data_table_column_events()` checks the independent capture
and decode capability. Use `messages.table_column_layout(0)` after mounting
to get the applied layout and zero-based `display_index`. The event's
`column` is the stable one-based source key. Keyed refreshes with the same
number of columns preserve width and order. Pass `None` to the layout setter
to restore defaults. Layout setters are silent.

To read exact changes yourself, call `capture_data_table_column_events()`
and drain `app.poll_interaction_notifications_v1()` after the step. The
shared queue also supports existing sort and selection events. Clearing the
handler with `None` leaves capture enabled. Pass `False` to the capture
method to stop future records. [C layout and queue contract](BRIDGE_COMPONENTS.md#resize-and-reorder-retained-datatable-columns-in-c)

## Pin DataTable columns

Pin a leading prefix in display order. The rest of the table scrolls
horizontally. Same-count keyed refreshes preserve the pins. A positional
replacement or changed column count clears them.

```python
from cui_bridge import App, column, data_table

with App(width=360, height=240) as app:
    inbox = (data_table("inbox")
             .table_data(["Subject", "Status"], [["Release notes", "Ready"]], row_keys=[101])
             .visual_size(168, 160))
    if app.supports_data_table_column_pinning():
        inbox.pin_table_columns(1)
    app.mount(column().children(inbox))
    app.step()
```

Use `inbox.table_pinned_column_count()` after mounting. Pass zero to clear
the pin, or leave it off when using an older provider.

[Pinning and viewport behavior](BRIDGE_COMPONENTS.md#pin-retained-datatable-columns-in-c)

## Show DataTable loading

After `table_data` binds column headers, call `table.table_loading()` before
mounting or between steps. Check `app.supports_data_table_loading()` for
optional provider support. On the UI thread, apply an accepted completion and
show the current matrix again.

```python
table.table_data(["Subject", "Status"], [["Release notes", "Ready"]], row_keys=[11])
table.table_loading(False)
```

The flag survives data replacement and pauses paging while set. [Loading and paging contract](BRIDGE_COMPONENTS.md#show-a-retained-datatable-loading-state)

## Enable DataTable row headers

With the matrix bound, enable the numbered leading band and register a
handler. The handler runs during `app.dispatch()` after step. Records carry
a stable row key and the available input evidence.

```python
def handle_row_header(event):
    if event.reason == "activate":
        print("Open row", event.row_key)
    else:
        print("Show row menu", event.row_key)

if app.supports_data_table_row_headers() and app.supports_data_table_row_header_events():
    messages.configure_table_row_headers(width=48).on_data_table_row_header_event(handle_row_header)
```

Omit `width` to use the default 40 logical pixels. Use
`table_row_header_bounds(row_key)` after mounting and completing a step to
read the current mounted geometry. Keyed refreshes preserve the setting.
The same band selects rows in Row mode. In Cell and Column modes the
application's selection stays in its chosen mode.

For manual polling, use `capture_data_table_row_header_events()` and drain
`app.poll_interaction_notifications_v1()` after stepping. Clearing the handler
with `None` keeps capture enabled. Passing `False` to the capture method stops
future records. The runnable Python inbox verifies opening a row by key and
uses the same headers for selecting a range in `--multi` mode.
[Python inbox](../bindings/bridge/examples/data_table_interactions.py)

## Select and archive several DataTable rows

Configure a selection capacity after binding the matrix. The builder supports
row, column and cell selection. Shift extends the range. Ctrl or Cmd toggles
a member. This example preselects one row by key and updates its count after
each user action.

```python
from cui_bridge import DataTableSelectionPair, column, data_table, label

count = label("1 selected", key="selected-count")
messages = (
    data_table("messages")
    .table_data(["Subject"], [["Release notes"], ["Inbox cleanup"]], row_keys=[31, 11])
    .configure_table_multi_selection(64)
    .replace_table_selection_set([DataTableSelectionPair(31)])
    .on_data_table_selection_set(lambda event: count.label(f"{len(event.value)} selected"))
)
app.mount(column().children(messages, count))
```

Call `app.supports_data_table_multi_selection()` for configuration,
replacement and readback. Check `app.supports_data_table_selection_set_events()`
separately before using exact event capture. Older providers retain the
ordinary single-selection API. With a compatible provider, make the choice
per table. A capacity of zero restores single selection and stops set capture.

Read the live set with `messages.table_selection_set()`. A row pair contains
a row key and column zero. A column pair has row key zero and a one-based
source column. Cell pairs carry both. Replacements accept distinct bound
pairs and copy them when called. The last supplied pair becomes the primary
and range anchor. An empty replacement clears the set. Setters produce no
selection notifications. Same-column-count keyed refreshes preserve surviving
members, while positional refreshes and changes to selection mode or column
count clear them.

Use `app.dispatch()` after `step()` to invoke the registered handler.
Alternatively, enable capture with `capture_data_table_selection_sets()` and
drain `app.poll_interaction_notifications_v1()`. A
`DataTableSelectionSetNotificationV1` carries frozen `previous` and `value`
tuples sorted by source keys, the previous and applied primary pairs, the
mode, and available input evidence. Those values remain valid after refresh
or app close. The primary can be outside the set after a toggle. Passing
`None` to the handler setter leaves capture enabled. Passing `False` to the
capture setter stops new snapshots. Pending snapshots can still be read.

ButtonGroup, table events and aggregate changes share the same queue. Pick
callback dispatch or manual polling for each notification. Ordinary
`poll_events()` skips exact DataTable set records. Use a single handler for
each side effect if also observing the existing aggregate `on_change`.

The runnable inbox checks sorting, Shift selection and bulk archive headlessly.
Add `--font /path/to/Inter-Regular.ttf` to open the interactive demo on an
SDL-enabled build.

```sh
cmake --build build --target cui_bridge
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/bridge/examples/data_table_interactions.py --multi
```

[Runnable Python inbox](../bindings/bridge/examples/data_table_interactions.py) ·
[C selection and queue contract](BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c)

## Tests and compatibility

[The new Python fixture](../bindings/python/test_value_notifications_v1.py) covers real NumberInput key mutation beyond float precision, copied UTF-8, selection/live and historical generations, old/new shared draining, existing boolean/table views, immutable fields and snapshots surviving app close. Its synthetic Python protocol provider separately checks exact UINT64_MAX frames/uint32 handles, compiled-known capability masking, wrong layout, malformed typed output, large retry and capacity limits. These are conversion/protocol tests, not fabricated UI input evidence. Existing initial V1 and legacy Python suites remain required.

The real old-library case requires `CUI_BRIDGE_OLD_LIBRARY` pointing to an actual initial-V1 library without value symbols. It queues text there, proves the new method reports unavailable, and then retrieves the same bytes through old V1 polling. Without this explicit library the old-library case skips; it must not be counted as proved merely by the synthetic provider.

Adjacent NumberInput and Input composition is also exercised through real input.
A renderer identity collision exposed during this work is fixed; regression tests
cover both ordinary and focused fields without changing public viewport IDs.

Native validation uses `python scripts/test_local.py --build-dir build`; the Python bridge backend is `none` for these fixtures. CTest registers the fixture as `bridge_python_value_notifications`; set the explicit old-library environment variable to include its compatibility case. No other language value wrapper is implemented by this change.

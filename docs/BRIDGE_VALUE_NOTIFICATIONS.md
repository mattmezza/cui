# Bridge value notification views (V1)

The C-only `cui_bridge_poll_value_notification_v1` opts into scalar, plain-text and selected-handle views on the **existing shared notification queue**. It preserves the shipped V1 layout, ABI version, size/version queries, old polling functions and dispatch timing. [Initial V1 notifications](BRIDGE_NOTIFICATIONS.md) still define ownership and queue behavior. This API reports existing applied bridge mutations; it is not a direct-C facade, controlled request, callback registration or synchronous foreign veto.

```c
#include <cui/cui_bridge.h>

static cui_bridge_status next_scalar(cui_bridge_app *app,
                                     cui_bridge_notification_v1 *out,
                                     char *text, uint32_t capacity,
                                     uint32_t *required) {
    if (!(cui_bridge_notification_versions() & 1u) ||
        cui_bridge_notification_v1_size() != sizeof(*out) ||
        !(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_SCALAR_V1))
        return CUI_BRIDGE_INVALID_STATE;
    return cui_bridge_poll_value_notification_v1(app, sizeof(*out),
        CUI_BRIDGE_VALUE_SCALAR_V1, out, text, capacity, required);
}
```

Dynamic consumers resolve the two optional symbols before calling them. With an older library, retain old APIs or report the capability as unavailable while leaving the queue intact. The category query advertises SCALAR, TEXT, SELECTION, ATTACHMENT_ACTION, DIALOG_ACTION, DIALOG_CLOSE, COMBOBOX, MENU_COMMAND, DATE, TIME, COLOR_RGBA, COMMAND, TREE, TREE_ACTIVATION, INPUT_SUBMIT and DISCLOSURE. Each bit is `1u << payload_tag`. Request only categories understood by your decoder. Attachment emits ACTIVATE with a typed action and optional evidence. Owning value polling is available in [Python](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md), [JavaScript and TypeScript](BRIDGE_VALUE_NOTIFICATIONS_JS.md), [Go](BRIDGE_VALUE_NOTIFICATIONS_GO.md) and [Rust](BRIDGE_VALUE_NOTIFICATIONS_RUST.md). Rust static builds use the paired SDK and dynamic builds negotiate exports. Existing V1 manual methods retain their initial typed allowlist. The component polls take the same events with typed Attachment actions enabled. Bundled Go and Rust SDK source snapshots include the C API. [Attachment actions](ATTACHMENT_EVENTS.md#retained-actions)

Retained C clients can also negotiate `DATA_TABLE_INTERACTION` and enable its
producer per DataTable. This category publishes individual selection, sort,
cell activation and context request records with available input evidence.
Python, JavaScript, TypeScript, Go and Rust expose the exact records and
retain the existing summary.
[C inbox](BRIDGE_COMPONENTS.md#observe-each-datatable-interaction-in-c) ·
[Python inbox](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-datatable-interactions) ·
[JavaScript and TypeScript inbox](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-datatable-interactions) ·
[Go inbox](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-datatable-interactions) ·
[Rust inbox](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-datatable-interactions)

Retained C can independently enable and negotiate `DATA_TABLE_GEOMETRY` for
applied column widths and moves. The records have no text and share the
same bounded queue, with one record for each applied change. Legacy polls
and masks without this bit skip these records. Python, JavaScript,
TypeScript, Go and Rust provide column configuration, readback and owning records.
[C](BRIDGE_COMPONENTS.md#resize-and-reorder-retained-datatable-columns-in-c) ·
[Python](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#resize-and-reorder-datatable-columns) ·
[JavaScript and TypeScript](BRIDGE_VALUE_NOTIFICATIONS_JS.md#resize-and-reorder-datatable-columns) ·
[Go](BRIDGE_VALUE_NOTIFICATIONS_GO.md#resize-and-reorder-datatable-columns) ·
[Rust](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#resize-and-reorder-datatable-columns)

Retained C can negotiate `CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1` and
independently capture numbered row-header ACTIVATE and context REQUEST records.
The fixed-size payload copies the stable row key and available input evidence.
The value and collection polls both support it. Older polls and masks skip
these records. The C ABI remains the same size. All five language bindings
expose their own copied records and owner callbacks.
[Retained C row headers](BRIDGE_COMPONENTS.md#enable-retained-datatable-row-headers-in-c) ·
[Python](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#enable-datatable-row-headers) ·
[JavaScript and TypeScript](BRIDGE_VALUE_NOTIFICATIONS_JS.md#enable-datatable-row-headers) ·
[Go](BRIDGE_VALUE_NOTIFICATIONS_GO.md#enable-datatable-row-headers) ·
[Rust](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#enable-datatable-row-headers)

For retained C multi-selection, the collection poll adds
`CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1` and copies both sets into
caller-owned buffers. That category is available through the collection poll
export. The original V1 capability mask and polling layout retain their
existing categories. The collection poll also reads ButtonGroup snapshots
from the same FIFO. Python, JavaScript, TypeScript, Go and Rust expose both through
their shared typed poll and dispatch a DataTable set callback after step.
[Python multi-selection](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#select-and-archive-several-datatable-rows) ·
[JavaScript and TypeScript multi-selection](BRIDGE_VALUE_NOTIFICATIONS_JS.md#select-and-archive-several-datatable-rows) ·
[Go multi-selection](BRIDGE_VALUE_NOTIFICATIONS_GO.md#select-and-archive-several-datatable-rows) ·
[Rust multi-selection](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#select-and-archive-several-datatable-rows) ·
[DataTable multi-selection guide](BRIDGE_COMPONENTS.md#select-multiple-retained-datatable-rows-or-cells-in-c)

## Complete scalar producer allowlist

All five language builders can also dispatch these snapshots to a
typed owner handler. [Python order preview](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-numeric-changes) ·
[JavaScript and TypeScript order previews](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-numeric-changes) ·
[Go order preview](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-numeric-changes) ·
[Rust order preview](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-numeric-changes)

| Existing bridge producer | New opt-in payload | Precision and event boundary |
| --- | --- | --- |
| Slider | CHANGE / SCALAR | Existing local float is promoted to stored double; no precision beyond the actual float interaction is invented. |
| NumberInput | CHANGE / SCALAR | Stored double copied directly after existing aggregate `result.changed`; numeric draft text is not a text event. |
| Rating | CHANGE / SCALAR | Existing float value promoted to double. |
| Pagination | CHANGE / SCALAR | Existing page stored as model double; not an arbitrary integer/ID transport. |

Read `payload.scalar_value` only for SCALAR. The full `legacy` snapshot is retained, including the same double in `legacy.value`, checked/raw fields, historical selected handle, frame and text length. Typed values are captured beside those fields at enqueue, before later model mutation. Poll does not parse JSON or query current node state. Existing component aggregate counts, input ordering and render traversal stay unchanged; this does not add per-edit/per-input multiplicity or COMMIT/SUBMIT notifications. Programmatic setters and render-only Progress do not acquire notification producers.

Initial CLICK/BOOLEAN/TABLE/SURFACE tags retain their original projection. Selection composites outside the allowlist retain LEGACY. Menu commands, ComboBox and picker changes have their own opt-in categories below.

## Complete plain-text producer allowlist

Input, Textarea, Editor and InputGroup expose CHANGE / TEXT on their existing
Change records. Regular field editing can aggregate multiple edits into one
final text snapshot per submission. Read the complete UTF-8 bytes from the
separate caller buffer using `text_length`. The legacy length describes the
same copied bytes. Input buffers hold up to 4096 bytes plus NUL. Edit ranges,
selection, commit and submission have separate contracts. InputGroup addon
Click keeps its own origin and order.

For plain fields, text classification occurs only after the enqueue copy
succeeds. A later setter changes the model without rewriting queued bytes or
producing an event of its own. Old V1 and unrequested TEXT masks return the
complete plain text as LEGACY. OTP, Speech and TextView remain LEGACY.

Settings Input uses the same text projection for its existing field Change.
A successful Settings reset can queue the restored text even when it already
matches the stored value. A reset between frames has no frame flag.

All five language builders support optional post-step owner callbacks for the
four text producers. Retained C uses manual TEXT polling.
[Python release draft](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-text-changes) ·
[JavaScript and TypeScript release drafts](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-text-changes) ·
[Go release draft](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-text-changes) ·
[Rust release draft](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-text-changes)

The portable key queue supports Backspace, Delete and Ctrl+A. An empty copied string requires one byte for NUL.

## Input and InputGroup submission

Retained C and all five language bindings can enable a separate record for
each eligible Enter. For plain fields, it carries the text at submission
and aggregate Change carries the final text. Request INPUT_SUBMIT in the C value poll or read
the Submit variant in the builder's typed interaction stream. Capture is off
by default.
[Enable Submit and run an example](INPUT_SUBMIT.md)

## Redacted password changes

Retained C password Input and InputGroup queue aggregate CHANGE /
`CUI_BRIDGE_PAYLOAD_PASSWORD_CHANGE`. The owner, kind and frame identify
the applied change. The payload union and both text lengths are zero.
Request the `CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2` bit on the wide
collection poll. Older polls and wide polls without that bit retain the
ordinary Change and report empty text. For opted-in Submit, the existing
INPUT_SUBMIT tag retains its keyboard evidence and clears the text-presence
flag. Copy-out for each redacted record needs one byte for NUL.

Both events share the same queue and capacity rules as plain fields. The
field never puts password bytes in the event queue. Use the explicit owner
copy only when you need the latest password. Settings fields and the foreign
language builders continue to use the plain-text contract.
[Configure and run a password field](INPUT.md#mask-a-retained-c-password-field)

## Accordion and Collapsible expansion

Retained C can request DISCLOSURE to read the existing aggregate Change with
its owner, previous and final expanded values, and available frame-local input
evidence. Python, JavaScript, TypeScript, Go and Rust can poll the typed record
or register an owner handler.
[C and language binding examples](DISCLOSURE_EVENTS.md#retained-expansion-notifications)

## Complete selection producer allowlist

RadioGroup, Tabs, Select, List and Stepper emit CHANGE / SELECTION at their existing aggregate enqueue sites. `payload.selected` is the full uint32 slot/generation handle captured at enqueue; `legacy.selected` retains the same historical identity and `legacy.value` retains its old numeric slot snapshot. This is a bridge Item handle, not a Core uint64 ID, numeric index, previous-selection record or direct-C selection callback. No reason/input index/activation evidence is invented.

Existing validation captures a nonzero selection only for a live direct child. A nonzero model value that fails that validation remains LEGACY rather than being mislabeled a clear. An explicit model0, if an existing producer enqueues it, represents an empty handle `{0,0}`. The public clear setter itself is silent; tests do not invent an empty selection input event to exercise that representation. Normal public selected setters reject stale/wrong-parent handles before mutation.

The enqueue count and final-state aggregation remain unchanged. List can enqueue the same selected Item again on activation. Select's existing final comparison can suppress a complete frame that returns to its initial item; direct C's newer per-transition observer does not cause bridge records to appear. Delayed delivery preserves the captured generation after selected-item removal/reuse; it never resolves a historical slot to a replacement. Origin-staleness cleanup remains the existing poll policy.

Retained C Settings Select fields also use this projection for a selected
option and for the value restored by Reset. The change origin is the Select
field and the payload owns the copied option handle. A closed menu alone
produces no selection record. [Settings field guide](SETTINGS.md#add-a-dropdown-to-retained-settings)

All five language builders support typed owner callbacks for these controls.
Retained C uses manual typed polling.
[Python deployment review](BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-selection) ·
[JavaScript and TypeScript deployment reviews](BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-selection) ·
[Go deployment review](BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-selection) ·
[Rust deployment review](BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-selection)

Menu and DropdownButton Item activations have their own opt-in category.
ComboBox and Command each have a category for query and selection reasons.
Tree has a separate category for net selection and branch expansion.
Carousel, Sidebar, Dock and Settings page navigation retain LEGACY.

## Named Dialog action activations

Retained C can opt in with `CUI_BRIDGE_VALUE_DIALOG_ACTION_V1`. The producer is
a direct named Footer Button marked Confirm, Cancel or Close on a composed
Dialog or AlertDialog. Its existing Click gains the copied action role,
owner handle and available input evidence. With the bit off, it projects to
`PAYLOAD_NONE` as an ordinary activation. Surface CLOSE stays a separate
lifecycle notification. [C example](DIALOG_COMPOSITION.md#observe-a-named-footer-action-from-retained-c)

Python, JavaScript, TypeScript, Go and Rust provide capability probes and
manual polls for the same category. [Python example](DIALOG_COMPOSITION.md#read-named-footer-actions-in-python) ·
[JavaScript and TypeScript examples](DIALOG_COMPOSITION.md#read-named-footer-actions-in-javascript-and-typescript) ·
[Go example](DIALOG_COMPOSITION.md#read-named-footer-actions-in-go) ·
[Rust example](DIALOG_COMPOSITION.md#read-named-footer-actions-in-rust)

## Built-in Dialog close causes

The retained C bridge accepts `CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1`. A completed
Dialog or AlertDialog CLOSE with a known built-in cause keeps its existing
owner, frame and result and adds optional input evidence. The cause and result
describe the same transition. An admitted programmatic close request and an
ambiguous aggregate Button activation have no event-specific evidence.
Unrequested and unclassified closes still project to SURFACE. Named Footer
activations and the resulting ordinary owner CLOSE remain separate.
[C usage and supported causes](DIALOG_COMPOSITION.md#observe-a-built-in-close-from-retained-c)
· [Python example](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-python)
· [JavaScript and TypeScript examples](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-javascript-and-typescript)
· [Go example](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-go)
· [Rust example](DIALOG_COMPOSITION.md#read-built-in-close-causes-in-rust)

The five language builders can also register typed Footer and
completed-close handlers. These handlers read the same FIFO through the
existing typed decoder. [Python callback example](DIALOG_COMPOSITION.md#use-typed-callbacks-in-python) ·
[JS/TS callback examples](DIALOG_COMPOSITION.md#use-typed-callbacks-in-javascript-and-typescript) ·
[Go callback example](DIALOG_COMPOSITION.md#use-typed-callbacks-in-go) ·
[Rust callback example](DIALOG_COMPOSITION.md#use-typed-callbacks-in-rust)

## ComboBox change reasons

Retained C apps can ask the existing V1 queue for
`CUI_BRIDGE_VALUE_COMBOBOX_V1`. Call this after a successful step in your
manual event loop. It returns the next notification from the shared FIFO.

```c
#include <cui/cui_bridge.h>

cui_bridge_status poll_with_combobox(cui_bridge_app *app,
                                     cui_bridge_notification_v1 *notice,
                                     char *text, uint32_t capacity,
                                     uint32_t *required) {
    const uint32_t mask = CUI_BRIDGE_VALUE_COMBOBOX_V1;
    if (!(cui_bridge_notification_value_payloads_v1() & mask))
        return CUI_BRIDGE_INVALID_STATE;
    return cui_bridge_poll_value_notification_v1(
        app, sizeof *notice, mask, notice, text, capacity, required);
}
```

On success, handle `CUI_BRIDGE_PAYLOAD_COMBOBOX` by switching on
`notice->payload.combobox.reason`:

- `CUI_BRIDGE_COMBOBOX_QUERY_V1` reports an aggregate query edit. The selected
  handle is the stored Item at that enqueue point, or `{0,0}` if there is
  no resolved selection.
- `CUI_BRIDGE_COMBOBOX_SELECTION_V1` reports a different confirmed Item.
  The handle captures the Item's slot and generation, including when that
  Item is later removed or its slot is reused.

Both copy the query text using the ordinary caller buffer, up to 4096 UTF-8
bytes plus NUL. A small buffer reports the required size and leaves the
notification queued. When typing and confirming a new Item share a step,
Query precedes Selection. The two records share the frame and query text.
They carry the selected Item before and after the bridge's selection update
respectively. Disabled controls and programmatic setters retain their silent
behavior. The view exposes the applied reason and frame. Event-specific
origin, input index and per-edit history are unavailable at this seam.

Request the bit only if your application implements the typed branch. Older
polls and masks excluding ComboBox return the same two LEGACY views with all
the previous text and selected fields. Existing callbacks still receive those
snapshots while the ComboBox uses ordinary Change dispatch.

### Handle ComboBox changes in Python

Register `on_combobox_change` on the ComboBox to receive the typed Query and
Selection snapshots through `app.dispatch()` or `app.run()`. Probe
`supports_combobox_notifications()` first. An unsupported provider raises
before mounting an opted-in builder or replacing a mounted handler.
Passing `None` restores ordinary `on_change`, including for later records
in the same drain.

```python
def update_region(event: cui.ComboBoxChangeNotificationV1):
    if event.reason == "query":
        query_status.label(f"Filtering regions for {event.query}")
    elif event.selected_node is americas:
        selected_status.label("Deploying to Americas")

region.on_combobox_change(update_region)
```

The handler runs after step. It can update mounted widgets on the app's owner
thread. The snapshot includes the query and Item identity saved at enqueue.
A live Item reference is optional. Consume each record through callbacks or
manual polling. Polling the record first leaves nothing for dispatch.

Run the full form headlessly from the repository root. It prints
`Deploying to Americas`. To open the native form, pass a font path as the
first argument and use an SDL-enabled provider.
[Example source](../bindings/python/examples/combobox_callbacks.py) ·
[Python setup](BINDING_BUILDERS.md#python-build-and-launch)

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/combobox_callbacks.py
```

### Handle ComboBox changes in JavaScript and TypeScript

Use `supports_combobox_callbacks()` to check the addon and the bridge before
mounting a ComboBox with `on_combobox_change`. The separate
`supports_combobox_notifications()` probe checks manual polling support.
An older addon can offer the poll without supporting dispatch. Registration on a
mounted ComboBox checks capabilities before replacing the current handler.

```js
region.on_combobox_change(event => {
  if (event.reason === 'query') filter.label('Filtering regions for ' + event.query);
  else if (event.selectedNode === americas) destination.label('Deploying to Americas');
});
```

The callback receives a frozen snapshot during `app.step()` or `app.run()`
after C finishes its step. Its `node` and callback `this` identify the ComboBox.
The historical `selectedHandle` survives removal. `selectedNode` is optional.
Pass `null` to restore ordinary `on_change`, including for later events in the
same drain. Pick callbacks or manual polling for each side effect.

Run either full form headlessly from the repository root. Both print
`Deploying to Americas`. The JavaScript example can take a font path to open
an SDL window with an SDL-enabled addon. The TypeScript example uses Node 22.18
or later for direct execution.
[JavaScript example](../bindings/node/examples/combobox-callbacks.cjs) ·
[TypeScript example](../bindings/typescript/examples/combobox_callbacks.ts) ·
[Node setup](BINDING_BUILDERS.md#dependencies-and-compiler)

```sh
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/node/examples/combobox-callbacks.cjs
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/typescript/examples/combobox_callbacks.ts
```

### Handle ComboBox changes in Go and Rust

Both runtimes use their existing ComboBox notification probe. In Go,
`OnComboBoxChange` registers the typed handler on a builder and
`SetComboBoxChangeHandler` registers or replaces it on a mounted ComboBox.
`SetComboBoxChangeHandler(nil)` restores ordinary Change. The handler
receives an owning snapshot and can update mounted widgets during dispatch
on the app's owner thread. `Dispatch` counts dequeued records.

```go
region.OnComboBoxChange(func(change cui.ComboBoxChangeNotificationV1) {
    switch change.Reason {
    case cui.ComboBoxQueryChange:
        must(filter.SetText("Filtering " + change.Query))
    case cui.ComboBoxSelectionChange:
        if change.SelectedNode == americas {
            must(destination.SetText("Deploying to Americas"))
        }
    }
})
```

In Rust, call `on_combobox_change` on the builder or app.
`clear_combobox_change_handler` restores ordinary Change for that owner.
Handlers borrow the snapshot and can clone it. Apply widget updates after
`dispatch()` or in the `run_with` after-frame hook when the app is mutably
available. Rust counts invoked handlers. A failed registration leaves the
previous callback and live node available.

```rust
app.on_combobox_change(region, move |change| {
    if change.reason == ComboBoxChangeReason::Selection && change.selected_node == Some(americas) {
        pending.borrow_mut().destination = Some("Americas");
    }
})?;
```

Both runnable deployment forms print `Deploying to Americas`. For native
SDL builds, pass `-font /path/to/font.ttf` in Go or `-- /path/to/font.ttf`
in Rust.
[Go form](../bindings/go/examples/combobox_callbacks/main.go) ·
[Rust form](../bindings/rust/examples/combobox_callbacks.rs) ·
[Go setup](GO_BUILDERS.md) · [Rust setup](RUST_BUILDERS.md)

```sh
(cd bindings/go && go run ./examples/combobox_callbacks)
cargo run --manifest-path bindings/rust/Cargo.toml --example combobox_callbacks
```

### Read ComboBox changes from the language builders

Use the opt-in poll after stepping without automatic dispatch. Each call
consumes the next record from the same FIFO and can return an ordinary value
notification. A typed ComboBox record contains the reason, the captured query
and the historical selected Item handle. The optional Item reference resolves
only when the full handle is still live. The copied query and handle survive
node removal and app close. Keep using legacy dispatch if it suits your app.
If the provider lacks the category, a typed poll leaves the queue intact.

| Builder | Capability probe | Manual poll after step |
| --- | --- | --- |
| Python | `supports_combobox_notifications()` | `poll_combobox_notifications_v1()` yields records; use `isinstance(event, ComboBoxChangeNotificationV1)` |
| JavaScript and TypeScript | `supports_combobox_notifications()` | `poll_combobox_notification_v1()` returns one record; narrow on `event.kind === 'combobox-change'` |
| Go | `SupportsComboBoxNotifications()` | `PollComboBoxNotificationV1()` returns one record with `Change` or `Value` |
| Rust | `supports_combobox_notifications()` | `poll_combobox_notification_v1()` returns one `ComboBoxNotificationV1::Change` or `::Value` |

This runnable Python example builds a region picker and drives it headlessly.
In an application, route real input through your host and use the same poll
after each step. A query handler can refresh suggestions, and a selection
handler can apply the choice to the rest of the application.

```python
import cui_bridge as cui

with cui.App(width=600, height=400) as app:
    europe = cui.item("europe", "Europe")
    americas = cui.item("americas", "Americas")
    region = cui.combobox("region").detail("Choose a region").children(europe, americas)
    app.mount(cui.column().children(cui.label("Deployment region"), region))
    if not app.supports_combobox_notifications():
        raise SystemExit("Use a CUI bridge with typed ComboBox notifications.")

    app.step()
    x, y, width, height = app.bounds(region)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()
    app.queue_text("Am")
    app.queue_key("down", "enter")
    app.step()

    for event in app.poll_combobox_notifications_v1():
        if isinstance(event, cui.ComboBoxChangeNotificationV1):
            if event.reason == "query":
                print("Suggest regions for", event.query)
            else:
                print("Apply selected region", event.selected_handle)
```

Use `event.selectedHandle` and `event.selectedNode` in JS/TS,
`change.SelectedHandle` and `change.SelectedNode` in Go, and
`change.selected_handle` and `change.selected_node` in Rust. Read the query
with `event.query`, `change.Query` or `change.query()`, respectively.
Frame and legacy metadata are available in every binding. Poll once per
record and route the result by type. Automatic dispatch does not replay
records that manual polling consumed.

## Menu and DropdownButton command activations

Retained C hosts can opt into `CUI_BRIDGE_VALUE_MENU_COMMAND_V1` after a step.
With the bit enabled, an Item activation from Menu or DropdownButton has
`kind == CUI_BRIDGE_NOTIFY_ACTIVATE` and
`payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND`. The payload's `command`
contains the historical Item slot and generation. Inspect `flags` before
reading `source` or `event_index`. The source describes accepted input and
the index belongs to the enclosing frame.

```c
#include <cui/cui_bridge.h>

cui_bridge_status poll_menu_commands(cui_bridge_app *app,
                                     cui_bridge_notification_v1 *notice,
                                     char *text, uint32_t capacity,
                                     uint32_t *required) {
    const uint32_t mask = CUI_BRIDGE_VALUE_MENU_COMMAND_V1;
    if (!(cui_bridge_notification_value_payloads_v1() & mask))
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_poll_value_notification_v1(
        app, sizeof *notice, mask, notice, text, capacity, required);
}
```

The selected handle matches `legacy.selected`. A command's `legacy.type`
is CHANGE, including in the typed ACTIVATE view. Initial V1 polling, extended
legacy polling and masks without the bit preserve the original CHANGE
projection. A DropdownButton's primary Click stays an ordinary activation.
Read the next record by its own tag as the shared queue also carries other
events.

The bridge emits one Item command record for the aggregate result. If a
Simple Menu accepts several commands in one step, the record carries the
last command and its evidence. Repeating a command after reopening still
produces an activation. Opening, navigation, disabled input and programmatic
selection do not produce command records. Item removal preserves a copied
command handle. Removing the owner before polling follows the ordinary
stale-origin rule.

### Read command activations in the language builders

Probe support after creating the App. Step the UI before polling. Each poll
can return an Item activation or an ordinary notification, such as the
DropdownButton's primary action.

| Binding | Capability probe | Poll |
| --- | --- | --- |
| Python | `supports_menu_command_notifications()` | `poll_menu_command_notifications_v1()` iterator |
| JavaScript and TypeScript | `supports_menu_command_notifications()` | `poll_menu_command_notification_v1()` |
| Go | `SupportsMenuCommandNotifications()` | `PollMenuCommandNotificationV1()` |
| Rust | `supports_menu_command_notifications()` | `poll_menu_command_notification_v1()` |

This runnable Python example opens a retained Menu and selects CSV by pointer.
The example uses the headless backend, so it works without a display.

```python
import cui_bridge as cui


def click(app, node):
    x, y, width, height = app.bounds(node)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()


pdf = cui.item("pdf", "PDF")
csv = cui.item("csv", "CSV")
menu = cui.menu("export", "Export").children(pdf, csv)

with cui.App(width=600, height=400) as app:
    app.mount(cui.column().children(menu))
    if not app.supports_menu_command_notifications():
        raise RuntimeError("This example needs a CUI bridge with Menu command support")
    app.step()
    click(app, menu)
    click(app, csv)
    for event in app.poll_menu_command_notifications_v1():
        if isinstance(event, cui.MenuCommandNotificationV1):
            assert event.command_node is csv
            print(f"Export CSV via {event.source}")
```

The record owns the Item's historical slot and generation. The optional Item
reference uses that exact generation. Source and event index may be absent.
With ordinary dispatch, the original CHANGE reaches the legacy change
handler if the owner has no typed handler. Existing legacy handlers work
with providers that lack the optional category.

These pollers consume the same FIFO as the existing dispatcher and the other
family-specific pollers. Handle each side effect through one path. Choose the
Menu poller when this is the typed category you need. It uses legacy projections
for unrelated family-specific categories. In retained C you can combine
supported categories in one mask. Immediate C applications can observe every
accepted command synchronously. [Simple Menu](SIMPLE_MENU_EVENTS.md) · [DropdownButton](DROPDOWN_EVENTS.md)

### Handle commands in Python

Register `on_menu_command(handler)` on a Menu or DropdownButton to receive
the same copied `MenuCommandNotificationV1` during `app.dispatch()` after a
step. Keep a DropdownButton's main action in `on_click`. On an Item activation,
the typed handler takes precedence over the owner's `on_change`.
`on_menu_command(None)` restores ordinary change delivery.

```python
from cui_bridge import dropdown_button, item

csv = item("csv", "CSV")
json = item("json", "JSON")

def export_format(event):
    if event.command_node is csv:
        print("Export CSV")
    elif event.command_node is json:
        print("Export JSON")

export = (dropdown_button("export", "Export CSV").children(csv, json)
          .on_click(lambda _event: print("Export CSV"))
          .on_menu_command(export_format))
```

Probe `app.supports_menu_command_notifications()` to select a fallback before
registering. Unsupported providers reject opt-in before changing the mounted
handler or mounting a tree that requests the category. The app keeps its
handler until cleared, the widget is removed, or the app closes. Its return
value has no effect on the applied activation. The command handle survives
removal of the Item. `command_node` can be absent when the handle no longer
resolves.

Dispatch counts records drained. A callback can update other widgets and
replace or clear an existing handler for later records. If the callback
enables a new category during a drain, the new category applies on the
next drain. Manual polling consumes records before dispatch can see them,
so choose one path per side effect.

The runnable Reports workspace updates its status and the split button's
preferred export format. Add `--font /path/to/font.ttf` to use an SDL-enabled
bridge. With no argument the example exercises both actions headlessly.
[Example source](../bindings/python/examples/menu_callbacks.py)

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/menu_callbacks.py
```

### Handle commands in JavaScript or TypeScript

Register `on_menu_command(handler)` on a Menu or DropdownButton.
`app.step()` drains the shared queue after stepping the C frame and
returns the number of callbacks invoked. With `app.step_only()`, the
existing manual polls are available. On a command record, a typed callback
takes precedence over `on_change`. Pass `null` to restore ordinary Change
delivery. The primary DropdownButton action keeps its own `on_click`.

```javascript
const {dropdown_button, item} = require('@cui/native');
const csv = item('csv', 'CSV');
const json = item('json', 'JSON');
const exportButton = dropdown_button('export', 'Export CSV').children(csv, json)
  .on_click(() => console.log('Export CSV'))
  .on_menu_command(event => {
    if (event.commandNode === csv) console.log('Export CSV');
    if (event.commandNode === json) console.log('Export JSON');
  });
```

Use the matching Node addon and check
`app.supports_menu_command_notifications()` before opting in. An unsupported
provider rejects the request before mounting or replacing a handler.
TypeScript knows the callback's owning control and the immutable copied
record. The `frame` uses `bigint`. `commandNode` can be absent after Item
removal, and `source` and `eventIndex` are optional. The lifecycle and
category rules match Python.

The Reports workspace exercises export and format switching headlessly.
For a native window, pass the JavaScript example a font path and use an
SDL-enabled addon. The TypeScript example runs with Node's type stripping.
[Build the addon](BINDING_BUILDERS.md#javascript-and-typescript-build-and-launch) ·
[JavaScript source](../bindings/node/examples/menu-callbacks.cjs) ·
[TypeScript source](../bindings/typescript/examples/menu_callbacks.ts)

```sh
export CUI_NODE_ADDON="$PWD/build-node/cui.node"
node bindings/node/examples/menu-callbacks.cjs
node bindings/typescript/examples/menu_callbacks.ts
```

### Handle commands in Go or Rust

In Go, register `OnMenuCommand` on a Menu or DropdownButton builder.
Use `SetMenuCommandHandler` to replace the handler on a mounted node or pass
`nil` to restore ordinary Change. Call `SupportsMenuCommandNotifications`
when a shared provider can vary. Mount checks a detached registration before
creating nodes. `Dispatch` counts drained records and a handler can update
other controls or clear itself. A callback can enable the category for the
next drain.

```go
export.OnMenuCommand(func(event cui.MenuCommandNotificationV1) {
    if event.CommandNode == csv {
        fmt.Println("Export CSV")
    }
})
```

In Rust, use the builder's `on_menu_command` or register on a live owner
with `app.on_menu_command`. Use `app.clear_menu_command_handler` to restore
ordinary Change. Probe `supports_menu_command_notifications` with shared
providers. `dispatch` counts invoked callbacks. The handler borrows the
event for the call and can clone it. Store application state in the handler
and apply UI updates after dispatch, for example in `run_with`'s after-frame
hook.

```rust
app.on_menu_command(export, move |event| {
    if event.command_node == Some(csv) {
        println!("Export CSV");
    }
})?;
```

Both bindings keep the primary action in the ordinary Click handler. They
use the same queue for Menu, Dialog, Input Submit, and ButtonGroup delivery.
Both retain historical Item handles when the live Item is unavailable.
Choose either dispatch or manual polling for each side effect.

Run the Reports example from either binding directory with no font argument
to exercise both split-button actions headlessly. Pass `--font /path/to/font.ttf`
to Go or `/path/to/font.ttf` to Rust with a native-enabled build to open the UI.
[Go example](../bindings/go/examples/menu_callbacks/main.go) ·
[Rust example](../bindings/rust/examples/menu_callbacks.rs) ·
[Go build](GO_BUILDERS.md) · [Rust build](RUST_BUILDERS.md)

```sh
go run ./examples/menu_callbacks
cargo run --offline --locked --example menu_callbacks
```

## Command query, selection and activation

Retained C can request `CUI_BRIDGE_VALUE_COMMAND_V1`. Probe that bit in
`cui_bridge_notification_value_payloads_v1()` after checking the V1 version
and size. The query and selection records belong to the Command. The
activation record belongs to the confirmed Item, including repeated
confirmation of the same Item. A [retained C group](COMMAND.md#group-a-retained-c-command-palette)
uses the same queue. The record carries the nested action handle and the owning
Command. Headings do not enqueue interaction records.

| `payload.command.reason` | Notification and origin | `payload.command.related` | Separate text |
| --- | --- | --- | --- |
| `CUI_BRIDGE_COMMAND_QUERY_V1` | CHANGE, Command | Selected Item or `{0,0}` | Raw query at enqueue |
| `CUI_BRIDGE_COMMAND_SELECTION_V1` | CHANGE, Command | Newly selected Item | Query at enqueue |
| `CUI_BRIDGE_COMMAND_ACTIVATE_V1` | ACTIVATE, Item | Owning Command | Empty |

```c
#include <cui/cui_bridge.h>

cui_bridge_status next_palette_event(cui_bridge_app *app,
                                     cui_bridge_notification_v1 *event,
                                     char *text, uint32_t capacity,
                                     uint32_t *required) {
    if (!(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_COMMAND_V1))
        return CUI_BRIDGE_INVALID_STATE;
    return cui_bridge_poll_value_notification_v1(app, sizeof(*event),
        CUI_BRIDGE_VALUE_COMMAND_V1, event, text, capacity, required);
}
```

Handle other payloads returned by this shared poll too. Use the typed reason
for dispatch and inspect `related` on that branch. The handle is a historical
slot and generation. Query edits that move selection emit Selection, then
Query. If a query removes selection, its typed related handle is empty even
when the legacy fields still report the previous Item. Setters do not enqueue
directly. Changing the query with a setter can produce a programmatic change
at the next step. Model-only selection loss has no separate retained record.
Empty-query Escape can produce a [separate opt-in cancel request](COMMAND.md#handle-escape-in-a-retained-command-dialog)
through the wide collection poll.
Retained C can also ask the wide poll for the
[app action ID captured with an activation](COMMAND.md#dispatch-retained-actions-after-the-step).
It is a different view of the same queued Item click.

The `CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1` and
`CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1` bits qualify `source` and `event_index`.
Confirmations can carry genuine pointer, keyboard or accessibility evidence.
Typing and hover selection can be aggregate. Programmatic changes have a
source and no input index. The enclosing frame is the step that enqueued the
record. Text and handles are copied when polled. Unrequested records retain
the original root CHANGE/LEGACY or Item ACTIVATE/NONE projection. The same
queue delivers each record once. The legacy Change and Item Click remain
available in every binding.

### Read Command events from Python and JavaScript or TypeScript

Check for `command` in `interaction_notification_categories_v1()` before
polling. Python returns a `CommandNotificationV1` with `related_handle` and
optional `related_node`. In JavaScript or TypeScript the fields are
`relatedHandle` and `relatedNode`. Query and Selection carry the copied query
and selected Item. Activate carries the Command as its related node and
has no query.

This example mounts a palette and a status label. It filters the palette
and clicks the resulting Item using its rendered bounds. Run it headlessly
with a bridge and binding that advertise the category.

```python
from cui_bridge import App, CommandNotificationV1, column, command, item, label

with App() as app:
    export = item("export", "Export report")
    palette = command("actions").children(item("open", "Open report"), export)
    status = label("Choose an action")
    app.mount(column().children(palette, status))
    app.step()
    if "command" not in (app.interaction_notification_categories_v1() or ()):
        raise RuntimeError("This example needs typed Command support")

    palette.label("export")
    app.step()
    x, y, width, height = palette.item_bounds(export)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()
    for event in app.poll_interaction_notifications_v1():
        if isinstance(event, CommandNotificationV1) and event.reason == "activate":
            if event.node is export:
                message = "Export selected"
                status.label(message)
                print(message)
    app.step()
```

```js
const {App, column, command, item, label} = require('@cui/native');
const app = new App();
try {
  const exportReport = item('export', 'Export report');
  const palette = command('actions').children(item('open', 'Open report'), exportReport);
  const status = label('Choose an action');
  app.mount(column().children(palette, status)).step_only();
  if (!app.interaction_notification_categories_v1()?.includes('command')) {
    throw new Error('This example needs typed Command support');
  }

  palette.label('export');
  app.step_only();
  const {x, y, width, height} = palette.item_bounds(exportReport);
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
  for (let event; (event = app.poll_interaction_notification_v1()); ) {
    if (event.kind === 'command' && event.reason === 'activate' && event.node === exportReport) {
      const message = 'Export selected';
      status.label(message);
      console.log(message);
    }
  }
  app.step_only();
} finally {
  app.dispose();
}
```

Both print `Export selected`. Callback dispatch consumes the same records,
so choose one delivery path per side effect.
[Binding setup guide](BINDING_BUILDERS.md)

### Handle Command events in Python

Register both optional handlers on the palette. `on_command_change` receives
Query and Selection. `on_command_activate` receives Item confirmations. Both
handlers receive a copied `CommandNotificationV1` during `app.dispatch()`
after a step. A confirmation's `node` is the Item and `related_node` is the
owning Command. Changes use the Command as the origin and the selected Item
as their optional related node.

```python
from cui_bridge import command, item

export = item("export", "Export report")

def confirm(event):
    if event.node is export:
        print("Export selected")

palette = (command("Report actions").children(export)
           .on_command_change(lambda event: print(event.reason, event.query))
           .on_command_activate(confirm))
```

With a shared provider, call `app.supports_command_notifications()` before
opting in. If the capability is missing, use ordinary Command `on_change`
and Item `on_click`. Passing `None` clears the matching typed handler and
restores its ordinary callback for later records. A handler can update
another widget after step. Enabling the Command category inside a callback
takes effect on the next drain. `dispatch()` returns the number of records
drained.

The Reports example types a query and confirms the selected action without
a window. Pass `--font /path/to/font.ttf` to run it with an SDL-enabled
bridge.
[Runnable example](../bindings/python/examples/command_callbacks.py)

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/command_callbacks.py
```

### Handle Command events in JavaScript and TypeScript

Use the matching Node addon and check `app.supports_command_notifications()`
for the provider's V1 Command category. Register each handler on the Command.
`on_command_change` receives `query` and `selection` snapshots. Their
`node` is the Command and `relatedNode` can refer to the selected Item.
`on_command_activate` receives an `activate` snapshot. Its `node` is the
confirmed Item and `relatedNode` is the Command. A regular function receives
the Command as `this` for both handlers.

```javascript
const {command, item, label} = require('@cui/native');
const exportReport = item('export', 'Export report');
const status = label('Choose a report action');
const palette = command('Report actions').children(exportReport)
  .on_command_change(event => {
    if (event.reason === 'query') status.label(event.query || 'Choose a report action');
  })
  .on_command_activate(event => {
    if (event.node === exportReport) status.label('Export selected');
  });
```

`app.step()` returns the number of callbacks delivered. Changes use ordinary
Command `on_change` when its typed handler is absent. Confirmations use the
Item's ordinary `on_click` when the Command has no typed activation handler.
Pass `null` to restore either fallback for later records. Enabling the Command
category during dispatch takes effect on the next drain. Callbacks can update
the UI after step and receive frozen snapshots. To poll explicitly, pair
`app.step_only()` with `app.poll_interaction_notification_v1()`. Use one
delivery path for each side effect.

The Reports examples exercise selection and confirmation headlessly. The
JavaScript example also accepts a font path for an SDL-enabled build.
[JavaScript example](../bindings/node/examples/command-callbacks.cjs) ·
[TypeScript example](../bindings/typescript/examples/command_callbacks.ts) ·
[Build instructions](BINDING_BUILDERS.md)

```sh
export CUI_NODE_ADDON="$PWD/build-node/cui.node"
node bindings/node/examples/command-callbacks.cjs
node bindings/typescript/examples/command_callbacks.ts
```

### Read Command events from Go and Rust

In Go, check for `InteractionCommandV1` and read the `Command` field of
`InteractionNotificationV1`. The record has a typed `Reason`, the
`RelatedHandle` and optional `RelatedNode`, and an optional copied `Query`.
In Rust, check for `InteractionNotificationCategoryV1::Command` and match
`InteractionNotificationV1::Command`. The record has a typed `reason`,
the `related_handle` and optional `related_node`, and `query()` borrows
from the owned event. An empty query on a Query or Selection event is a
present empty string. Activation has no query. Both bindings report a typed
source and an optional frame-local input index.

The [shared stream examples below](#read-one-typed-interaction-stream) use
these records to filter a palette and invoke its Item.

### Handle Command events in Go and Rust

Probe `app.SupportsCommandNotifications()` (Go) or
`app.supports_command_notifications()` (Rust) before opting in. Go's
`OnCommandChange` and `OnCommandActivate` configure the Command before
mounting. Use `SetCommandChangeHandler` and `SetCommandActivateHandler`
to replace or clear either handler between steps. Rust offers
`on_command_change` and `on_command_activate` on a live Command or its builder.

```go
export := cui.Item("export", "Export report")
palette := cui.Command("actions").Children(export).
    OnCommandChange(func(event cui.CommandNotificationV1) {
        if event.Reason == cui.CommandQueryV1 {
            fmt.Println("Search:", *event.Query)
        }
    }).
    OnCommandActivate(func(event cui.CommandNotificationV1) {
        if event.Node == export {
            fmt.Println("Export selected")
        }
    })
```

```rust
app.on_command_change(palette, |event| {
    if event.reason == CommandReasonV1::Query {
        println!("Search: {}", event.query().unwrap_or_default());
    }
})?;
app.on_command_activate(palette, move |event| {
    if event.metadata.node == Some(export) {
        println!("Export selected");
    }
})?;
```

Change events originate on the Command. Confirmations originate on the Item,
with the Command recorded as the related node. Go callbacks own their copied
event data and can update the UI during `Dispatch`. Go counts dequeued records.
Rust callbacks borrow an event for the call and can clone it. Rust counts
invoked Command handlers. Apply Rust UI updates after `dispatch()` or through
`run_with` in a native runner.

Pass `nil` in Go or use Rust's `clear_command_change_handler` and
`clear_command_activate_handler` to restore ordinary Command Change and Item
Click independently. An older Go provider rejects an opted-in tree before
mounting. Both bindings reject unsupported registration on an existing
palette and leave ordinary delivery available. Manual polling consumes the
same records without invoking handlers.

The two Reports examples run headlessly. For an SDL-enabled shared build,
pass `-font /path/to/font.ttf` in Go or `-- /path/to/font.ttf` in Rust.
[Go example](../bindings/go/examples/command_callbacks/main.go) ·
[Rust example](../bindings/rust/examples/command_callbacks.rs) ·
[Go setup](GO_BUILDERS.md) · [Rust setup](RUST_BUILDERS.md)

```sh
(cd bindings/go && go run ./examples/command_callbacks)
cargo run --manifest-path bindings/rust/Cargo.toml --example command_callbacks
```

## Tree selection and expansion

Check `cui_bridge_notification_value_payloads_v1()` for
`CUI_BRIDGE_VALUE_TREE_V1` before requesting the category on the shared poll.
Check the returned payload tag before reading the Tree member.

| `payload.tree.reason` | Notification origin | Related handle | Final typed value |
| --- | --- | --- | --- |
| `CUI_BRIDGE_TREE_SELECTION_V1` | Tree | Previous Item or `{0,0}` | `legacy.selected` is the newly selected Item |
| `CUI_BRIDGE_TREE_EXPANSION_V1` | Branch Item | Owner Tree | `legacy.checked != 0` is the final expanded state |

```c
#include <cui/cui_bridge.h>

void inspect_tree_change(const cui_bridge_notification_v1 *notice) {
    if (notice->payload_kind != CUI_BRIDGE_PAYLOAD_TREE)
        return;
    const cui_bridge_tree_notice_v1 change = notice->payload.tree;
    if (change.reason == CUI_BRIDGE_TREE_SELECTION_V1) {
        cui_bridge_node previous = change.related;
        cui_bridge_node selected = notice->legacy.selected;
        /* Use the copied Item handles to update the details view. */
        (void)previous;
        (void)selected;
    } else if (change.reason == CUI_BRIDGE_TREE_EXPANSION_V1) {
        cui_bridge_node branch = notice->node;
        uint32_t expanded = notice->legacy.checked;
        /* Persist the branch's final expansion. */
        (void)branch;
        (void)expanded;
    }
}
```

The selection record comes first, followed by changed branches in Tree
preorder. A selection edit that returns to the original Item in one step
has no retained change record. A branch that returns to its original state
is also silent. When present, the source and frame-local index apply to the
last observed transition to the final value. The index can be present on
typeahead text with no input source. Queue order follows the state snapshots
and can differ from input index order.

The Tree's selection and expansion setters are silent. A removed related
Item keeps its historical slot and generation in snapshots from a surviving
origin. Legacy polling skips removed origins and retains the original Change
projection. Use the immediate C observer to read intermediate transitions.
[Immediate Tree observers](TREE_EVENTS.md)

### Read Tree events from Python, JavaScript and TypeScript

Check for `tree-change` in `interaction_notification_categories_v1()`.
Python returns `TreeSelectionNotificationV1` or `TreeExpansionNotificationV1`.
JavaScript and TypeScript use `kind === 'tree-change'` and the `reason`
discriminator. Selection has previous and selected Item handles. Expansion
has the owner Tree handle and the final `expanded` boolean. Resolved nodes can
be absent after removal. Older providers deliver the legacy Change view. As
with other interaction categories, polling and callback dispatch consume the
same queue.

These headless examples update a details label when an Item is selected.
They click the rendered Item by its bounds so they can run without a window.
Both print `Selected Release notes`. [Binding setup](BINDING_BUILDERS.md)

```python
from cui_bridge import App, TreeSelectionNotificationV1, column, item, label, tree

with App() as app:
    folder = item("docs", "Documents").checked(True)
    notes = item("notes", "Release notes").step_status(1)
    files = tree("files").children(folder, notes).select(folder)
    details = label("Choose a document")
    app.mount(column().children(files, details))
    app.step()
    if "tree-change" not in (app.interaction_notification_categories_v1() or ()):
        raise RuntimeError("This example needs typed Tree support")

    x, y, width, height = app.bounds(notes)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()
    for event in app.poll_interaction_notifications_v1():
        if isinstance(event, TreeSelectionNotificationV1) and event.selected_node is notes:
            message = "Selected Release notes"
            details.label(message)
            print(message)
    app.step()
```

```js
const {App, column, item, label, tree} = require('@cui/native');
const app = new App();
try {
  const folder = item('docs', 'Documents').checked(true);
  const notes = item('notes', 'Release notes').step_status(1);
  const files = tree('files').children(folder, notes).select(folder);
  const details = label('Choose a document');
  app.mount(column().children(files, details)).step_only();
  if (!app.interaction_notification_categories_v1()?.includes('tree-change')) {
    throw new Error('This example needs typed Tree support');
  }

  const {x, y, width, height} = notes.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
  for (let event; (event = app.poll_interaction_notification_v1()); ) {
    if (event.kind === 'tree-change' && event.reason === 'selection' && event.selectedNode === notes) {
      const message = 'Selected Release notes';
      details.label(message);
      console.log(message);
    }
  }
  app.step_only();
} finally {
  app.dispose();
}
```

### Read Tree events from Go and Rust

In Go, check for `InteractionTreeChangeV1` in the capability list before
reading `InteractionNotificationV1.TreeChange`. The record sets either
`Selection` with previous and selected Item handles or `Expansion` with
the owning Tree handle and final expanded state.

In Rust, check for `InteractionNotificationCategoryV1::TreeChange`. Match
`InteractionNotificationV1::TreeChange` and then `TreeChangeV1::Selection` or
`TreeChangeV1::Expansion` in its `change` field. Both bindings also expose
resolved nodes when available, the copied legacy fields, source and frame-local
event index. An older bridge returns the existing legacy record through the
same poll.

The [shared stream examples below](#read-one-typed-interaction-stream) mount
a document Tree and use the new selection to update a status label.

## Retained Tree membership changes

In multiple mode, use the existing
`cui_bridge_poll_collection_notification_v2` FIFO with
`CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2`. Probe the bit through
`cui_bridge_collection_notification_payloads_v2` if using a provider loaded
at runtime. The payload is `CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP` on the Tree.
Its `tree_membership` field carries an Item handle, the previous and current
membership bits, and available source and event-index evidence. Test the
`CUI_BRIDGE_ACTIVATION_HAS_*` flags. The event index refers to the included
frame sequence.

For each submitted Tree, net branch expansion records come first.
Membership, optional row clicks, context requests and drop requests then
follow input order. Each membership record precedes its matching Click. Two toggles in one frame
produce two changes even if they restore the initial set. Setters and
removal are silent. The selected set updates independently of FIFO
capacity. On overflow, Step reports `CUI_BRIDGE_CAPACITY` and the FIFO
retains the prefix. Older and unnegotiated pollers skip membership records.

The Item handle is a historical copy. Removing an Item clears live
membership and leaves unread records on the live Tree available. Removing
the Tree discards its unread records on poll. Read current membership with
`cui_bridge_tree_get_selection_v1`; polling does not apply changes again.
Use one notification path for each side effect. Queue scratch is bounded
by the app's `max_events`, and each multiple Tree owns space for 64 keys.
[Build the retained C file picker](TREE.md#select-files-in-a-retained-c-tree)

## Retained Tree context requests

Enable `cui_bridge_tree_set_context_requests_v1(app, tree, 1)` between steps.
Include `CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2` in the mask for
`cui_bridge_poll_collection_notification_v2`. Dynamic hosts can resolve these
optional functions and query `cui_bridge_collection_notification_payloads_v2`
before enabling capture. The producer is off by default.

Secondary press, Menu, and Shift+F10 can queue a Request on the target Item.
The payload identifies the owner Tree. The next user action is yours to define.
For example, open a menu or show an inspector for `notification.node`. The
request leaves selection, expansion and focus alone. To offer the same actions
to touch and assistive technology, add a button for the selected Item.

`payload.tree_context` is pointer-free. Test `CUI_BRIDGE_TREE_CONTEXT_POINTER_V1`
before reading `input.pointer_type`. For keyboard requests read `input.key`.
The low four bits of `flags` are the usual `CUI_BRIDGE_MOD_*` bits. Test the
`HAS_ANCHOR` bit before reading `anchor_x` and `anchor_y`. These coordinates
identify the press or the lower left edge of the last laid-out row. Use
`cui_bridge_node_bounds` on the Item or Tree for a fallback. Test `HAS_INDEX`
before reading the input index in the enclosing frame. Immediate C also
provides the full row anchor rectangle and pointer identity.

Net selection and expansion are queued first. Context and drop Requests,
membership changes and Item Clicks follow input order within the Tree. Disabling capture leaves queued
requests intact. Polling skips removed Items, and copied handles can become
stale if the application delays acting on them. Older or unnegotiated polls
skip the Request. A full queue retains its prefix, and Step returns
`CUI_BRIDGE_CAPACITY`. Admitted input and applied state survive overflow.
These requests are currently exposed through the retained C API.

The [file-actions example](../bindings/bridge/examples/tree_context_actions.c)
opens a CUI dialog for the row under the secondary press even when another
row is selected. **File actions** opens it for the selected row. Its Input passes copied Change text to the [retained Tree filter](TREE.md#filter-a-retained-tree-from-an-input).

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_BRIDGE=ON
cmake --build build --target bridge_tree_context_example
python scripts/test_local.py --build-dir build -- -R '^bridge_tree_context_example$'
```

With the optional SDL3 backend built, launch the same example in a native
window.

```sh
./build/bridge_tree_context_example --native third_party/inter/Inter-Regular.otf
```

## Retained Tree drop requests

Set `cui_bridge_tree_set_drop_requests_v1` between steps.
`CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1` keeps touch panning and
`CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1` gives row dragging touch priority.
Capture defaults to off and works with single or multiple selection. One
captured Item and its descendants are proposed per release. Membership
stays intact. Hold at the edge of a scrolling Tree to reach offscreen Items.
The existing queue preserves the source handle even if the source row scrolls
out of view.

Resolve the optional setter and query
`cui_bridge_collection_notification_payloads_v2` if you load providers
dynamically. Pass `CUI_BRIDGE_COLLECTION_TREE_DROP_V2` to the wide collection
poll. `CUI_BRIDGE_PAYLOAD_TREE_DROP` is a REQUEST with the dragged Item in
`notification.node`. `payload.tree_drop` contains the owner Tree, anchor Item,
placement in the `CUI_BRIDGE_TREE_MOVE_*_V1` vocabulary, release pointer type
and frame-local event index. `UINT16_MAX` denotes an unavailable index. The
retained record uses the existing V1-sized union. Immediate C provides the
full pointer samples.

Record order follows the existing net selection and expansion changes, then
input order relative to membership, context requests and Item Clicks within
the Tree. Ignoring the Request leaves the topology unchanged. To accept it,
validate your application policy and call `cui_bridge_tree_item_move_v1`
on the owner thread between steps. The move revalidates both handles. A removed
source discards its unread record on poll. The anchor is a historical copy and
can be stale even if you just polled. Older and unnegotiated readers skip drops.

Step reports `CUI_BRIDGE_CAPACITY` when the queue fills and keeps its available
prefix. Disabling capture keeps queued requests available. A drag already in
progress is cancelled without generating a new request or a row Click.
A drag's input is consumed independently of any app action. The language
builders have no drop setter or decoder. [Run the retained file explorer](TREE.md#move-a-retained-c-subtree)

For an application action that moves the current selection as a group, use
[`cui_bridge_tree_items_move_v1`](TREE.md#move-selected-subtrees-together-in-retained-c)
with an explicit list of handles. Transfer preserves queued records with
their original Tree and Item handles. The application decides whether a
historical proposal is still applicable.

## Retained Tree transfer requests

Configure both Trees via `cui_bridge_tree_set_drop_requests_v1`, then set a
shared nonzero group through `cui_bridge_tree_set_drop_group_v1` between
steps. Use group zero to leave the group. Turning the drop mode off also
clears the group. Changing either configuration can cancel an active drag.
Touch requires touch-drop mode on both Trees. The destination must be
enabled, visible through its viewport and eligible for pointer input.

Dynamically loaded providers can resolve the group setter and probe
`CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2` with
`cui_bridge_collection_notification_payloads_v2`. Enable that bit on the
wide collection poll. `CUI_BRIDGE_PAYLOAD_TREE_TRANSFER` uses the existing
V1-sized union. This REQUEST targets the dragged Item as
`notification.node`. The `payload.tree_transfer` value copies the historical
destination Tree and anchor Item, placement, release pointer type, and
frame-local release event index. A root drop copies the Tree for the anchor
and Into for the placement. The handles need revalidation before applying the
request. Removing the dragged Item discards its unread records at poll.

The provider checks the release against the last completed geometry and
requires the anchor and destination to participate in the release frame.
It appends eligible transfers after ordinary frame records, in raw release
order. Rejected targets consume no queue capacity. Step reports
`CUI_BRIDGE_CAPACITY` when the queue fills and keeps the available prefix.
Prior polling interfaces skip transfer requests. Ordinary same-Tree drops
continue to use `CUI_BRIDGE_PAYLOAD_TREE_DROP`.

Capture, cancellation and input consumption follow the existing Tree drag
rules. The request leaves topology and selection for the app to manage. Apply
it between steps with `cui_bridge_tree_items_move_v1`, or copy the value to
inspect later. The Python, JavaScript, TypeScript, Go, and Rust builders omit
the group setter and payload decoder. [File picker example](TREE.md#drag-between-retained-c-trees).

## Tree row activation

Enable capture for a Tree with `cui_bridge_tree_set_row_activation_v1(app,
tree, 1)` after creating it. It starts disabled. An accepted pointer or
keyboard invocation appends one Item Click even when that Item is already
selected. Navigation, typeahead and branch toggles can still produce their
existing Change records. Each Tree appends its net changes first, then
invocations in observed order. Turning capture off preserves pending records.

Request `CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1` on the shared poll. The ACTIVATE
record's `node` is the invoked Item and `payload.tree_activation.tree` is
its copied owner Tree. The source and frame-local input index use the standard
`CUI_BRIDGE_ACTIVATION_HAS_*` flags. The poll skips removed origins. A consumer
that omits the bit sees ACTIVATE/NONE and the same legacy Item Click.

Python, JavaScript and TypeScript configure capture with
`tree.row_activation()` and read `TreeActivationNotificationV1` via the
`tree-activation` discriminator. `app.supports_tree_row_activation()` checks
both the setter and typed delivery. On older providers, leaving capture off
preserves ordinary Tree events. Requesting capture fails before attaching
nodes at mount or changing a mounted Tree.

Go uses `Tree.RowActivation(true)` and reads the `TreeActivation` field
of the shared interaction record. Probe `app.SupportsTreeRowActivation()`
first. An unsupported opt-in fails mount preflight. A rejected call on a
mounted Tree reports through `tree.Err()`, following the fluent builder's
error convention. Call `RowActivation(false)` before mount to clear the
request. Rust uses `Builder::row_activation(true)` or
`App::set_tree_row_activation`. Probe `app.supports_tree_row_activation()`
and leave the Tree at its default on older providers. Explicit Rust setter
calls require support for either boolean value. Match
`InteractionNotificationV1::TreeActivation` to read the owned invocation.

The first enable reserves one shared scratch entry per configured queue slot,
up to 4096 entries. A full queue keeps its existing records and the prefix it
could append, and the step reports `CUI_BRIDGE_CAPACITY`. Already applied Tree
state survives. Keep draining the shared poll or dispatching callbacks as
usual. Select one delivery path per side effect.

```c
#include <cui/cui_bridge.h>
#include <stdbool.h>

cui_bridge_status enable_file_open(cui_bridge_app *app, cui_bridge_node tree) {
    return cui_bridge_tree_set_row_activation_v1(app, tree, 1);
}

bool file_to_open(const cui_bridge_notification_v1 *event, cui_bridge_node tree,
                  cui_bridge_node *item) {
    if (event->payload_kind != CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION)
        return false;
    cui_bridge_node owner = event->payload.tree_activation.tree;
    if (owner.slot != tree.slot || owner.generation != tree.generation)
        return false;
    *item = event->node;
    return true;
}
```

Call `enable_file_open` between steps and pass each record from the shared
poll to `file_to_open`. Open the document mapped to the copied Item handle.
Dynamic C hosts resolve the setter and check the capability bit before using
this route. [Tree event model](TREE_EVENTS.md#row-activation)

### Handle Tree events in Python

Register `on_tree_change` on the Tree to update selection or branch expansion.
Register `on_tree_activate` on the same Tree to open the invoked Item.
Both handlers run during `app.dispatch()` after `app.step()`, or as part of
`app.run()`. The change `reason` identifies selection or expansion. Expansion
and activation originate on an Item and carry its owner as `tree_node`.

```python
def update_selection(event):
    if event.reason == "selection" and event.selected_node is notes:
        detail.label("Selected Release notes")
    elif event.reason == "expansion":
        detail.label("Expanded" if event.expanded else "Collapsed")

def open_document(event):
    if event.node is notes:
        preview.label("Release notes")

files.on_tree_change(update_selection).on_tree_activate(open_document)
```

Probe `app.supports_tree_change_notifications()` and
`app.supports_tree_row_activation()` before opting in. Registering
`on_tree_activate` enables capture. `files.row_activation(False)` pauses
future invocation records while preserving the handler and any records
already queued. Registering a handler again resumes capture.

Pass `None` to restore the corresponding legacy handlers while keeping the
current capture setting. Selection falls back to the Tree's `on_change`,
expansion to the branch's `on_change`, and invocation to the Item's
`on_click`. Both handlers observe already applied state. You can save the
immutable notification for later use. Its copied handles remain available
after removal, when the associated widgets can become stale. Manual polls
consume the same FIFO without dispatching handlers.

Run the [complete document preview](../bindings/python/examples/tree_callbacks.py)
from the repo root on Linux with a built bridge. It opens Release notes with
a headless keyboard sequence. Pass `--font /path/to/font.ttf` with an
SDL-enabled bridge to use the same UI in a window.
[Build and load the Python bridge](BINDING_BUILDERS.md#dependencies-and-compiler)

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/tree_callbacks.py
```

### Handle Tree events in JavaScript and TypeScript

Probe `app.supports_tree_change_notifications()` and
`app.supports_tree_row_activation()` before registering. `app.step()` and
`app.run()` dispatch on the Tree after submission. A regular callback
function receives the owner Tree as `this`. TypeScript narrows
`TreeChangeNotificationV1` using `reason`. Selection originates on the
Tree, while expansion and invocation originate on an Item and carry the
owner in `treeNode`.

```js
files.on_tree_change(event => {
  if (event.reason === 'selection' && event.selectedNode === notes)
    detail.label('Selected Release notes');
  else if (event.reason === 'expansion')
    detail.label(event.expanded ? 'Expanded' : 'Collapsed');
}).on_tree_activate(event => {
  if (event.node === notes) preview.label('Release notes');
});
```

Registering an activation handler enables capture. `row_activation(false)`
pauses future invocation records and keeps pending records and the handler.
Pass `null` to either registration method to restore the corresponding
ordinary Change or Item Click. Clearing a handler keeps the capture
setting. The frozen records own their numeric evidence and handles.
Related Items may become stale. Manual polls drain the same queue without
invoking handlers. Retained C uses manual polling.

Run either complete example from the repo root against a built Node addon.
Both open Release notes headlessly. The JavaScript example also takes a font
path when the addon is built with SDL. The TypeScript command uses Node
22.18+ type stripping. [Build the Node addon](BINDING_BUILDERS.md#dependencies-and-compiler)
· [JavaScript example](../bindings/node/examples/tree-callbacks.cjs)
· [TypeScript example](../bindings/typescript/examples/tree_callbacks.ts)

```sh
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/node/examples/tree-callbacks.cjs
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/typescript/examples/tree_callbacks.ts
```

### Handle Tree events in Go and Rust

In Go, register `OnTreeChange` and `OnTreeActivate` on the builder, or
use `SetTreeChangeHandler` and `SetTreeActivateHandler` on a live Tree.
Probe `SupportsTreeChangeNotifications` and `SupportsTreeRowActivation`.
`Dispatch` passes owned snapshots and counts dequeued records. A handler
can update application state or mounted widgets on the owner thread.

```go
listing.OnTreeChange(func(event cui.TreeChangeNotificationV1) {
    if selection := event.Selection; selection != nil && selection.SelectedNode == notes {
        fmt.Println("Selected Release notes")
    }
}).OnTreeActivate(func(event cui.TreeActivationNotificationV1) {
    if event.Node == notes {
        fmt.Println("Opened Release notes")
    }
})
```

In Rust, probe `supports_tree_change_notifications()` and
`supports_tree_row_activation()`. The already attached Builder or App can
register `on_tree_change` and `on_tree_activate`. `dispatch()` counts
invoked handlers. Each handler borrows its snapshot for the call and can clone
it. Apply widget changes after `dispatch()` or in the `run_with` after-frame
hook when the app is mutably available.

```rust
app.on_tree_change(listing, move |event| {
    if let TreeChangeV1::Selection { selected_node: Some(item), .. } = event.change {
        if item == notes {
            println!("Selected Release notes");
        }
    }
})?;
app.on_tree_activate(listing, move |event| {
    if event.metadata.node == Some(notes) {
        println!("Opened Release notes");
    }
})?;
```

An activation handler enables capture. Go's `RowActivation(false)` and
Rust's `set_tree_row_activation(listing, false)` pause future capture
and leave handlers and pending records intact. Clear handlers by passing
`nil` to the Go setters or by calling Rust's `clear_tree_change_handler`
and `clear_tree_activate_handler`. Clearing restores the corresponding
ordinary Tree or Item Change and captured Item Click. Go checks capabilities
before mounting opted-in builders. Rust checks at registration and leaves
the live node available on failure. Both offer manual polling over the same FIFO.

Run either document preview headlessly. For an SDL-enabled shared build, pass
`-font /path/to/font.ttf` in Go or `-- /path/to/font.ttf` in Rust.
[Go example](../bindings/go/examples/tree_callbacks/main.go) ·
[Rust example](../bindings/rust/examples/tree_callbacks.rs) ·
[Go setup](GO_BUILDERS.md) · [Rust setup](RUST_BUILDERS.md)

```sh
(cd bindings/go && go run ./examples/tree_callbacks)
cargo run --manifest-path bindings/rust/Cargo.toml --example tree_callbacks
```

### Open a Tree item from Python

This headless example builds a document picker and simulates a click on the
Release notes row. In a manual native loop, use the same poll after each step
to route actual user invocations.

```python
import cui_bridge as c

with c.App(width=480, height=320) as app:
    if not app.supports_tree_row_activation():
        raise RuntimeError("This example needs Tree row activation support")
    overview = c.item("overview", "Overview")
    notes = c.item("release-notes", "Release notes")
    files = c.tree("documents").children(overview, notes).select(overview).row_activation()
    detail = c.label("Choose a document", "detail")
    app.mount(c.column().children(files, detail))
    app.step()

    x, y, width, height = app.bounds(notes)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()
    for event in app.poll_interaction_notifications_v1():
        if (isinstance(event, c.TreeActivationNotificationV1)
                and event.tree_node is files and event.node is notes):
            detail.label("Opened Release notes")
            print("Opened Release notes")
    app.step()
```

### Open a Tree item from JavaScript

```javascript
const c = require('@cui/native');
const app = new c.App({width: 480, height: 320});
try {
  if (!app.supports_tree_row_activation())
    throw new Error('This example needs Tree row activation support');
  const overview = c.item('overview', 'Overview');
  const notes = c.item('release-notes', 'Release notes');
  const files = c.tree('documents').children(overview, notes).select(overview).row_activation();
  const detail = c.label('Choose a document');
  app.mount(c.column().children(files, detail)).step_only();

  const {x, y, width, height} = notes.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
  for (let event; (event = app.poll_interaction_notification_v1()) !== undefined;) {
    if (event.kind === 'tree-activation' && event.treeNode === files && event.node === notes) {
      detail.label('Opened Release notes');
      console.log('Opened Release notes');
    }
  }
  app.step_only();
} finally {
  app.dispose();
}
```

TypeScript narrows `event.node` to an Item and `event.treeNode` to a Tree in
this branch. An application using Item `on_click` handlers can dispatch the
same records through its ordinary callback loop instead.

### Open a Tree item from Go

```go
package main

import (
    "fmt"

    "github.com/mattmezza/cui/bindings/go/cui"
)

func check(err error) {
    if err != nil {
        panic(err)
    }
}

func main() {
    app, err := cui.New(cui.Options{Width: 480, Height: 320})
    check(err)
    defer app.Close()
    supported, err := app.SupportsTreeRowActivation()
    check(err)
    if !supported {
        panic(cui.ErrTreeRowActivationUnavailable)
    }
    overview := cui.Item("overview", "Overview")
    notes := cui.Item("release-notes", "Release notes")
    files := cui.Tree("documents").Children(overview, notes).Selected(overview).RowActivation(true)
    detail := cui.Label("Choose a document")
    check(app.Mount(cui.Column("root").Children(files, detail)))
    check(app.Step(0))

    bounds, err := app.Bounds(notes)
    check(err)
    x, y := bounds.X+bounds.Width/2, bounds.Y+bounds.Height/2
    check(app.QueuePointer(cui.PointerDown, x, y))
    check(app.QueuePointer(cui.PointerUp, x, y))
    check(app.Step(0))
    for {
        event, present, err := app.PollInteractionNotificationV1()
        check(err)
        if !present {
            break
        }
        if opened := event.TreeActivation; opened != nil && opened.TreeNode == files && opened.Node == notes {
            check(detail.Text("Opened Release notes").Err())
            fmt.Println("Opened Release notes")
        }
    }
    check(app.Step(0))
}
```

### Open a Tree item from Rust

```rust
use cui_builders::{App, Error, InteractionNotificationV1, Kind, Phase, Result};

fn main() -> Result<()> {
    let mut app = App::headless(480., 320.)?;
    if !app.supports_tree_row_activation() {
        return Err(Error::TREE_ROW_ACTIVATION_UNAVAILABLE);
    }
    let root = app.root(Kind::Column, "root")?;
    let files = app
        .build_child(root, Kind::Tree, "documents")?
        .row_activation(true)?
        .finish();
    let overview = app.build_child(files, Kind::Item, "overview")?.text("Overview")?.finish();
    let notes = app.build_child(files, Kind::Item, "release-notes")?.text("Release notes")?.finish();
    let detail = app.build_child(root, Kind::Label, "detail")?.text("Choose a document")?.finish();
    app.select(files, overview)?;
    app.step(0.)?;

    let bounds = app.bounds(notes)?;
    let (x, y) = (bounds.x + bounds.width / 2., bounds.y + bounds.height / 2.);
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.step(0.)?;
    while let Some(event) = app.poll_interaction_notification_v1()? {
        if let InteractionNotificationV1::TreeActivation(opened) = event {
            if opened.tree_node == Some(files) && opened.metadata.node == Some(notes) {
                app.text(detail, "Opened Release notes")?;
                println!("Opened Release notes");
            }
        }
    }
    app.step(0.)
}
```

## Typed picker changes

| Retained producer | Optional mask | Value captured at enqueue |
| --- | --- | --- |
| Calendar and DatePicker | `CUI_BRIDGE_VALUE_DATE_V1` | `payload.date` as Gregorian year, month and day for the single selected date |
| Default TimeField | `CUI_BRIDGE_VALUE_TIME_V1` | `payload.time` as hour 0–23, minute and second 0–59 |
| ColorPicker | `CUI_BRIDGE_VALUE_COLOR_RGBA_V1` | `payload.color_rgba` as exact `0xRRGGBBAA` |

These bits select typed payloads for existing aggregate CHANGE records. Legacy
text, scalar fields, owner and frame stay available. Default TimeField's
legacy scalar does not represent the time. No input source or index is
available at these aggregate boundaries. Setters are silent. Popup opening,
dismissal and date navigation alone produce no selected-date change.

Call after `cui_bridge_step` and handle the event independently of live
component state. This C helper asks for the supported picker payloads and
preserves ordinary projections for any unavailable category.

```c
#include <cui/cui_bridge.h>

cui_bridge_status next_picker_event(cui_bridge_app *app,
                                    cui_bridge_notification_v1 *event,
                                    char *text, uint32_t capacity,
                                    uint32_t *required) {
    const uint32_t wanted = CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_TIME_V1 |
                            CUI_BRIDGE_VALUE_COLOR_RGBA_V1;
    uint32_t mask = cui_bridge_notification_value_payloads_v1() & wanted;
    return cui_bridge_poll_value_notification_v1(app, sizeof *event, mask,
                                                   event, text, capacity, required);
}
```

The helper consumes the next shared record, including an unrelated activation
or change. Check `payload_kind` before accessing a union member. For dynamic
loading, check the V1 version and exact size and resolve value polling first.
On CAPACITY retry with the indicated text buffer size.

The localized, explicitly configured TimeField reports changes with
`cui_bridge_time_field_poll_change_v1` on its own opt-in queue. The TIME
category applies to default TimeField instances. [Localized TimeField bridge](BRIDGE_TIME_FIELD_LOCALIZED.md)

### Observe a retained ColorPicker popup in C

Use the ordinary RGBA Change to update a live preview. Opt into
`CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1` for open and close edges and explicit
swatch or hex Commit, including commits of the current value.
[Configure and poll the retained popup](COLOR_PICKER_POPUP.md#add-a-palette-popup-in-retained-c).

### Observe a retained DatePicker popup in C

Enable capture on a mounted DatePicker between steps with
`cui_bridge_date_picker_set_popup_events_v1(app, picker, 1)`. Verify that
`cui_bridge_notification_value_payloads_v1()` advertises
`CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1`. If your host loads providers
dynamically, resolve the setter as well. Add the bit to the mask used by your
shared event drain. Inspect `payload.date_picker_popup` on
`CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP` with kind `CUI_BRIDGE_NOTIFY_LIFECYCLE`.

The fixed-size record copies the final open bit and reason, with the originating
node and frame in the notification envelope. The reasons are trigger, Escape,
outside press, Calendar selection, disabled, invalid viewport, preset selection
and clearing. Check
`CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1` and
`CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1` before reading their fields. An input
index belongs to the record's frame. Disabling or closing because of invalid
geometry carries frame evidence alone.

When a step changes the selection and closes the popup, its DATE or DATE_RANGE
change precedes the popup record in the same FIFO. Confirming the selected date still reports
the close. Calendar navigation and application setters are silent. Capture
defaults to off. Disabling capture keeps pending records, and removing a node
invalidates its queued events. Legacy views and masks that omit the popup bit
skip these records. A full queue retains its existing prefix and the applied
date and popup state. Step reports CAPACITY. Drain the prefix using the same
poller. An edge omitted because the queue was full is dropped.

The appointment example updates separate labels for the selected date and
the popup reason. Run it headlessly or pass a TTF path to launch it with an
SDL-enabled bridge. [C example](../bindings/bridge/examples/date_picker_popup.c)

```sh
cmake --build build --target bridge_date_picker_popup_example
./build/bridge_date_picker_popup_example
# Launch the native window with an SDL-enabled bridge.
./build/bridge_date_picker_popup_example /path/to/font.ttf
```

The retained popup API covers C single-date and range pickers, including
[optional presets and Clear](DATE_PICKER_ACTIONS.md#add-presets-and-clear-to-a-retained-datepicker-in-c).
User clearing yields a zero scalar, zero date endpoints and empty ISO text. A valid numeric edit uses the same DATE or DATE_RANGE category. [Retained numeric entry](DATE_LOCALE_YEAR.md#pair-a-retained-datepicker-with-a-text-field)
The Python, JS/TS, Go and Rust builders expose typed single-date changes.
Civil DateTime uses the same popup capture option and the DATE_TIME change category. [Retained DateTime example](DATE_TIME_PICKER.md#schedule-an-appointment-in-retained-c)

### Pick a date range in retained C

Create a `CUI_BRIDGE_DATE_PICKER` node and assign a range between steps.

```c
const cui_bridge_date_range_v1 trip = {.start = {2026, 11, 27}};
cui_bridge_status status = cui_bridge_date_picker_set_range_v1(app, picker, &trip);
```

A zeroed pair starts empty. A start with no end opens on that date and lets
the user choose the end. For a complete range, supply two valid Gregorian
dates in inclusive order. A one-day range uses the same date for both
endpoints. Invalid assignments leave the selection unchanged. The setter
copies the range, and `cui_bridge_date_picker_get_range_v1` copies it back.
Both calls use the owning app thread between steps.

The first user selection leaves the Calendar open. The second completes the
range and closes it. Choosing an earlier end orders the two dates. Escape or
an outside press preserves a partial selection, so reopening can continue it.
Changing modes closes an open popup silently. Reassigning an open range
moves keyboard focus to the new date grid on the next frame. Pass `NULL` to
return to a single date at the current start, or 2000-01-01 if the range was empty. In range mode,
use the range getter and setter in place of the single-date calls.

Check for `CUI_BRIDGE_VALUE_DATE_RANGE_V1` and add it to the mask for
`cui_bridge_poll_value_notification_v1`. On `CUI_BRIDGE_PAYLOAD_DATE_RANGE`,
`payload.date_range` holds copied start and end records. An endpoint with year
zero is absent. The FIFO carries one applied CHANGE for the net change in a
step, followed by the opt-in popup edge when applicable. Range CHANGE carries
frame evidence. Read the popup record for its routed source or event index.
Programmatic assignments are silent. Legacy polls return a CHANGE with the
start as YYYYMMDD and ISO text for the available endpoints. The typed range
route is currently C-only. Use [retained date presentation](DATE_LOCALE_YEAR.md#localize-a-retained-picker-or-calendar-in-c) to localize the trigger and popup while preserving canonical queue values.

```sh
cmake --build build --target bridge_date_picker_popup_example
./build/bridge_date_picker_popup_example --range
# Launch the native window with an SDL-enabled bridge.
./build/bridge_date_picker_popup_example --range /path/to/font.ttf
```

The example starts with November 27 selected. Choose the end with the mouse
or with the arrow keys and Enter. The summary shows the applied inclusive
range and the popup status reports confirmation. [C example](../bindings/bridge/examples/date_picker_popup.c)

### Handle picker changes in Python

Calendar and DatePicker use `on_date_change`. For the default TimeField,
use `on_time_value_change`. ColorPicker uses `on_color_change`. Check the
matching `date-change`, `time-change` or `color-change` category in
`app.interaction_notification_categories_v1()` before opting in.

```python
def show_date(event: cui.DateChangeNotificationV1):
    year, month, day = event.date
    date_label.label(f"{year:04d}-{month:02d}-{day:02d}")

calendar.on_date_change(show_date)
```

Handlers run in `app.dispatch()` or `app.run()` after the C step, in the
existing queue order. The values remain readable after later updates and
shutdown. Pass `None` to restore ordinary `on_change`, including for later
records in the same drain. Registration checks the provider before mounting
an opted-in builder or replacing a mounted handler. The localized TimeField
uses its existing `on_time_change` and separate queue.

The full launch settings form updates labels for the date, time and accent.
Run it without arguments for a headless check. Pass a font path to open
the window with an SDL-enabled bridge.
[Python form source](../bindings/python/examples/picker_callbacks.py) ·
[Python setup](BINDING_BUILDERS.md#python-build-and-launch)

```sh
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/picker_callbacks.py
```

### Handle picker changes in JavaScript and TypeScript

Calendar and DatePicker use `on_date_change`. Default TimeField uses
`on_time_value_change`, and ColorPicker uses `on_color_change`. Check the
matching category in `app.picker_callback_categories_v1()`. This probe reports
the categories that both the addon and bridge can dispatch. A bridge can
support manual typed polling with an older addon that lacks picker callbacks.

```js
calendar.on_date_change(({date: [year, month, day]}) => {
  const monthDay = [month, day].map(value => String(value).padStart(2, '0'));
  dateLabel.label([year, ...monthDay].join('-'));
});
```

The handler runs during `app.step()` or `app.run()` after the C step. In a
function handler, `this` and `event.node` both reference the mounted owner.
The copied value remains readable after later updates and shutdown. Pass
`null` to restore ordinary `on_change`, including for later records in the
same drain. The configured localized TimeField continues to use
`on_localized_change` and its own queue.

Run the launch settings forms to verify the date, time and accent handlers.
The CommonJS form also opens an SDL window when given a font path and an
SDL-enabled addon. The TypeScript command uses Node's type stripping.
[Node build and setup](BINDING_BUILDERS.md#javascript-and-typescript-build-and-launch) ·
[CommonJS form source](../bindings/node/examples/picker-callbacks.cjs) ·
[TypeScript form source](../bindings/typescript/examples/picker_callbacks.ts)

```sh
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/node/examples/picker-callbacks.cjs
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/typescript/examples/picker_callbacks.ts
```

### Handle picker changes in Go

Use `OnDateChange` on Calendar or DatePicker, `OnTimeValueChange` on the
default TimeField, and `OnColorChange` on ColorPicker. Check the individual
categories with `app.InteractionNotificationCategoriesV1()`. Each handler
takes the corresponding owned notification by value.

```go
date.OnDateChange(func(event cui.DateChangeNotificationV1) {
    value := event.Date
    label.SetText(fmt.Sprintf("%04d-%02d-%02d", value.Year, value.Month, value.Day))
})
```

Handlers run during `Dispatch` or `Run` after the bridge step. Use
`SetDateChangeHandler`, `SetTimeValueChangeHandler` or
`SetColorChangeHandler` for checked replacement on a mounted control. Pass
`nil` to restore ordinary Change. Later records in the same drain use the
current handler. The stored date, time and color remain readable after
the owner is removed or the app closes. A configured localized TimeField
uses `OnTimeFieldChange`. To configure an existing default TimeField for
localized time, clear its default value handler first.

Run the form with the bundled source or an explicit shared provider.
With an SDL-enabled shared provider, pass `-font /path/to/font.ttf` for a
native window.
[Go build guide](GO_BUILDERS.md) ·
[Launch settings form source](../bindings/go/examples/picker_callbacks/main.go)

```sh
cd bindings/go
go run ./examples/picker_callbacks
CUI_BRIDGE_LIBRARY="$PWD/../../build/libcui_bridge.so" go run -tags cui_dynamic ./examples/picker_callbacks
```

### Handle picker changes in Rust

Use `on_date_change` for Calendar or DatePicker, `on_time_value_change`
for the default TimeField, and `on_color_change` for ColorPicker. These are
available on `App` and the app-borrowed builder. Check the individual
categories with `app.interaction_notification_categories_v1()`.

```rust
let chosen = std::rc::Rc::new(std::cell::Cell::new(None));
let next = chosen.clone();
app.on_date_change(calendar, move |event| next.set(Some(event.value)))?;
```

Each handler borrows its typed picker snapshot for the call during
`dispatch()` or `run_with()`. Copy `event.value` or clone the full
snapshot to keep the metadata. Apply UI mutations after `dispatch()` or in
the `run_with()` after-frame closure. Use `clear_date_change_handler`,
`clear_time_value_change_handler` or `clear_color_change_handler` to restore
ordinary Change. Configured localized TimeField continues to use
`on_time_field_change`. Clear the default time handler before applying a
localized configuration to its owner.

The form renders date, time and color in a summary. Run it headlessly or pass
a font path to an SDL-enabled shared bridge for a native window.
[Rust build guide](RUST_BUILDERS.md) ·
[Launch settings form source](../bindings/rust/examples/picker_callbacks.rs)

```sh
cargo run --manifest-path bindings/rust/Cargo.toml --example picker_callbacks
CUI_BRIDGE_LIB_DIR="$PWD/build" cargo run --manifest-path bindings/rust/Cargo.toml --example picker_callbacks
```

### Read picker changes in the language builders

The shared interaction poll can report `date-change` with `date` as
`(year, month, day)`, `time-change` with `time` as `(hour, minute, second)`,
and `color-change` with `rgba` as an unsigned 32-bit integer. Python uses
immutable tuples and JS/TS uses frozen arrays for dates and times. Go exposes
`DateChange.Date`, `TimeChange.Time`, and `ColorChange.RGBA` on the corresponding
nonnil fields of `InteractionNotificationV1`. Rust variant names are
`DateChange(MetadataV1, Date)`, `TimeChange(MetadataV1, Time)` and
`ColorChange(MetadataV1, u32)`. Probe the shared interaction categories for
individual kinds. The [Go and Rust examples below](#read-one-typed-interaction-stream)
read a Calendar selection alongside other event types.

This headless Python example composes a launch settings panel and selects
February 29 in the mounted Calendar. The resulting status label uses the
copied date. Run it with a Python binding and bridge that expose `date-change`.
Use a manual step before polling. The native `run` entry points drain the queue
through ordinary callbacks before their after-frame hook.

```python
from cui_bridge import App, calendar, color_picker, column, label, time_field

with App(width=640, height=620) as app:
    date = calendar("launch-date").date_value(2024, 2, 27)
    starts_at = time_field("opens-at", "Opens at").time_value(9, 45)
    accent = color_picker("accent").color_rgba(0x2563EBFF)
    status = label("Pick a launch date")
    app.mount(column().gap(12).children(
        label("Launch settings"), date, starts_at, accent, status,
    ))
    app.step()
    if "date-change" not in (app.interaction_notification_categories_v1() or ()):
        raise RuntimeError("This example needs typed picker support")

    x, y, width, height = app.calendar_day_bounds(date, 2024, 2, 29)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()
    for notice in app.poll_interaction_notifications_v1():
        if notice.kind == "date-change":
            year, month, day = notice.date
            message = f"Launch date: {year:04d}-{month:02d}-{day:02d}"
            status.label(message)
            print(message)
    app.step()
```

Expected output is `Launch date: 2024-02-29`. See the
[binding setup guide](BINDING_BUILDERS.md) for installation.

## Read one typed interaction stream

Python, JavaScript, TypeScript, Go and Rust can consume the supported typed
categories together. This includes ButtonGroup selection snapshots on the same
queue as their preceding child Clicks.

| Builder | Probe before consuming records | Manual poll after a frame | Result |
| --- | --- | --- | --- |
| Python | `interaction_notification_categories_v1()` | `poll_interaction_notifications_v1()` after `step()` | Iterator of notification classes |
| JS/TS | `interaction_notification_categories_v1()` | `poll_interaction_notification_v1()` after `step_only()` | One tagged object or `undefined` |
| Go | `InteractionNotificationCategoriesV1()` | `PollInteractionNotificationV1()` after `Step()` | One struct with exactly one nonnil variant, a presence flag, and an error |
| Rust | `interaction_notification_categories_v1()` | `poll_interaction_notification_v1()` after `step()` | `Result<Option<InteractionNotificationV1>>` with a non-exhaustive enum |

A compatible provider can report an empty category collection and still
deliver ordinary Clicks and legacy changes. An incompatible provider reports
no capability in Python and JS/TS or an error in Go and Rust, and leaves the
queue intact. Reports include only categories that both provider and wrapper
understand. An unavailable optional category keeps its ordinary projection.
The ButtonGroup record owns historical selected and activated handles and can
include live node references. Input evidence, when present, applies to the
recorded frame.

Choose manual polling or callback dispatch for each side effect. Both consume
the same records and manual polling invokes no callbacks.

Runnable [Go](../bindings/go/examples/interaction_notifications/main.go) and
[Rust](../bindings/rust/examples/interaction_notifications.rs) examples build an
export toolbar, Calendar, Command palette and document Tree. They supply pointer
input to each control and use typed events to update a status label. Run from
the indicated binding directory with a current bundled or shared provider. The
examples print `Export CSV`, `Grid selected: true`, `Run date: 2024-02-29`,
`Command palette: Export report` and `Selected Release notes`.

```sh
# bindings/go
go run ./examples/interaction_notifications
# bindings/rust
cargo run --example interaction_notifications
```

This Python example builds a small export toolbar and prints a command and a
toggle selection from the same stream. Run it with a current CUI bridge.

```python
import cui_bridge as cui


def click(app, widget):
    x, y, width, height = app.bounds(widget)
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()


csv = cui.item("csv", "CSV")
export = cui.menu("export", "Export").children(csv)
grid = cui.button("grid").label("Grid")
layout = cui.button_group("layout").children(grid).selection("multiple")

with cui.App(width=600, height=400) as app:
    categories = app.interaction_notification_categories_v1()
    if categories is None or not {"menu-command", "button-group-change"}.issubset(categories):
        raise RuntimeError("This example needs typed Menu commands and ButtonGroup changes")
    app.mount(cui.column().children(export, layout))
    app.step()
    click(app, export)
    click(app, csv)
    click(app, grid)
    for event in app.poll_interaction_notifications_v1():
        if isinstance(event, cui.MenuCommandNotificationV1) and event.command_node is csv:
            print("Export CSV")
        elif isinstance(event, cui.ButtonGroupNotificationV1):
            print("Grid selected:", grid in event.selected_buttons)
```

C can enable the same combination by passing its supported value mask to
`cui_bridge_poll_button_group_notification_v1` with a selection buffer.
The fixed notification envelope is accompanied by the selected handles when
the record contains a ButtonGroup Change. [ButtonGroup guide](BUTTON_GROUP.md)

## Backward compatibility and failures

Existing Go/Rust V1 decoders reject unknown/reserved tags after consuming a record. Therefore `cui_bridge_poll_notification_v1` keeps the original LEGACY, NONE or SURFACE projection, with complete unchanged legacy fields/text and an inactive zeroed union. The new poll with mask0 does the same. The opt-in poll returns SCALAR, TEXT, SELECTION, ATTACHMENT_ACTION, DIALOG_ACTION, DIALOG_CLOSE, COMBOBOX, MENU_COMMAND, DATE, TIME and COLOR_RGBA only for explicitly requested categories and their supported producers. Legacy `poll_event_ex` retains its original scalar snapshot; filtered `poll_event` still skips/discards CHANGE while looking for CLICK. Every path drains the **same FIFO**; it never broadcasts duplicate events.

Unsupported mask bits (including bits for NONE/BOOLEAN/TABLE/SURFACE/LEGACY), wrong struct size, null fixed-output or null required-capacity pointer fail INVALID_ARGUMENT before stale cleanup or queue consumption, with outputs intact. This check does not modify the legacy poll contract. Existing stale origin/generation cleanup still happens during a valid poll. CAPACITY changes only `required_capacity`, preserving fixed/text output and the live record; preceding stale cleanup is not rolled back. Empty text requires capacity1 for NUL. Exact-capacity retry retrieves the same captured scalar. EMPTY and other failures preserve outputs. Caller storage extents must be valid and disjoint as required by V1.

The poll allocates nothing, adds no text cap, truncates nothing and introduces no queue or per-event typed allocation. Existing queue-full behavior is unchanged: a control may already have mutated before enqueue fails, and prior records remain queued. No rollback is implied. Copied scalar/metadata records survive later frames, origin removal and app destruction while caller storage survives; handles do not own live nodes.

The origin `node` retains its full uint32 slot/generation identity. `HAS_FRAME` indicates whether the exact uint64 frame sequence is available. Scalar, text, generic selection and picker payloads carry no input source or index. Menu commands, named Dialog and Attachment activations, classified Dialog closes, and Command and Tree notifications can carry optional source and index in their payloads. Preserve frame identities as exact integers in language wrappers.

## Proof and validation

[test_bridge_value_notifications.c](../tests/unit/test_bridge_value_notifications.c) drives real headless bridge input for all four producers, including NumberInput key mutation above float precision, pointer Slider/Rating/Pagination changes, delayed capture after a later setter, disabled controls and closed Collapsible child suppression. There is no new public bridge inert/layout-only switch; the fixture exercises existing closed-content suppression rather than injecting Core routing. It freezes V1 size/offsets, verifies category negotiation, invalid mask/size/output atomicity, exact capacity retry, mask0/old-V1 downgrade, old extended/filtered poll interleaving, unchanged boolean/text classifications and queue exhaustion without false rollback. Existing initial-V1 and bridge core/component tests remain required.

```sh
python scripts/test_local.py --build-dir build -- -R '^(bridge_selection_notifications|bridge_text_notifications|bridge_value_notifications|bridge_notifications_v1|bridge_core|bridge_components)$'
```

[test_bridge_text_notifications.c](../tests/unit/test_bridge_text_notifications.c) additionally drives all four text producers with real UTF-8 input, one aggregate for two queued edits,4096-byte boundary/exact retry, delayed copies, old/masked-out/extended-poll interleaving, unchanged disabled behavior and queue-full mutation without rollback. It does not inject a secure bridge configuration or allocation-failure hook.

[test_bridge_selection_notifications.c](../tests/unit/test_bridge_selection_notifications.c) additionally drives all five selection producers, old/masked-out/extended polling, delayed selected handles, stale selected generations and slot reuse, List repeat, Select return-to-initial suppression, clear-setter silence, disabled controls, exact capacity/error atomicity and overflow without rollback. It checks menu command aggregation, source and index, legacy projections and stable Item generations. The same test exercises real pointer selection,
same-step query and Enter, UTF-8, historical generation reuse, old poll projections,
exact buffer retry and queue overflow for the new retained ComboBox view.

Native automated tests use the invisible wrapper; no desktop display is required. Build registration, generated SDK source snapshots and human/LLM indexes include this C API. Python, JS/TypeScript, Go and Rust have owning value wrappers. The [design checkpoint](design/BRIDGE_VALUE_NOTIFICATIONS_SLICE.md) describes deferred categories and compatibility decisions; it is not evidence those categories ship.

## Retained Sheet dismissal proposals

A guarded Sheet queues `CUI_BRIDGE_NOTIFY_REQUEST` with
`CUI_BRIDGE_PAYLOAD_SHEET_DISMISS` and the Sheet handle. Read
`payload.sheet_dismiss` with the wide collection poll and
`CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2`. The cause is built-in Close,
Escape or modal outside press. An admitted input supplies the keyboard,
pointer or accessibility source and its frame-local input index when
available. Copy-out uses one byte for NUL. The original queue capacity and
stale-owner rules apply. A full queue keeps its prefix and the Sheet
stays open. Legacy and unnegotiated polls skip proposals.

The owner can ignore a proposal or schedule an explicit close result
between steps. The ordinary `CUI_BRIDGE_PAYLOAD_SURFACE` Close separately
reports completion after any exit motion. It has no inferred input source.
Named Header and Footer child controls keep their own events. Polling
never applies a request or repeats a change.
[Guard a draft in C](SURFACES.md#keep-a-draft-open-on-a-dismissal-request)

## Collection poll with a 64-bit capability mask

`cui_bridge_poll_collection_notification_v2` drains the same FIFO using
`cui_bridge_collection_notification_v1` records and the original retry and
copy-out contract. `cui_bridge_collection_notification_payloads_v2` returns
a 64-bit mask. For dynamic loading, resolve both optional symbols before
configuring a producer that depends on the wide poll. Enable only categories
your application understands. `CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1`
requires its existing paired buffers. The wide-only bit
`CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2` enables copied Dialog or AlertDialog
proposals. The Sheet uses its own wide-only `CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2`
bit. Narrow polls and wide polls without the relevant bit skip proposals.
Use one poll to receive proposals alongside the ordinary queue records.
For retained Notification, the `NOTIFICATION_ACTIVATION` and
`NOTIFICATION_CLOSE` bits project copied built-in activation and completed
exit causes. The Close-control activation also requires a producer opt-in.
The `CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2` bit enables the redacted
password Change tag. `CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2` projects the
opt-in copied offset and follow policy. Narrow polls retain MessageScroller's
scalar offset Change and skip following-only records.
[MessageScroller events](MESSAGE_EVENTS.md#observe-offset-and-following-policy-from-retained-c)
[Dialog guard example](DIALOG_COMPOSITION.md#guard-dismissal-in-retained-c) ·
[Retained Notification events](NOTIFICATION_COMPOSITION.md#observe-activation-and-completed-close-in-retained-c)

The `CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2` bit receives opt-in Chart
datum activations with a copied label and value. The existing FIFO preserves
each admitted release in the Chart's submission order. Legacy polls and
polls without this bit skip these records. [Dashboard example](CHART.md#open-details-from-a-retained-chart-datum)

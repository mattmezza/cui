# Disclosure applied transitions

Include `cui/cui_disclosure_events.h`. `cui_base_collapsible_events` and
`cui_collapsible_events` add a synchronous observer to the existing owned bool.
They preserve the old return in `result.changed`; `change_count` counts actual
observer calls and saturates at SIZE_MAX with `count_overflow`. A missing observer
still permits editing and ignores its user pointer. `cui_accordion_present` and
`cui_collapsible_present` accept this same handler when using
[design sizes and SVG indicators](DISCLOSURE.md#size-and-indicators).

```c
static void expanded(void *user, const cui_disclosure_change *change) {
    bool *needs_save = user; /* unrelated application state */
    *needs_save = true;
    /* Copy *change here if needed after this callback. */
}
/* During the normal UI submission: */
/* cui_collapsible_events(ui, id, theme, label, &open, options, panel, panel_user,
                         (cui_disclosure_handler){expanded, &needs_save}); */
```

Each real bool write emits CHANGE immediately afterward. Two toggles in one frame
emit twice even when the final bool equals its initial value. `previous` and
`expanded` describe applied values, never a rejectable request. Collapsible uses
item_index 0. Notification precedes final expanded semantics and Styled header,
panel and motion work; those retain their original timing. There is no notification
for animation, passive/layout-only submission, disabled input or absent observers.

Metadata targets the compound identity. When Core supplies accepted activation
evidence, it is copied before the write; `event.activation.target` retains the
original activation identity. Otherwise only actual frame/input-index/type-source
facts are copied. Presence flags define what is available; no cause is invented.
Payloads contain no borrowed strings/pointers and may be copied by value.

The callback and user pointer are borrowed for the operation. The observer must
not mutate/rebind/free expanded state, active items/motion/style storage, input or
context, recursively submit UI, or destroy resources. Unrelated flags may change.
Defer omission, removal and teardown until the outer call returns and the frame's
renderer has consumed retained resources. Existing header/panel callback contracts
remain unchanged. The retained bridge has its own post-step queue.

## Accordion

`cui_base_accordion_events` takes an explicit nonzero compound target;
`cui_accordion_events` uses its container ID. Item IDs and required pointers must
be valid before admission; invalid required arguments return a zero result without
calling the legacy operation. Existing unique/stable ID preconditions apply.

`item` and `item_index` identify the affected model slot. Opening in single mode
closes each true sibling in ascending index order, including a disabled-open
sibling, then opens the chosen item. Already-false writes stay silent. Each callback
sees this intermediate array; there can temporarily be no open item or several
remaining old items. No normalization occurs just because input starts multi-open.
Multiple mode only changes the chosen slot. Noncollapsible open activation is silent.

Explicit accessibility activation addresses its own trigger for each event in a
batch and leaves the keyboard navigation cursor in place. An explicit focus action
updates the cursor for subsequent keyboard events in the same batch. The WASM
gallery's accessibility mirror uses semantic activation for disclosure triggers.

The copied activation still identifies the originating trigger, even when keyboard
navigation redirects the reducer cursor or single-open policy closes another item.
`event.target` remains the compound. Notifications precede the existing final
semantic pass: Button checked values reflect initial registration and expanded
details have not yet been finalized. Do not infer finalized semantics, panel paint
or motion from a callback. No observers run for spring updates or passive cleanup.

## Retained expansion notifications

After `cui_bridge_step`, poll the shared V1 queue with
`CUI_BRIDGE_VALUE_DISCLOSURE_V1`. Check the provider's advertised categories
first. Each `CUI_BRIDGE_PAYLOAD_DISCLOSURE` record carries the affected Item
or Collapsible as `node`. Read `payload.disclosure.owner` for the containing
Accordion or the Collapsible itself. The payload contains the bools at the
start and end of submission, and the last observed write's source and
frame-local index when their flags are present.

```c
#include <cui/cui_bridge.h>
#include <stdio.h>

static cui_bridge_status read_changes(cui_bridge_app *app) {
    const uint32_t mask = cui_bridge_notification_value_payloads_v1() &
                          CUI_BRIDGE_VALUE_DISCLOSURE_V1;
    cui_bridge_notification_v1 event;
    char text[4097];
    uint32_t required;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_value_notification_v1(
                app, sizeof event, mask, &event, text, sizeof text, &required)) == CUI_BRIDGE_OK) {
        if (event.payload_kind == CUI_BRIDGE_PAYLOAD_DISCLOSURE) {
            const cui_bridge_disclosure_notice_v1 change = event.payload.disclosure;
            printf("Disclosure %u in %u expanded from %u to %u\n",
                   (unsigned)event.node.slot, (unsigned)change.owner.slot,
                   (unsigned)change.previous, (unsigned)change.expanded);
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}
```

The poll consumes ordinary events too. In a complete application, handle
them in that same loop. Providers with the V1 value poll and without this
category still return the legacy Change projection. Initial V1 and older
polls continue to report the same `checked` value. The typed poll copies the
historical handles and evidence and releases the queued record. Removing
the affected node discards its unread records.

Accordion reports net-changed Items in child order after it composes their
panels. In single-open mode a disabled-open sibling can close with the input
evidence of the activation that opened another Item. Collapsible reports
one Change even if several toggles return it to its original value. Checked
setters and animation alone are silent. A full queue preserves the prefix
and can report capacity after the model has already changed.

The [C workspace preferences example](../bindings/bridge/examples/disclosure_preferences.c)
uses the typed queue to update a summary and handles legacy Change records
with older V1 providers. [Binding checkpoint](design/RETAINED_DISCLOSURE_EVENTS.md)

## Handle expansion in Python

Probe `app.supports_disclosure_change_notifications()` before registering a
handler. Register `on_disclosure_change(handler)` on the Accordion or
Collapsible. The copied `DisclosureChangeNotificationV1` reports the affected
widget in `event.node` and the registered owner in `event.owner_node`. The
owner and origin are the same for Collapsible. Check `previous` and `expanded`
for the applied values. `source` and `event_index` are optional.

```python
from cui_bridge import App, accordion, column, item, label

status = label("Select a preference section.")
editor = item("editor", "Editor").children(label("Auto-save is enabled."))
sections = accordion("sections").children(editor)

with App() as app:
    if app.supports_disclosure_change_notifications():
        sections.on_disclosure_change(
            lambda event: status.label("Editor open" if event.expanded else "Editor closed")
        )
    else:
        editor.on_change(
            lambda event: status.label("Editor open" if event.checked else "Editor closed")
        )
    app.mount(column().children(sections, status))
    app.step()
    x, y, _, _ = app.bounds(editor)
    app.queue_pointer("down", x + 20, y + 12)
    app.queue_pointer("up", x + 20, y + 12)
    app.step()
    app.dispatch()
```

Dispatch runs after step. Each record goes to the owner's typed handler when
registered. Otherwise it goes to the affected Item or Collapsible through
ordinary `on_change`. Pass `None` to restore ordinary routing. If a callback
first enables the category during a drain, the next drain uses it. Once the
category is active, dispatch uses the current handler for each record.
Older providers support ordinary Change and reject typed registration.

To process records yourself, use `app.poll_interaction_notifications_v1()`.
It returns a `DisclosureChangeNotificationV1` for each typed disclosure
record from a capable provider and consumes the shared queue without invoking
callbacks. Use one delivery path per side effect. The frozen event owns its
scalar values and handle tuples. Its widget references can be absent and
stop being usable when the App retires them. Read `handle` and
`owner_handle` to keep the historical identities. An explicit post-step
handler can close its App. Shutdown releases handlers and discards unread events.

Run the [Python workspace preferences example](../bindings/python/examples/workspace_preferences.py)
with a matching bridge. It uses Accordion and Collapsible handlers together.

```sh
cmake -S . -B build -G Ninja -DCUI_BUILD_NATIVE=OFF -DCUI_BUILD_BRIDGE=ON
cmake --build build --target cui_bridge
PYTHONPATH=bindings/python CUI_BRIDGE_LIBRARY="$PWD/build/libcui_bridge.so" \
  python bindings/python/examples/workspace_preferences.py
```

For a native window, build a native-capable bridge and add `--font FONT.ttf`.
[Python setup](PYTHON_SKELETON.md)

## Handle expansion in JavaScript and TypeScript

Check `app.supports_disclosure_change_notifications()` before registering
`on_disclosure_change(handler)` on the Accordion or Collapsible. The callback
runs after step with the owner bound as `this`. The immutable snapshot
carries `node`, `ownerNode`, `previous`, `expanded` and the optional `source`
and `eventIndex`. Its historical handles are `handle` and `ownerHandle`.

```js
const editor = item('editor', 'Editor').children(label('Auto-save is enabled.'));
const sections = accordion('sections').children(editor);
const status = label('Select a preference section.');

if (app.supports_disclosure_change_notifications()) {
  sections.on_disclosure_change(event => {
    status.label(event.expanded ? 'Editor open' : 'Editor closed');
  });
} else {
  editor.on_change(event => {
    status.label(event.checked ? 'Editor open' : 'Editor closed');
  });
}
app.mount(column().children(sections, status));
```

A registered owner handler receives the existing record in place of ordinary
`on_change`. Pass `null` to restore ordinary routing. Changes to an existing
handler apply to later records in the same drain. If a callback first enables
this category during a drain, it takes effect on the next drain. The Node
builder runs dispatch automatically in `step()`; use `step_only()` to keep the
records for manual polling.

For a manual drain, look for `'disclosure-change'` in
`app.interaction_notification_categories_v1()` and use
`app.poll_interaction_notification_v1()`. Each poll consumes one record
without invoking handlers. Some older addons can lack the callback route.
Use the capability probe for the delivery path you choose. The widget
references can be absent in manually polled records and expire when their
nodes are removed. Snapshot values and handles can be retained. Removing a
node discards its pending records. Disposing the App from a post-step handler
ends dispatch and discards unread records.

Run the [JavaScript workspace preferences example](../bindings/node/examples/workspace-preferences.cjs)
with a matching addon. The [TypeScript example](../bindings/typescript/examples/workspace_preferences.ts)
uses the same API and checks the Accordion handler against the published types.

```sh
cmake -S bindings/node -B build-node -G Ninja -DCUI_BUILD_NATIVE=OFF
cmake --build build-node --target cui_node_bindings
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/node/examples/workspace-preferences.cjs
CUI_NODE_ADDON="$PWD/build-node/cui.node" node bindings/typescript/examples/workspace_preferences.ts
```

Run the `.ts` example directly with Node 22.18 or newer, or compile it first.
Pass a font path to the JavaScript example to open a window with a native-capable addon.

## Handle expansion in Go

Call `app.SupportsDisclosureChangeNotifications()` before registering
`OnDisclosureChange` on an Accordion or Collapsible. Its
`DisclosureChangeNotificationV1` reports the affected `Node`, its
`OwnerNode`, `Previous`, `Expanded` and available input evidence.

```go
support, err := app.SupportsDisclosureChangeNotifications()
if err != nil {
    return err
}
if support {
    sections.OnDisclosureChange(func(change cui.DisclosureChangeNotificationV1) {
        fmt.Printf("Section %d expanded: %t\n", change.Handle.Slot, change.Expanded)
    })
} else {
    editor.OnChange(func(change cui.Event) {
        fmt.Printf("Editor expanded: %t\n", change.Checked)
    })
}
```

Call `Dispatch()` after `Step()`, or let `Run()` dispatch each native frame.
Each event uses the owner's current handler if registered, with ordinary
Change on its affected Item or Collapsible as the fallback. Call
`SetDisclosureChangeHandler(nil)` to restore ordinary routing. Enabling
the category during a drain takes effect on the next drain. Once enabled,
adding or clearing a handler applies to later records in the current drain.

For manual delivery, `app.PollInteractionNotificationV1()` returns one
record with `DisclosureChange` set. It consumes the record without calling
the handler. A copied notice owns its values and handles. Widget
pointers can be absent and follow the node's lifetime. A removed node's unread
records are discarded. A post-step handler can update other widgets or close
its App. Closing releases handlers and discards unread events.

Run the [Go workspace preferences example](../bindings/go/examples/disclosure_preferences/main.go)
with the bundled provider.

```sh
cd bindings/go
go run ./examples/disclosure_preferences
```

The same example can use a shared provider with the `cui_dynamic` build tag.
To open a window, use a native-capable provider and pass `-font FONT.ttf`.
[Go provider setup](GO_BUILDERS.md)

## Handle expansion in Rust

Probe `app.supports_disclosure_change_notifications()` before registering
`app.on_disclosure_change(owner, handler)`. The fluent builder also accepts
`.on_disclosure_change(handler)?`. Register on an Accordion or Collapsible.
The event's `metadata.node` identifies the affected Item or Collapsible.
`owner_node` identifies its owner if it still resolves. The snapshot includes
previous and final expanded values and available input evidence.

```rust
use std::{cell::Cell, rc::Rc};

let editor_expanded = Rc::new(Cell::new(false));
let state = editor_expanded.clone();
if app.supports_disclosure_change_notifications() {
    app.on_disclosure_change(sections, move |event| {
        if event.metadata.node == Some(editor) {
            state.set(event.expanded);
        }
    })?;
} else {
    app.on_change_event(editor, move |event| state.set(event.checked))?;
}

app.step(0.016)?;
app.dispatch()?;
app.text(status, if editor_expanded.get() { "Editing preferences" } else { "Ready" })?;
```

Run handlers with `dispatch()` after `step()`, or use `frame()` or
`run_with()`. The handler replaces ordinary Change for records from that
owner. Use `clear_disclosure_change_handler(owner)` to restore delivery to
ordinary Item or Collapsible handlers. A callback can update captured app
model state. Apply CUI changes after dispatch, such as in the `run_with`
hook, when you have a mutable App borrow. Removing the owner or closing
the App releases its handler captures.

For manual delivery, match `InteractionNotificationV1::DisclosureChange`
from `poll_interaction_notification_v1()`. Polling consumes the record once
without invoking the callback. Callbacks borrow the snapshot for the call.
Clone it to retain its values and historical handles. A resolved Node is
only valid while its generation remains live.

Run the [Rust workspace preferences example](../bindings/rust/examples/disclosure_preferences.rs)
with the bundled provider.

```sh
cd bindings/rust
cargo run --locked --example disclosure_preferences
```

For a native window, use a native-capable provider and pass the TrueType
font path after `--`. [Rust provider setup](RUST_BUILDERS.md)

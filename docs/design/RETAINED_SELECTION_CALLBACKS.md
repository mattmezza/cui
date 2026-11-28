# Retained single-selection callback checkpoint

Audited from `f4f9a894`. The
[SELECTION projection](../BRIDGE_VALUE_NOTIFICATIONS.md#complete-selection-producer-allowlist)
already captures the selected Item in the bridge's ordinary Change record.
The proposed binding callbacks observe that same record.

## Existing producers

| Owner | State and reducer result | Existing enqueue |
| --- | --- | --- |
| RadioGroup | The bridge owns the selected slot. It maps the styled radio result's selected CUI ID back to a direct Item. | After the group reports `changed`, with the resulting Item handle. Standalone Radio has its own contract. |
| Tabs | The bridge owns the selected slot. The Tabs reducer takes the selected CUI ID and renders its active panel. | After the bridge's Tabs adapter reports a change, with the resulting tab Item. |
| Select | The bridge owns popup state and the selected slot. The Select adapter compares initial and final selection across a submission. | One final Change when the comparison differs. A batch returning to its starting item can be silent. Opening or dismissing the popup alone queues no Change. |
| List | The bridge owns list viewport state and one selected slot. Its List adapter reports activation, including activation of the already selected row. | The existing Change carries the selected row even if a previous record had the same handle. Keep the repeat. |
| Stepper | The bridge owns the selected slot. Button layouts read the existing changed result. Visual layouts collect a navigation request and apply its index inside the bridge. | The chosen step Item is captured after that existing write. Foreign observation adds no permission to grant or deny native navigation requests. |

All five queue active-frame Change with the bridge's normal order and capacity.
An enqueue copies the owner's slot and generation, node kind, frame and the
selected Item handle. The legacy selected handle is the same and the legacy
numeric value is its slot. These producers have no text payload. They provide
no prior selection, list position, source, input index, modifiers or activation
reason. Ordinary selection setters, including clearing a selection, stay silent.

A nonzero selection is captured only while the Item belongs to the owner.
An invalid nonzero slot produces its existing Legacy projection. The wire
permits `{0,0}` for a selection record produced with a zero model value. Keep
that representation available without introducing a producer or an empty
selection event. Pending records preserve the full handle after Item removal.
The existing poll skips a removed owner. If that owner remains live, an Item
removed and recreated at the same slot cannot match the queued generation.
The model may already have changed when an enqueue fails. Existing queue
prefix, overflow reporting and removal rules still apply.

## Proposed binding contract

- Add optional `on_selection_change` or `OnSelectionChange` on precisely the
  five owners above. Reuse the owning selection event shape where the binding
  already exposes it. An app gets the copied selected handle, optional live
  Item and the existing metadata. Keep the selected handle even when the item
  can no longer be resolved. Resolve live items by the full handle. Rust can
  borrow the owning event during the call and let the handler clone it.
- Probe optional V1 symbols, exact layout, version, and the advertised
  SELECTION bit before a handler or opted-in mount takes effect. Keep the
  current ordinary Change behavior on older providers. Preserve initial,
  manual-value and component polling APIs and exhaustive variants.
- Decide the opt-in mask at dispatch entry. An active category uses the
  owner's current handler at delivery and otherwise falls back to ordinary
  Change. Registering the first owner during a drain takes effect the next
  time it starts. Clearing or removing the last owner drops the opt-in next
  time. Keep the ordinary dispatch buffer limit and each other active
  feature's existing allowances.
- For a typed delivery, verify CHANGE, matching live owner and kind, coherent
  frame metadata, empty text, complete selected slot and generation or
  `{0,0}`, matching legacy handle, and numeric slot equality. Optional node
  resolution may fail for a historical Item. Report a malformed consumed
  record through the provider error path and an undersized buffer through the
  normal capacity path without consuming that record.
- Invoke the typed handler once in place of ordinary Change. Dispatch runs
  synchronously after step on the UI owner thread. Manual polling consumes the
  exact same record without calling any handler, and reading selection or paint
  results is silent. Handler registration, callback-driven changes, removal,
  reentrancy and shutdown follow the binding's existing dispatch rules. This
  notification describes already applied selection. Input acceptance,
  consumption, propagation and platform default prevention remain separate.

A legacy Change adapter could reuse old fields, but would bypass typed
negotiation and classify unrelated owners that happen to carry Item handles.
A second queue would change record order, capacity and ownership. Exposing
native per-transition requests would require a different authority and timing
contract. This proposal needs no bridge ABI, renderer, dispatch architecture or
C reducer changes.

## Binding coverage and delivery

| Surface | Present support | Independently reviewable slice |
| --- | --- | --- |
| Immediate C | Existing component-specific request and observer APIs. | Keep the existing signatures and synchronous timing. |
| Retained C | Optional V1 manual SELECTION poll and ordinary Change. | Keep the existing ABI and producer behavior. |
| Python | Frozen manual SELECTION snapshot and ordinary Change. | Implemented `on_selection_change` and capability probing with [headless tests](../../bindings/python/test_selection_callbacks.py) and a [runnable deployment review](../BRIDGE_VALUE_NOTIFICATIONS_PYTHON.md#handle-applied-selection). |
| JavaScript and TypeScript | Frozen manual SELECTION snapshot, TypeScript declaration and ordinary Change. | Implemented `on_selection_change` and capability probing with [headless tests](../../bindings/node/test/selection-callbacks.test.cjs), [TypeScript checks](../../bindings/node/test/selection-callbacks.types.ts) and [runnable deployment reviews](../BRIDGE_VALUE_NOTIFICATIONS_JS.md#handle-applied-selection). |
| Go | Owning manual selection variant and ordinary Change. | Implemented `OnSelectionChange` and capability probing with [bundled and shared bridge tests](../../bindings/go/cui/selection_callbacks_test.go) and a [runnable deployment review](../BRIDGE_VALUE_NOTIFICATIONS_GO.md#handle-applied-selection). |
| Rust | Owning manual selection enum variant and ordinary Change. | Implemented `on_selection_change` and capability probing with [bundled and shared bridge tests](../../bindings/rust/tests/selection_callbacks.rs) and a [runnable deployment review](../BRIDGE_VALUE_NOTIFICATIONS_RUST.md#handle-applied-selection). |

Menu, DropdownButton, ComboBox, Command, Tree and ButtonGroup already have
their own typed contracts. Accordion, Carousel, Sidebar, Dock and Settings
keep their existing records. Standalone Radio and multi-selection controls do
not get a single-Item observer through this proposal.

Before implementation, the headless C selection and value suites, Python
manual value suite, and Rust shared ButtonGroup and manual value suites
passed. The [C selection tests](../../tests/unit/test_bridge_selection_notifications.c)
exercise all five producers, repeated List activation, a net-zero Select
batch, silent setters, a replaced generation, disabled controls, capacity and
legacy interleaving. Each binding slice will add real input and fallback
checks, a shared FIFO test, manual consumption, historical selected handles,
handler removal and a reproducible app. Probe older capability and malformed
synthetic records separately. Native behavior stays covered by its own tests.

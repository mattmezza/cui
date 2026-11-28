# Retained ComboBox callback checkpoint

Audited at `9182ecc9`. The [immediate C ComboBox contract](../COMBOBOX_EVENTS.md)
and the [retained notification contract](../BRIDGE_VALUE_NOTIFICATIONS.md#combobox-change-reasons)
give applications different access to the same control. The retained builder
uses the bridge-owned query and selected Item. Items belong to the retained
tree. UI setters and programmatic state updates keep their existing behavior.

| Interaction | State and results | Existing delivery | Timing, payload and lifetime |
| --- | --- | --- | --- |
| Query edit | Immediate C edits the supplied single-line model and reports `query_changed`. The retained bridge owns its editor. Typing and confirmation can occur in one step. | Retained generic Change or opt-in V1 Query on the same queue. | One aggregate record per step with the final query and selected Item at the first enqueue site. Copied text is bounded to 4096 UTF-8 bytes. The Item handle includes its generation. |
| Selection | Immediate C writes to the caller's selected ID. Its optional synchronous observer runs at each existing write. Retained C stores the effective selected Item in its own node. | Retained generic Change or opt-in V1 Selection. The bridge enqueues only for the existing aggregate `changed` result. | Follows Query when both are emitted in the same step. It carries the same query and the selected Item after the bridge's write. Delayed polls resolve a live Item only when the saved generation still matches. |
| Confirmation and popup | Same-value confirmation, unmatched Enter, navigation and opening or dismissing the popup retain ComboBox-specific behavior. | No distinct retained activation, submission or popup lifecycle record at this seam. | Query-only edits can report Query. Callback dispatch cannot infer confirmation solely from a key, text or selection record. |
| Setters, disabled or omitted widget | Setters may replace text or the selection. Disabled or omitted controls do not reduce user input. | Silent unless the existing reducer observes a later eligible change. | Removal suppresses pending records with a stale ComboBox origin. A surviving ComboBox may deliver a historical handle to a removed Item. Shutdown discards undrained records. |

## Compatible contract

Add one optional retained owner handler (`on_combobox_change` or the binding's
equivalent) for already-applied Query and Selection. Use the existing typed
record and capability probe. The reason distinguishes both notifications. This
is the same post-step dispatch as ordinary Change. It has no influence on value
acceptance, input consumption, propagation or platform defaults. The event
has a frame and copied query and Item handle. No originating input index,
pointer evidence or accessibility source is available at this bridge seam.

A typed handler substitutes for generic Change on the same ComboBox record.
Ordinary Change still works without it. Check the exact optional category
before storing a mounted handler or attaching a builder that opts in. Rust
checks on its builder's already-created node before storing a handler. Clearing
should remain available and restore ordinary routing. A failed registration
preserves the previous callback. Keep the dispatch category mask stable within
a drain and select the current handler per record, so clearing in a callback
can restore legacy delivery for the following record. Keep each runtime's
existing dispatch counts, error handling, mutation and teardown rules.

Use the shared bounded FIFO, its existing copy and retry protocol, and the
runtime's existing ordinary text limits when enabling only owner categories.
Manual polling consumes the same queue. It never dispatches handlers or replays
side effects. Handlers and userdata live until cleared, owner removal, or app
shutdown. The existing immutable or cloneable records can be kept after
delivery. Copies retain their query and generation-qualified identity, and live
widget references can go stale. No C layout change or allocation is needed.

## Alternatives and implementation slices

Two per-reason handlers would give separate fallback controls but duplicate
registration for owners that need both values. A single discriminated record
already expresses the distinction with a familiar change callback. Exposing
per-transition C callbacks to bindings would change aggregation and require
callback reentrancy while the C bridge is reducing input. Reading generic text
or current selection cannot recover the original reason or historical Item.
A second queue would duplicate records and alter cross-component ordering.

| Surface | Existing support | Planned slice |
| --- | --- | --- |
| Immediate C | Synchronous selection observers and frame results | Retain timing, ownership and omission rules. |
| Retained C | Manual shared queue with typed Query and Selection | Use manual polling. No C API change. |
| Python | Typed manual polling and generic dispatch | Implemented and verified with a runnable deployment-region form, older provider, mutation and mixed-queue tests. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-combobox-changes-in-python) |
| JavaScript and TypeScript | Typed manual polling and generic dispatch | Implemented owner handler, type declarations, exact addon mask and capacity tests, older provider, and runnable forms. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-combobox-changes-in-javascript-and-typescript) |
| Go and Rust | Typed manual polling and generic dispatch | Implemented owner dispatch, live setters or app-borrowed builder, and runnable deployment forms. Headless checks exercise shared, bundled and older providers. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-combobox-changes-in-go-and-rust) |

Exercise real queued input with multiple query updates and confirmation in one
step, historical Item generations, mutation before and during dispatch,
manual polling, legacy fallback, disabled state, teardown and a provider
without the category. Run the existing C retained queue and immediate ComboBox
tests alongside binding tests. Keep unsupported physical accessibility and
per-input retained interaction evidence explicit.

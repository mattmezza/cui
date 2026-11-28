# Retained Command callback checkpoint

Audited at `715d1680`. This extends existing typed Command notifications
through the language builders' opted-in post-step dispatch. The bridge
producer, FIFO, V1 wire layout and legacy projections are described in
[Retained Command notifications](RETAINED_COMMAND_NOTIFICATIONS.md).

| Interaction | State and existing result | Payload and timing | Lifetime |
| --- | --- | --- | --- |
| Query | The bridge owns the edit buffer. A setter can change the query on the next submission. Typing can produce one aggregate edit. | A Command CHANGE owns the raw query and optional selected Item. Explicit programmatic updates carry that source but no input index. If a query selects a new Item, its selection record precedes the query record. | The shared queue copies UTF-8 up to 4096 bytes plus a terminator. A copied identity can outlive its related Item. |
| Selection | The reducer owns selection. Pointer, keyboard or accessibility navigation can commit several selections within one step. A model-only loss is silent. | A Command CHANGE owns the selected Item and query. Source and frame-local index appear only where established. | Same queue and ownership as Query. The getter reports final selection; each event preserves its own snapshot. |
| Activation | The reducer accepts a confirmation. It can accept the same Item again. Existing Item Click and immediate C confirmation remain available. | An Item CLICK projects to typed ACTIVATE with its historical Command owner and optional input evidence. The text payload is empty. | A stale origin is skipped by the queue. Surviving snapshots retain their copied handles even after removal of live objects. |
| Cancellation | Empty-query Escape has no retained cancellation event. Immediate C can opt into a synchronous cancellation request with a separate contract. | No retained record. Clearing a nonempty query follows the Query path. | No change to ownership, dispatch or cancellation. |

## Compatible callback contract

Register both optional handlers on the Command. `on_command_change` receives
Query and Selection, distinguished by the typed reason. `on_command_activate`
receives confirmed Items. Go uses `OnCommandChange` and `OnCommandActivate`.
Registration uses each binding's existing mounted checks and clear conventions.
A detached tree that opts in requires the exact V1 Command capability before
allocating nodes. A mounted registration probes before replacing existing
handler state. Manual polling remains available in all bindings.

Deliver the same payload as manual polling. A local change handler replaces
ordinary Command Change for that record. Activation targets the handler of its
captured Command owner and preserves the Item as the notification origin. With
no typed activation handler, the Item's ordinary Click remains the fallback.
The same callback is eligible once per record. An application should choose
one path for each side effect. Handler return values affect neither the applied
state nor input consumption, propagation or platform defaults.

Run after step through the existing drain. Resolve opted-in categories at its
start and current handlers at each record. New category registration during
a drain starts on the next drain. Clearing a handler restores legacy delivery
for later records. Preserve each binding's counts, error propagation and
shutdown behavior, including existing bounds on ordinary text. No new
queue, allocations in the C reducer, asynchronous dispatch or reentrant
native submission. Bindings retain callbacks and captures until cleared, the
Command is removed, or shutdown. Owned snapshots can be deferred. A Rust
handler can clone its borrowed record and apply UI changes after dispatch.

## Alternatives and delivery

A handler on every Item would require callers to repeat registrations to
handle one palette's actions. An all-reasons handler would force applications
to replace unrelated Change or Click callbacks. Enqueuing an additional
Command activation would break FIFO multiplicity and repeat side effects.
Moving callbacks to the native reducer would change timing, threading and
life cycle. The two owner handlers project the existing records without those
changes.

1. **Implemented.** Python builders and a runnable Reports palette use the
   existing queue. Headless tests cover original order, repeated same-step
   confirmation, keyboard and pointer evidence, manual polls, independent
   fallbacks, an older provider, removal and shutdown.
   [Python guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-command-events-in-python)
2. **Implemented.** JavaScript and TypeScript use the native addon's exact mask
   and keep the ordinary queue's text limit for Menu and Command-only dispatch.
   Tests cover compatibility with an older provider, legacy fallbacks, mixed
   FIFO order, strict declarations and runnable headless examples.
   [JavaScript and TypeScript guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-command-events-in-javascript-and-typescript)
3. **Implemented.** Go and Rust preserve their existing dispatch counts
   and copied or borrowed handler arguments. Tests exercise same-step
   repeat confirmation, legacy fallback, manual polls, compatible providers,
   removal and shutdown. The examples run against shared and bundled providers.
   [Go and Rust guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-command-events-in-go-and-rust)

The current Command typed poll works in C and all five language builders.
Retained C continues to use the manual poll and native runner's after-frame
hook. This proposal leaves retained cancel requests and adapter-specific
physical accessibility acceptance outside the callback slices.

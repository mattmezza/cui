# Retained Tree callback checkpoint

Audited at `d14bbc69`. This proposal adds owner handlers to the language
builders. The [retained Tree notification contract](RETAINED_TREE_NOTIFICATIONS.md)
and the [synchronous immediate C API](../TREE_EVENTS.md) define the existing
state ownership and dispatch behavior.

| Interaction | State and result | Retained record and timing | Ownership and lifetime |
| --- | --- | --- | --- |
| Selection | The bridge publishes the final selected Item. Immediate C can observe each applied change. | A Tree Change reports the net selection once after reduction. A→B→A produces no record. The prior and final Item handles describe the change. | The shared queue stores handles and numeric evidence. The Items can be removed before poll or after a snapshot is copied. |
| Expansion | The bridge applies the Items' final expanded flags. Immediate C can observe each transition. | One Change per branch Item with a net difference. These follow selection in preorder. The record contains the owner Tree and the expanded flag. | The branch is the origin. The queue skips stale origins. A snapshot may carry historical handles. |
| Row invocation | The Tree accepts an invocation independently of whether its selection changes. Immediate C reports every accepted invocation and returns the last invoked key. | When capture is enabled, an Item Click follows the aggregate changes for that Tree. Accepted invocations appear in input order, including repeats of the same row. The typed record adds the owner Tree. | The existing bounded queue stores the record with empty text. Disabling capture preserves records already queued. |
| Setters, omission and disabled state | Setters and cursor repair do not constitute user input. Disabled or inert Trees do not reduce these actions. | No new interaction records. | Existing capacity, removal, and shutdown rules apply. |

Each typed record includes the source and frame-local input index that the
producer can establish, independently. A typeahead event can have an input
index without a known source. A change that summarizes several transitions
carries evidence for the transition to the final value. Queue order can differ
from input index order. The delivery API adds no synthetic accessibility action.

## Compatible callback contract

Provide optional `on_tree_change` and `on_tree_activate` on the Tree builder,
using the binding's usual naming and clear conventions. The first receives
typed Selection or Expansion snapshots. A Selection originates at the Tree.
An Expansion originates at its branch Item and routes through the captured
owner handle. Each handler replaces the ordinary Change for the corresponding
record. The second receives typed Item invocations and routes through the
captured Tree owner. With no typed handler, ordinary Tree or branch Change and
Item Click stay available for their respective records.

Registering an activation handler enables the existing opt-in producer.
Explicitly disabling capture stops future invocation records and preserves the
handler and pending records. Clearing the handler restores Item Click delivery
and leaves capture as configured. An explicit registration enables capture
again. A detached Tree with a typed handler requires the exact V1 capability
before attachment. Rust's app-borrowed builder configures an already
attached node and checks capabilities before changing it.
An activation handler also requires the capture setter,
including when capture has been paused. A mounted registration probes before
changing stored callbacks or capture. Setter errors preserve the old callback
and capture state.

Dispatch runs in the existing drain after step. Keep a category mask for the
whole drain and look up the current handler for each record. A category first
enabled during dispatch starts on the next drain. Clearing restores legacy
delivery for later records. Each record is consumed once. Manually polling has
no dispatch effects. Applications should perform each side effect through one
chosen path. These are applied notifications. Handler results do not affect
value acceptance, consumption, propagation or platform defaults. Native
reduction remains synchronous with its existing reentrancy constraints.

Use the existing dispatch counts, error propagation and supported teardown of
each binding. Handlers and their captures remain retained until cleared, the
Tree is removed or the app shuts down. Dropped origins do not invoke handlers.
Bindings copy numeric evidence, handles and the existing legacy snapshot.
Owned snapshots may be deferred after removal or shutdown, when live node
references can become stale. Rust callers may clone a borrowed callback record
before deferring work. Preserve ordinary text buffer limits when dispatch
includes only Menu, Command and Tree categories. No additional C queue,
variable-size Tree payload or reducer allocation is needed.

## Alternatives and delivery

Per-row handlers would duplicate registrations in large Trees. A single
handler for all reasons would replace unrelated legacy callbacks. A second
queue would require a new interleaving guarantee and risk duplicate actions.
Native callbacks on every transition would change multiplicity and could
reenter the bridge during reduction. Owner handlers use the existing snapshots
and leave the immediate C API available for per-transition observation.

| Surface | Available at this checkpoint | Planned slice |
| --- | --- | --- |
| Immediate C | Synchronous per-transition observers and ordinary result access | Existing API remains authoritative for those lifetimes. |
| Retained C | Manual shared FIFO, typed selection/expansion and opt-in invocation | Manual polling remains the supported retained C interface. |
| Python | Typed manual poll, ordinary callbacks, explicit capture setter | Implemented owner handlers and a runnable document preview. Tests cover queue order, capture, fallbacks, compatibility and teardown. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-python) |
| JavaScript and TypeScript | Typed manual poll, ordinary callbacks, explicit capture setter | Implemented owner handlers, strict declaration checks, exact addon mask and text capacity tests, and runnable previews. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-javascript-and-typescript) |
| Go and Rust | Typed manual poll, ordinary callbacks, explicit capture setter | Implemented owner handlers and document previews with shared and bundled providers. Tests exercise net ordering, repeat invocation, fallback, removal, shutdown and an older provider. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-tree-events-in-go-and-rust) |

Test retained behavior with actual routed input, repeated invocation in one
step, zero net changes, available pointer and keyboard evidence, manual
polling, disabled and removed rows, disposed builders and baseline providers.
Preserve existing stale-origin and saturation behavior in the C tests.
Physical accessibility acceptance remains outside these slices.

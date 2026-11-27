# Retained Tree notification checkpoint

Reviewed against `aa1a5a8a`. This proposal extends the retained event coverage.
The synchronous C contract is described in the [Tree event guide](../TREE_EVENTS.md).
The compatible C projection and Python, JavaScript and TypeScript binding
support are implemented. Go, Rust and retained row invocation are pending.
[Retained API](../BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion)

## Existing behavior

| Operation | State owner and immediate result | Retained record and lifetime |
| --- | --- | --- |
| Selection | The immediate reducer writes its selected key. Its observer runs after each distinct write. The bridge supplies a local key seeded from its selected Item and publishes the final Item afterward. | One Tree CHANGE if the selected key differs at the end of reduction. It carries the final Item handle and its scalar slot. No record for A→B→A in one step. |
| Expansion | The immediate reducer edits each row's expansion flag and observes each transition after its rebuild attempt. The bridge builds that array from its retained Items' checked flags. | The bridge applies final flags and emits one Item CHANGE per net difference, in preorder after the Tree selection record. The Item's checked snapshot is the final expansion. |
| Row activation | The immediate reducer reports each accepted row invocation and stores the last activated key in its result. Repeating the same row still invokes it. A branch toggle only changes expansion. | The retained renderer does not forward row invocation. A selection caused by invocation may be visible through the existing selection record. |
| Setter, rebuild, omission, disabled | Setters update bridge-owned state. Rebuild and cursor repair do not constitute user input. | These operations emit no Tree records. The queue drops stale origins on poll. A surviving record can still carry a historical, removed related Item. |

Baseline Tree, Tree events, standalone Tree Base, controlled sibling, and retained
Command regression tests passed under the isolated Linux runner.

## Compatible selection and expansion contract

Add one opt-in tag to the existing fixed-size V1 value union. It adds a typed
reason, a related handle, and proven source/index fields to the existing CHANGE
records. For a selection the enclosing node is the Tree, the new Item is
`legacy.selected`, and the related handle is the Item selected at the beginning
of the step, or zero. For an expansion the enclosing node is the Item, its
owner Tree is the related handle, and the final expansion is `legacy.checked`.
The prior expansion was the opposite of this boolean because the record
requires a net difference.

Use the immediate observers to copy the input evidence of the last transition
to the final value. Evidence identifies that transition even when the typed
snapshot summarizes multiple writes. Absence of a proven source or index is
explicit. In particular, typeahead TEXT can supply an index without a keyboard
source. The Item ordering and frame stay those of the prior queue, even if
the triggering input indices have a different order. Keep the exact legacy
records and projection for callers that omit the new bit.

The bridge owns state; these are notifications of already applied state. The
observers borrow bounded stack storage during reduction and copy only numeric
evidence. A poll copies handles and fields and has no callbacks or allocations.
Stale origins, capacity failures, setter behavior, and input consumption retain
their current contracts. The V1 union and legacy structs retain their size.

Putting raw transition callbacks on the legacy queue would change callback
multiplicity, delivery order and capacity. Comparing only final state preserves
those properties but forfeits input evidence that the reducer already provides.
Forwarding row invocation as an ordinary Click would invoke existing handlers
on retained Tree Items for the first time and consume their existing queue
capacity. Selection is insufficient as a substitute for invocation, since it
misses repeated invocation and confuses keyboard movement with activation.

## Implementation slices

1. Add the compatible C projection for net selection and expansion. Verify
   legacy order and fields, keyboard and pointer evidence, unknown typeahead
   source, same-step net-zero behavior, disabled behavior, stale handles, queue
   capacity and the unnegotiated view.
2. Add the equivalent typed snapshots to Python, JS/TS, Go and Rust with
   runtime negotiation, runnable examples and fallback to the legacy views.
3. Design and verify opt-in retained row invocation separately from the
   compatible projection. A producer-level opt-in can preserve default queue
   occupancy and use the same FIFO once enabled. Specify legacy poll behavior,
   ordering relative to aggregate changes, queue saturation, and repeated
   invocation before exposing that event. A separate activation FIFO would
   require an additional drain path and ordering contract. Keep the immediate
   per-transition API available in every slice.

Only the immediate C APIs provide every applied transition and row activation
today. The retained projection proposal does not confer a new accessibility
ability on TREEITEMs. See the [immediate contract](../TREE_EVENTS.md#row-activation).

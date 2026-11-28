# Retained Tree notification checkpoint

Reviewed against `aa1a5a8a`. This proposal extends the retained event coverage.
The synchronous C contract is described in the [Tree event guide](../TREE_EVENTS.md).
The compatible C projection for net selection and expansion and all five
language bindings are implemented. Retained C and all five language bindings
also support opt-in row invocation.
[Retained API](../BRIDGE_VALUE_NOTIFICATIONS.md#tree-selection-and-expansion)
Python, JavaScript and TypeScript also dispatch typed changes and invocations
to owner handlers.
[Callback checkpoint](RETAINED_TREE_CALLBACKS.md)

## Behavior before retained event extensions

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

Immediate C provides every applied transition. Retained C reports net changes
and can opt into each accepted row activation. The existing TREEITEM
accessibility capabilities apply. See the [immediate contract](../TREE_EVENTS.md#row-activation).

## Retained row activation checkpoint

Reviewed against `9f0af985`. The existing per-Tree reducer owns accepted
invocation. The immediate observer runs once for each accepted row invocation
after the reducer applies its selected key and cursor. Retained C supplies a
temporary selected key and publishes the final value. Its current Tree
selection and Item expansion snapshots are final-state CHANGE records.

| Surface | Current ownership and delivery | Proposed addition |
| --- | --- | --- |
| Immediate Tree | Caller owns the model, selected key and expansion storage. Its synchronous observer borrows a pointer for the call and may copy the metadata. | Existing observer, result and input routing apply. |
| Retained C | The bridge owns state. Manual polling drains historical snapshots after step. Default Item Click is absent for Tree. | Set `cui_bridge_tree_set_row_activation_v1` on the Tree to enqueue an Item Click per actual invocation. A separate `CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1` bit requests a typed ACTIVATE view. |
| Python, JavaScript and TypeScript | The shared poll understands typed Tree CHANGE. Wrappers also consume ordinary Item Clicks. | Builder tests cover activation opt-in, optional source/index, shared FIFO, stale origins and older provider preflight. TypeScript narrows Item and Tree ownership. |
| Go and Rust | The shared poll understands typed Tree CHANGE. Wrappers also consume ordinary Item Clicks. | Optional setter and typed delivery work with bundled and dynamic providers. Headless tests cover order, shared polling and callbacks, malformed owner handles and legacy fallback. Rust's explicit setter requires support for either boolean value. |

An activation carries the invoked Item as origin, a copied owner Tree handle,
the original frame, and independently optional source and input index from the
observer. The legacy projection is an ordinary Item Click with empty text and
zero value, checked and selected fields. Unnegotiated V1 polling delivers
ACTIVATE with payload NONE and a zeroed union. Existing optional Tree CHANGE
remains a separate tag so a consumer that understands only that tag can keep
polling safely. Removing the origin before polling drops its records under
the existing queue rules. Disabling capture or disabling a Tree leaves already
queued records intact.

Default capture is off. A successful owner-thread set changes only future
steps. A wrong kind, stale handle, invalid boolean or allocation failure leaves
the prior settings intact. Enabled Trees stage invocation evidence in one lazy
app-owned workspace bounded by the queue capacity. The bridge first appends
its existing selection and expansion snapshots for that Tree, then appends
invocations in observed order. The FIFO retains older records and the component
traversal order between Trees. On saturation it keeps the successfully enqueued
prefix and reports CAPACITY through the normal step result. Any applied state
survives saturation, as with existing queue producers. Invocations are applied
notifications. Polling cannot accept, reject, consume input or prevent a platform
default, and dispatch does not replay any mutations. Only the bridge's internal
observer runs during reduction. Foreign callbacks keep their existing dispatch
timing, effect and teardown rules.

A repeated invocation of an already selected row yields another Click. Keyboard
movement, typeahead, branch toggles, setters, disabled rows, disabled Trees and
inert or omitted Trees do not create invocation records. The bridge transports
evidence supplied by the current reducer and creates no new accessibility
action for TREEITEMs.

Default-on delivery would introduce callbacks and occupy queue slots in old
apps. Reusing the CHANGE tag for a third reason would require new wrapper
decoders to read existing safely negotiated streams. A separate queue would add
a drain path and ordering rules. A producer option and new value bit preserve
default behavior and the existing dispatch architecture.

The headless C tests exercise real pointer and keyboard input, repeated
invocation, legacy projections, cutoff priority, stale origins, and disabled,
inert and omitted behavior. The language binding slice will expose the same
opt-in. Browser gallery input and physical accessibility validation require
separate evidence.

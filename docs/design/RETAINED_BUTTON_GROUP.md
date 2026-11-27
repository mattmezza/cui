# Retained ButtonGroup design checkpoint

The Button family is one of the 78 catalog entries. ButtonGroup is a compound
control within that family. This checkpoint records the proposed retained API
and its compatibility boundary before changing production code.

## Existing coverage

| Route | Value ownership and events | Timing and lifetime |
| --- | --- | --- |
| Immediate Base and styled ButtonGroup | The caller owns the Boolean selection array. An optional group handler receives the activated ID, child index and proposed indices. It may accept by writing the array. Without a group handler, each child gets its own activation callbacks. The result counts accepted activations and callbacks. | Callbacks run synchronously during group submission in input order. The proposed indices and callback users are borrowed. The caller supplies a bounded workspace. |
| Retained standalone Button | The application owns its action behavior. The bridge queues one Click for each accepted activation, including pointer, keyboard and accessibility. | The bridge copies the target handle and frame sequence. Builders drain the queue on the application thread after stepping. Legacy Click carries no input-source field. |
| Retained RadioGroup and other existing single selections | The bridge owns the applied single selection. A typed notification can carry a copied selected handle. | Polling consumes the queue. It does not mutate the selected value. Destruction and stale-owner filtering follow the existing bridge rules. |

The immediate ButtonGroup default sends pointer-driven requests. Its existing
opt-in route includes keyboard and accessibility activation. Disabled and loading
children block activation. The styled wrapper paints joined geometry and delegates
the accepted activation checks to Core. The group must own its child layout: a
retained Row containing independent Buttons cannot reproduce this behavior.

## Proposed additive slices

1. Add a retained ButtonGroup kind with direct Button children, horizontal or
   vertical joins, and an owner-level focus treatment. The default is an action
   group. A child retains its ordinary queued Click and existing style setters.
   Reuse the styled C group so that input acceptance, joins, dimensions and
   focus evidence come from the existing component. Use one bounded scratch
   workspace per application, allocated when the first group is created.
2. Add explicit single and multiple selection modes, with a setter and getter
   using full direct-child handles. The bridge owns the applied value. Changed
   values are committed in submission order after reserving enough queue space.
   For each child activation, queue its ordinary Click followed by a group
   notification when the selection actually changed. A repeated selection in
   single mode is still a Click. A multiple activation toggles its child.
   Programmatic setters and removing a child update the value silently. Group
   background activation has no effect on the retained selection.
3. Expose construction, options and events through retained C, Python, JavaScript,
   TypeScript, Go and Rust. Probe versioned capabilities, provide real UI examples
   and verify existing providers. Keep the existing C/WASM example and its
   controlled requests as the authority for immediate-mode behavior.

For the selection slice, prefer an opt-in typed snapshot copied when the event
is queued. It should identify the initiating child, frame, available activation
source and event index, together with selected child handles in presentation
order. A stale child handle in a historical snapshot is permitted. A stale
owner follows the queue's existing discard behavior. Bound storage by the
existing event limit and the group child limit. An undersized caller buffer
must leave the event available for a retry. A change event represents an applied
value, and reading it neither requests nor repeats that change.

## Implementation status

The retained C presentation and selection slices are implemented. Selection
uses the styled group's existing typed child callbacks, so the toolbar keeps
its ordinary background and focus behavior. Each child callback can apply
the next selection before painting and enqueue the pair in the existing FIFO.
The expanded poller also drains ordinary notifications and delegates all
existing value masks to the V1 poller implementation. Legacy structs and queue
entry types remain unchanged. Python, JavaScript and TypeScript expose the
three modes, shared focus and ordered committed snapshots through the existing
dispatch paths. The JavaScript and TypeScript manual V1 poller preserves exact
frame sequences and uses the existing V1 projection for other components.
Probes distinguish an absent provider from an action-only provider. Go uses
the existing Dispatch loop for typed callbacks and adds PollButtonGroupEvent
for manual consumption without changing the existing Event struct. Rust
keeps its exhaustive Kind and notification enums and exposes groups through
a dedicated constructor and an owning notification type. Typed handlers use
the existing post-step order. They borrow the snapshot during the call and
apply UI mutations after dispatch or from the native after-frame hook.

## Alternatives and compatibility

Existing single-selection payloads hold one handle. Reusing that field alone
would lose the value of a multiple selection and make two notifications drained
after one step indistinguishable. Live getters are useful separately. A compact
delta could work for incremental display, but consumers would need to retain
every delta from a known starting selection to recover historical values.
Sharing the existing FIFO preserves ordering with surrounding Button events,
unlike a separate selection queue.

A synchronous foreign veto hook would require a separate lifetime and exception
contract. This feature can use the bridge's existing post-commit delivery
without introducing one. It needs no new input dispatch, owner reentrancy, or
end-of-frame retiming of immediate callbacks. Continue to expose the immediate
C request for callers who must reject changing a selection. No old ABI layouts
or kind values change. During a bridge step callers cannot reenter, destroy the
context or mutate its tree. Queued binding callbacks run under the existing
post-step and shutdown contracts.

The first slice should cover joined geometry, keyboard and pointer clicks,
disabled and omitted children, lifetime checks, capacity and legacy callbacks.
The selection slice should cover two activations in one step, exact copied
historical values, capacity, stale handles and old polling APIs. Bindings remain
documented omissions until their version probes, examples and tests land.

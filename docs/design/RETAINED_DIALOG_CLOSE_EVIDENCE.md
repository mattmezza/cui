# Retained Dialog close evidence checkpoint

Retained Dialog and AlertDialog already report completed closes. This proposal
adds the cause of observable built-in dismissals to the existing CLOSE record.
Named Footer activations use the separate
[activation contract](RETAINED_DIALOG_ACTION_EVENTS.md). Close evidence is
observational and follows the existing decision and focus policy.

## Existing coverage

| Route | State, timing and result | Available evidence at the decision |
| --- | --- | --- |
| Uncomposed AlertDialog Confirm or Cancel, and the legacy close icon | The Base surface update reads the routed activation for a previously submitted part. The close function writes the existing result, restores focus, and invokes the existing close callback. The bridge takes the result after submission. | The surface update already has the exact frame event index and expected part ID. Core may provide an activation snapshot for that event. |
| Composed default AlertDialog Footer or close icon | The styled Button submits and dispatches its existing accepted activations. The dialog action reducer applies one aggregate decision from the Button result. The bridge takes the completed close after composition. | The built-in emitter knows the part. There can be several accepted activations in that Button call, so the aggregate result alone cannot identify an event. |
| Escape and outside press | The Base surface update checks the existing routing, bounds, previous-frame admission and options. An accepted event closes through the existing reducer. A veto can leave the surface open. | The selected event and its frame-local index are available inside the existing loop. Escape is a routed key event and outside dismissal a routed primary press. Neither requires a Button activation snapshot. |
| Programmatic close request | One pending result is applied on the next admitted update. A later request can replace it. The completed lifecycle is delivered once. | The pending-request branch knows the programmatic cause. The completion supplies no input source or index. |
| Authored named Footer Button | Existing V1 opt-in activation captures its own immutable role and optional input evidence. The owner separately produces CLOSE through the existing action reducer. | There is no reliable one-to-one relation between queued Clicks and aggregate closure. No new linkage is proposed in this slice. |
| Immediate C callbacks, other surfaces, and omission | The existing observer runs synchronously where supported. Sheet exit can span frames. Removing or omitting a retained owner has its existing queue and lifecycle behavior. | These paths keep their current contracts. Sheet onset evidence would require separate retained storage and cancellation rules. |

The close result and focus transitions are owned by the surface. Foreign
callbacks run as consumers of the bridge queue after stepping. The current
CLOSE snapshot owns the result, frame and full owner handle and carries no
cause. The queue can already run out of capacity after the owner has closed.

## Proposed compatible contract

1. Add a negotiated V1 value category for completed retained Dialog and
   AlertDialog CLOSE records with a known cause. Start with the default Confirm,
   default Cancel, close icon, Escape, outside press and admitted programmatic
   request. A fixed-width payload carries the result, cause and optional input
   source and frame-local index. It fits the existing notification union on
   platforms with four-byte double alignment. The existing owner handle and
   completion frame remain authoritative.
2. Capture evidence at the branch that really completed the close. Borrow a
   pointer-free, stack-local output from the retained bridge's rendering call.
   Thread it through private surface and composition calls and copy it at the
   existing result drain. Public state, options, and composition descriptor
   layouts remain unchanged. Starting each submission with an empty output
   avoids leaking evidence across reopening, an omitted owner or a failed
   composition.
3. For a raw key or outside pointer event, record the existing reducer's event
   index and source when that event is accepted and completes the closure.
   For a built-in Button, reuse its existing accepted-activation observer
   and record the source and index of a single accepted activation where
   present. An aggregate with multiple accepted activations can still name
   the built-in part and must omit event-specific evidence. Apply the shared
   source and index presence flags independently. A programmatic request
   provides no input evidence. Never export a private part ID as a retained
   Button handle.
4. Record the cause only for the transition that produced the existing
   completed result. A veto, disabled route, absent control, repeated Escape
   or unadmitted snapshot yields no new record. When no cause is available,
   including an authored Footer close, retain the existing Surface payload.
   A completed close carries no implication about input consumption,
   propagation or platform default prevention.
5. Decorate the existing owner record. Unrequested polls and legacy callbacks
   see the unchanged Surface result, with the same frame, order and capacity
   behavior. A valid poll drains a record once. Copy-out contains no borrowed
   pointers or per-event allocation. Preserve the existing stale-origin filter
   and provider compatibility. A new language poll can request this category
   alongside named Footer activations while preserving the older poll methods.

## Alternatives

| Approach | Decision |
| --- | --- |
| Infer a cause from the close result, last input or an adjacent Click | Reject. Cancel, Escape and outside press often share a result. A previously queued Click can belong to another control or an earlier activation. |
| Append public state or V1 notification fields | Reject. Existing C callers allocate these structures and foreign decoders depend on the V1 extent. |
| Add a separate cause FIFO or callback dispatch path | Reject. It changes multiplicity, capacity or timing and can misalign the Close outcome with its cause. |
| Share a submission-local close snapshot through private reduction calls | Adopt. It preserves the delivery boundary, existing callbacks and focus policy. Animated Sheet causes remain a separate design. |

## Implementation and proof

1. Add the private capture path to the decision sites. Keep public wrappers on
   the existing path when there is no collector. Regression-test result,
   focus and callback timing alongside provenance. Cover default Footer,
   close icon, Escape, outside press, request-close, veto, nested owner,
   stale scope, reopen, and simultaneous input.
2. Add the optional C bridge projection and portable ABI checks. Verify
   ordering with the named Footer path, preserved old polls, unaffected
   Popover and Sheet closes, capacity, removal, and pointer, keyboard and
   core accessibility activation. Prove metadata presence and absence
   without treating injected accessibility as physical hardware acceptance.
3. Add independent binding slices after the C view is verified. Keep existing
   enums and managed callback signatures. Give current and older providers
   headless tests and examples in each binding. Update source metadata, skill
   resources and the roadmap only for supported coverage.

The private capture path and optional C bridge projection are implemented.
[The usage guide](../DIALOG_COMPOSITION.md#observe-a-built-in-close-from-retained-c)
describes the current contract. Python offers a
[typed close poll](../DIALOG_COMPOSITION.md#read-built-in-close-causes-in-python).
JavaScript and TypeScript offer a [typed close poll](../DIALOG_COMPOSITION.md#read-built-in-close-causes-in-javascript-and-typescript).
Go offers a [combined poll](../DIALOG_COMPOSITION.md#read-built-in-close-causes-in-go).
Rust offers a [combined poll](../DIALOG_COMPOSITION.md#read-built-in-close-causes-in-rust).
The named activation payload remains available independently.

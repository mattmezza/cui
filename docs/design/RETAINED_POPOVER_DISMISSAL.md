# Retained Popover dismissal checkpoint

| Path | State and results | Timing and ownership |
| --- | --- | --- |
| Immediate Base and Styled C | Legacy surface state owns the open flag, close decision and one-shot completed result. The opt-in controlled presenter accepts the application's boolean and proposes dismissal with `cui_popover_dismiss_request_v1`. | Decision runs synchronously before close and focus restoration. Controlled userdata and the pointer-free request are borrowed during submission. The legacy completed-close callback retains its existing lifetime. |
| Retained C | The Popover node owns logical open state. The owner writes it with `cui_bridge_set_open`. Built-in dismissals apply directly. A qualifying secondary trigger toggles once per step. The FIFO reports completed `CLOSE`. | Placement uses a copied record and the anchor's last completed bounds. A close result enters the bounded FIFO during a step. Node removal withdraws queued records by full generation. Anchor removal closes through the existing lifecycle. |
| Python, JavaScript, TypeScript, Go and Rust | Retained placement, focus policy, secondary trigger, explicit owner open/close and completed Close are available with a matching provider. | Language hooks consume the existing queue after a step. Synchronous immediate decisions and the new retained dismissal request are outside these builders. |

## Proposed contract

Add an opt-in flag to the existing exact-size retained Popover placement
record. An admitted Close button activation, Escape, outside primary press,
or an enabled secondary trigger while open proposes dismissal. The open
panel stays submitted. The app may accept after the step using the existing
`cui_bridge_set_open(app, panel, 0)` or leave it open by doing nothing. The
explicit setter keeps its scheduled completed Close, closed result and trigger
focus policy. Anchor removal still closes. A secondary trigger on a closed
panel retains its automatic opening behavior.

Copy each admitted built-in request into the existing bridge FIFO in
submission order with a typed REQUEST payload. A secondary press is
coalesced per owner and step by the existing trigger router, after ordinary
component submission. Capture the first admitted secondary press. Keep its
existing input consumption; built-in vetoes retain the immediate reducer's
unconsumed behavior. Queueing or accepting a request has no general
propagation or platform default effect. The outside target can act in the
same frame. Requests carry a historical node handle, frame-local index,
source, cause and proposed surface result. Include logical coordinates for
pointer evidence and modifiers for pointer and keyboard. Omit raw device and
contact IDs and key/action subcodes in this fixed record. Admission, disabled
or inert state, hidden anchor, and existing dismissal flags constrain emission.
No repeat occurs from reading or ignoring a record. Multiple built-in requests
may precede the owner's single decision. Old requests are snapshots; an owner
correlates them with its current workflow before applying them.

Use the remaining 32-bit V1 capability bit and a fixed member that fits the
existing payload union. Legacy pollers and typed polls without the bit skip
requests and still receive existing events. Copy the payload inline without
an allocation or retained handler. Queue exhaustion reports the existing
capacity status and leaves the panel open. Removal invalidates the owner
handle and drops unread requests for it. No callbacks or teardown occur
inside polling or in a consumer handler during `step`.

## Alternatives and implementation slices

An observer after automatic close cannot guard edits. A synchronous foreign
callback would require new lifetime, reentrancy and dispatch rules. Reusing
Dialog's completed-close payload would make pending requests ambiguous to an
existing consumer. A separate poll would lose ordering with the ordinary FIFO.
The immediate controlled presenter already defines matching input and rejection
behavior. Reuse it locally and leave its public contract intact. Future
payload tags beyond this one will need a separate negotiation extension.

1. Commit this coverage and compatibility checkpoint before production changes.
2. Add the retained C flag and copied payload on the existing presenter and
   FIFO. Add a runnable account-panel guard and headless regressions for
   multiple input, exact evidence, no replay, queue overflow, disabled/omitted
   surfaces, removal, secondary routing and legacy close behavior. Update the
   event matrices, consumer docs, source SDKs and skill. Run warnings-enabled
   builds, focused private-Xvfb CTest and the skill generator/test.

Foreign dismissal authorship is deferred. Keep existing binding smoke checks
and report native assistive-technology acceptance separately from injected
accessibility actions.

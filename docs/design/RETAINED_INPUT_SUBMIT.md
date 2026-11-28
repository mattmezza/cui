# Retained Input submit checkpoint

Reviewed against `a9dd65c5`. Immediate C already exposes eligible Enter
submissions through [Input events](../TEXT_INPUT_STYLED_EVENTS.md) and
[InputGroup events](../INPUT_GROUP_EVENTS.md). This checkpoint proposes an
opt-in retained submission notification using the existing queue. Retained C,
Python, JavaScript and TypeScript implement the contract. Go and Rust remain
open. [Submit guide](../INPUT_SUBMIT.md)

| Surface | State, results and timing at checkpoint | Ownership and forwarding |
| --- | --- | --- |
| Immediate Input | The caller owns the editor and state. Eligible non-repeated Enter sets the aggregate submitted flag and calls the optional text observer at that input's position in the reducer. A submitted value can be empty or read-only. | The observer borrows UTF-8 until it returns and holds no retained userdata. Masked and password-purpose fields redact event text. |
| Immediate InputGroup | The nested Input reports the same submit with its own target. Addon callbacks run during the same group submission with independent activation semantics. | The group borrows model, addon descriptors and handler for the call. |
| Retained Input and InputGroup | The node owns the editor and buffer. A frame with applied edits queues one aggregate CHANGE, with final UTF-8. InputGroup can queue its independent addon Click after that Change. The retained bridge drops the aggregate submitted flag. | Applications copy queued snapshots after a step. Form fields using these presenters are ordinary retained nodes. Settings owns its own fields. |
| Language builders | Existing Change callbacks run when draining after step. There is no Input Submit callback or typed view. | Older providers keep legacy callbacks and receive no automatic new traffic. |

## Proposed contract

Each standalone Input or InputGroup starts with submit capture off. An
owner-thread setter changes future steps and can opt in before the first
step. A Form field uses its own handle. Settings-owned fields, NumberInput,
OtpInput, Textarea, Editor, Command and ComboBox have separate input policies
and are outside this slice. Reject a wrong kind, invalid Boolean or stale
handle before changing state. No redraw or event is needed for setting it.

Forward each SUBMIT observed by the same immediate reducer. Do not infer a
submission from text edits, an addon Click, IME commits, a programmatic setter,
a Textarea newline or a global Enter. Eligibility remains that of immediate
Input, including read-only values and already-consumed, repeat, composition,
focus and disabled/inert guards. Submission has no form-validation, value
acceptance or final commit meaning. The observer never consumes an event or
changes platform handling.

The enclosing node is the Input or InputGroup. Attach the frame, available
keyboard source and frame-local input index. Preserve the corresponding
modifier bits when that indexed key is available. Copy the exact UTF-8
present when the observer runs, including the empty value. Carry a text
presence flag so a redacted payload is distinguishable from an empty value.
Only the bridge's internal observer runs synchronously. After the step the
same queue contains a new SUBMIT event with a copied snapshot. No callback,
userdata or pointer to text survives submission.

Append submits as the reducer observes them, in their input order. The
field's existing final aggregate CHANGE follows the submits. Its old
InputGroup addon Click still follows that aggregate Change. Component traversal
sets order across unrelated nodes. Other legacy events keep their old relative
order. This does not promise that a final Change precedes a Submit triggered
earlier in that frame. After opt-in, submits occupy the ordinary bounded
queue. They use at most 4096 bytes plus NUL per successfully copied record.
Saturation reports CAPACITY and preserves the prefix, including earlier live
records. Later edits still apply. Allocation failure uses the existing step
error path. Like all queued records, records with a removed origin are dropped.
Disabling capture leaves already queued records intact.

`cui_bridge_poll_event_ex` can return the new SUBMIT type for opted-in fields
with the usual separate text buffer. The Click-only poll skips it as a
non-Click. A value poll that requests the new category returns SUBMIT with
typed evidence, while the original V1 poll and masks without that category
skip it and continue to the next record. They keep their original event-kind
sets. These are views of one FIFO. A poll that skips a record consumes it.
Applications use one drain path and perform each side effect there. No poll
dispatches a callback or replays a mutation. On inadequate caller buffer the
record stays queued. This is additive to the enums and V1 union within the
existing layout, size and ABI version.

Default broadcast would change queue occupancy and introduce new legacy
events. Reusing CHANGE or CLICK would confuse write, activation and submission
and would fire existing handlers. Reporting only the legacy aggregate submitted
flag would lose multiple Enters and their intermediate text. A second queue or
a new global pre-dispatch hook would introduce a scheduling contract. The
producer opt-in and existing reducer observer provide exact delivery without
a new input-dispatch architecture.

## Implementation slices

1. Add the C setter, event and typed payload. Verify current legacy traces,
   multiple ordered text snapshots, input evidence, form context, read-only,
   disabled/inert/omission, repeat and IME guards, copy-out, capacity and
   removal. Keep bundled C SDK in sync.
2. Add negotiated Python and JS/TS builders and callback dispatch. Provide
   runnable form examples and verify old shared libraries, ordinary Change
   callbacks and one-time manual polling.
3. Add the Go and Rust builders and callback paths with matching installed and
   shared-provider validation. Update the coverage matrix and consumer skill.

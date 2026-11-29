# DatePicker popup observations

| Existing C path | State and aggregate | Callback and lifetime |
| --- | --- | --- |
| Base DatePicker and Calendar extension | Caller owns selection and popup. Returns Calendar aggregate. Caller composes the overlay. | Optional typed net CHANGE after trigger semantics. Callback and userdata are borrowed for the call. |
| Styled DatePicker and v1 presentation | Same ownership. Returns the legacy changed boolean, including false on late popup errors. Styled owns popup composition. | Same net CHANGE after paint and focus work. The payload is a copy, with trigger ID and frame. |
| Standalone trigger | Caller owns the popup and controls Calendar composition and close policy. | Trigger state and semantics only. |
| Presets and clear, and DateTime | Caller owns distinct typed values and popup storage. Each uses its own selection and close policy. | Value observations or applied result, with each facade's existing timing and lifetime. |
| Retained C and Python, JS/TS, Go and Rust | Existing retained single-date facade manages interaction state. | Existing supported value observation only. Popup evidence is outside these facades. |

Add `cui_base_date_picker_present_events` and `cui_date_picker_present_events`
to the immediate C event header. Keep the existing result with a separate popup
result containing final open state, whether a net edge occurred, and actual
callback count. C11 types and the legacy state, selection and options retain
their existing layouts. The Styled API keeps v1 trigger presentation.

Observe one net edge per active submission. Opening and closing in the same
call is silent. If a net edge remains after several edges, report its final
cause. Distinguish trigger activation, Escape, outside press, accepted Calendar
selection, picker disable and invalid Styled viewport. A same-date confirmation
can close the popup. The first range endpoint leaves it open. Escape in the year
or month chooser belongs to that chooser. A directly opened or closed overlay
supplies the next call's baseline. Omission, inert composition and layout-only
passes emit no callbacks. Picker disable and invalid viewport can close in an
active frame, with frame evidence and no input attribution. The popup result
describes the model's open state. A failed scope submission can leave that state
open.

Record the routed input index at the decision point. The public event targets
the picker trigger. Trigger activation, Calendar acceptance, Escape and
outside press carry the actual frame/index and source. Core activation
snapshots require current semantics admission, which follows the legacy
reduction. Preserve that order and omit the snapshot. The event adds no input
consumption, acceptance policy, propagation or native default prevention.

Keep existing selection callbacks at their current timing. Freeze popup
evidence first, notify selection first, then popup, synchronously before
returning. Base dispatches before caller-owned popup composition. Styled
dispatches after its own painting and focus changes. Reading either aggregate
never replays a callback. Handlers and userdata are borrowed for submission.
Payloads contain no pointers and may be copied. There is no allocation or queue.
Observers may mutate unrelated application state. Defer destruction, removing
active storage, or rebinding the picker until the call and frame consumption
finish. Recursive UI submission and destroying the context during dispatch
are unsupported.

An outer before/after comparison alone loses both the winning cause and correct
input evidence. Recomputing causes from the full input queue would duplicate
routing and misidentify input after later focus changes. A per-edge callback
would expose intermediate state and change synchronous mutation boundaries.
Record the existing transition decisions with optional private evidence and
preserve the legacy observer/result behavior.

Verify the additive Base and Styled APIs against their current reducer and
observer entry points. Cover pointer, keyboard, accessibility, same-date,
range, dismissal, callback order, net-zero batches, disabled/passive/omitted
submission, and copied payloads. Wire the standard WASM DatePicker to the
observer and verify it in headless Chromium. Presets, DateTime and retained
bindings keep their existing contracts and require separate lifecycle designs.

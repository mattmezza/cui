# Retained DatePicker popup events

| Existing path | State and input | Result, timing and lifetime |
| --- | --- | --- |
| Retained C DatePicker | The node owns one selected date, a Calendar and modal popup. Setters change values silently. Normal submission applies trigger and Calendar input. | The existing CHANGE queues the applied date and legacy text/scalar. The owning FIFO copies the payload and projects typed DATE when requested. Opening, dismissal and same-date confirmation currently add no records. |
| Immediate Base and Styled C | The caller owns the state and selection. Optional synchronous popup observations trace net changes at existing transition sites. | The existing selection observer runs before the popup observer. Popup metadata carries the routed cause and optional source/index. See [picker events](../PICKER_EVENTS.md#datepicker-popup-events). |
| Python, JS/TS, Go and Rust | Existing binding builders use the retained single-date node and ordinary date authoring. | Existing typed dates and callbacks stay supported. Language APIs for enabling and decoding the popup payload are outside this C slice. |

Add per-node `cui_bridge_date_picker_set_popup_events_v1`, accepting 0 or 1
between steps on the owner thread, off by default. Advertise the
`CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1` capability. Enabled DatePicker nodes
queue at most one LIFECYCLE record per step with an open bit, stable reason,
source and frame-local event index when available. Use the shared immediate
reducer and preserve its legacy presentation and value result. Disabled and
invalid-viewport maintenance carry frame evidence only. Escape in a chooser
belongs to that chooser. A direct setter and withdrawal of a node are silent.

Queue a date CHANGE first when the same step changes the date and closes the
popup. A same-date confirmation can report just the popup edge. Queue records
are fixed-size copies, with the retained slot/generation as origin. Polling
neither dispatches callbacks nor repeats input or mutation. Use one side-effect
path for each application action. Legacy pollers and V1 callers without the
popup mask consume and skip this optional record. Disabling capture preserves
already queued data. Removing the node invalidates its pending events.

Share the queue capacity and overflow rules. When it fills, retain the prefix
and any already applied value or overlay transition. Report CAPACITY from step.
A record that did not fit is dropped rather than retried in a later step.
Notification delivery is separate from input acceptance, consumption, routing
and frame presentation. No new allocation, context-level queues, borrowed
application handlers or cancellation protocol is needed.

Derive lifecycle evidence from the same shared trace used by immediate C.
Inferring from CHANGE misses non-value edges and cannot identify the actual
input. Reusing the old CLOSE record for only the closing edge leaves different
semantics across immediate and retained DatePicker. A private queue would add
allocation and lose ordering with DATE. Use the existing typed notification
schema without changing its sizes or existing projections. Capture and polling
are independent choices so old consumers continue to use their current masks.

Validate real headless input, changed and same-date closure, open and close
ordering, pointer and keyboard evidence, skipped old views, capacity retry,
overflow, disable, removal and copied values. Update human and agent reference
material, retained C example and source SDK snapshots. Retained DateTime,
preset and range authoring remain separate work.

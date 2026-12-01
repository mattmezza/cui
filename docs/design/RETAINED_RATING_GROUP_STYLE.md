# Shared retained size and cursor for Rating and ButtonGroup

| Component | Existing state, timing and payload |
| --- | --- |
| Rating | Immediate C borrows the caller's value and presentation for submission. The retained bridge copies optional presentation, pins its SVG resources and owns the value. It queues an aggregate numeric Change when the value after submission differs. |
| ButtonGroup | Immediate C borrows styled items and uses their selection policy and existing synchronous handlers. The retained bridge copies group style, owns the selected children and queues child clicks plus the optional owning selection snapshot. |
| Cursor | The bridge copies one enum between steps. Core resolves it from the current eligible hit. Cursor registration neither accepts a value nor dispatches an event. |

Support both families in the existing retained design size setter. ButtonGroup
uses the same scalar as its copied group style. Rating updates the scalar in
its copied configuration when present. When omitted, Rating sizes the stock
presentation without acquiring config or icon references. The last successful
write of a size wins. Passing NULL to a specialized config setter restores the
existing default. Writing INHERIT through the shared setter resets only size.
A named Rating size also sets the optional Clear button's height, padding
and font. The Clear button shares the marks' vertical center.

Support both families in the existing retained cursor setter. A ButtonGroup's
segment can override the group. A segment set to INHERIT inherits the group.
Rating applies the override to mark targets and its optional Clear control.
Readonly, disabled, clipped and omitted targets follow Core hit rules. A
style update is silent and preserves current values and queue contents. The
original selection, action timing, keys and focus paths keep their semantics.

A new config version or per-family cursor setter would split a shared
authoring operation and complicate runtimes. Reuse the exact public structs,
status checks and owner-thread conventions. Existing language builders keep
their documented methods and optional provider requirements.

Verify both immediate regression suites and retained geometry, paint or
cursor observations with the existing fixtures. Exercise invalid writes,
reset, icon lifetime, disabled or readonly behavior and unchanged polling.

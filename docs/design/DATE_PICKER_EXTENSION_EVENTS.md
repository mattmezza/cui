# DatePicker extension change observers

The [component event contract](COMPONENT_EVENTS_CONTRACT.md) and
[existing picker observers](../PICKER_EVENTS.md) define the shared timing,
metadata, aggregation and borrowing rules. The current immediate C inventory
has three distinct date-only paths.

| Submission | Owner value and result | Observer coverage before this slice |
| --- | --- | --- |
| Original Base and Styled picker | Caller-owned `cui_date_selection`, aggregate Calendar result or Styled bool | Typed final endpoint changes after the whole operation |
| Calendar forwarding (`_ex`) | Same state and result, caller-selected Calendar presentation and behavior | Result only |
| Preset and clear actions | Caller-owned `cui_date_picker_value` with single or range shape, independent child Calendar value, `cui_date_picker_actions_result` | Result only |

Add `cui_base_date_picker_ex_events` and `cui_date_picker_ex_events` in the
existing observer header. The original event entry points forward a zero
extension. Preserve exact legacy results, including a false Styled result
after a late popup failure. Compare final endpoints once after the wrapped
operation. The observer target remains the outer trigger ID.

Add `cui_base_date_picker_actions_events` and `cui_date_picker_actions_events`
in the actions header. The notification copies both typed values including
their shapes. Use the current changed result, which compares owner endpoints
and shape after the existing Calendar and action passes. A clear can apply
while only the Calendar child is disabled. Opening, chooser navigation,
same-value preset activation and silent synchronization do not notify. Keep
the original action and result paths unchanged.

Both additions deliver at most one synchronous CHANGE. A count is an observer
invocation count. Report frame and target, with UNKNOWN origin for the
aggregate. Handlers and userdata are borrowed through submission. Payloads
are pointer-free copies. Finish original semantics and Styled painting first.
Base popup composition by the caller still follows the callback. The callback
may update a separate application model and must defer destruction until the
call and frame consumption finish. Input consumption and acceptance remain
the existing reducer's responsibility.

An alternative was to wrap the old observer around a second Calendar pass.
That would duplicate input and fail to observe presets that replace the outer
model. Another was to treat any action activation as CHANGE. A same-value
preset can still close the popup, so operation results retain action evidence
separately. No new dispatch architecture is required.

Qualify both variants against the equivalent existing paths, with frame
aggregation, disabled/passive input, payload copies and focus at delivery.
Exercise pointer, keyboard and accessibility actions in native headless tests
and the real WASM date-only actions story. Extend consumer documentation and
generated resources. Retained C and foreign packages keep their supported
single-date notification subset. DateTime, popup lifecycle and typed date
entry are outside this slice.

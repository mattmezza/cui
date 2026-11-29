# Popup events for preset and date/time pickers

The [shared popup contract](DATE_PICKER_POPUP_EVENTS.md) stays the immediate C
model. These are the remaining composed DatePicker entry points.

| Existing path | State owner and result | Existing callbacks and timing |
| --- | --- | --- |
| Base preset picker | Caller owns action/Calendar state, overlay and dates with a single or range shape. Aggregate includes validity, Calendar result, changed and activated action. | Optional typed net CHANGE after trigger semantics. Caller submits the popup afterward. |
| Styled preset picker | Same value and aggregate. Styled also submits presets, popup and focus. | Same CHANGE after composition. |
| Base DateTime | Caller owns action/Calendar/time state, overlay and one civil date/time. Aggregate includes confirmation, time edits and action/Calendar evidence. | Optional typed CHANGE after trigger semantics. It compares against the value after owner and configuration sync. |
| Styled DateTime | Same value and result. Styled submits popup, time, presets and focus. | Same CHANGE after composition. |
| Retained C and Python, JS/TS, Go and Rust | Retained standard picker manages its own overlay. Language builders expose existing date changes. | Keep the existing single-date value subset. |

Add `cui_base_date_picker_actions_present_events` and
`cui_date_picker_actions_present_events`, and the equivalent
`cui_base_date_time_picker_present_events` and
`cui_date_time_picker_present_events`. Each takes its existing typed CHANGE
handler alongside the shared popup handler. Return the existing event result
plus the shared popup aggregate. Keep the caller-owned state and public layouts.

Record net popup edges at the existing transition sites. Use the shared
trigger, outside, Escape, disabled and Calendar-selection reasons. Add PRESET
and CLEAR to the shared reason enum. Clear covers its dedicated control and
admitted Delete. A same-value preset can close an open popup without CHANGE.
A later preset or clear may replace the value after Calendar already closed
the popup. The event then keeps the earlier selection close as its cause.
Clearing an already closed picker emits no popup edge. DateTime keeps a changed
day or time edit open and closes on confirming the date currently shown.
Use the confirmation event index, including when selection and confirmation
arrive in the same batch. DateTime owner replacement can withdraw the popup
during silent synchronization. Observe from the overlay state after that
synchronization. Styled composition can refuse invalid geometry before
reduction, leaving the prior model state and producing no edge.

Record source and frame/index from the input that caused the edge. Disable
uses frame evidence alone. Active-frame and validity checks are unchanged.
Current semantic admission follows the reduction, so activation snapshots stay
absent. Preserve ordered phases, stale-input rejection, consumption, focus and
every old entry point. Dispatch after the existing value observer and freeze
popup evidence before either callback. Base and Styled retain their current
semantics and paint boundaries. Results are passive summaries. Handlers and
userdata are borrowed for submission. Payloads copy by value. Update unrelated
app state synchronously and defer teardown through frame and render consumption.

An observer on the action flag alone loses same-value and actual-close
distinctions. Replaying Calendar or flattening its separate phases with preset
input changes admission and callback timing. Sharing the existing transition
trace handles these paths without changing any dispatch architecture.

Verify Base and Styled against the current entry points. Cover same-value
preset closure, coalesced Calendar/preset input, Clear and scoped Delete,
DateTime change versus confirmation, silent owner replacement, disabled,
passive and missing handlers, and payload lifetime. Exercise both composed
gallery modes with copied C and headless mouse and touch.

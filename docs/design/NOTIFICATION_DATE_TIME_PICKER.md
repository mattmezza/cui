# DateTimePicker in retained Notification slots

## Current contracts

| Route | Ownership and composition | Input and events |
| --- | --- | --- |
| Retained Notification | The bridge owns and retains its Body and Actions descendants across card openings. Hidden cards and cards in exit motion can submit inert layout. | The card's Close button and its completed dismissal are independent of child interactions. |
| Retained DatePicker in a Notification | The bridge renders a bounded trigger and a responsive, nonmodal Calendar using the available space around the card's Close and date trigger. | Outside press keeps the receiving control's input and focus. Lifecycle retains real evidence. Omission retires the popup and preserves its applied dates. |
| Retained DateTimePicker | The bridge owns copied single civil date/time configuration and value. The DateTimePicker holds its Calendar, segmented time input and optional presets and Clear. | The standalone picker uses a modal popup. Each submission can report one copied applied date/time change, followed by an optional popup lifecycle record. Existing time input retains a partially entered digit sequence across ordinary standalone close. |

## C contract

Admit DateTimePicker in either retained Notification slot through
`cui_bridge_notification_slot_supports_kind_v1`. Reuse the ordinary
configuration, value setter and getter, scrollbar style and
`CUI_BRIDGE_VALUE_DATE_TIME_V1` notification. The optional
`CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1` record retains its existing format,
net-state reporting and source evidence. No public type or ABI changes.

Share the DatePicker host policy for sizing, appearance and dismissal. A
nonmodal, scrollable panel uses the available space while leaving the trigger,
card Close and an authored Clear button reachable. Pressing Clear uses the
existing clear action and evidence rather than an outside-press record. This
also applies to date-only pickers with Clear inside this host.

When card content is inert or hidden, keep the trigger's layout and suppress
reduction, popup rendering and child events. Closing, clipping or omitting the
card or trigger retires the child popup silently. Ending a popup clears the
pending multi-digit edit and previous time targets for this lifetime. The
existing DateTimePicker applies valid segment edits immediately, so the last
applied civil value survives retirement and reopening. The standalone
DateTimePicker keeps its current draft, reduction and callback rules.

## Design choices and verification

Adding a slot-only widget would duplicate the existing time and calendar
models. Calling the regular modal presenter would intercept pointer input
outside the calendar and make the card's Close control unreliable. Use a
private inline policy at the existing Styled and Base boundary. Reuse the
bridge's post-layout check for missing or clipped triggers. Keep time drafts
and event payloads in the existing bounded state.

Implement the C bridge and shared picker behavior as one verified slice.
Test narrow geometry, touch activation, time edits, real popup event evidence,
outside focus, Clear, omission, exit, old queued input and reopening. Keep
the standalone Base, Styled and retained tests as compatibility evidence.
Add a Notification mode to the runnable Appointment example, which already
exercises copied DateTime edits. Keep the date-only Reports example and update
both consumer guides and generated source distributions. Physical assistive
technology and language builder coverage are follow-up work.

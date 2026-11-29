# Retained date availability checkpoint

| Existing path | State and input | Timing and ownership |
| --- | --- | --- |
| Immediate C Calendar, DatePicker and DateTime | Caller provides an inclusive minimum and maximum and an optional pure disabled-day predicate. Calendar day input checks eligibility. Date inputs validate typed endpoints and the enabled-preset policy can reject preset values. | Callers own dates and Calendar state. The predicate is borrowed during composition. Existing typed observers and results report applied values. |
| Retained C Calendar, DatePicker and DateTime | Nodes own their dates, Calendar state and optional draft or presets. Date editing and day activation share the immediate reducers. The bridge currently supplies no availability policy. | Owner setters are silent. Applied DATE, DATE_RANGE or DATE_TIME and optional popup lifecycle are copied into the shared FIFO after input. |
| Python, JavaScript, TypeScript, Go and Rust | Existing date authoring remains available with current scope and lifecycle. | The new constraint configuration and eligibility query are C-only. Existing queued records retain their types and timing. |

Add one versioned date-availability setter and a pure query on all three
retained node kinds. The immutable copied options contain optional inclusive
Gregorian limits and a bounded array of inclusive unavailable spans. Zero
dates mean unset limits. Input spans can overlap and arrive in any order.
Validate the entire configuration before replacing it. Normalize overlapping
spans once so the existing Calendar callback stays cheap. NULL with no spans
restores unrestricted selection. Reject invalid ranges, malformed calendar
dates and reversed limits. An application can query date eligibility before
authoring a value. Eligibility stays independent of the node's disabled state.

Require applied nonempty dates and range endpoints to satisfy the rule.
A policy replacement that would invalidate an existing selection is rejected
atomically. Establish an eligible selected date before installing a narrower
policy. For a schedule change, clearing the old policy, assigning a replacement
and installing the new policy can all run before the next step. These calls do
not queue events. The date-time clock value and range interior are outside
date eligibility. Clear and initially absent endpoints remain available
where supported by the node's existing API. Returning from an empty range to
single mode uses the first eligible date when the legacy default is unavailable.
If every date is blocked, the range remains empty and exiting range mode
returns INVALID_STATE.

Pass the copied policy to Calendar, DatePicker, localized text entry and
DateTime. Filter unavailable presets before submitting their controls and
retain the immediate enabled-preset check during reduction. An admitted second
range endpoint must leave both endpoints eligible. Keep owner changes and
invalid drafts silent. Existing date notifications and ordered popup
observations continue through the same FIFO. No new callback, borrow,
input-dispatch or platform-default contract is needed. Applying a policy
withdraws an open popup silently, keeps the applied selection and returns
browse state to it. An empty selection starts browsing at an eligible anchor
when available. Closing and reopening the popup resumes ordinary focus rules.

Bounds-only support would leave holidays and scheduled closures to consumer
workarounds. A retained callback would add lifetime and reentrancy requirements
and repeated external calls. A copied bounded interval set avoids those costs.
Silently clearing selections on rule replacement would obscure validated
application state and make assignment order affect notifications.

Validate real keyboard, pointer and targeted accessibility actions, both
range paths, typed draft rejection, copied or overlapping spans, preset
visibility and eligibility, configuration failure, clearing and restored
legacy behavior. Update the appointment example, C guidance, source metadata
and generated consumer resources. No manifest entries are added.

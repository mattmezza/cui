# DatePicker in retained Notification slots

## Existing ownership and behavior

| Surface | State and lifetime | Input and observation |
| --- | --- | --- |
| Retained Notification | The bridge owns the card and its Body and Actions subtrees. Completing or reopening a card preserves its authored children. | Close has a separate target and an observable exit. Retained Select, Combobox, Menu and DropdownButton are already nonmodal when mounted in a slot. |
| Retained DatePicker | The node owns single or range selection, calendar state and optional preset or numeric-entry configuration. The app supplies copied configuration. | The ordinary picker has a modal popup. Applied changes use the existing Change record. Opt-in popup lifecycle produces one typed record for a changed final open state, with available source and input-index evidence. |
| DatePicker inside Notification | The node and copied configuration have the same owner. Mounting is currently rejected by the slot allowlist. | The ordinary modal popup would intercept attempts to dismiss the enclosing card. The calendar also needs more width than a narrow card's content column. |

## Contract

Admit a DatePicker in either retained Notification slot through
`cui_bridge_notification_slot_supports_kind_v1` and the ordinary node
factory. Use the existing localized single-date and range APIs, presets,
clear action, optional numeric entry, sizing and typed popup observation.
No bridge kind, public descriptor, ABI or event record changes.

The trigger and numeric entry are bounded by the slot and inherited width
limits. The Calendar remains responsive to the host viewport and scrolls
when necessary. Bound its portal away from the latest published Close lane.
If the resulting space cannot fit the calendar, the existing
invalid-viewport behavior applies. Placement follows the completed geometry
while the card moves.

Use a nonmodal popup only for the Notification descendant. The existing
date-popup reducer handles dismissal and preserves its typed evidence.
Pressing outside retires the popup without consuming the outside press or
restoring focus over the receiving control. Pressing the trigger still
toggles normally. Escape and a completed selection retain their ordinary
return-to-trigger behavior and ordering. Applying a date does not close
the card.

Host retirement on closing, clipping or omission cancels popup participation
without a synthetic child event and preserves the last applied date. The
ending card cannot accept stale selection. Reopening does not resurrect a
retired calendar. Ordinary date pickers elsewhere keep their existing modal
focus, input and lifecycle behavior.

Placement and state ownership remain in the C bridge and existing Base and
Styled picker. Retained language factories may use the provider's capability
query if they already expose both APIs. Language-specific authoring and
verification, DateTimePicker, and physical assistive technology remain
separate. No networking, allocation pool or new dispatcher is needed.

## Alternatives and verification

Treating a Calendar as inline card content would force its grid into the slot
and discard the DatePicker's value, preset and editable trigger contracts.
Copying the existing inline Select retirement ahead of the DatePicker reducer
would lose typed outside-press evidence. Keep one DatePicker implementation
and pass a private outside-focus policy through its reducer.

First verify DatePicker activation, selection, dismissal, narrow placement,
ending and reopen in the existing headless Notification and picker suites.
Exercise a localized review date in the runnable Reports workspace. Publish
the C example, the capability and lifetime guidance, and update the
feature ledger and generated distributions together.

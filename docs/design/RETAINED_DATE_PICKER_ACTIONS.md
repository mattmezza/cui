# Retained C DatePicker presets and clear

| Existing path | State and input | Result and ownership |
| --- | --- | --- |
| Immediate DatePicker actions | Caller owns action state and dates. Optional presets and Clear belong to the composed Calendar and popup. Opt-in Delete is trigger- or popup-scoped. | Applied selection observer before popup observer. A same-date preset can close without a value change. A clear outside an open popup changes the selection alone. Options and callbacks are submission-borrowed. |
| Retained DatePicker | The node owns single-date or range selection, a popup and copied presentation. Programmatic set/open is silent. | Changes use copied DATE or DATE_RANGE and ISO text on the shared FIFO. Optional popup edges follow value changes. Existing single and range entry points are preserved. |
| Python, JavaScript, TypeScript, Go and Rust | Retained single-date builders and typed date events are supported. | Authoring presets and clearing through the new C configuration remains a documented binding omission. |

Add an opt-in copied actions configuration for a retained DatePicker.
Accept up to eight rows in total with bounded UTF-8 labels and Gregorian date
values. A start without an end is a single-date preset. Two ordered endpoints
are an inclusive range preset. The popup submits only presets matching the
current mode. An optional Clear button and off, trigger-only or popup-scope
Delete use the existing immediate C reducer. Clear retains the mode and sets
both dates to zero. Owners can restore a value with the existing setters.
A null configuration removes the actions and leaves the selected dates
(including an empty selection) intact. Configuration and owner operations
apply silently. Replacing actions closes the current popup and invalidates
the old action targets before mounting new controls.

The retained node continues to own the applied model. Reuse the composed
Styled reducer and its prior-submission checks for range, keyboard, pointer,
accessibility, disabled and stale-input routing. Give each installed preset and
Clear a stable bridge-owned ID. Adopt whole configuration atomically after
validation and successful allocation. No retained caller strings or handlers.
For viewports that cannot fit the full preset panel, keep the regular trigger
and clear behavior available. Restore available presets when the popup fits.

Use existing typed DATE and DATE_RANGE applied notifications, including an
empty ISO string and zeroed typed date fields on a user clear. Legacy scalar
becomes zero. Preserve the FIFO capacity, invalidation and polling rules.
An opt-in popup edge can report PRESET or CLEAR with routed source/index.
Apply and queue the date before its edge. A same-value preset reports only
an edge if it closes the popup. No new retained activation stream is needed.
Preset Tab behavior follows the existing composed Calendar. Accessibility
activation remains available through the core semantic target.

A separate retained widget would duplicate style and mode handling.
Borrowed preset storage would introduce a lifetime obligation. Carrying
two preset sets through mode changes in application code would complicate
shared examples. The additive record, copied bounded storage and common
reducer preserve compatibility and allow host-independent application code.

Exercise pointer, Delete and targeted accessibility routes, copied labels,
mode filtering, range clearing, lifecycle ordering, smaller viewports,
invalid setup, replacement, and legacy polling. Verify immediate C and
browser paths separately. This slice leaves retained numeric entry and
civil DateTime to their own composition work.

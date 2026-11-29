# Retained C DateTime picker

| Existing path | Applied state, input and events | Ownership |
| --- | --- | --- |
| Immediate DateTime | A Gregorian date plus retained civil time. A changed day stays open and selecting the same day confirms it. Segments edit the applied time. Optional presets, Clear, Delete and popup edges use the same styled reducer. CHANGE reports net applied values after synchronization. | The caller owns state and values. Options and handlers are borrowed during submission. Observer values are copied. |
| Retained DatePicker | Standard dates and ranges, localized entry, presets and popup lifecycle. Value notifications copy the endpoints and ISO text before optional popup lifecycle records. | The node owns dates and drafts. Owner assignment stays silent. |
| Retained TimeField | A standalone editor of a time. It publishes typed TIME or an explicitly configured localized change. | Independent of any picker. |
| Python, JS/TS, Go and Rust | Existing builders support typed single dates and standalone time. | New composed DateTime authoring and typed decoding remain C-only. Source SDKs carry the portable C ABI. |

Add an independently created retained DateTime node. It has a typed civil
date/time value with zero date for absence. User clear resets the time to its
configured default and preserves it in the snapshot. Construction starts empty. Owner assignment is silent and
closes the popup, applying the selected precision immediately. An empty
owner assignment uses the configured default time. No clock, zone or date
range is implied. Date-only and standalone time setters keep their existing
kind restrictions.

Copy a versioned configuration with default time, minute or second
precision, use of 12-hour controls, optional Clear and Delete policy, and up
to eight dated presets with optional time. Preset rows and Clear use
bridge-owned IDs. Replacement is atomic, closes silently and rejects
stale targets. Precision and default changes are applied by the shared
reducer before input on the next step. Get reports the currently applied
value. Use the existing retained locale, pattern, trigger size and open
setters. DateTime patterns accept time tokens. The viewport policy keeps
a visible trigger in small layouts. Fit the Calendar cell width where
possible, omit presets when the full panel would overflow, and temporarily
disable the trigger if the basic Calendar and time controls cannot fit.
An open popup that becomes too small reports the existing invalid viewport
reason. Scrollable DateTime popup content is a separate layout follow-up.

Use the shared DateTime reduction and its applied observer to queue one
typed DATE_TIME CHANGE on the existing FIFO. The payload, copied legacy
date scalar and ISO local text describe the applied snapshot. An absent
date has zero scalar and empty text, with retained time still available in
the typed record. Changes precede popup edges. Unchanged confirmation
reports only its optional close edge. Separate Input Submit or TimeField
events would duplicate state and are unnecessary. Older pollers retain
LEGACY projection. Preserve the V1 notification layout and prefix retention
on queue overflow. No retained callbacks or dispatch changes are needed.

An opt-in mode on the old DatePicker node would make ranges and existing
date-only setters ambiguous. Independently composing retained Calendar and
TimeField would lose integrated same-day confirmation, scoped focus and
preset synchronization. A distinct leaf reuses the existing compound
behavior without changing old kind values.

Verify empty initialization, assignment and normalization, copied
configuration, changed-day and same-day actions, keyboard segment edits,
preset and clear, viewport transitions, notification ordering and legacy
projection, and removal of pending records. Retain existing immediate API,
software and browser coverage. Add a runnable appointment example.

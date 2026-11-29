# Localized date entry in C

The existing DatePicker trigger opens a Calendar and can jump by year. Its
formatters display Gregorian dates, and its applied observer reports the final
selection. The release ledger still lists typed date parsing as open. A birth
date or an invoice date is easier to enter directly when the value is known.

| Operation | Ownership and timing |
| --- | --- |
| Parse | A pure companion to `cui_date_format_locale`. Accept the locale's numeric order and literal separator with four ASCII year digits and one or two month/day digits. Validate the full string and Gregorian date. Modify the output only on success. |
| Edit | A Styled field built on ordinary C Input, with explicit accessible name, editing keys, optional clipboard and the normal input focus and IME contract. A fixed-size draft and bounded history belong to the context resource associated with the field ID. |
| Submit | Enter on the focused field asks the date field to interpret its draft. An invalid or unavailable date remains in the draft and leaves the caller's committed date alone. Input's normal consumption still applies. A valid date, including the already selected date, accepts the submission. |
| Change | Copy the accepted date into the caller's model before an optional synchronous typed observation. The observer runs after field submission, with the Enter evidence when available. A same-date accepted submission emits no CHANGE. Frame results never replay work. |
| Update and omission | A changed external date or numeric locale resets the draft and its history. Disabled and omitted fields cannot process input. A stale draft from an earlier mount is discarded. Caller model, labels and handler userdata are submission-borrowed. |

Offer a single-date field that can sit alongside the existing Calendar trigger
and share `cui_date_selection.start` with it. Keep the Calendar usable by pointer,
keyboard and assistive technology. The field uses an independent stable ID. This
keeps Calendar popup focus and close rules, date/time modes, action reducer
ordering and existing public structs intact. Embedded popup editing and range
entry need their own focus and ownership design. A pure parser on its own would
leave every application to implement the draft and submit behavior.

The C entry API uses a bounded UTF-8 separator of up to 16 bytes, the Calendar
minimum, maximum and disabled-date predicate, and the pre-existing typed
`cui_date_selection_handler`. The input result carries the last submission
outcome and change count. Attempt each Enter in event order using the established
Input observer, record real metadata of the last accepted value transition, and
report at most one net CHANGE after the field returns. This follows DatePicker's
existing aggregate notification boundary. An application may use the result or
the callback for a side effect. Callback lifetime and mutation restrictions are
the same as the existing date observers. Keep semantic identity stable while
showing a readable validation message.

Require a finite, valid input geometry and an empty or valid caller date before
processing edits. Use a canonical numeric preview in the placeholder, independent
of the Calendar trigger's optional display pattern. Keep bounded numeric parsing
separate from arbitrary date pattern parsing, localized digit scripts, time
zones and month names. Leave foreign wrappers for the binding milestone. Add a
copyable C DatePicker gallery mode and a headless test of parsing, real text and
keyboard input, multiple submissions, constraint rejection, external updates,
disabled/omitted behavior, and legacy Calendar selection.

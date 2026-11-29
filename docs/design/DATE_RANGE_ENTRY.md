# Localized numeric range entry

| Existing route | Owner, dispatch and lifetime |
| --- | --- |
| Calendar and DatePicker | The caller owns `cui_date_selection` and month/range-phase state. Calendar can commit an incomplete range on the first day and complete it on the second. The optional picker observer compares the outer selection before and after submission and reports a pointer-free typed CHANGE. |
| Single-date entry | The caller owns the committed date. CUI associates bounded draft, history, caret and validation state with the context and field ID. Each admitted Enter validates in input order. The observer runs once after paint for a net change and can carry Enter evidence. |
| Retained C and language builders | The retained Calendar and DatePicker own their selection. Existing DATE notifications expose applied single-date changes. No dedicated numeric entry authoring or copied range notification is exposed by those builders. |

Add a pure `cui_date_range_parse_locale` helper and a styled `cui_date_range_entry`
using the existing `cui_date_selection`, `cui_date_entry_options`,
`cui_date_entry_result` and typed date handler. Use two numeric Gregorian dates
in the same locale separated by the literal ASCII delimiter `" .. "`. Parse each
date structurally so a custom locale may use the same delimiter within a date.
Accept equal endpoints. Reject a reversed, incomplete or malformed submission.
The pure parser leaves its output unchanged on failure.

Calendar can give the field empty, partial-start or ordered complete values.
It shows a partial start as a draft and accepts only a complete typed range.
Enter checks bounds and the availability predicate for each endpoint in order.
Use the existing rejection feedback, with a localized override and a default
range example or unavailable-endpoint message. Interior dates are outside
this validation, matching Calendar's optional endpoint validation. A rejected
attempt leaves both committed endpoints unchanged and keeps the editable
draft. An accepted attempt commits both endpoints without a visible half edit.

Reuse Input's normal event admission, consumption, editing, clipboard and
accessibility. External selection or numeric-format changes and omission
discard the draft as in single-date entry. Bound the range to 84 text bytes,
with the existing 40-byte limit still in force for single dates. Handler,
policy userdata, options strings and the selection pointer are borrowed
during submission. Observer payloads can be copied. Processing order, disabled
and inert behavior, lifetime, aggregate change count and reentrancy follow the
existing date entry contract. No parser, observer or result changes focus or
opens the associated Calendar. The app may recenter Calendar on accepted edit.

Two independently committed Input fields could expose a half edited range
and would need a separate focus and submission policy. A single numeric draft
fits the existing typed selection boundary. Committing a partial value or
auto-sorting reversed endpoints would hide entry mistakes. Keep those
decisions distinct from Calendar's established click-by-click interaction.
No new dispatch architecture, public state layout, or dependency is needed.

Verify the pure parser, ordered rejection and aggregate observations,
semantic feedback, external and incomplete Calendar state, disabled, inert
and omitted entry, and legacy single-date behavior. The WASM story will allow
typing or choosing the same range, including localized examples, with
copyable C usage. Retained entry, date/time ranges, masks and localized digit
scripts remain separate work.

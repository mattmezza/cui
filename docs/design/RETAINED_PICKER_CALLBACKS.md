# Retained picker callback checkpoint

Audited at `a16b8d9f` after the retained [ComboBox callbacks](RETAINED_COMBOBOX_CALLBACKS.md).
[Immediate C picker observers](../PICKER_EVENTS.md) and the [retained picker
notifications](../BRIDGE_VALUE_NOTIFICATIONS.md#typed-picker-changes) already
describe applied changes. This checkpoint proposes a callback route for
existing retained records.

| Producer | Ownership and result | Existing retained record | Timing and limits |
| --- | --- | --- | --- |
| Calendar | Immediate C owns selection through caller-supplied state, including ranges. The bridge owns a single date and its Calendar navigation state. | CHANGE with legacy date text and scalar. An opted-in V1 viewer can receive Gregorian year, month and day. | The bridge enqueues when the legacy Calendar result reports a change after submission. Navigation and same-value activation alone are silent. |
| DatePicker | Immediate C has caller-owned popup and date-selection state. The retained bridge owns the popup and a single date. | CHANGE from the DatePicker owner with the same DATE category as Calendar. | The bridge enqueues only at the historical successful Styled bool path, after popup work. Opening, dismissal, navigation and same-date actions do not establish a retained change. The separate immediate applied observer can still report a change after some late errors. |
| Default TimeField | The bridge owns the time and focused segment state. The default renderer includes seconds. | CHANGE with a legacy formatted time and exact V1 hour/minute/second. The legacy scalar does not encode time. | The legacy reducer supplies one bool result for the submission. Multiple eligible key changes in a frame can appear as one committed time. |
| ColorPicker | The bridge owns color and picker state, including alpha. The immediate observer has its own applied-value comparison. | CHANGE with formatted hex and exact V1 unsigned RGBA. Legacy scalar remains available. | The existing renderer result decides enqueue. Popup and latent HSV transitions do not create a new callback category. |
| Configured localized TimeField | The language builder and C bridge opt into the existing localized contract, with its own provider and queue. | Localized applied change receipts with their existing callback/poll route. | No normal TIME record is produced by the localized renderer. Existing capture, evidence, capacity, and dispatch order remain separate. |

The four ordinary producers store the owner handle, applied typed value,
legacy text, and frame in the bounded retained FIFO. No input source,
event index, acceptance decision or platform default state is available.
Programmatic setters stay silent. Disabled, inert and absent controls follow
existing routing. Removed owners cannot receive pending callbacks. Shared
typed polling in retained C and all five bindings already delivers copied
values after step, including when a newer programmatic value exists.

## Compatible callback contract

Expose typed owner callbacks for date, time and color, following each
binding's normal spelling. Calendar and DatePicker share `on_date_change`.
Use `on_color_change` for ColorPicker and `on_time_value_change` for the
default TimeField so existing localized `on_time_change` methods retain
their meaning. Provide a matching live registered callback or app-borrowed
builder where supported. A typed handler may replace the ordinary Change
for a record. Clearing restores the existing fallback. Kind checks should
exclude localized TimeField before storing a default handler. A provider or
addon that lacks one category must still support other advertised categories
and ordinary dispatch.

Use the existing FIFO and typed snapshot structs. Preserve the category mask
for each drain and resolve the current handler per record. With an active
handler, poll typed values only for the requested categories. An application
can copy the snapshot and defer work, or manually poll the same FIFO instead.
Keep the existing runtime dispatch counts, ordinary capacity, synchronous
post-step timing, exception behavior and teardown permissions. Typed and
ordinary callbacks never both handle the same record. Handler returns cannot
change the already applied value, consumption, propagation or platform
defaults. No new C queue, data layout, default TimeField state or locale
dependency is needed.

The language bindings must check their category and exact layout before
registration or attachment. The Node addon also needs to signal the
categories its typed dispatch path accepts. Registration fails before
replacing a mounted handler. Clearing, closing or removing an owner releases
its captured userdata. Closed or stale references remain unusable while
the copied dates, times and colors remain readable. Rust handlers may clone
borrowed snapshots. Use one delivery route per side effect.

## Alternatives and implementation slices

One untyped picker callback would force applications to inspect values at
runtime. Separate typed callbacks permit static checking while sharing
the dispatch path. Parsing the legacy text or scalar would lose the V1
validation and can misrepresent time. Forwarding immediate C observers
would change result timing and multiplicity and permit foreign reentrancy
during reduction. A second retained queue would change interleaving.

| Surface | Existing support | Planned slice |
| --- | --- | --- |
| Immediate C | Calendar, DatePicker and ColorPicker applied observers and legacy results | Existing contracts remain authoritative. |
| Retained C | Shared typed FIFO for four ordinary picker kinds | Continue manual polling. |
| Python | Shared typed polling and ordinary dispatch | Implemented typed handlers and a runnable launch settings form. Checks cover current, older and selectively advertised capabilities. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-picker-changes-in-python) |
| JavaScript and TypeScript | Shared typed polling and ordinary dispatch | Implemented typed handlers and launch settings forms. Checks cover capability negotiation, older providers, the exact dispatch mask and strict declarations. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-picker-changes-in-javascript-and-typescript) |
| Go | Shared typed polling and ordinary dispatch | Implemented typed handlers and a launch settings form. Checks cover the shared, bundled and older providers. Clear a default time handler before applying a localized configuration. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-picker-changes-in-go) |
| Rust | Shared typed polling and ordinary dispatch | Implemented typed handlers and a launch settings form. Checks cover the shared, bundled and older providers. Clear a default time handler before applying a localized configuration. [Guide](../BRIDGE_VALUE_NOTIFICATIONS.md#handle-picker-changes-in-rust) |

Test real calendar date selection, DatePicker keyboard selection, multiple
TimeField segment edits in one step, ColorPicker alpha changes, interleaving
with an ordinary action, manual polling without replay, later silent setters,
disable/omission/removal, clearing and localized TimeField compatibility.
Record platform accessibility acceptance separately. Range, DateTime,
navigation, lifecycle, controlled rejection and per-input evidence require
other contracts.

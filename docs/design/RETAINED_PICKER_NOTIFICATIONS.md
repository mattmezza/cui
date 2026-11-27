# Retained picker value notifications

The retained picker builders already expose typed setters and getters. Their
ordinary CHANGE records currently expose formatted text and a legacy scalar.
Add an owning typed projection of the same record to let consumers handle
applied picker changes without parsing display strings or sampling newer state.

## Existing coverage

| Producer | State and change boundary | Regular FIFO today | Other observers |
| --- | --- | --- | --- |
| Calendar | The bridge owns a single date. The Calendar reducer reports its final changed selection for the submission. | CHANGE with the existing YYYY-MM-DD text and YYYYMMDD scalar. Month and year navigation alone enqueue nothing. | Immediate C has typed Calendar actions and navigation observers outside the retained API. |
| DatePicker | The bridge owns the selected date and the popup. The DatePicker reducer reports its final changed selection. | CHANGE with the same text and scalar as Calendar. Opening, dismissing and navigating the popup without choosing a new date enqueue nothing. | Immediate C offers range, presets and explicit action APIs. The retained producer is single-date. |
| TimeField with default configuration | The bridge owns a 24-hour time. The default reducer reports aggregate value changes on submission. | CHANGE with HH:MM:SS text and the existing scalar, which the time reducer does not update. | Immediate C has typed time handlers and the configured reducer. |
| TimeField with explicit localized V1 configuration | The bridge owns the time and copied configuration. The reducer stages a committed change with previous and current values, validation, and frame outcome. | The ordinary FIFO receives no configured time change. | A separately enabled typed FIFO owns these records. The existing preflight capacity, failed-frame publication and stale-node rules apply. |
| ColorPicker | The bridge owns RGBA. The reducer reports the aggregate applied value after pointer or keyboard actions. | CHANGE with its existing hexadecimal text and exact packed RRGGBBAA in the scalar field. | Immediate C color entry and picker APIs expose dedicated edit and proposal behavior. |

Ordinary retained notifications are delivered after a step when the builder
dispatches or polls. The queue owns copied text and a slot/generation, frame
and value snapshot. A valid poll skips stale owners. Manual polling consumes
one record and runs no handlers. Programmatic value setters are silent. A
component can mutate before an ordinary enqueue fails when the queue is full.

## Public contract

Reserve optional V1 payloads DATE, TIME and COLOR_RGBA for the ordinary
Calendar/DatePicker, default TimeField and ColorPicker changes respectively.
Use the existing fixed-width date and time structs and a uint32_t packed color
in RRGGBBAA byte order. Capture the typed value where the bridge already copies
its legacy text and fields. Keep the public union size, V1 schema version,
legacy snapshots, FIFO, capacities, callback dispatch and existing mutation
order. Each tag has an independent bit. The initial V1 poll and callers that
omit the corresponding bit keep the original CHANGE/LEGACY projection.

This is a notification of a completed reducer change. No callback in this
view can accept or reject it. The existing reducer continues to govern input
consumption, and the host continues to govern platform defaults. The frame is
available when supplied by the bridge. Exact input source and event index are
unavailable at these aggregate boundaries and are omitted. No new propagation,
lifecycle or programmatic-change behavior is needed.

Configured localized TimeField keeps its separate typed FIFO and preflight
contract. Sending these changes to the ordinary FIFO would introduce another
delivery path for the same mutation and could make the configured reducer fail
under capacity conditions it never encountered before.

## Alternatives and implementation slices

Parsing legacy text would bind the typed API to formatting. Reading the live
node on dequeue would expose a later mutation. Creating a second event or
reusing the default scalar tag would change ordering or lose the component
value type. Keep the existing event and add its typed projection.

1. The retained C bridge exposes the three opt-in snapshots on the existing
   exports. Headless fixtures exercise real picker input, legacy downgrade,
   copied values, ordering, independent masks, capacity retry and silence
   on actions that leave values unchanged. The configured TimeField test
   also checks that changes stay on its separate queue.
2. Expose and validate the typed variants in the owning Python and JS/TS
   interaction stream. Test negotiation and compatibility with providers
   that offer none or only a subset, plus mixed stream ordering.
3. Expose the same variants in the owning Go and Rust interaction stream.
   Check bundled and shared providers. Document typed values, examples and
   the configured TimeField path in human and agent references.

Retained C and all five language builders expose the new payloads. Python
and JS/TS use immutable date and time triples. Go and Rust use their existing
`Date` and `Time` structs. RGBA is an unsigned integer in all languages.
Existing family polls continue to choose their previous payload masks.
The localized TimeField binding API continues to use its explicitly enabled
queue.

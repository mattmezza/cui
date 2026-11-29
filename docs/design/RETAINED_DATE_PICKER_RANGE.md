# Retained DatePicker range authoring

| Existing path | State and input | Result, timing and lifetime |
| --- | --- | --- |
| Immediate Base and Styled DatePicker | The caller supplies an owned selection with two dates and opts into the shared Calendar range reducer. The first endpoint leaves the popup open. The second orders the dates and confirms the selection. | The selection result reports the net applied value. The optional synchronous selection observer runs before the popup observer. Pointer, keyboard and accessibility activation reach the same reducer. Popup observations can report routed input evidence. |
| Retained DatePicker | The node owns its single-date selection, Calendar cursor and modal popup. Direct setters are silent. | One value CHANGE per step when selection changes. The queue copies a DATE payload, scalar and ISO text. Opt-in popup edges follow a value CHANGE from the same step. A removed node invalidates pending records for its generation. |
| Foreign builders | Python, JS/TS, Go and Rust use the retained single-date node. | Existing typed dates and callbacks remain supported. They do not expose range authoring or range notification decoding. |

Add versioned C set/get functions for the retained DatePicker. The setter
copies a caller-provided range and enters range mode. A zero date is the
absent endpoint. Accept two absent endpoints, a valid start with an absent
end, or two valid Gregorian dates in order. The end is inclusive and can
equal the start. Reject an end without a start, invalid dates and reversed
programmatic ranges before mutating state. Passing null exits range mode and
keeps its start as the single date or restores the existing initial date
2000-01-01 when empty. A redundant exit does nothing. The existing single-date
set/get operations return INVALID_STATE in explicit range mode. The range
getter returns INVALID_STATE in single-date mode and leaves output untouched
on failure.

The node owns the applied selection. Programmatic assignment is silent,
resets Calendar navigation to the start (or the initial date if empty), and
arms end selection for a partial range. Switching modes closes an open popup
silently and restores trigger focus. Assignments in the same mode leave popup
openness unchanged and focus the navigation cursor in the next rendered grid. The existing range reducer accepts user changes with
its default policies. One endpoint stays partial. Two endpoints selected in
reverse order are sorted. Existing Escape, outside press, and disabled
behavior apply. Dismissal retains the applied selection, including a partial
range, so reopening can continue it. No acceptance callbacks or routing
changes are needed.

Queue the final applied range using the existing CHANGE ordering and FIFO
capacity policy. Insert it before a same-step opt-in selection-close
notification. Advertise a separate range payload capability in the unchanged
V1 envelope. Compact endpoints use a 16-bit year and 8-bit month and day.
This holds the full Calendar domain and fits the existing union on 32- and
64-bit builds. The previous single-date payload stays unchanged. Polls
without the range bit project the new range CHANGE to LEGACY with a start
scalar in YYYYMMDD format and text `YYYY-MM-DD` for a partial range or
`YYYY-MM-DD / YYYY-MM-DD` for a complete one. The range payload has frame
evidence like DATE. The reducer's aggregated range change does not expose
an individual event index or source. The separately negotiated popup edge
continues to carry its routed evidence.

Configuration copies caller storage during the call, at the usual bridge
boundary between steps. Range notification values are owned by the queue
until consumed and copied into caller storage on success. A capacity retry
keeps the pending snapshot. Origin removal discards pending records. There
are no new callback, userdata, resource retention or teardown rules.
Reading a getter or notification does not apply input again.

A separate component kind would duplicate the retained DatePicker and its
focus and popup policies. Two independent single-date pickers would not
offer one shared Calendar, range highlighting, or atomic final snapshots.
Storing two full-width dates in the V1 union would risk an ABI change.
The explicit mode, shared reducer and compact notification preserve the
existing kind, ABI, default behavior and foreign APIs.

Implement and verify the retained C slice together with a runnable
headless/native C example. Use the existing immediate C and WASM range
coverage to protect those entry points. Cover configuration, pointer opening,
keyboard selection, same-step notification order, legacy projection, copied
snapshots, capacity and removal. Update human and agent references.
Retained date entry, presets, locale configuration and DateTime authoring
remain separate slices.

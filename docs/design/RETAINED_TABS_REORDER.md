# Retained Tabs reorder checkpoint

| Path | Ownership and results | Callback timing and lifetime |
| --- | --- | --- |
| Immediate Base and Styled C | Application owns the item array, selected ID and optional drag state. Drag reports whether a move was requested, the moved ID and the ID to insert before. Tab selection is applied during reduction. A drop leaves the array and selection alone. | Existing aggregate selection observer runs synchronously after Base selection and before Styled paint. Drag stays a result on the caller's state. No callback or source index is attached to a drop. |
| Retained C | The bridge owns the Item list and stores selection as a stable Item handle. Optional bounded horizontal and vertical layout and overflow already reuse Styled Tabs. Existing managed Items have no reorder operation. | The bridge copies applied selection to its FIFO after composition. Callers configure or poll on the owner thread between steps. Removing an Item invalidates its handle. |
| Python, JavaScript, TypeScript, Go and Rust | Existing retained authoring and selected Item notifications keep their contracts. | Reorder capture, typed polling and application are new C-only APIs. Legacy and unnegotiated pollers skip the request. |

## Proposed contract

Add independent opt-in drag capture to retained C Tabs. Support default
unbounded layout and existing bounded horizontal or vertical strips. Reuse
the Styled drag reducer and insertion marker, including its pointer threshold,
drop validation and cancellation. An actual layout change or disabling drag
clears the in-progress gesture. Keep existing input dispatch, selection,
focus handling, state ownership and callback order.

Deliver at most one copied reorder REQUEST per Tabs submission in the
ordinary FIFO, after any applied Tabs selection for that submission. As in
the immediate result, multiple eligible drops coalesce to the last request.
A private reducer snapshot keeps that drop separate from a later candidate
marker within the frame. Public immediate state and result stay unchanged.
Negotiate the new payload explicitly. Copy two full Item handles with their
generations. An all-zero destination means append. The outer handle is the
Tabs node. The private snapshot carries the actual frame-local index of
the admitted pointer release, with pointer source and frame sequence. Reusing
the result does not repeat the action. Queue overflow uses the bridge's
existing capacity reporting and does not move any Items.

Provide a separate owner-thread move operation to place one direct child
Item before another or append it. Validate both handles before editing any
links. Same-item, adjacent and already-last moves succeed silently. Stale
endpoints and foreign Items fail without mutation. Preserve the Item's
identity, selected panel and descendants. Drops and applying moves do not
produce selection notifications. Pending requests describe their original
frame and can contain handles that became stale before polling. Ignore a
request to reject it.

Keep shuffling to a single strip. The request has no host-default or
general propagation semantics. Focused tab navigation, overflow menu and
legacy layout setters still work. Cross-strip transfer, autoscroll and a
built-in keyboard or touch reorder gesture are outside this API. Applications
can use the same owner operation from their own commands.

## Alternatives and verification

Auto-applying drags would take ownership from applications that persist or
validate tab order. A dedicated poll would split sequencing from the rest
of the bridge. A generic reparenting operation would broaden tree validation
and cross-widget lifetime rules beyond Tabs. An independently enabled
capture flag preserves the existing bounded layout record and supports
unbounded tabs.

Implement the retained API and compatible queue extension with a runnable
workspace example. Add focused tests for real horizontal/vertical pointer
drops, unchanged selection until acceptance, stable panel/handles, copied
events, cancellation, disabled and layout transitions, malformed/stale
handles and legacy polling. Native verification uses private Xvfb. Reflect
supported and omitted surfaces in the component matrices, docs and skill.

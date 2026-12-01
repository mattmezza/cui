# Calendar pickers in retained DataTable cells

| Path | State and lifetime | Input and events |
| --- | --- | --- |
| Immediate C DataTable | The app owns the picker state it submits from the cell callback. | The app chooses its popup and placement policy. |
| Retained keyed live cell | A Row already owns supported controls and bounded choice or command popups. Its row key and source column survive data refresh. | Children submit their own events independently of table selection. Existing choices and command menus keep their suspension policies. |
| Retained DatePicker and DateTimePicker | Each node owns its date, presentation, optional clear and presets, and popup session. DateTimePicker owns its segmented time draft. | The existing queue reports applied values and opt-in popup observations. The same nodes already support nonmodal calendars when mounted in notifications. |

## Additive contract

Allow DatePicker and DateTimePicker as ordinary children of a keyed live cell
Row or Column. Keep the existing cell factory, slot budget, key and source
column address, and picker configuration. Use the existing visual size for
the trigger, limited by a known containing width. A date entry or Clear stays
in the cell; only the calendar portal escapes it. Keep the window as the
horizontal popup viewport and choose a vertical band clear of the trigger and
any visible Clear control. The ordinary responsive Calendar scroll policy
fits the panel in that band. Escape restores the opener. An outside press
retains its own hit target and focus. Calendar values, typed notices and
available input evidence keep their ordinary meanings.

A moved or resized cell cannot dispatch a calendar action from its previous
location. Suspend it through that input batch, close its popup silently, and
allow a new activation after layout. Loading, unavailable rows, disabled
state and clipped anchors likewise retire an open popup. The value survives.
Retire the staged time digits with the session, and use Core's existing
focus and input ownership retirement. Programmatic open follows the same
visibility constraints. No generated binding authoring surface is added.

A keyed live cell fills its fixed-height row directly. This lets a composed
Dialog Body measure the DataTable without relying on a percentage height
inside the row. When a containing surface closes, it owns focus return and
retires the nested calendar session before stale input can reach it.

## Alternatives and verification

Adding picker-specific cell factories would duplicate composition and prevent
putting a picker beside another live control. Treating the calendar like a
choice menu would lose its responsive sizing, time editor and lifecycle
notifications. Reuse the existing nonmodal picker policy and bound its
lifetime to the keyed cell. Keep unrelated selection and default picker
presentations compatible.

Verify real input and typed copies in a keyed C inbox. Cover placement beyond
the pane, click-through and Escape, keyboard or accessibility selection,
segmented time edits, clipping, loading, movement with queued stale input,
keyed address reuse and legacy ordinary picker behavior. Keep the C example
usable with a native or headless host.

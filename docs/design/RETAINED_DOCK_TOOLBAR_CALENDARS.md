# Calendar pickers in retained Dock toolbars

| Surface | State ownership and dispatch | Payload and lifetime |
| --- | --- | --- |
| Styled Dock toolbar | The application submits live controls through the active panel's callback and owns their state. | Existing immediate C results, handlers and borrowed callback data. |
| Retained Dock toolbar | A named Row belongs to a direct Dock Item. Only the active panel of each visible group submits its toolbar. Core routes input from the completed geometry and the bridge suppresses it for one submission after a known move. | Children queue ordinary events. The application reads copied records on the owner thread and reuses state across tab switches or moves. |
| Retained DatePicker and DateTimePicker | Each node owns committed values and transient popup state. The presenter reduces routed input during composition and offers a nonmodal calendar in other bounded slots. | The queue carries applied date or civil date/time changes and optional popup lifecycle edges with available evidence. Enable capture through the existing setter. Polling does not replay interactions. |

## Additive contract

Allow DatePicker and DateTimePicker in the existing retained toolbar Row and
its structural descendants. Keep the trigger and optional Clear in the short
strip. Port the calendar and segmented time controls into the window's usable
vertical space. Plan the calendar clear of the trigger and visible Clear
button. Opt for compact sizes. Keep DatePicker's optional separate numeric
entry in panel content, where it has room for its field. Reject that feature
up front for a toolbar picker. Retain the ordinary value, locale,
presentation, preset and notification APIs. Add no event or layout-packet
schema. This slice supports C authoring.

Escape restores trigger focus. An outside press can continue to its own
target. A moved, clipped, disabled or inactive toolbar retires the popup and
its transient edits silently, including when opened programmatically.
Suppress input aimed at the previous placement during that retirement.
A restored toolbar keeps the committed value. Previously copied queue
records survive. Use existing Core routing and popup cleanup.

## Alternatives and verification

A modal calendar would block workspace controls outside the toolbar. New
Dock-specific picker factories or events would duplicate the existing
retained node and typed queue. Reuse the bounded calendar path and Dock's
existing placement check instead.

Exercise the compact controls in the retained Reports workspace. Verify
touch or accessibility opening, calendar placement, Escape and outside
focus, applied typed notices, disabled controls, and retired stale input
during clipping, tab switches and split moves. Keep existing toolbar
editing, standalone pickers and layout persistence behavior covered.

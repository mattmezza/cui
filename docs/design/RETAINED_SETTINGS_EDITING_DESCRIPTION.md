# Input and Select in retained Settings descriptions

| Route | Ownership and current delivery |
| --- | --- |
| Direct Settings field | Settings owns the row presentation and reset baseline. A standard Input or checked Menu field emits the existing field Change. |
| Retained live description | The existing factory owns one independent subtree per field. Button and Boolean descendants emit their usual FIFO records. Search, page selection and virtual windowing can omit the subtree. |
| Ordinary retained Input and Select | Input owns committed text, selection and composition state. It queues copied text Change and optional per-Enter Submit records. Select owns its option handles and open state and queues copied selection Change after an accepted choice. Both reduce during submission. |

Extend the existing live factory and its structural descendants to accept Input
and Select. Select owns ordinary Item children only. The passive factory and
direct field restrictions stay intact. Child values and records remain independent
of Settings search, navigation and reset. Existing compatible bridge functions
configure both controls, including Input bounds and Submit policy, Select
placeholder and selected Item, and separate Select shadow targets. The normal
bridge value queue stays authoritative.

Use the Settings content pane's current offset and prior measured viewport
during description submission. A clipped editor cannot accept input or expose
IME ownership. Use a geometry-only submission for a hidden control so that
subsequent reveals can be measured. Inherit field, slot and control disabling.
Preserve committed text and chosen Item across omission and reset. A new Input
session after omission must reject commits addressed to the retired session.

Close an open description Select when its pane moves or reflows. The old popup
cannot apply an option from the moving pane's previous snapshot. During stable
placement, use the standard Select portal and selection reduction. Check the
completed trigger and popup semantics so an omitted or unplaceable anchor
cannot reopen an old popup on return. The behavior uses the existing event
targeting, retained queue and clipping mechanisms. No public type changes,
dispatch retiming or new lifetime rules are needed.

## Implementation and verification

Reuse the private Settings presentation entry point to give the bridge the
in-progress pane geometry. Keep immediate description callbacks unchanged.
Bridge-owned controls are rendered from the ordinary Input and Select path.
Avoid admitting unrestricted popup kinds or nested editor models until their
own suspension behavior is verified. Foreign builders keep their current
support.

Exercise copied Change/Submit and selected Item results, pointer and keyboard
interactions, standard field reset, inherited disable, clipping, filtering and
page omission, stale option activation, stale composition commit, and
reveal with preserved values. Use private-display headless tests, extend the
runnable preferences app, and update the guide and generated consumer assets.

# Choices in retained Notification slots

| Route | State and events | Placement and lifetime |
| --- | --- | --- |
| Existing Notification Body and Actions | Authored subtrees stay alive across close and reopen. Controls queue their ordinary records after submission. Card activation and Close are separate. | Column layout reserves a Close lane. Slots inherit disabled, hidden and exit behavior. The stack timer pauses on focus within it. |
| Existing Select and Combobox | The node owns its selection and, for Combobox, editable query. Item handles are owned children. Legacy and opt-in typed queue views share one record. | Select is normally modal. Combobox is nonmodal. The current host viewport bounds their option portals. |
| Proposed Notification Select and Combobox | The same retained state, Item descriptors and queue records. Selection and query edits leave the card open. The card retains its existing dismissal lifecycle. | Cap the trigger to the slot and fit a popup to that width. Use a nonmodal popup, scoped to the existing Notification stack, so the card Close target and outside controls can still receive presses. |

Extend the existing capability query and the slot's descendant allowlist. Admit
Items only under these two choice kinds. Keep existing parent, depth, option
capacity and stale-handle checks. No new state-ownership or input-dispatch model
is required. The existing bridge queue keeps its ordering and lifetime rules.
Providers with the optional query supply their actual allowlist at runtime.
Python, Node, Go and Rust already forward this query for ordinary builders.
Headless Python tests cover mounting both controls, selection and query
callbacks, and capability fallback. The new choice flows in other bindings
remain unverified.

Use the existing fitted presenters and inline popup outside-press policy.
Escape and selection take their usual within-popup routes. On outside press,
close without overriding the receiving control's focus. As in pinned Sidebar
menus, an outside press retires the previous list before reducing its inputs
for that submission. A completed layout
retires the popup if its trigger is disabled, clipped or omitted. Suppress
popup input while a card is ending and preserve the last selection and draft
query for reuse. The normal Core text-input session gates delayed IME commits
after focus leaves. Pointing at the portal uses its existing high paint layer.

Keeping the modal Select policy would block the separate Close target. Creating
Notification-specific Widget kinds would duplicate the bridge's selection state
and event APIs. The bounded, nonmodal use of the existing kinds avoids both.
Stack controls in a column where each can use the slot width. Rows without
enough space retain their existing horizontal clipping policy.

Verify pointer, keyboard, outside focus, Close, disable, omitted triggers and
reopen in the private-display C suite. Extend the Reports workspace to use
these ordinary controls and update the component and agent discovery metadata
alongside the implementation. Native peripheral and screen-reader acceptance
remain separate.

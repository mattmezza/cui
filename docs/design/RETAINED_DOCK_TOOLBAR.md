# Retained Dock panel toolbars

Styled Dock already renders registered toolbar content in a clipped 32-pixel
strip above the active panel's body. The retained bridge supplies a body
callback and the built-in zoom and close controls. Apps currently have to put
actions in the body, where they move with the panel's content.

| Surface | Owner and timing | Results and lifetime |
| --- | --- | --- |
| Styled Dock toolbar | Caller borrows a panel callback and user data for synchronous composition of the active panel in each visible group. | Children report their ordinary C interactions, and Dock reports its own changes. The caller owns children and stored state. |
| Retained Dock today | App owns Item and child nodes. The Dock maintains layout and tab selection. | Selection queues Change, while an opted-in close button queues a Request. Each panel body is submitted only while active. |
| Retained toolbar Row | App creates or removes one named Row per direct Dock Item between steps. The bridge submits it from the existing Styled toolbar callback. | Child Click and Change records keep their own node, values, input evidence and ordinary queue lifetime. Slot edits enqueue no events. Inactive, removed or inert nodes have no live actions. |

Add `cui_bridge_dock_panel_toolbar_create_v1`. Keep the Row outside the
ordinary body child list. Use normal retained handles and recursive removal.
The bridge keeps the toolbar mounted to its Item through tab selection, moves
and splits. The existing layout packet continues to describe the Dock layout.
Apps rebuild toolbar content along with the rest of their panel content.

Accept ordinary Buttons, ButtonGroup, Checkbox, Switch, Toggle and the shared
passive display kinds in the Row and its structural children. The toolbar
inherits disabled state from the Dock and Item and can be disabled independently.
Use the existing clipped toolbar bounds for pointer routing and filter fully
clipped descendants from focus and semantics. Editable controls and popup owners
need contracts for clipping, placement and retirement, so they are a separate
slice. An inactive tab submits neither its body nor its toolbar. The bridge
does not dispatch a toolbar-specific event or transfer focus to a toolbar when
selection changes.

A separate top-level toolbar would lose per-panel ownership and would need its
own multiplexing across visible split groups. Reclassifying the first body Row
would change existing panel content. A named attachment keeps layout and event
compatibility and reuses Styled Dock's existing placement and clipping.

Implementation adds the C factory, ordinary child submission, and regressions
for clipping, tab switching, event evidence and teardown alongside the existing
close tests. The workspace example uses a live local action alongside Dock's
built-in controls. This is a C authoring API. Existing language builders retain
their existing provider requirements and cannot create the slot.

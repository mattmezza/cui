# Retained Command content checkpoint

| Route | State and content ownership | Input, results and lifetime |
| --- | --- | --- |
| Immediate C | The caller owns the editor, model workspace, and loading state. Header, footer and empty renderers borrow the current theme and state during submission. | Change and confirmation remain synchronous. The existing keyboard policy applies inside the whole palette focus scope. Confirmed actions run before the confirmation observer. |
| Retained C today | The palette owns its editor and workspace. The app authors direct Items and optional one-level groups. The palette supplies default empty text. | Query and selection changes queue observations. Confirmations queue an Item Click with input evidence where available. Polling copies the existing record without dispatch or replay. |
| Retained C with slots | A named Header, Footer or Empty slot is an ordinary owned Column under the palette. Its root is linked separately from Items and groups. The owner sets loading between steps. | Slot controls retain their ordinary events. When a palette has slots, list shortcuts run only with focus on its search field or the palette itself. The pane's pointer and accessibility action behavior stays intact. Empty appears only when the component submits its empty state. |
| Python, JavaScript, TypeScript, Go and Rust | Existing flat item authoring, query and typed records remain available. | The new content and loading APIs are exposed in retained C. No language-level authoring is added in this slice. |

## Contract

Create at most one slot per role. Header precedes search and results. Footer
follows results. The Empty slot replaces the built-in message within the
existing bounded empty viewport. Each slot and its descendants count toward
normal bridge node and depth limits. Slot creation, removal and loading
updates queue no events and preserve the action/group capacity and handles.
Remove the palette to free its slots. Remove a slot to restore its default
presentation. All mutations happen on the owner thread between steps.

Loading publishes busy semantics and uses the existing Command loading
indicator. It suppresses the Empty slot while loading. Existing results
remain available. Applications own asynchronous work and decide which
actions to disable. Disabling the palette makes its content inert.

Use the existing Command rendering callbacks to submit the nodes. An
ordinary Button in a slot keeps its own Click and Tab behavior. It does
not confirm a result when activated. A slot Input keeps its own editing
keys. Preserve the existing dispatch path for palettes without slots and
immediate-mode callers. Typed cancellation, result-row composition and
application action registry integration are separate slices.

## Alternatives and verification

Putting slot roots in the action sibling list would couple decorative
content to capacity checks, flattened action indices and stale event
routing. Storing a separate owned attachment reuses bridge node lifetimes
while keeping the result model independent. A passive-only slot would
block common footer actions and header controls. Reserve the existing
palette shortcuts for its search field and root in the opted-in route
instead of introducing a general keyboard dispatch mechanism.

Verify all roles, resizing and loading transitions, focus and keyboard
ownership, disabled controls, pointer and accessibility activation,
removal, and the unchanged action model and typed notification order.
Update the workspace example, public guide, parity and binding metadata,
roadmap, and generated distributions and consumer references.

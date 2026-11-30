# Retained Command item content

A command palette can show the type of an action, a secondary label or a
key hint alongside its title. Immediate Styled C already provides content and
measurement callbacks for a result. The retained C bridge can pass these
through an owned passive slot while keeping the Action Item as the input
target.

## Coverage and contract

| Route | Ownership | Input and delivery | Lifetime |
| --- | --- | --- | --- |
| Immediate Base | Caller owns entries, labels, editor and row workspace | Callers move and confirm the selected path and can install synchronous typed observers | Text and userdata remain borrowed as specified in the Command event contract |
| Immediate Styled | Caller provides optional result content and measurement callbacks | Styled submits an Option for the result, paints its content, and uses the same ordered selection and confirmation path | Content and measurement userdata are borrowed during submission |
| Existing retained C | Bridge owns flat or grouped Items, search and selection | Standard query, selection, confirmation and optional cancellation records go through the after-step queue | Items are generation-checked. Copied notification payloads keep their existing lifetime |
| Retained C with item content | An action Item may own one passive Row of ordinary bridge nodes. Its title remains the search and accessible name. Its keyword text remains searchable | The result is still one Option. Pointer, keyboard and accessibility interaction use the Item even over decoration. The slot stays out of focus and adds no events | Owner-thread construction and removal between steps. Removing the slot restores ordinary text. Removing the Item, group or palette releases the slot and its descendants |
| Python, JavaScript, TypeScript, Go and Rust | Existing flat Item builders and installed C provider snapshots | Existing typed records stay supported and their layouts stay stable | Custom retained result authoring is omitted from these wrappers |

The Row itself fills the current result's content area and aligns children
vertically. The factory copies a finite content height in logical pixels.
Zero uses the default content height at the theme's text scale. The result
adds its standard vertical padding. Descendants are clipped to the content
box and restricted to the existing passive component set. Use a Column in
the Row for two lines. Emptying the Row leaves a decorative empty result.
Remove the Row to restore default painting. The slot uses retained node
capacity and leaves the 64 action and group slots available.

Label decoration inherits the current result foreground unless explicitly
styled. Decorative components keep their own theme tokens. Slots are
submitted only for visible results. Filtering and virtualization omit their
geometry together with the owning row. This path adds no proposed value,
input consumption, propagation, platform default handling or event replay.
No event wire layout, callback timing or existing plain-row behavior changes.

## Alternatives and slices

Adding separate built-in icon, hint and subtitle setters would constrain
layout and duplicate existing drawable components. Passing a rendering
function through the retained ABI would give bindings a new lifetime
contract and introduce a reentrancy problem during stepping. A typed factory
composes bounded, owned nodes using the existing immediate rendering hooks.
Interactive descendants would require a separate focus and activation design.

First add the C factory and result rendering with focused headless coverage
for rendering, filtering, clipping, action identity, disabled state, capacity
and removal. Reuse the Reports workspace so the authored result runs inside
a real retained Dialog. Update the public guide, source metadata and
generated distributions in the same implementation slice. Future wrapper
work can expose the same factory without changing event dispatch.

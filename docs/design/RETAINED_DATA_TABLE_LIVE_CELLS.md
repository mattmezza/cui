# Retained C layouts in keyed DataTable cells

| Route | State and lifetime | Input and results |
| --- | --- | --- |
| Immediate C cell renderer | The application owns the child state and borrows the cell callback arguments during submission. | Table input uses the existing keyed reducer. Each child submits its own interaction. |
| Retained passive cell and dedicated controls | A stable row key and source column own one passive Row or a Button, Boolean, Input or Select. The table retains the node while its address is unavailable. | Existing clipping, silent synchronization and copied notices apply. Only the dedicated Select owns a popup. |
| Retained live cell layout | The same address and slot budget own one Row and its ordinary descendants. An empty Row restores the matrix label. Descendants preserve values and handles across sorting, column reordering and temporary omission. | The child owns focus, activation and changes. Button activation can copy the keyed address. Other child notices carry the child handle, which can resolve its live address. |
| Language builders | Existing passive cells and table observations remain available. | The new retained cell layout factory is C only. |

## Contract

Add a checked live-cell Row factory alongside the static Table layout and the
live DataTable footer. Use the existing bounded node storage and shared
live Table allowlist for Row, Column, passive content, Button, Checkbox, Switch,
Toggle, Slider, Input, NumberInput and Rating. Keep the one-slot-per-address
rule. Missing keys, duplicate addresses and allocation or capacity failures
leave the table and output unchanged. Nested popups still need separate
placement and suspension rules. Existing special-purpose factories keep
their sizing, input admission and event projection.

Use the existing cell callback to paint the Row within the padded cell.
Compute whether the current cell intersects its pane after applying the
table reducer, including horizontal pinning and vertical virtualization.
Omit the subtree for a fully hidden cell before reducing child input.
Partially visible cells compose normally. The completed layout uses the
cell and pane clips to exclude entirely clipped descendants from tab,
pointer and accessibility input. The current frame otherwise routes input
from the last published layout, as for ordinary retained controls. Loading
and positional data omit the subtree. Disabled state reaches the child
controls without resetting their values.

Children keep the existing bridge queue and timing. An action on a child
does not change the table selection or produce a cell action. The GridCell
keeps its matrix name and position. Extend the existing live address query
through the composed Row while the node is alive. Copied Button addresses
survive node destruction once polled. Unread notices follow the existing
removal policy. Removing a Row removes its descendants, and
missing source rows or columns suspend their nodes until they return.

Extending the passive factory in place would change existing event and
focus behavior. A separate factory for every control would preclude
combining them and duplicate existing behavior. Reuse the current retained
composition and callback, with an internal opt-in for semantic clipping
through the DataTable's ancestor clips.

## Verification

Use a keyed inbox with two controls in the same cell. Exercise independent
pointer, touch, keyboard and accessibility actions and address copying.
Verify fallback, bounds, clipping at both panes, loading, disabled state,
same-frame full scroll-out, keyed replacement, column moves, recursive
removal and compatibility with the legacy dedicated controls. Build the
example and run repository checks with an isolated display.

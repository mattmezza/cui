# Retained DataTable live summary footer

| Route | Ownership and result | Input and lifetime |
| --- | --- | --- |
| Immediate C parts | One caller-declared footer height and label plus optional composition callback. | The callback borrows the current context, theme and userdata during submission. Children own their events. |
| Retained C passive footer | One copied, table-owned Row. The label names the summary cell and supplies fallback paint. | Passive children paint inside the fixed footer. The table keeps its own selection and notifications. |
| Retained C live footer | One optional table-owned Row at the same summary address and slot budget. The factory accepts an explicit height, with zero selecting a default. | Ordinary child handles and copied bridge notifications. Controls use their own events and tab stops. Loading and disabled state suspend interaction while preserving values. |
| Language builders | Existing DataTable support stays available. | The new footer authoring factory is C only. |

## Compatibility and implementation

Add a versioned factory for a live footer with the same bounded ownership as
the passive footer. Both factories reserve the same address. A duplicate,
invalid height, stale owner or capacity failure leaves the output and table
unchanged. The live slot owns ordinary Row and Column descendants and uses
the same control kinds as a live static Table cell. A zero height uses 48
logical pixels. The width follows the table and the footer remains outside
the scrollable grid body. Empty slots show the copied summary label.

Reuse the existing immediate parts callback and retained Table content
renderer. Keep the existing summary cell name, grid span and indexing.
Child activation, Change and editing events follow the ordinary child FIFO
route. Footer events do not resolve to a body row, select a cell, or produce
a table action. Disabled or loading tables publish disabled children and
apply no child input. Removing the slot removes the descendants and the
footer reservation. Removing a child keeps the remaining footer content.
Prior published geometry routes queued input. The completed clip snapshot
limits later input and removes entirely clipped descendants from focus and
accessibility. The footer does not use the keyed body cell address query.

Changing the existing passive factory would alter its child admission and
tab order. Requiring a Button-specific factory would limit composition and
duplicate ordinary retained notification wiring. Moving the action into a
body row would make it scroll and virtualize with that row. The live footer
shares the established static Table child allowlist and keeps popup controls,
live body-cell layouts and other table regions as separate design work.

## Verification

Cover passive and live exclusivity, invalid and stale handles, inherited
loading and disabled state, stable geometry through scroll and empty
results, clips, focus, pointer/keyboard/accessibility input, unchanged
selection, check state, normal notification order and recursive removal.
Exercise the public path in the retained inbox by hosting its Archive
selected action in the live footer. Run native checks on the private display
and update the source manifests and generated consumer guidance.

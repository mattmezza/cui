# Responsive panes for retained C layouts

The immediate presenter already allocates named panes from their minimum
widths and grow weights. A retained C application currently has to rebuild
the tree or arrange widths itself to take the same path. A sidebar and
reading pane should move from beside to stacked while keeping their handles,
focus and editor state.

| Existing entry point | State and resources | Dispatch |
| --- | --- | --- |
| Immediate responsive panes | Width, pane declarations and callback userdata are borrowed during one submission. The application keeps pane identity and component models. | Each pane submits once in order using its allocated width. Its component callbacks keep their original timing. |
| Retained Row and Column | The bridge owns the ordered child list, state and configuration. Row and Column choose the axis at creation. | Each live child submits once. Input uses the existing Core route and component changes reach the retained FIFO after stepping. |

## Contract

An optional retained C setter copies up to 32 minimum-width and grow
descriptors for direct Row or Column children of an ordinary Row or Column.
Handles must belong to the current direct child list and be unique. An
unlisted pane has a zero minimum and grow weight one. A later child uses that
default as well. A reused handle slot never inherits a removed pane's hint.
Clearing the record restores the original axis and intrinsic layout. Invalid
input or allocation failure leaves the active policy in place.

Width is the padded root's current logical allocation for the root and its
direct children under a root Column, an explicit width from another
responsive group, or the current definite inner width of the containing
column. When no definite width is available, use intrinsic stacked layout.
Use the same minimum and weight allocator as immediate C. Fit the gaps and
minimums for a row, or stack full-width panes. Unallocated width in an
all-fixed row stays empty. A pane receiving zero width is omitted for that
frame. Previously applied model data remain available.

The pane is the retained container itself and keeps its ID, paint and theme
scope. Children submit once at the resolved width, so width-dependent
components can measure during submission. The change adds no UI event or
callback and uses existing hit testing and focus for input. Component-specific
minimums and clipping still apply to pane descendants. Separately managed
slot wrappers continue to control their own placement.

Making the entire retained tree rebuild at a breakpoint would disrupt edit
state and focus. A global second composition pass would violate the event
contract. Explicit pane declarations let fixed or flexible siblings resolve
before submission using the existing C allocator.

## Verification and delivery

Check exact and near breakpoints, equal and unequal weights, inherited
declared widths, nested current-frame text wrapping, root and nested group
padding, unchanged input state and stable focus through live reflow. Verify
invalid configurations, copied inputs, defaulted or removed panes, and a
reset without changes to ordinary Row and Column behavior. Run a C workspace
example through its visible navigation action. The new configuration is
retained C only. Current language builders use their existing Row and Column
surfaces. Use a separately qualified native or browser artifact for deployment.

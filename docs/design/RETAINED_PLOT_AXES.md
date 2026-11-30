# Retained Plot axes checkpoint

The numeric axes are available in
[`cui_bridge_plot.h`](../../include/cui/cui_bridge_plot.h). The
[consumer guide](../PLOT_INTERACTIONS.md#add-numeric-axes-and-a-grid)
shows the supported API. The paragraphs below record the design checkpoint.

Immediate C can compose numeric or categorical axes as separate bounded paint
surfaces. The caller supplies geometry and text. The current retained C viewport
owns numeric scales, dot projection, the data region and pointer picking. It
has no axes. Legacy C and the five language builders continue to use copied
pixel-coordinate points.

Add an optional copied axes descriptor to the numeric retained viewport. Each
axis independently selects a baseline, numeric labels and grid lines. X can
use the bottom or top edge. Y can use the left or right edge. With labels
enabled, each reserves an explicit gutter with a default. Gutter size is
capped at half the available cross extent. Keep the existing visual size as
the whole component. The data rectangle inside that size is shared by dots,
grid, gesture reduction, the programmatic transform and scale readback.

Use the existing linear/logarithmic tick generation and scale projection.
Choose an automatic tick count from available length unless the app supplies
a bounded hint. Draw compact, decimal or scientific numeric labels in a
single line. Measure with the active renderer's text path. Skip overflowing or
overlapping labels. Use the projected ticks for grid paint underneath the
dots. Grid and dots clip at the data rectangle. Use the existing theme
palette by default and accept copied explicit line, label and grid colors.

Keep the existing semantic identity attached to the data rectangle. The
optional frame around it contains the passive gutters and occupies the authored
component size. Normal bridge node bounds report the full item. Add a checked
copy-out query for window-local data bounds from the latest successful
submission. Changing a gutter or resizing keeps input routed against the last
successful data rectangle. Reading bounds or changing presentation produces
no queue records. Point activation stays on the existing FIFO. Gutters
cannot pan, zoom or pick a dot.

The side, extent, theme and rendering state are values. No borrowed user
formatter or label lifetime crosses a step. Format buffers are bounded and
frame-owned after text submission. Invalid settings preserve the current
axes. A NULL descriptor clears the axes while keeping the viewport. Replacing
the viewport preserves its copied axes. Clearing the viewport restores the
legacy path. No new dispatch, renderer or language API is needed.

Reserving layout from automatically varying tick widths would move the
viewport during gestures when labels gain a digit. Use stable gutters and
omit labels that do not fit. Drawing labels inside the plot would obscure
points and create misleading hit targets. Start with a bounded numeric axis
contract. Caller-formatted tick labels, titles and categorical axes remain
available through immediate C.

Verify label and grid alignment with actual draw output, pan and zoom across
size changes, date-independent reversed and log projection, opposite edges,
narrow widths, clipping and glyph fit. Verify picking in the shifted data
region and ordinary interaction when no axes are configured. Update the
working example, C API metadata, generated skill and roadmap.

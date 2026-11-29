# Static Table cell presentation

The frozen [Table implementation](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
applies cell and header style refinements over the defaults. CUI's immediate
cell already determines its geometry, semantics and alignment. Retained C
now uses the same cell path for ordinary and spanning Items. Both can
benefit from the same paint and edge controls.

Add an opt-in cell record and checked begin function to immediate Table.
Support physical padding, fill, physical border widths/color and per-corner
radius. Respect explicit zero values and leave absent fields inherited.
Use ordinary Core box paint and clipping. Fit supplied padding and border
widths to positive cell dimensions with the existing table edge fitter.
Keep caller-authored immediate text color independent. The caller can
attach ordinary Core box shadows by cell ID using the existing API.

Add a copied retained C style on a cell Item, independent of the style of
the row or column. It configures the same edges and paint and optionally
changes the built-in label's foreground color. Null or zero fields clear
the override. Exact record size and schema, valid active geometry and a
valid Table cell are required. Allocation or validation failure preserves
the current style. Copy/read/reset apply between steps on the owner thread
and emit no events. Store the descriptor only for styled cells.

Keep the previous options and checked begin signatures. Accept the same
column span in the new begin path. Scope style to presentation so caller
styling cannot change the grid, focus, accessible name or address. The
retained body/heading layout continues to derive dimensions from the
column, span and design size. Row paint still shows behind transparent
cells. No language facade updates are required for the C beta milestone.

A full `cui_box` replacement would allow changing width, clipping and
semantics-related layout flags. A nested styling box would paint inside
the old padding and could fail to cover the assigned cell. Resolve the
override on the existing cell box instead. Use one shared validator for
immediate and retained geometry. Custom retained child composition and
other static Table parts remain separate gaps.

Exercise real paint and geometry, mixed spans, reset and disabled/invalid
styles. Check the copied retained record and allocation failure. Include
the C review queue and verify the new WASM mode headlessly.

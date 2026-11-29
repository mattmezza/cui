# Table column spans

The frozen [reference](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
allows header and body cells to span adjacent columns. CUI's existing
`cui_table_span_width` and `cui_table_begin_cell_span` provide geometry.
The latter uses legacy implicit cell naming and exposes no span to accessibility
clients. Retained C places each Item in one column.

## Contract

Add `cui_table_begin_cell_spanning_v1` with the existing named cell options
and a column count. The layout width is caller-supplied. Use
`cui_table_span_width` with fixed or resolved flexible widths when the
cell must follow a grid. The caller provides the one-based first column
index for a multi-column cell. Existing Table entry points retain their
behavior and option layouts.

Add a retained C setter on a Table cell Item. Any valid span consumes that
many successive logical columns. It starts at the ordinal assigned by the
preceding siblings. Publish one semantic cell with the first column index
and span, then advance by that span. The Table column count is the widest
logical row. Configured alignment comes from the first column. Resizing
uses the sum of covered column widths. The existing 64-column bound
applies to the logical row. Reject overflows before changing the tree or
span. A span of one restores ordinary cells. Setters emit no events.

Core preserves the public semantic structures. A lazily allocated,
resource-budgeted `unsigned` per semantic carries the span. Clear and
compact it with semantic registration, inert filtering and dismissed focus
scopes. The getter uses the finalized semantic index and returns zero for
no override or an unavailable snapshot. Allocation failure follows Core's
capacity error contract. Native AccessKit snapshots include the span in
their owned cache. HTML mirrors use
[`aria-colspan`](https://www.w3.org/TR/wai-aria-1.2/#aria-colspan) for
multi-column cells and remove it on reset.

Alternatives considered include appending fields to existing by-value
structs, encoding the span in child nodes and applying a pixel width alone.
Those choices would change ABI layout, manufacture extra semantics or
discard grid information. Caller-owned widths keep the immediate entry
point independent from retained row planning. The API covers adjacent
columns within one row, as in the frozen Table. Vertical row spans,
independent cell edge paint, binding facades and screen reader acceptance
remain outside this slice.

## Verification

Exercise real retained geometry and semantics across mixed-width rows,
span changes, reset, entry removal and a capacity boundary. Test immediate
checked submission, snapshot isolation, stale and inert entries, and
allocation failure. Check live WASM geometry and ARIA without using the
desktop display. Build the optional Linux provider against the new API
and verify existing publication regressions.

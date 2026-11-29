# Retained Table column geometry

The [pinned Table source](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
supports fixed widths, flex cells, spans and left, middle or right alignment.
Its Table is passive. Selection, sorting and user-resizable columns belong
to DataTable. CUI's immediate Table already accepts explicit cell width and
alignment. Retained Table currently splits its authored width equally and
aligns every label left.

Add a copied, optional column record for retained C. Each entry has a width
minimum, a grow weight, and independent heading and body alignment. A zero
grow weight requests a fixed width whenever the table can fit its constraints.
The shared responsive column solver distributes remaining width. If requested
widths exceed the table, scale the minima proportionally to keep the row
within bounds. Minima are strictly positive. Unspecified columns use a
one-pixel minimum with equal growth. An entirely fixed grid may leave unused
space at the trailing edge. Keep the row background painted through that
space without adding any cell semantics. No configuration keeps the legacy
equal-width path, including its handling of ragged rows.

The array has at most 64 entries. Count and size are validated before any
allocation or mutation. Each ordinal corresponds to the displayed column,
including later cells mounted at that ordinal. Records outside the current
column count are stored but dormant. NULL/count zero restores legacy widths.
An exact-size getter copies the authored record; a missing record is EMPTY
with no output mutation. Call between steps on the owner thread. Neither
layout edits nor repeated paint emit events or change passive semantics.

Do not retrofit DataTable identity, reordering or callbacks to the static
component. Reuse the responsive solver instead of introducing a second flex
policy. Use fixed and flexible columns to exercise the same design principle
in the immediate WASM story. See [proportional grids](TABLE_PROPORTIONAL_GRID.md) for the opt-in flex
policy and [column spans](TABLE_COLUMN_SPANS.md) for merged cells. Broader
binding authoring remains separate.

Verify live width changes, clipped small widths, actual text positioning
and stripe coverage, retention across structural changes, copied ownership,
transactional validation and reset. Update the C review queue and its guide.

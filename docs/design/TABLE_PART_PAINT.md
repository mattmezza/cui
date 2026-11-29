# Table part paint

The pinned [Table component](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
refines the table, sections, rows, cells and caption independently. Immediate C
has checked cell paint and row fills. Retained C can copy cell paint and the
default header, body and stripe colors. Root, group and caption styles still
have to come from the surrounding theme.

Use the existing Table cell style representation as the portable paint
descriptor. Add checked immediate functions for the Table root, sections,
rows and caption. These parts accept background, physical border and corner
overrides on their existing boxes. Padding remains a cell operation. Preserve
the old immediate functions and their normalization rules. Immediate text
colors remain caller-owned. The caption draws its text in the supplied
theme's muted color.

Add one retained style setter and getter for a Table root, group, row, cell
or caption. Reuse the existing copied record and storage. A node may override
paint and its built-in text color. The cell-specific setter remains a
cell-only entry point to the same record. Use the established exact size,
schema, copy, reset and failure rules. Allocate the record only when used.
No style edit changes component ownership, sizing or events.

In a retained section, an authored group fill supplies the default row
background. The table's header/body/stripe overrides and explicit row
fills take precedence. A retained root text override flows through sections
and rows. An explicit cell text color affects the fallback label. Passive
cell content inherits the surrounding row text color and may set its own
text style. A caption can use a local color or inherit an explicit root text
color. With no root text override it uses the theme's muted color.

Using full layout boxes would admit padding, fixed widths and other flags
that can break the shared grid. Adding a separate palette per group would
duplicate existing role and stripe logic. Keep paint and inherited text
independent of column geometry. Global theme tokens, more layout refinement
and interactive retained cell content can be handled separately.

Verify explicit zero and transparent values, nonfinite and unsupported
fields, copied ownership, reset, invalid targets, allocation failure, layered
fills and inherited text. Exercise the immediate and retained examples,
changing the footer and a cell independently within the same grid.

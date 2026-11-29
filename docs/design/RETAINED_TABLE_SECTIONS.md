# Retained Table sections and caption

The pinned [Table source](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
supports authored header, body and footer groups and descriptive captions.
Immediate C has matching row-group and caption primitives. Retained C
currently treats the first direct Item as a heading row and all later Items
as body rows.

Add explicit factories for section and caption Items on a retained C Table.
The factories preserve keys, owner-thread mutation, allocation failure and
handle lifetime rules shared with other retained slots. The caption is a
text-only leaf set through the ordinary text setter. Allow one Header, one
Footer, one Caption and multiple Body groups. The mounted order is Header,
Body groups in insertion order, Footer, then Caption. Every section accepts
ordinary row Items. Rows continue to accept the existing cell span, style
and passive composition APIs. A caption is available to both the flat and
sectioned forms. Explicit sections and direct row Items are mutually
exclusive within one Table. Reject invalid or mixed ownership before
allocating, and free full subtrees when their owners are removed.

Reuse the immediate Table primitives for the hierarchy and styling. Only
Header rows provide column headings. A Footer row contributes to the table's
global one-based row index and uses ordinary cells. Body striping counts
body rows across all groups. The complete grid shares the existing column
geometry, including ragged rows and fixed columns. Fill structured rows to
the assigned table width without contributing cells. The visible caption is
a named Label under Table, outside the grid and separate from the root name.
Keep the legacy direct-row geometry, row roles, results and paint unchanged
when the new factories are unused. No public enum or record changes size.

Treating special Item keys as section markers would reserve formerly valid
application keys. Using layout-only Row or Column nodes would lose row-group
identity, prevent structural validation and still require an opt-in. Mixing
old and new row layouts would make the first-row rule depend on unrelated
mutations. Keep a clear factory boundary and share rendering with the
legacy path. Interactive retained cell children, group-specific paint
overrides and language facades remain independent slices.

Verify canonical order with sections created out of order, table-wide
span and index geometry, unchanged legacy output, real caption and row
groups, body stripes across groups, footer styling and clipped ragged rows
without phantom cells. Verify invalid ownership, duplicate singleton groups,
failed allocation, stale handles and tree cleanup. Show the same structure
in the runnable C review queue and immediate browser Table example.

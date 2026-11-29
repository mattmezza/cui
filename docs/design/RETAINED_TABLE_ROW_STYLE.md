# Retained Table row styles and named sizes

| Path | Ownership, paint and events today | Proposed extension |
| --- | --- | --- |
| Immediate Table | Borrowed row options select a custom background, and rows can use the shared design scale. The author owns any stripe policy and cell typography. | Reuse its row and cell submission from the retained path. Preserve existing immediate calls. |
| Retained Table | The Table and Item tree owns copied names and text. The first row is the passive header. Body rows inherit the theme, use 32-pixel heights and have no event queue producer. | One named Table size applies to all rows. A copied optional V1 record separately overrides header, body and alternate body backgrounds. |
| DataTable | A different matrix and viewport owner handles virtual cells, sorting, selection and typed interactions. | Keep those event and paint contracts independent. |

Use the existing named size setter. Inherit reproduces the 32-pixel row, four-pixel
cell insets and theme text size. Explicit sizes resolve once against the theme
scale, including label font size and vertical padding. Existing Table width
authoring and passive semantics stay intact.

Use a versioned record with independent RGBA presence bits. The first body row
uses the regular background, the second uses the alternate, and later rows
continue in current display order. A zero-alpha color is explicit. Clear with
NULL or an empty fields mask. Honor overrides across the authored Table width,
including the end of short rows, without creating fictitious semantic cells.
The copied record is owned until replacement, clear, removal or shutdown. It
requires one small allocation per configured Table, with only one pointer in
the node even when unconfigured. Validation and allocation failures preserve
applied state. Size and paint changes take effect on the next frame and emit no
interaction events. These are owner-thread operations between steps.

A Table-level configuration is simpler to keep consistent than per-row setters
for three repeated backgrounds. Using DataTable for every static summary would
add interaction and a distinct model lifetime. Expanding immediate row structs
to carry inherited retained policy is unnecessary. Keep existing foreign
builders at their advertised scope.

Verify geometry and text for the full named scale, transparent and independently
inherited paint, stripe phase after row removal, a short row, passive semantic
hierarchy, copy-out validation, stale handles, omission and queue emptiness.
Use a small runnable C summary and document building it and resetting its style.

# DataTable column padding checkpoint

The frozen DataTable baseline includes per-column padding. Immediate C currently
has a uniform inset on leaf headings and data cells. The checked static Table
cell has its own uniform padding, and retained C uses the same immediate
presenter with custom content slots. See the [versioned column reference](https://gpui-kit.com/versions/v0.7.1/component/data-table/#column-configuration).

| Surface | Existing contract | Proposed coverage |
| --- | --- | --- |
| Model and state | The model borrows rows and columns. Column moves mutate the supplied array. Rebind validates before publishing a new snapshot. | The opaque model copies optional physical padding by stable column key. Rebind preserves matching keys and discards removed keys. Failed rebind preserves overrides. |
| Styled paint | Leaf headings and data cells use uniform padding. Heading sort and resize affordances share the heading box. | An override applies to heading and body contents, including custom render callbacks. Constrain oversize insets to the available space. Reserve header chrome and keep the full cell box for selection, focus and clipping. |
| Base and events | The reducer owns no content padding, returns final visible ranges and load demand, and dispatches typed input observers synchronously. | Preserve all results, event timings, selection and scrolling. Style setters are quiet. Base callers can query configured padding if they render their own cells. |
| Retained providers | The C bridge lays out cell slots against its existing uniform padding. | Retained C, WASM gallery controls and language wrappers need separate authoring and geometry checks. The first slice exposes the immediate C configuration. |

## Proposed API

Add `cui_table_set_column_padding(model, key, const cui_border_edges *)` and
`cui_table_get_column_padding(model, display_index, cui_border_edges *)`.
Set after binding the key. NULL restores default padding. The getter returns
false for an unset override and leaves the output alone. All four edges can
be explicitly zero. Only finite edges in the range 0–4096 are accepted.
Allocation or validation failure leaves the prior configuration in place.
The arrays and callback lifetimes of the current model remain unchanged.

Limit model storage to one lazy array for up to 128 columns. Use direct
indexing for mounted cells, shift entries alongside column descriptors on
a move, and remap by key after successful bind validation. Rendering clamps
the applied edges within the actual box budget. Content padding does not
increase column widths, row heights or scroll extents. No public struct grows.

Adding fields to the borrowed column descriptor would change its stride for
existing C callers. Adding another Styled entry point per event facade would
require callers to migrate, and would duplicate the model setup. A global theme
inset alone cannot express a dense amount column next to a padded name column.
The model setter gives every immediate presenter the same opt-in.

## Verification and delivery

The first slice will verify invalid input, explicit zero, copying, keyed move and
rebind, narrow columns, clipping, heading geometry and legacy defaults. Include
focused headless C tests, a reproducible example, generated distributions and
consumer guidance. A subsequent slice can expose the override in retained C and
adapt its interactive cell clipping to the same applied insets. Foreign binding
helpers follow the C and Linux milestones.

## Retained C follow-up

Immediate C and the Composed gallery landed in `eef45404`. The retained C
follow-up adds `cui_bridge_data_table_set_column_padding_v1` and
`cui_bridge_data_table_get_column_padding_v1`. They accept a zero-based
source column and an exactly sized, four-float V1 record. NULL clears the
override. The getter returns EMPTY with its output untouched for inherited
padding. Validation, capacity and allocation errors leave the previous visual
state intact. Updates are quiet and request a redraw. Existing structs and
event queues keep their layouts and contracts.

Use the immediate model's keyed padding storage and the same applied insets
for Styled layout and retained Button visibility. Layout reset can restore
source order without changing padding. Same-count keyed matrix replacement
transfers the allocation after the new model validates. Positional replacement
or a different column count releases it, following the existing column layout
contract. Include the optional allocation in the bridge's table budget and
release the charge when the last override is cleared or the table is removed.
Body bounds, hit boxes and the resize/reorder event sequence stay as documented.
Cell Button placement is verified within the padded rectangle and at both
scroll boundaries, including pinned neighbors.

Extending the old column layout descriptor would change its ABI and combine
padding with unrelated reset semantics. Duplicating padding in retained slots
would leave default text out and require independent clipping rules. The
updated model provides one override for every leaf heading and data cell in
that source column. Static Table, foreign helpers and platform acceptance
remain separate.

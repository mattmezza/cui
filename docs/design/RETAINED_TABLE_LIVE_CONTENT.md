# Retained Table live cell content

The frozen [Table source](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/table/table.rs)
lets applications put controls inside either heading or body cells. Immediate
C already composes children inside the checked cell functions. Retained C has
an explicit passive Row for display children. The Table has no selection,
sorting or row-activation reducer of its own.

| Surface | State and interaction ownership | Evidence and lifetime |
| --- | --- | --- |
| Static Table, rows and cells | Retained tree owns copied names, grid and layout. A cell Item supplies the accessible name. | Passive semantics, no cell interaction events. |
| Passive cell content | App owns a retained Row and children. The slot replaces the visual label when populated. | Inert drawing. No descendant semantics or events. Removing the slot or its children restores the visual label. |
| Live cell content | App owns a retained Row and eligible in-flow child controls with their normal retained state. The Table retains the same name, span and child bounds policy. | The existing child event or notification record carries its own handle, value, ordering and available evidence. No additional cell record. Events follow the original synchronous input/reducer timing and retained polling lifetime. |

Add `cui_bridge_table_cell_live_content_create_v1` for a heading or body
cell Item. Each cell may have one live or passive slot. Keep legacy direct
children and the original passive API unchanged. Use normal retained Rows and
Columns, the existing passive kinds and the supported in-flow controls Button,
Checkbox, Switch, Toggle, Slider, Input, NumberInput and Rating. Popups and
nested viewports need independent sizing, clipping and focus contracts.
Dedicated binding helpers are follow-up.

Render the live Row in the same aligned, padded and clipped cell area. Core's
existing semantic ancestry makes visible controls descendants of their cell.
Opt the cell's clip into suppressing fully clipped semantic descendants in
the completed geometry snapshot. The live Row also clips within the padded
content box. A partly visible control keeps its intersected
pointer target. A fully clipped descendant is omitted, clears focus under
the existing omission rule and cannot receive a new action through the
published snapshot. This uses the existing frame timing. Input already
routed from the prior painted frame remains governed by that frame, as it
does when a sibling or window moves while input is queued. Ordinary scroll
viewports keep their existing offscreen-focus and reveal contracts.

Implicitly treating the passive factory as live would change its semantics
and enable actions in existing apps. A keyed DataTable action record is for
virtual cells and would duplicate static handles. Constraining children to a
single factory-created Button would leave no path for mixed labels,
multiple actions or editable cells. Submit normal retained controls under
the explicit slot and keep the passive grid and the child's interaction
contract independent.

Test layout and stable cell semantics, mixed content and child focus, ordered
keyboard and pointer events, exact accessibility targeting, disabled and
fully clipped controls, slot uniqueness, removal and stale handles, and
visual label fallback. Show an action in the retained C review queue and in
the browser preview.

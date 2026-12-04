# Description List

`cui_description_list` composes borrowed label/value strings or custom callbacks
into horizontal or vertical rows. Items have stable nonzero IDs; duplicate IDs
and invalid dimensions reject the call before it submits layout or semantics.
There is no persistent allocation or interaction state.

The frozen GPUI Kit 0.7.1 `description_list.rs` supplies the defaults: three
columns, horizontal bordered cells, a 120px label, medium 8px/4px padding, 14px
labels at the default 16px text size, and full-width 8px separators. Small and
extra-small use 4px/2px padding; large uses 12px/6px. Unbordered lists remove cell
padding and use size-dependent spacing between rows. Label backgrounds and
foregrounds are independent theme tokens.

The headless row iterator groups spans into 1–10 columns. Zero columns select
three; zero spans normalize to one. Separators occupy isolated rows. Oversized
spans retain proportional shrink, without the upstream empty leading row edge
case. In an incomplete row, CSS flex free space is shared equally: spans 1 and 2
in four columns receive 37.5% and 62.5%, respectively. Percentage box sizing
resolves these widths in the same frame, including after a parent resize.

Set `custom_label_width` to use `label_width` (including zero), and additionally
`label_width_percent` to interpret it as a fraction of the cell. Vertical mode
ignores label width. Callbacks receive a theme copy with the appropriate text
size and color; they own their semantics. Plain content exposes passive labels
inside a group and adds no Tab stops.

## Fit project details to a pane

In retained C, create a `CUI_BRIDGE_DESCRIPTION_LIST` with Item children.
Set each Item's label with `cui_bridge_set_text` and its value with
`cui_bridge_set_detail_text`. Pass a positive width to fix the list's width,
or pass `-1` or `0` to fill the parent. Height is intrinsic, so pass zero.
Use `-1` to share a definite Row with another growing component.

```c
cui_bridge_set_visual_size(app, details, -1, 0);
cui_bridge_set_text(app, area_item, "Area");
cui_bridge_set_detail_text(app, area_item, "Southwest region and nearby cities");
```

Use `options.width = -1` or leave it at zero in immediate C for the same
parent-width behavior. Each default horizontal label takes half its allocated
cell width, up to 120 logical pixels. This includes a growing list beside a
fixed sibling, where the final cell width depends on the sibling and item
spans. Labels and values wrap at their current widths, and the next control
moves with the row on the first resize frame. Built-in text that still exceeds
its lane is clipped visually. Its full text stays in the accessible label.
Custom label widths retain their authored sizes.

Set [text defaults](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)
on the surrounding Row or Column to share font family, size, weight, tracking
and line height. Labels use seven-eighths of the value's font size and keep
their theme color. A named design size chooses the base font size and the
scope still sets the other text properties. Authored callbacks retain their
own text rendering.

The [runnable C workspace](RESPONSIVE_LAYOUT.md#size-a-nested-retained-container)
shows scoped project details in a reading pane that changes width when the
navigation moves above it. The details share the Row with a project Table.
The [preferences example](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)
shows named sizes.

## Reserve details height beside a filling viewport

In a definite retained Column, a DescriptionList reserves the current
height of its wrapped rows before the remaining space goes to a filling
viewport. Place the details above or below the viewport. The Column can
also contain a definite Row where the details share space with an action.

```c
cui_bridge_set_gap(app, project_column, 8);
cui_bridge_set_visual_size(app, details, -1, 0);
cui_bridge_set_visual_size(app, preview, -1, -1);
```

The allocation follows changes to the list's width, text, named size and
inherited line height on the current frame. Width zero also fits a definite
Column. Use a positive width to keep the list's lane fixed while the viewport
resizes. Very narrow cells without a measurable text lane use ordinary layout.

`tests/unit/test_description.c` covers grouping, oversized spans, separators,
first-frame and resized fractions, all four themes/sizes/layouts/border modes,
custom content, wrapped row height, percentage labels, and invalid IDs.
It also resizes a growing list beside a fixed sibling and checks the label
cap, value width, following control position, and authored label widths.

The list and its built-in text use rectangular clips. Custom overflowing
children can cross a cell boundary before reaching the outer list clip. Rich Text values use host callbacks until the complete Text component is
available. The headless fixtures verify immediate and retained resize,
typography, and passive semantic identity.

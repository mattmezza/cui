# Toolbar and ToolbarGroup

Toolbar is a transparent horizontal command container. It exposes Toolbar
semantics, preserves ordinary Tab traversal through its controls, and handles
unconsumed Left/Right keys after its children render. Focus wraps among enabled
Tab stops in the scope, including nested groups. Nested toolbars handle their
own keys first. Hosted inputs retain caret navigation when their input behavior
consumes those events. The toolbar itself is passive. `disabled` suppresses only
its navigation; applications disable hosted controls individually.

This implementation follows the frozen GPUI Kit 0.7.1 `base/src/toolbar.rs` and
`component/src/toolbar.rs`. The website mentions vertical navigation, but the
actual source fixes orientation to horizontal and handles Left/Right only; CUI
follows that implementation.

`cui_toolbar_default()` selects Small. XSmall uses height 28, padding4, gap4,
font12, and sized wrapper 20. Small uses 32/4/4/14/24. Medium uses 48/8/8/14/32.
Large resolves to Medium. Custom preserves its numeric size for control
callbacks while using Medium bar geometry and a 24px sized wrapper, matching the
source's wildcard cases. Invalid enum/nonfinite/negative custom values fail
before submitting the container. Arrays are bounded at 1024 items and borrowed
for the call; no persistent allocations are required.

Each item has a render callback. Sized items receive `prepared=true`, final
preset metrics, and a centered wrapper with a distinct nonzero ID. Their
callback implements the control-specific `prepare_for_toolbar` hook before
applying the final size; arbitrary C callbacks cannot be mutated automatically.
Unsized content gets `prepared=false` and no wrapper. Items render in source
order. A nested group callback forwards the presentation metrics into group
options to inherit the enclosing size. Group carries passive Group semantics
and an optional accessible label, lays out children horizontally and centered,
and adds no padding or gap. Its owner supplies spacing and disables controls.

`cui_toolbar_command_render` is the supplied sized-command callback: it renders
an actual compact ghost button, uses controlled selected/disabled state,
separate visible and accessible names, an optional icon callback, and validated
pointer/keyboard activation. A label-less command requires an accessible name.
Host tooltip display remains an application integration; the renderer does not
invent a tooltip from invisible text. Icon rendering and callbacks are borrowed
for the render call. Custom label commands retain natural content height and
20%-of-size horizontal padding; custom icon commands are square, as in source.

`custom_box=true` supplies a complete container layout/style replacement, rather
than guessing which zero fields in a C aggregate mean a style refinement. It can
add a background/border or override dimensions, but its owner must preserve the
source's intended horizontal layout when desired. Default containers have no
background or border. The surrounding header or pane owns the surface.

The base begin/end API accepts application-owned layout and supports arbitrary
children without the styled layer. Pair end only after a successful begin. A
base toolbar opens a nonmodal focus scope; a base group adds semantics without
owning navigation. All pointer, focus, modal, clipping and inert rules come from
core. Arrays/callbacks/state belong to the application; no platform or Clay types
appear in the public API.

In retained C, create a `CUI_BRIDGE_TOOLBAR` with Item slots. Put text on an
empty Item for a passive label, or add your own controls to its slot. The
shared `cui_bridge_set_design_size` sizes the bar and its built-in labels.
Hosted controls keep their own sizes and queued events.
[Runnable preferences example](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Share typography with an editing toolbar

Set box text defaults around a Toolbar to share its font family, weight,
line height and other text styles with built-in commands and nested
ToolbarGroups. Ordinary command foregrounds use the scoped color when set.
Selected, hovered, pressed and disabled commands use their theme colors.

<!-- toolbar-typography-example-begin -->
```c
#include "cui/cui_toolbar.h"

bool draw_editing_toolbar(cui_context *ui, cui_id id, const cui_theme *theme,
                          const cui_toolbar_item *items, size_t count,
                          cui_design_size size) {
    cui_begin_box(ui, 0, (cui_box){.width = -1});
    const bool ok = cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){
            .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                      CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
            .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
            .font_size = 26,
            .line_height = 42
        });
    const bool submitted = ok && cui_toolbar(
        ui, id, theme, items, count,
        (cui_toolbar_options){.label = cui_string("Editing toolbar"), .design_size = size});
    cui_end_box(ui);
    return submitted;
}
```
<!-- toolbar-typography-example-end -->

Use the host's registered family ID, or family zero for its default. Pass
`CUI_DESIGN_INHERIT` to use the scoped font size. A named design size sets
the label size and keeps the scoped face and line height. The gallery's
**Serif labels** option demonstrates this with the selected design size.

With a typography scope, the default bar keeps its preset height as a
minimum. The bar and sized wrappers fit taller hosted content in the current
frame and center their contents. Callbacks still receive the preset metrics
for preparing individual controls. A custom bar box controls its own height.
The toolbar stays horizontal, so the surrounding layout determines how to
show commands in a narrow pane.

In retained C, set `cui_bridge_set_text_defaults_v2` on the enclosing Row or
Column. Passive Item labels share the typography. A hosted control applies
its own sizing rules and dispatches its ordinary typed events.
[Box typography guide](TYPOGRAPHY.md#share-typography-with-a-box)

## Fit a toolbar beside a growing pane

Place a retained Toolbar beside a growing TextView or Command in a definite
Row. The toolbar can also sit in a fitting Column in that Row. Its current
size, caption text, typography, padding and gaps determine the remaining
width before the pane wraps. Passive Item captions, standard Buttons,
Clipboard triggers and Inputs with a definite width participate.

```c
/* reading and tools are children of the same definite Row. */
check(cui_bridge_set_visual_size(app, reading, -1, 160));
cui_bridge_node toolbar, caption, actions, save;
check(cui_bridge_node_create(app, tools, CUI_BRIDGE_TOOLBAR, "Report tools", &toolbar));
check(cui_bridge_node_create(app, toolbar, CUI_BRIDGE_ITEM, "Stage", &caption));
check(cui_bridge_set_text(app, caption, "Ready for review"));
check(cui_bridge_node_create(app, toolbar, CUI_BRIDGE_ITEM, "Actions", &actions));
check(cui_bridge_node_create(app, actions, CUI_BRIDGE_BUTTON, "Save", &save));
check(cui_bridge_set_text(app, save, "Save report"));
```

With a growing Command, its named Header and Footer can also wrap their
TextViews at the new width in the same step. A toolbar with other hosted
controls, or a row too narrow for the toolbar's natural width, uses ordinary
layout. Use a responsive pane policy when your whole tools pane should stack.
The runnable workspace includes a Clipboard action in the guide toolbar.
[Responsive workspace](RESPONSIVE_LAYOUT.md#reflow-an-editing-row)

## Fit a toolbar above a growing viewport

Put a Toolbar and a filling viewport in the same definite-height Column.
Give the viewport height `-1`. The Toolbar uses its preset height, or
grows with its type and controls when a typography scope is active.

```c
/* toolbar, document and status are direct children of page. */
check(cui_bridge_set_gap(app, page, 8));
check(cui_bridge_set_design_size(app, toolbar, CUI_BRIDGE_SIZE_SM));
check(cui_bridge_set_visual_size(app, document, -1, -1)); /* TextView */
check(cui_bridge_set_visual_size(app, status, -1, 30));   /* Row */
```

The Column reserves the Toolbar's height on the current step, even when
the Toolbar comes after the viewport. Passive captions, standard Buttons,
Clipboard, Input and NumberInput can contribute their heights to a scoped
Toolbar. Other controls in a scoped Toolbar use ordinary layout. Use a
fixed-height wrapper to reserve space for those controls beside a filling
viewport. Hosted actions and editors keep their ordinary queued events.
[Workspace layout](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

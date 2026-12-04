# Foundational controls

## Share typography across choice controls

Set typography on a containing box to share a face, weight, tracking and
line height across the built-in labels of Checkbox, Switch, Toggle and Radio.
RadioGroup uses the same defaults for its labels and descriptions.

```c
#include <cui/cui_components.h>

void notification_choices(cui_context *ui, const cui_theme *theme,
                          cui_id panel, uint32_t family,
                          bool *updates, bool *muted, bool *calendar) {
    cui_begin_box(ui, panel, (cui_box){.width = -1, .gap = 8});
    (void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = family, .weight = CUI_TEXT_WEIGHT_MEDIUM},
        .font_size = 20,
        .line_height = 28,
    });
    cui_checkbox(ui, cui_id_from(ui, "updates"), theme,
                 cui_string("Product updates"), updates, false);
    cui_switch_ex(ui, cui_id_from(ui, "mute"), theme, cui_string("Mute reminders"),
                  muted, NULL, (cui_switch_options){.width = -1});
    cui_toggle_ex(ui, cui_id_from(ui, "calendar"), theme,
                  cui_string("Show team calendar"), calendar, NULL,
                  (cui_toggle_options){.width = -1});
    cui_end_box(ui);
}
```

Use a registered family ID or zero for the host's default face. Default
Medium labels inherit the scope's size. A named design size or a legacy
Small, Extra Small or Large size supplies its own font size. The face and
line height can still inherit. Checkbox and Radio paint callbacks can
refine the resolved label. Built-in state colors continue to come from
each control's theme and presentation.

The indicators keep the dimensions of the control's size setting. With
typography defaults, a text-only Toggle treats its usual height as a
minimum so that a long label can wrap within a constrained width. Use
application layout for a custom content callback. In retained C, set
`cui_bridge_set_text_defaults_v2` on the parent Row or Column.
[Box typography guide](TYPOGRAPHY.md#share-defaults-in-a-retained-ui)

In a [definite retained Row](RESPONSIVE_LAYOUT.md#fill-the-remaining-width-beside-a-fixed-pane),
Checkbox, Switch, Toggle and standalone Radio contribute their current label
and indicator or padding widths before growing siblings wrap. Retained Radio
includes the padding, gap, indicator extent and label typography from its
copied Base paint. Changes to that paint affect the Row on the next step.
In a definite retained Column or Form, the same controls reserve the height
of the label at the current width. A filling preview above or below them
receives the remaining height on that resize frame.
[Choice controls beside a viewport](RESPONSIVE_LAYOUT.md#fit-choice-controls-above-or-below-a-viewport)

## Checkbox indicator fills

Use `cui_checkbox_ex_v2` in a Draw V2 frame with backgrounds enabled. The
palette styles the indicator square. The label, border, checkmark and mixed
dash keep their own paint. The selected phase covers both Checked and Mixed.

```c
#include <cui/cui_components.h>

bool receive_updates(cui_context *ui, const cui_theme *theme, cui_check_state *value) {
    cui_background selected;
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.20f, 0.18f, 0.68f, 1}, 0},
            (cui_background_stop){{0.06f, 0.45f, 0.56f, 1}, 1}, &selected))
        return false;
    return cui_checkbox_ex_v2(ui, cui_id_from(ui, "updates"), theme,
        cui_string("Receive updates"), value, (cui_checkbox_options){0},
        (cui_checkbox_indicator_v2_options){.backgrounds = {.selected = &selected}}, NULL);
}
```

Fill precedence and fallback follow the Switch rules below. Set
`.parts.indicator` if you also want to address the box for a shadow.
Zero leaves the indicator anonymous. An optional rejected phase mask reports
invalid brushes. Ordinary Draw V1 and Draw V2 without backgrounds use the
existing fill. Use `cui_checkbox_events_v2` for synchronous typed requests
with the value and palette captured before callbacks.
[Checkbox events](CONTROL_EVENTS.md) · [Retained example](BRIDGE_DRAW_V2.md#style-a-retained-checkbox-indicator)

## Switch

`cui_switch` retains the bool-pointer convenience interface and renders a real track and
thumb. `cui_switch_ex` adds sizes, disabled state, accessible-name override, optional
custom label content and tooltip, label placement, Tab exclusion, focus-ring suppression,
custom checked color, and persistent spring motion. Zero options select Medium and the
source defaults. Track sizes are 28×16 (Extra Small/Small), 36×20 (Medium), and 44×24
(Large); thumbs have a two-pixel inset. Theme radius below four preserves square themes.
Disabled tracks halve their alpha, while the thumb remains opaque.

Without `on_change`, activation writes the caller's bool. With it, the callback receives
the requested value and the bool stays controlled by the application. It may update the
bool synchronously; painting and checked semantics use the resulting actual value.
Callbacks and content userdata are borrowed for the call. Enter, Space release, pointer
activation on either track or label, and normal Tab traversal use the base Switch.
`skip_tab` removes sequential focus without removing programmatic/pointer focus.

A caller-owned, zero-initialized `cui_switch_state` enables the theme's `spring_move`
response/damping/epsilon policy. Supply monotonic `now_seconds`; the first paint is
immediate, changes retain position and velocity, and settled controls request no frames.
`next_wake_seconds` exposes the next suggested wake while core invalidation requests a
follow-up frame. Reduced motion, zero response, and disabled travel settle immediately.
The convenience function (and an extended call with null state) paints without animation.
The state also owns the optional tooltip reducer; its options need the normal viewport
and elapsed-time inputs described in the surface documentation.

Legacy Switch labels start with 16/20/24-pixel line heights and can inherit box
typography. Tooltip hit ownership covers the whole control. The host text renderer
supplies the requested font weight. `label_left` can place the label before the track.

### Style the track and thumb by state

Pass a `cui_switch_backgrounds` palette to `cui_switch_ex_v2` in a Draw V2
frame with backgrounds enabled. The track and thumb each accept solid fills
or two-stop gradients. The same `cui_state_backgrounds` record works for Button.

```c
#include <cui/cui_components.h>

bool notification_switch(cui_context *ui, const cui_theme *theme, bool *enabled) {
    cui_background active, thumb;
    cui_background_stop start = {
        cui_background_color_from_srgba8((cui_color){55, 48, 163, 255}), 0};
    cui_background_stop end = {
        cui_background_color_from_srgba8((cui_color){14, 116, 144, 255}), 1};
    if (!cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB,
                                    90, start, end, &active) ||
        !cui_background_make_solid(
            cui_background_color_from_srgba8((cui_color){219, 234, 254, 255}), &thumb))
        return false;
    return cui_switch_ex_v2(
        ui, cui_id_from(ui, "notifications"), theme, cui_string("Notifications"),
        enabled, NULL, (cui_switch_options){.design_size = CUI_DESIGN_BASE},
        (cui_switch_backgrounds){.track = {.selected = &active},
                                 .thumb = {.selected = &thumb}}, NULL);
}
```

The fills are copied before synchronous callbacks. A disabled part uses its
disabled fill or the theme. Otherwise an authored visible-focus fill
wins, followed by the on, pressed, hover, and normal phases. An unset on, pressed,
or hover phase can fall back to an explicit normal fill. Omitting normal keeps
the theme fallback. An explicit transparent fill still replaces the built-in fill.
The thumb stays clipped to the track. The fills do not change focus decoration
or motion. Inspect each part's rejected phase mask for invalid supplied brushes.

Use `cui_switch_events_v2` for typed synchronous requests. Its paint and semantic
value use the same entry snapshot as `cui_switch_events`. Ordinary Draw V1 frames
use the theme or the options' checked color. Retained C can copy an individual
part and phase with `cui_bridge_switch_set_background_v1`. The language
builders use the ordinary Switch fills. [Draw V2 setup](CORE_DRAW_V2.md)
[Retained Switch example](BRIDGE_DRAW_V2.md#style-each-part-of-a-retained-switch)
The gallery demonstrates independent track and thumb fills under **Gradient fills**.

## Toggle and ToggleGroup

`cui_toggle` now paints its label without an invented indicator. `cui_toggle_ex` adds
Ghost (default) and Outline variants, four source sizes, arbitrary child content,
accessible-name override, tooltip, Tab exclusion, optional focus outline, independent
corner radii/edge widths, and the same controlled boolean callback contract as Switch.
Pressed and enabled-hovered toggles use accent/accent-foreground; disabled presentation
keeps the source colors and suppresses interaction. Extra Small/Small/Medium/Large have
20/24/32/36-pixel minimum widths and fixed heights, with horizontal padding 2/4/8/12.
A composed icon or long label can grow the width. No automatic focus outline is painted,
matching the frozen source; `focus_ring` is an explicit C accessibility option.

`cui_toggle_group_ex` is the richer source composition. The existing Choice module's
`cui_toggle_group` remains available with its older selection options. Supply stable,
unique item IDs, caller-owned values, and per-item label/content/tooltip configuration.
The passive horizontal Toolbar group overrides child size and variant and combines
group/child disabled state.
Selections are independent; it does not introduce radio exclusivity or roving focus.
Ordinary groups have an eight-pixel gap; segmented groups have zero gap, only outside
corners, and no repeated left border. `custom_gap` permits an explicit spacing override.

Without a group callback, activation writes `values`. With a callback, provide a separate
`requested_values` scratch array of at least `count` elements. Each activation copies the
current rendered vector, flips its corresponding entry, and synchronously reports that
request. The callback may update the owner values immediately. Callback vectors are
borrowed only during the callback. Do not replace item/value storage during rendering.
Child callbacks are superseded by the group, matching the source grouping contract.
Pointer, Enter and Space all report the group request; keyboard delivery fixes a frozen
source limitation. The arrays and tooltip reducers stay application-owned, and rendering
allocates no persistent group state. Invalid sizes, variants, numeric geometry, duplicate
IDs, malformed strings, and insufficient/overlapping request scratch suppress the call.

Toggle labels use the source 1.25 line-height multiplier, subject to core integer layout
quantization. Hosts provide icon content and font weight; these remain rendering gaps.

### Style the Toggle surface by state

Use `cui_toggle_ex_v2` for a bool owner or `cui_toggle_events_v2` to handle
typed requests. `cui_toggle_paint_v2` only paints. A Draw V2 frame with
backgrounds enabled accepts solid and gradient palettes. Draw V1 keeps the
ordinary Ghost or Outline fill.

Disabled uses its own brush or the theme. A visible focused brush wins when
`focus_ring` is enabled, followed by selected, pressed, hovered and normal
state. If the resolved state has no brush, normal is the fallback. Paint
replaces the surface fill. The outline and text colors still come from the
chosen variant and theme, so choose brushes with adequate text contrast.

```c
#include <cui/cui_components.h>

bool draw_pin_toggle(cui_context *ui, const cui_theme *theme, bool *pinned) {
    cui_background selected;
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.60f, 0.87f, 0.97f, 1}, 0},
            (cui_background_stop){{0.91f, 0.69f, 0.96f, 1}, 1}, &selected))
        return false;
    return cui_toggle_ex_v2(ui, cui_id_from(ui, "pinned"), theme,
                            cui_string("Pin this item"), pinned, NULL,
                            (cui_toggle_options){.variant = CUI_TOGGLE_OUTLINE,
                                                 .focus_ring = true},
                            (cui_state_backgrounds){.selected = &selected}, NULL);
}
```

`cui_toggle_group_ex_v2` copies a shared palette before any group request
or child callback runs. Each segment resolves its own phase and anchors its
gradient to its own surface. Controlled requests and sibling repaint follow
the ordinary ToggleGroup rules. Each entry point optionally reports malformed
brushes as a bit mask indexed by `CUI_STATE_BACKGROUND_*` in Draw V2 frames.

[Retained C appearance](BRIDGE_DRAW_V2.md#style-retained-toggles)

# Content components

`cui_content.h` adds controlled alert dismissal; named avatar initials; composable bubble and group surfaces; empty states; keyboard hints; loading indicators; dividers; and a shared delayed hover lifecycle. These portable C11 APIs use the existing theme and draw list. They do not imply complete GPUI Kit family parity.

Alerts carry text naming their severity, an optional title, custom textual icon, banner style, width, and size multiplier. A dismiss button reports activation and updates optional application-owned visibility. Passing false visibility omits the entire subtree next frame. Success and warning currently use the theme primary color with distinct text because the theme has no separate success/warning tokens. Rich content can instead be composed with boxes; the convenience alert renders plain text.

Avatar fallback takes the first scalar of the first and last ASCII-whitespace-separated words, uppercases ASCII letters, and preserves valid non-ASCII UTF-8. Empty or invalid input produces `?`. Its semantic name retains the person's name. Use `cui_avatar_ex` for a host-decoded image, shared design sizes, an identity palette or an anonymous icon. See [profile images and overlapping groups](AVATAR_MESSAGE_EXAMPLES.md).

A retained Avatar reserves its diameter beside a filling viewport, including
in a definite-width header with a wrapping Label.
[Media header example](RESPONSIVE_LAYOUT.md#fit-a-media-header-beside-a-filling-viewport)

Bubble and GroupBox begin/end pairs accept arbitrary child controls or text. Bubble offers filled, secondary, muted, tinted, outline, ghost, and destructive surfaces. The caller supplies child text colors and owns horizontal placement, maximum width, wrapping, reactions, and footer content. Empty provides a plain title and description. Its composed C API also accepts media and action slots, and its plain retained card can fit to the current Row or Column. [Empty guide](EMPTY.md)

## Fit a GroupBox beside a growing pane

The GroupBox title inherits the enclosing box's typography and foreground.
Set the scope before calling `cui_begin_group_box`. A positive GroupBox
width lets long titles wrap inside the themed padding. Use zero for
content sizing, subject to the parent's available width.

In retained C, put the GroupBox beside a growing document in a definite
Row. The row can reserve a fixed GroupBox width immediately. When the
GroupBox itself fits content, the row uses its current heading, measurable
children and horizontal padding. For example, use a TextView for a report
and put its Publish button and status labels in a GroupBox.

```c
/* report (TextView) and actions (GroupBox) are children of report_row. */
cui_bridge_set_visual_size(app, report_row, -1, 0);
cui_bridge_set_gap(app, report_row, 12);
cui_bridge_set_visual_size(app, report, -1, 200);
cui_bridge_set_text(app, actions, "Publication and approval tools");
/* Set actions to a positive width to reserve it for arbitrary content. */
```

A GroupBox in a fitting Column follows the same rule. Children whose width
depends on layout keep the ordinary measurement fallback. To stack the
panes when they run out of room, use
[responsive pane declarations](RESPONSIVE_LAYOUT.md#stack-retained-panes-when-they-no-longer-fit).

## Give a GroupBox the remaining width

A retained GroupBox can take the same width policy as its content. For a
report page, place a GroupBox around the reading pane and put the tools
Column next to it. Set both the card and its TextView to width `-1`. The Row
allocates the card before rendering it. The document wraps at the new inside
width after the theme padding, including during a live resize.

```c
/* guide_card (GroupBox) and tips (Column) share guide_row.
 * guide (TextView) is a child of guide_card. */
cui_bridge_set_visual_size(app, guide_row, -1, 0);
cui_bridge_set_gap(app, guide_row, 12);
cui_bridge_set_visual_size(app, guide_card, -1, 0);
cui_bridge_set_visual_size(app, guide, -1, 160);
```

A GroupBox also fills a definite Column. An unresolved Row uses ordinary
grow layout and may need a follow-up layout when intrinsic siblings change.
A zero allocation omits the card and its controls until space returns.
Use width zero to restore content sizing. The immediate
`cui_begin_group_box` API uses a positive width or its existing content
sizing rule.
[Responsive workspace source](../bindings/bridge/examples/responsive_workspace.c)

## Reserve GroupBox height above or below a growing pane

Place the retained GroupBox and a filling TextView in a definite Column.
The Column accounts for the GroupBox title, the height of supported children,
and the theme padding and gaps before allocating the viewport. Narrowing the
window rewraps the title and any growing Textarea on the same frame.

```c
/* options (GroupBox) and report (TextView) are children of review_column. */
cui_bridge_set_gap(app, review_column, 8);
cui_bridge_set_text(app, options, "Publishing and access review");
cui_bridge_set_visual_size(app, options, -1, 0);
cui_bridge_set_visual_size(app, report, -1, -1);
```

Use a positive GroupBox width for a fixed card or zero for fitting text
and measurable controls. Use width `-1` when a child, such as a growing editing
Row, needs a definite width to measure itself. An auto-growing Textarea
submitted before the viewport can resize it when an edit adds a row. An edit
submitted after the viewport can request a follow-up frame when its height
changes. [Retained Column sizing](RESPONSIVE_LAYOUT.md#fill-the-height-between-a-toolbar-and-a-status-bar)

## Keyboard hints and loading

Keyboard formatting takes modifier bits, the display key label, and an explicit platform convention. It supports Ctrl/Alt/Shift/Win labels and macOS symbols in stable order, reports required bytes, and bounds/NUL-terminates the output. The caller supplies special-key labels; action/keybinding lookup is application-owned. `cui_kbd` styles any resulting string.

The legacy `cui_spinner` is an eight-dot phase ring with Loading status semantics and moving-frame invalidation. Use `cui_spinner_ex` for the source-style decorative Loader SVG, custom color/icon/easing/size and caller-owned bounded wake scheduling; see [Spinner](SPINNER.md). Skeleton supports arbitrary size, radius, a secondary opacity, and a legacy cosine pulse; `cui_skeleton_ex` adds source-style caller-clocked motion. Reduced motion freezes both APIs. Divider accepts horizontal/vertical orientation and length.

`cui_hover_update` is the reusable Tooltip/HoverCard timing reducer. Trigger hover
and keyboard focus open after a configured delay. Hovering card content or
focusing a child keeps the card open. Leaving starts a cancellable close delay.
Escape or disabled closes immediately. Escape suppresses reopening until hover
and focus leave the trigger. Both components use previous-frame trigger geometry
and flip or clamp their portals to the supplied viewport. HoverCard is nonmodal.
Tooltips never own a focus stop, and their descriptions preserve the trigger's
existing semantic details.

### Fit a HoverCard to its children

Submit the trigger first and pass its ID, the viewport and the frame time.
Leave `height` at zero to fit the card around its children. Text wraps
inside the supplied width after accounting for padding. A positive
`max_height` caps the intrinsic card, and clipped content that needs scrolling
can use an explicit scroll region. A positive `height` sets a fixed card size
subject to the viewport.

Placement starts with the previous measurement and clips that frame to the
viewport. If a child changes the fitted height, CUI requests a follow-up frame
to update collision placement. This also works while a card is already open.
`content_revision` is optional and can explicitly request a redraw when
the app moves an anchor within the same viewport. Submit the requested redraw
in idle hosts. The gallery shows this with compact, wrapped and near-edge
profiles. Coordination with other overlay families and native accessibility
announcements remain open.

Headless tests verify UTF-8 validation, formatting truncation, lifecycle transitions, reduced motion and animated redraw, measured geometry, named semantic snapshots, controlled pointer dismissal, actual portal clipping escape, edge flipping, keyboard opening, hover-card retention, Escape suppression, trigger-description preservation, and omission of dismissed content across all four themes. The worker compiles the new files with C11 strict warnings, runs `test_content` linked to the core library, and runs the existing CTest suite. Build/distribution registration belongs to the integrator.

Avatar initials in `cui_avatar_ex` support independent `custom_background` and
`custom_foreground` flags with `background` and `foreground` colors. Zero options
retain the theme primary/on-primary defaults; explicit colors apply only when the
image is missing or invalid, including transparent colors. Photo ring colors
continue to use `custom_ring`/`ring`.

## Compose a Tooltip in C

Use `cui_tooltip_present_v1` from `cui/cui_hover_events.h` after submitting the
trigger. The panel fits its text and uses the theme's popover colors. A
shortcut appears beside the body when it fits and below it at narrow
widths. The panel clamps to the viewport. Supply a positive width or height
to set that dimension explicitly, or cap intrinsic height with `max_height`.
When content height changes, CUI may request a follow-up frame for placement.

```c
#include <cui/cui_components.h>
#include <cui/cui_hover_events.h>

/* Keep hover zero-initialized with the caller's state between frames. */
void draw_help(cui_context *ui, const cui_theme *theme, cui_hover_state *hover,
               cui_rect viewport, float dt) {
    cui_id trigger = cui_id_from(ui, "help-trigger");
    cui_button(ui, trigger, theme, cui_string("Help"), false);
    (void)cui_tooltip_present_v1(
        ui, cui_id_from(ui, "help-tooltip"), theme, hover,
        (cui_hover_options){.trigger = trigger, .viewport = viewport,
                            .gap = 6, .dt = dt, .open_delay = .25f},
        (cui_tooltip_presentation_v1){.text = cui_string("Find keyboard shortcuts"),
                                      .shortcut = cui_string("Ctrl+K")},
        (cui_hover_handler){0});
}
```

For a custom panel body, set `content` to a `cui_content_slot_fn` and provide
a nonempty `description` for the trigger. The callback runs while the panel
is being composed and can submit decorative labels, icons or layout. Its
children paint in an inert subtree, and the trigger keeps the description
without gaining extra focus stops. Put interactive children in a HoverCard
or Popover. The shortcut is a literal visual hint. To announce it, include it
in `description`. Format it from the active application command with the
[Kbd API](KBD.md).

The optional observer runs after composition. `control_result` reports
admission and `changed` reports the final open-state transition. Tooltips
manage their own box balancing. Content and handler userdata are borrowed
during submission. Existing plain-text calls retain their sizing and
presentation. The gallery offers text, shortcut and custom body variants
with copyable C. [Hover event contract](HOVER_EVENTS.md)

### Share typography with the tooltip

Set box typography around `cui_tooltip_present_v1` or `cui_tooltip_group_v1`.
The literal body and shortcut use the scoped face and line height. Their
sizes are 87.5% and 75% of the scoped base size, or of the theme size when
there is no scoped size. The theme supplies the popover and muted colors.
The measured shortcut width determines whether it fits beside the body.
The group reads the scope where it is submitted, after its triggers.

```c
/* Register family 2 with your text provider before using this scope. */
cui_begin_box(ui, 0, (cui_box){0});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 24, .line_height = 30, .style = {.family = 2},
});
draw_help(ui, theme, hover, viewport, dt);
cui_end_box(ui);
```

The gallery's **Larger type and shortcut** preview sets the scope after
submitting the trigger.

### Fit centered text on a retained Tooltip

The plain `cui_tooltip` also accepts box typography. With a scoped font
setting, it fits the text up to 200 logical pixels by default and centers
each wrapped row. Positive `width` or `height` in immediate C set that
dimension explicitly. An intrinsic panel can request a follow-up frame if
its measured height changes the placement near a viewport edge.

For a retained Tooltip, set the scope on an enclosing Row or Column, or
apply it directly to the Tooltip after anchoring it to a live trigger. The
Tooltip's own fields override the corresponding inherited fields. A color
field sets the text tint. Clear the local record with `NULL` to inherit again.

```c
#include <cui/cui_bridge.h>

cui_bridge_status style_hint(cui_bridge_app *app, cui_bridge_node tooltip) {
    const cui_bridge_text_defaults_v2 type = {
        .struct_size = sizeof type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 22,
        .line_height = 30,
    };
    return cui_bridge_set_text_defaults_v2(app, tooltip, &type);
}
```

The gallery's **Centered larger text** example shows the same presenter in
immediate C. Shortcut and callback slots are available through the composed
immediate C API.

## Coordinate Tooltips for a set of controls

Use `cui_tooltip_group_v1` when adjacent controls should share one Tooltip.
Keep one zero-initialized group state per window or independent region.
Submit the controls, then submit their targets together once per eligible
frame. Set a unique panel ID for each trigger.

```c
#include <cui/cui_components.h>
#include <cui/cui_hover_events.h>

double draw_actions(cui_context *ui, const cui_theme *theme,
                    cui_tooltip_group_state_v1 *group, cui_rect viewport,
                    double now_seconds, bool reduced_motion) {
    cui_id search = cui_id_from(ui, "search");
    cui_id files = cui_id_from(ui, "files");
    cui_begin_box(ui, 0, (cui_box){.row = true, .gap = theme->gap});
    cui_button(ui, search, theme, cui_string("Search"), false);
    cui_button(ui, files, theme, cui_string("Files"), false);
    cui_end_box(ui);

    cui_tooltip_target_v1 targets[] = {
        {.panel = cui_id_from(ui, "search-hint"),
         .hover = {.trigger = search, .viewport = viewport, .side = CUI_POPUP_BELOW, .gap = 8},
         .content = {.text = cui_string("Find your work"), .shortcut = cui_string("Ctrl+K")}},
        {.panel = cui_id_from(ui, "files-hint"),
         .hover = {.trigger = files, .viewport = viewport, .side = CUI_POPUP_BELOW, .gap = 8},
         .content = {.text = cui_string("Browse files")}}};
    return cui_tooltip_group_v1(ui, theme, group, targets, 2,
        (cui_tooltip_group_options_v1){.now_seconds = now_seconds, .keyboard_focus = true,
                                      .reduced_motion = reduced_motion},
        (cui_tooltip_group_handler_v1){0}).next_wake_seconds;
}
```

Mouse and pen reveal the first hint after 500 ms. After leaving a trigger,
the group keeps the hint open for up to 300 ms so moving to another trigger
can switch it immediately. With `keyboard_focus` enabled, keyboard-visible
focus can also start a hint. Escape or a primary press on a registered
trigger dismisses it. Presses still reach the original control.

Pass monotonic host time in seconds. Schedule a frame at the returned
nonzero deadline and honor `cui_needs_redraw` for motion and placement.
Cancel the scheduled wake when omitting the entire group. Reduced motion
snaps visual transitions to their final position. Touch users can use
the same controls and need another way to access information conveyed
by hover-only hints.

This is an immediate C API. Existing per-trigger and retained text Tooltip
calls keep their timing and ownership. The WASM gallery's **Managed group**
preview has a copyable two-button example. [Group event contract](HOVER_EVENTS.md#managed-tooltip-group)

## Explicit HoverCard tap mode and relationships

[Style the HoverCard panel in C](HOVER_CARD_EXTENDED.md#style-the-panel-in-c)
with the same fill, padding, radius and bounded shadows as a Popover.

[HoverCard extended policy](HOVER_CARD_EXTENDED.md) adds caller-accepted trigger toggles, a bounded outside-tap workspace and optional current-trigger controls/expanded snapshots. The legacy hover helper is unchanged. The additive raw-primary-release policy uses prior content-only bounds without down/movement requirements; strict outside taps remain the default. Collapsed native accessibility state and foreign wrappers remain separate work.

Typed single-stroke hints and ordinary grouped composition are documented in [Keyboard shortcut hints](KBD.md). For decorative Skeletons with an application-owned busy region and completion status, see the [loading-region example](../examples/loading_region/README.md). These examples distinguish Core/DOM/native event evidence from unverified screen-reader speech.

# Content components

`cui_content.h` adds controlled alert dismissal; named avatar initials; composable bubble and group surfaces; empty states; keyboard hints; loading indicators; dividers; and a shared delayed hover lifecycle. These portable C11 APIs use the existing theme and draw list. They do not imply complete GPUI Kit family parity.

Alerts carry text naming their severity, an optional title, custom textual icon, banner style, width, and size multiplier. A dismiss button reports activation and updates optional application-owned visibility. Passing false visibility omits the entire subtree next frame. Success and warning currently use the theme primary color with distinct text because the theme has no separate success/warning tokens. Rich content can instead be composed with boxes; the convenience alert renders plain text.

Avatar fallback takes the first scalar of the first and last ASCII-whitespace-separated words, uppercases ASCII letters, and preserves valid non-ASCII UTF-8. Empty/invalid input produces `?`. Its semantic name retains the person's name. The circular surface has an explicit pixel size. Image loading, generated hue palettes, exact typographic centering, custom icons, and overlapping groups remain pending.

Bubble and GroupBox begin/end pairs accept arbitrary child controls or text. Bubble offers filled, secondary, muted, tinted, outline, ghost, and destructive surfaces. The caller supplies child text colors and owns horizontal placement, maximum width, wrapping, reactions, and footer content. Empty provides title and description; a custom actionable empty state can use a GroupBox instead. Empty custom-image/icon slots and GPUI's exact typography remain pending.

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
profiles. Tooltip animation, coordination among unrelated overlays and native
accessibility announcements remain outside this behavior.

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
with copyable C. Managed tooltip switching, motion and broader native
accessibility acceptance remain open. [Hover event contract](HOVER_EVENTS.md)

## Explicit HoverCard tap mode and relationships

[Style the HoverCard panel in C](HOVER_CARD_EXTENDED.md#style-the-panel-in-c)
with the same fill, padding, radius and bounded shadows as a Popover.

[HoverCard extended policy](HOVER_CARD_EXTENDED.md) adds caller-accepted trigger toggles, a bounded outside-tap workspace and optional current-trigger controls/expanded snapshots. The legacy hover helper is unchanged. The additive raw-primary-release policy uses prior content-only bounds without down/movement requirements; strict outside taps remain the default. Collapsed native accessibility state and foreign wrappers remain separate work.

Typed single-stroke hints and ordinary grouped composition are documented in [Keyboard shortcut hints](KBD.md). For decorative Skeletons with an application-owned busy region and completion status, see the [loading-region example](../examples/loading_region/README.md). These examples distinguish Core/DOM/native event evidence from unverified screen-reader speech.

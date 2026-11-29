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

## Explicit HoverCard tap mode and relationships

[Style the HoverCard panel in C](HOVER_CARD_EXTENDED.md#style-the-panel-in-c)
with the same fill, padding, radius and bounded shadows as a Popover.

[HoverCard extended policy](HOVER_CARD_EXTENDED.md) adds caller-accepted trigger toggles, a bounded outside-tap workspace and optional current-trigger controls/expanded snapshots. The legacy hover helper is unchanged. The additive raw-primary-release policy uses prior content-only bounds without down/movement requirements; strict outside taps remain the default. Collapsed native accessibility state and foreign wrappers remain separate work.

Typed single-stroke hints and ordinary grouped composition are documented in [Keyboard shortcut hints](KBD.md). For decorative Skeletons with an application-owned busy region and completion status, see the [loading-region example](../examples/loading_region/README.md). These examples distinguish Core/DOM/native event evidence from unverified screen-reader speech.

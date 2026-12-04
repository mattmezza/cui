# Progress

Progress uses a controlled normalized fraction (`0..1`). Submit it each frame;
its numeric semantic value is the target fraction even while the visible bar
animates. Indeterminate progress is busy and has no numeric value in the browser
accessibility bridge. It never adds a Tab stop.

```c
#include <cui/cui_components.h>

void draw_download(cui_context *ui, const cui_theme *theme,
                   cui_progress_motion *motion, float fraction, double now) {
    cui_progress_options options = cui_progress_defaults();
    options.name = cui_string("Downloading assets");
    options.size = CUI_CONTROL_SMALL;
    options.motion = motion;
    options.now_seconds = now;
    cui_progress_ex(ui, cui_id_from(ui, "download"), theme,
                     fraction, 240, options);
}
```

Keep a zero-initialized `cui_progress_motion` in application state and supply a
monotonic host clock in seconds. The first submission displays the value
immediately. Later changes animate over 180ms by default, and reversing a target
continues from the currently displayed value. Set `duration` to customize it;
zero selects the default. `reduced_motion`, or context reduced motion, snaps to
the target. The return value reports whether another animation frame is needed;
CUI also invalidates the context while moving.

For a loading bar, set `indeterminate = true`. The defaults use the frozen
one-second cycle: the segment grows from the left, then contracts toward the
right using quadratic ease-in-out. Reduced motion produces a static centered
35% segment. Invalid or negative clock values also select that static segment.
A zero-initialized options struct preserves the earlier CUI 1.6-second,
fixed-width 30% loading cycle; explicitly set `source_motion = true` or use the
constructor to select the source-style cycle.

Extra-small/small/medium/large heights are 4/6/8/10px; positive `height` overrides
them. The bar radius is half its height, except that a square theme remains
square. `custom_corners` and `corners` refine each corner on both track and fill.
`custom_color` and `color` override the solid fill, including transparent color;
the track uses 20% of its alpha. Zero/negative/nonfinite width selects 160px.
Nonfinite fractions become zero; finite fractions clamp to `0..1`. CUI uses
fractions rather than the reference's `0..100` percentage API.

## Style the track and fill

Use `cui_progress_ex_v2` in a Draw V2 frame with backgrounds enabled. The
track and fill accept independent solid or gradient brushes, including
transparent paint. A null brush uses the ordinary theme or color override.
CUI consumes the brushes during submission. Draw V1 keeps the ordinary
colors. The WASM gallery exposes **Gradient fills** for linear Progress.

```c
#include <cui/cui_components.h>

cui_progress_result draw_upload(cui_context *ui, const cui_theme *theme,
                                 float fraction, cui_progress_options options) {
    cui_id id = cui_id_from(ui, "upload");
    cui_background fill;
    if (!cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.03f, 0.58f, 0.77f, 1}, 0},
            (cui_background_stop){{0.64f, 0.12f, 0.82f, 1}, 1}, &fill))
        return cui_progress_ex_v2(ui, id, theme, fraction, 240, options,
                                  (cui_progress_backgrounds){0});
    return cui_progress_ex_v2(ui, id, theme, fraction, 240, options,
                              (cui_progress_backgrounds){.fill = &fill});
}
```

The result carries the track and any submitted fill ID. For a zero-width
fill, the fill ID is zero. Use `cui_progress_part_id` to derive candidate
IDs from the owner. Target the result's available IDs for box effects such
as shadows in the same frame. The track clips its fill. A malformed brush
on a submitted part in an enabled Draw V2 frame leaves that part's ordinary
color and sets the corresponding `1u << CUI_PROGRESS_*` result bit. The
circle has a separate raster painter.

## Retained C

Create a `CUI_BRIDGE_PROGRESS` node and set its normalized target with
`cui_bridge_set_value`. Use `cui_bridge_set_design_size` for a named track
height. By default, the 160-logical-pixel track is a determinate bar
that updates immediately. Call `cui_bridge_progress_set_motion_v1` to
animate changes or show indeterminate loading. Animated mode takes a duration
in seconds from 0 to 60, with zero selecting 180ms. In animated mode, changing
the duration applies to the next transition. Pass zero for immediate or
indeterminate mode. The bar uses the app clock and the context's reduced
motion preference. Its target value remains available while loading.

[Style a retained bar with Draw V2](BRIDGE_DRAW_V2.md#style-retained-progress)

### Fit a retained Progress bar to its pane

Set width `-1` to fill the current definite Column or to share an ordinary
definite Row with other growing components. A positive width specifies a fixed
track width. Width `0` restores the default of 160 logical pixels. The height
can also be set in logical pixels. Height `0` keeps the selected design size.

```c
/* save_row contains a fixed-width status column and the Progress bar. */
cui_bridge_set_visual_size(app, save_row, -1, 0);
cui_bridge_set_gap(app, save_row, 12);
cui_bridge_set_visual_size(app, status_column, 112, 0);
cui_bridge_set_visual_size(app, save_progress, -1, 0);
```

In an unresolved container, the fill-width bar uses the default width. A
definite zero allocation omits its paint and semantic node for the frame. The
same handle retains the target value and styles. Resizing a visible bar scales
its currently animated fraction into the new track. [Preferences app](../bindings/bridge/examples/form_sizes.c)
In a definite Column with a filling viewport, a retained linear track
contributes its explicit or named height on the current frame.
[Standalone actions](RESPONSIVE_LAYOUT.md#use-standalone-actions-beside-a-filling-viewport)

### Style a retained Progress shadow

Query `CUI_BRIDGE_SHADOW_TRACK` and `CUI_BRIDGE_SHADOW_FILL` on the Progress
handle, then set the copied layers with `cui_bridge_set_target_box_shadows_v1`.
MAIN aliases TRACK. A drop shadow on the track can extend outside the bar
where its parent allows. The fill shadow stays clipped to the track and is
drawn whenever there is a visible segment. Both parts support inset shadows.
The Preferences app uses an inset track and a fill shadow for save feedback.
[Runnable C app](../bindings/bridge/examples/form_sizes.c) ·
[Target and ownership guide](BRIDGE_PART_SHADOWS.md#toggle-faces-and-linear-progress)
· [Notification preferences example](DESIGN_SIZES.md#build-a-form-with-an-adjustable-size)

## Base composition

`cui_progress_measure` is allocation-free, independent geometry in normalized
track units. It returns the clamped fraction, segment start/length and whether
loading needs another frame. An application can scale the geometry to pixels and
paint its own track, indicator or arbitrary child content with Core boxes.

Inside the root box, call `cui_base_progress` with the same ID to register
progress semantics without painting. The styled adapter uses this same base
behavior. There is no independent interaction reducer in the styling layer.

`cui_progress_animate` is a caller-owned deterministic value transition, also
usable by custom styling. Its duration is explicit, with zero meaning instant;
invalid arguments preserve the state and output. A regressing clock is held at
the last observed time. The move easing is cubic-bezier `(0.2,0,0,1)`; arbitrary
easing/theme-motion-token overrides remain a separate API gap.

The loading formula and sizes follow the [frozen Progress source](https://github.com/longbridge/gpui-kit/blob/87d10ae5e1299d1be18670a37570c5402f952e34/crates/component/src/progress/progress.rs).
The quadratic easing was checked against its pinned `gpui-pre 0.3.8` dependency
(crate SHA-256 `d7f0bc3ebba070f8981b3f8e905a12f47d27794a30d029e59cdb9edf7a4b3360`).
No engine or runtime dependency is added. Base and styled tests cover geometry,
cycle boundaries, reduced motion, colors/sizes, reversal continuity, clock
regression, invalid-state transactionality and controlled semantics.

## ProgressCircle

`cui_progress_circle` uses the same controlled fraction, semantic behavior,
caller-owned value motion and source loading cycle. Start from
`cui_progress_circle_defaults`. Its nested `progress` options supply size,
name, clock, loading/reduced-motion flags and color; bar height/corner/style
fields do not affect the ring. Extra-small/small/medium/large diameters are
8/12/16/20px. A positive `diameter` overrides them up to256px.

Keep a `cui_progress_circle_state` with writable RGBA storage, capacity and a
zero initial revision. Defaults rasterize at twice logical size; required storage
is `ceil(diameter*raster_scale)^2*4` bytes. Scale must be greater than zero and at
most4; output is bounded to512px per side. Pixels are borrowed by the draw list:
retain them unchanged until rendering completes. Use distinct state/storage for
simultaneously displayed circles. Insufficient capacity submits no UI, invokes
no child callback and preserves motion, pixels and revision.

The optional content callback composes children at the ring's center. Use a
larger custom diameter for a text label. It runs synchronously; its user data and
borrowed strings follow normal Core frame/render lifetimes. The circle is a
progress indicator, with no automatic interaction or Tab stop.

`cui_progress_circle_measure` exposes pure annulus/start/end geometry;
`cui_progress_circle_raster` produces a portable4x4 antialiased RGBA bitmap
without allocating. Stroke width is `min(diameter*0.15,5)`, with clockwise arcs
starting at12 o'clock and a20%-alpha track. Transparent/custom colors remain
explicit. CUI uses its raster sampling rather than GPUI vector paths; the
reference's0.0001-radian path-closing seam for spans at least half a turn is not
reproduced. Arbitrary vector/style refinement and child clipping are application
composition, not automatic source tree reproduction.

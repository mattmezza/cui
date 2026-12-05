# Letter spacing

Set `cui_text_style.letter_spacing` to a signed distance in logical pixels. A
value of `2` adds two logical pixels between eligible visual shaping clusters;
`-1` compresses them by one. Density scales the distance with the rest of the UI.
Zero preserves the existing natural shaping and layout path.

Build Core, providers, renderers and applications against matching headers.
Zero-initialize style and config values or use designated initializers.

## Configure the provider

Tracking is opt-in. The provider must measure, shape contextual lines and draw
with the same cluster policy. Native `cui_text` with Bidi enabled supports it:

```c
cui_config config = {
    .measure_user = font,
    .measure_styled = cui_font_measure_styled,
    .text_geometry = cui_font_text_geometry,
    .text_geometry_line = cui_font_text_geometry_line,
    .text_capabilities = cui_font_text_capabilities(),
};
cui_context *ui = cui_create(config);

/* Inside a frame, within the desired available width. */
cui_text_style style = {.letter_spacing = 1.5f};
bool ok = cui_text_paragraph_colored(
    ui, cui_string("Clear typography"), 24,
    (cui_color){255, 255, 255, 255}, 30, style, true, NULL, 0);
```

`cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING` reports the configured
provider promise; it requires both styled measurement and contextual geometry.
Custom providers may set the bit only when all their measurement, geometry and
rendering paths implement this contract. Their caches must include tracking
where they retain positioned shapes. A legacy measure callback is insufficient.
The capability does not guarantee that a particular font covers the text.

| Provider / renderer | Nonzero tracking |
| --- | --- |
| Native HarfBuzz + Bidi, software, SDL_Renderer, SDL_GPU and Sokol GLCORE | Supported |
| Native build without Bidi | Unavailable |
| Default Canvas gallery provider | Unavailable |
| Opt-in shaped WASM gallery | Supported with the supplied fonts |

The native bridge host configures the capability. Retained C sets the spacing
with `cui_bridge_set_text_defaults_v2` and
`CUI_BRIDGE_TEXT_DEFAULT_LETTER_SPACING`. Other native hosts opt in through the
configuration above. Manual glyph callbacks receive positioned glyph coverage.
[Retained C typography](TYPOGRAPHY.md#select-faces-and-formatting-in-retained-c)

With Sokol GLCORE, configure the same native font on the renderer and in
the Core context. At uniform densities up to 16×, solid foregrounds,
byte-color spans and linear gradients rasterize at the physical pixel density.
Tracking still uses logical units. Anisotropic targets and densities above
16× use the 1× logical raster for solid foregrounds and color spans. Linear
gradients require a uniform density within the supported range.
[Sokol renderer setup](../backends/sokol/README.md)

Unsupported geometry returns `CUI_TEXT_LAYOUT_UNAVAILABLE`; measurement returns
zero, boolean submission/drawing returns false, and void text helpers submit
nothing. Prefer boolean paragraph/contextual APIs when failure matters. Invalid
values return the existing invalid/failure result. No provider silently counts
UTF-8 bytes, draws individual characters or substitutes solid default text.
The default gallery leaves this capability disabled. Its headless Chromium probe
measured an extra 5 px on a single Latin glyph with `letterSpacing = "5px"`,
while the Arabic sample kept its original width. The default `TextMetrics`
interface exposes whole-run measurements. CUI needs cluster positions as
well as the same trailing-edge rule in both layout and paint.
[HTML canvas text metrics](https://html.spec.whatwg.org/multipage/canvas.html#textmetrics)

The optional [shaped WASM gallery](TYPOGRAPHY_ROADMAP.md#shared-shaper-in-wasm)
measures, wraps and positions text with the native provider. Theme exposes a
Letter spacing control and copyable C. The companion browser fixture checks
tracking geometry and compares composited glyph tiles with the software renderer.

## Shaping and negative values

HarfBuzz shapes complete directional/script runs first, preserving required and
optional ligatures, kerning, Arabic joining and combining-mark placement. A
ligature remains one cluster; tracking does not split it into individual letters.
Spacing is then inserted between positive-advance clusters in visual order,
including spaces and across visual run boundaries. Zero-advance clusters,
including standalone default-ignorables, earn no gap. Combining and emoji
sequences follow the shaper's cluster boundaries. This is cluster tracking, not
CSS per-character spacing.

There is no gap after the final eligible cluster of a visual line. Hard breaks
reset spacing; empty lines and a single cluster gain no width. Tabs retain the
provider's existing shaping behavior; this API introduces no tab stops.

Negative tracking can overlap glyph ink. Each eligible cluster's advance after
its following gap must remain nonnegative and all geometry must remain finite.
A value that would reverse progression rejects the line; it is never clamped.
Glyph ink may extend outside advance bounds, as it already can for italic text.
Cluster-edge carets and selection include the following gap. Hit testing remains
based on those edges, with its existing affinity rule for coincident positions.
Original glyph advances remain available in `cui_text_glyph`; adjusted glyph
positions, cluster spans and layout width describe the tracked result.

Wrapping measures the exact contextual candidate line, so its last cluster has
no trailing gap. It keeps shaped clusters intact. Core reuses the contextual
width of an explicit line when it fits or when the wrap policy is
`CUI_TEXT_WRAP_NONE`. With wrapping disabled, a narrower pane can clip the
line, while alignment and line-anchored paint use the full shaped advance.
When a line needs a soft break, Core measures candidates in the same layout
pass. A word moved to a new row is measured again from that row's start.
Tracking can cost more than ordinary wrapping. Joining or ligatures can
change at a chosen line boundary.

Color spans, gradients, alignment, clipping and inherited opacity use the same
tracked geometry. Paint changes do not change shaping. Native glyph raster
cache keys stay unchanged because tracking moves glyph origins and does not
change their glyph IDs, faces or raster sizes.

## Verification scope

`test_letter_spacing.c` checks real-font cluster and glyph identity, positive and
negative widths, no final gap, combining marks, ligatures, zero-width text,
caret/hit/selection consistency, narrow/wide reflow, unsupported providers and
software pixels. A counted native-provider fixture verifies one contextual
query per intact line, bounded candidate queries when the pane narrows, and
right alignment and line-anchored gradients at both widths. An optional Arabic
font argument exercises joining, RTL and
mixed-direction runs. `test_letter_spacing_sdl.c` checks actual SDL pixels at
1×, 1.5× and 2×, including gradient coverage. `sokol_text_layout` compares
solid, span-colored and gradient framebuffer coverage with native raster
output at the same densities, and verifies positive and negative spacing and
coverage-cache reuse. `sdl_gpu_text` compares atlas coverage, logical glyph
quads and span ink against the native raster at those densities. It checks
both spacing signs and coverage reuse within one density. Native tests use
the private-display wrapper. Sokol's tracking pixels are verified on Linux
software OpenGL. `sdl_gpu_gradient` also checks the tracked raster through the
offscreen Vulkan shader and swapchain. Physical-window acceptance and Canvas
tracking remain open.

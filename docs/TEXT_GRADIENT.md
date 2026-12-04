# Gradient text

`cui_text_paragraph_painted` paints real glyph coverage with a continuous linear
color field. One glyph can contain many colors. Wrapping, shaping, fallback,
contextual line sources, alignment, carets and selection retain their existing
geometry. The paint does not insert extra text runs or split shaping clusters.

```c
cui_text_gradient_stop stops[] = {
    {0, {236, 72, 153, 255}},
    {1, {59, 130, 246, 255}},
};
cui_text_paint paint = {
    .kind = CUI_TEXT_PAINT_LINEAR,
    .x0 = 0, .y0 = 0, .x1 = 1, .y1 = 0,
    .anchor = CUI_TEXT_ANCHOR_BLOCK,
    .stops = stops, .stop_count = 2,
};
bool ok = cui_text_paragraph_painted(ui, cui_string("A colorful heading"),
    36, 44, (cui_text_style){0}, true, CUI_TEXT_ALIGN_LEFT, paint);
```

Call inside an active frame. Check the returned boolean and frame error. Core
copies the 2–8 stops into frame storage; the caller may reuse its array after the
call. The emitted stop pointers and text remain borrowed until frame invalidation.
A retained draw-list snapshot must deep-copy both. `cui_typography_text_painted`
provides the same operation using a typography token. A zero-initialized solid
paint uses `paint.color` through the existing solid paragraph path.

In retained C, copy an inline gradient into a Label with
`cui_bridge_label_set_text_gradient_v1`. Choose block or line anchoring.
With a configured Label width and wrap policy, changing the paint preserves
the submitted geometry. The bridge owns the stop record until it is replaced,
reset or removed with the Label. [Retained workspace heading](LABEL.md#paint-a-retained-heading-with-a-gradient)

Command also accepts paint for normal, selected and disabled built-in result
titles. A title and its ellipsis share the same gradient axis.
[Command result paint](COMMAND.md#set-the-result-title-paint-by-state)

## Fit a gradient heading beside a status label

Use `cui_text_ellipsis_painted` for a single-line heading in a constrained row.
With `.width = -1`, the heading uses the space remaining after the row's other
children. It truncates on the same frame that the row resizes. Both the visible
prefix and the ellipsis share an axis anchored to their combined advance box.
The full heading remains the accessible name.

```c
#include <cui/cui_components.h>
#include <cui/cui_text_overflow.h>

bool draw_report_heading(cui_context *ui, const cui_theme *theme, float width) {
    const cui_text_gradient_stop stops[] = {
        {0, {244, 40, 90, 255}}, {1, {30, 90, 250, 255}},
    };
    const cui_text_paint paint = {
        .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2,
    };
    cui_begin_box(ui, cui_id_from(ui, "report-header"),
                  (cui_box){.row = true, .width = width, .fixed_width = true, .gap = 12});
    bool ok = cui_text_ellipsis_painted(
        ui, cui_id_from(ui, "report-heading"), cui_string("Quarterly workspace report"),
        (cui_text_ellipsis_options){.width = -1, .font_size = 24}, paint);
    cui_begin_box(ui, cui_id_from(ui, "report-status"),
                  (cui_box){.width = 64, .fixed_width = true, .align_x = CUI_ALIGN_CENTER});
    cui_label(ui, theme, cui_string("Draft"));
    cui_end_box(ui);
    cui_end_box(ui);
    return ok;
}
```

Call inside an active frame, passing the available row width. The heading sizes
to the chosen face's natural height. Paint overrides the ellipsis options'
color and inherits opacity from the containing box. Both parts use the same
normalized endpoints, and each retains the standalone shaping behavior of
`cui_text_ellipsis`. The C helper copies text and stops during submission.
The solid prefix and ellipsis each inherit the enclosing box opacity once.

For custom layout-aware drawing, `cui_prepaint_emit` also accepts a linear text
command. Resolve the endpoints in global logical coordinates. The writer
copies the stops into bounded frame storage and applies inherited opacity
before returning. A
malformed paint rolls back that callback's output. Exhausting frame storage
empties the final draw list, as with other prepaint capacity failures.

## Coordinates and interpolation

Input endpoints are finite normalized coordinates in [0, 1], and must differ.
Use (0,0) to (1,0) for rightward paint, (0,0) to (0,1) for downward paint, or
(0,0) to (1,1) for a diagonal. Reversing endpoints reverses the direction.
`CUI_TEXT_ANCHOR_BLOCK` uses the complete paragraph layout container, including
hard breaks and empty rows. Every visual row receives the same resolved axis.
`CUI_TEXT_ANCHOR_LINE` restarts the axis in each aligned visual row. The line
box uses the row's advance width and layout line height. Extra leading stays
inside the gradient field while glyphs keep their vertically centered draw
origin. Ink can extend beyond the line box. Draw commands contain resolved
global logical coordinates.
A resolved axis collapsed by an empty layout dimension samples its final stop.

Choose **Vertical gradient per line** in the Theme gallery to see the ramp
restart when a paragraph wraps. The usage panel copies the selected family,
size and line height along with the downward axis.

Stop positions are finite, nondecreasing values in [0, 1]. Outside the first or
last stop, extend that stop's color. Equal positions make a hard edge: the last
stop at the exact position wins. Project each pixel center onto the axis.
Interpolate **premultiplied, encoded sRGB byte channels**, including alpha, then
unpremultiply and round to RGBA8. This is neither linear-light nor Oklab
interpolation. Transparent red to opaque blue therefore has a blue midpoint with
half opacity. Multiply the sampled alpha by glyph coverage. Ancestor opacity is
applied once to copied stop alpha in Core. Existing surface compositing follows.
This explicit contract does not promise CSS gradient color-space equivalence.

## Renderer support

Software and SDL_Renderer advertise `CUI_RENDER_TEXT_LINEAR_GRADIENT` when a native font is
available. They sample actual glyph masks. SDL samples in logical coordinates at
the current raster density, preserving Retina positioning and existing solid
text cache behavior. Its temporary colored glyph surface is bounded to 4 MiB;
allocation or renderer errors return failure. Painted glyph results are not
cached by paint identity.

Sokol GLCORE advertises the same capability with a native font. Gradient text
requires uniform physical density up to 16×. Sokol samples physical glyphs at
pixel centers in logical coordinates and draws them in command order through
the original clips. With a native Bidi build, gradients also honor letter
spacing. Sokol allocates a 1024 × 1024 RGBA8 transient atlas and 4 MiB of
CPU staging on first use, then uploads only occupied rows each frame. GPU atlas
storage follows the Sokol runtime's in-flight image count. A density or capacity
failure returns before clearing the target. Solid glyphs retain their own cache.

SDL_GPU advertises the same capability with a native font. Its fragment shader
samples the field at the drawable pixel center and applies the same shaped
coverage atlas used by solid text. Changing the stops can reuse cached coverage.
Uniform scales through 16× use physical glyph rasters. Unequal X/Y scales and
scale above 16× use the 1× coverage raster, with the gradient still sampled at
each drawable pixel. The Vulkan adapter uploads a 176-byte uniform for each
painted command that emits glyphs. It uses no extra glyph texture.

The Canvas module `web/modules/cui_text_paint.js` paints one complete shaped
visual row into a coverage mask, then samples the same field per physical pixel.
It preserves contextual shaping and italic ink overhang. Existing clipping,
alpha and compositing apply when the mask is drawn. Its temporary mask is bounded
to 4 MiB per row. Positive axis-aligned scale and translation are supported;
rotation, shear, invalid paint and oversized masks throw explicit errors.

Custom renderers must inspect the capability and paint kind, and implement the
documented sampling or reject the list. Ignoring paint and drawing a solid
substitute is unsupported.

Gradient text and byte color spans are separate paint modes. Linear paint
uses one axis, and selection highlighting is a separate draw operation.
Retained Label gradients are available from C. The high-level language
builders expose ordinary Label text.

## Validation and integration

`tests/integration/test_text_gradient.c` checks copied stops, opacity, block and
line anchors, wrapping and identical bounds/caret/selection queries, hard edges,
transparent interpolation and two colors inside one actual native glyph.
`test_text_gradient_sdl.c` checks captured glyph pixels and clips at densities
1, 1.5 and 2 under private Xvfb. The `sokol_text_gradient` test reads an RGBA8
framebuffer at the same densities on Linux software OpenGL, including nested
clips, alpha blending, atlas exhaustion and recovery. `sdl_gpu_gradient` compares
Vulkan readback at those densities with the native raster and CPU paint sampler.
It covers clipping, hard stops, translucent interpolation and failed-list
recovery. The test uses SDL offscreen and requires a headless Vulkan swapchain.
Physical-window acceptance remains open. `tests/web/test_text_gradient.py` runs headless
Chromium pixel checks at the same densities and compares contextual italic mask
coverage with a direct full-line Canvas fill.

For integration, register the native tests with an explicit font fixture, copy
the new browser module with the gallery, and inline the private paint helper when
generating the Core amalgamation. Regenerate distribution/SDK artifacts together
with the public draw-command layout change. Test native builds through
`python scripts/test_local.py --build-dir <build>`; browser tests stay headless.

## Public gallery example

Open **Theme** in the public gallery, then change **Typography paint** from
**Solid text** to **Linear gradient paragraph**. The typography sample uses the real
Core painted-paragraph API with copied pink-to-blue stops; the browser receives
the resolved axis and stops from WASM. The font family, size, weight and italic
controls continue to apply. The gradient's paragraph wraps within the sample
container. The solid sample keeps its existing single-line presentation.

The component's copy button supplies the painted-paragraph C example while the
gradient is selected. Its **Gradient text** guide link opens this guide. This
uses the existing Theme entry and preserves all 78 catalog families. Select
**Linear gradient heading** to see a heading truncate beside a fixed Draft label
as its container narrows and restore its full text when space returns. This mode
copies the corresponding `cui_text_ellipsis_painted` example.

`tests/web/test_gradient_gallery.py --directory <built-gallery>` loads the real
compiled gallery, changes the public paint control, checks serialized paint
stops and resolved coordinates, and reads actual glyph interiors. It exercises
desktop and 390px viewports at device pixel ratios 1 and 2, heading
truncation and restoration during resize, copyable code, the return to solid
paint and guide navigation. The mobile preview also checks word wrapping,
wrapping anywhere, horizontal overflow, and the glyph position and gradient
axis after changing line height. Canvas bounds the glyph mask to the visible
viewport and active clips, with the paint axis still in layout coordinates.
